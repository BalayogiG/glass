#include "server.h"

#include <QDateTime>
#include <QRandomGenerator>
#include <QTimer>

namespace {

QByteArray header(const QList<QByteArray> &lines, const QByteArray &name) {
    for (const QByteArray &line : lines) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0 && line.left(colon).toLower() == name)
            return line.mid(colon + 1).trimmed();
    }
    return {};
}

// A web page elsewhere can point its own domain name at this machine (DNS
// rebinding). Devices here are only ever given an address, so refuse names.
bool addressedByNumber(const QByteArray &host) {
    const QByteArray name = host.left(host.lastIndexOf(':') < 0 ? host.size() : host.lastIndexOf(':'));
    return name == "localhost" || !QHostAddress(QString::fromLatin1(name)).isNull();
}

} // namespace

bool Server::listen(const QList<QHostAddress> &addresses, quint16 port) {
    close();
    for (const QHostAddress &address : addresses) {
        auto *listener = new QTcpServer(this);
        if (!listener->listen(address, port)) {
            delete listener;
            close();
            return false;
        }
        connect(listener, &QTcpServer::newConnection, this, [this, listener] { accept(listener); });
        m_listeners << listener;
    }
    m_wrong = 0;
    m_lockedUntil = 0;
    newPin();
    return listening();
}

void Server::close() {
    qDeleteAll(m_listeners);
    m_listeners.clear();
    revoke();
    for (QTcpSocket *socket : QSet<QTcpSocket *>(m_sockets))
        socket->abort();
}

quint16 Server::port() const {
    return m_listeners.isEmpty() ? 0 : m_listeners.first()->serverPort();
}

void Server::newPin() {
    m_pin = QString("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QChar('0'));
    emit pinChanged();
}

void Server::revoke() {
    m_tokens.clear();
    for (QTcpSocket *socket : QList<QTcpSocket *>(m_viewers))
        socket->abort();
}

QStringList Server::viewers() const {
    QStringList addresses;
    for (const QTcpSocket *socket : m_viewers)
        addresses << socket->peerAddress().toString();
    return addresses;
}

void Server::broadcast(const QByteArray &jpeg) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (QTcpSocket *socket : std::as_const(m_viewers)) {
        // A slow device skips frames instead of falling ever further behind.
        if (socket->bytesToWrite() > 0)
            continue;
        // An unchanged picture is only worth repeating now and then. This is per
        // device: one that skipped the latest change must still get it.
        Sent &sent = m_sent[socket];
        if (sent.jpeg == jpeg && now - sent.at < 500)
            continue;
        sent = {jpeg, now};
        socket->write("Content-Type: image/jpeg\r\nContent-Length: " + QByteArray::number(jpeg.size()) + "\r\n\r\n");
        socket->write(jpeg);
        // The boundary goes with its frame: browsers paint on seeing it.
        socket->write("\r\n--frame\r\n");
    }
}

void Server::accept(QTcpServer *listener) {
    while (QTcpSocket *socket = listener->nextPendingConnection()) {
        socket->setParent(this);
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            m_pending.remove(socket);
            m_sockets.remove(socket);
            m_sent.remove(socket);
            if (m_viewers.removeOne(socket))
                emit viewersChanged();
            socket->deleteLater();
        });
        if (m_sockets.size() >= MaxSockets) {
            m_sockets.insert(socket);
            socket->abort();
            continue;
        }
        m_sockets.insert(socket);
        m_pending.insert(socket, {});
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
        // A connection that never finishes its request doesn't keep its slot.
        QTimer::singleShot(10000, socket, [this, socket] {
            if (m_pending.contains(socket))
                socket->abort();
        });
    }
}

void Server::respond(QTcpSocket *socket, const QByteArray &status, const QByteArray &body, const QByteArray &headers) {
    socket->write("HTTP/1.1 " + status + "\r\nContent-Length: " + QByteArray::number(body.size())
                  + "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Frame-Options: DENY\r\n" + headers + "\r\n"
                  + body);
    socket->disconnectFromHost();
}

void Server::read(QTcpSocket *socket) {
    if (!m_pending.contains(socket)) {
        socket->readAll();
        return;
    }
    QByteArray &request = m_pending[socket];
    request += socket->readAll();
    if (request.size() > 8192) {
        socket->abort();
        return;
    }
    const qsizetype split = request.indexOf("\r\n\r\n");
    if (split < 0)
        return;
    const QList<QByteArray> lines = request.left(split).split('\n');
    const int length = header(lines, "content-length").toInt();
    if (length < 0 || length > 1024) {
        socket->abort();
        return;
    }
    if (request.size() < split + 4 + length)
        return;
    const QByteArray body = request.mid(split + 4, length);
    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    m_pending.remove(socket);

    if (first.size() != 3 || !addressedByNumber(header(lines, "host")))
        return respond(socket, "400 Bad Request");
    const QByteArray method = first[0], path = first[1];

    bool paired = false;
    for (const QByteArray &cookie : header(lines, "cookie").split(';'))
        if (cookie.trimmed().startsWith("glass=") && m_tokens.contains(cookie.trimmed().mid(6)))
            paired = true;

    if (method == "GET" && path == "/") {
        emit visited();
        return respond(socket, "200 OK", m_page, "Content-Type: text/html; charset=utf-8\r\n");
    }
    if (method == "GET" && path == "/status")
        return respond(socket, paired ? "204 No Content" : "401 Unauthorized");
    if (method == "POST" && path == "/pair") {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now < m_lockedUntil)
            return respond(socket, "429 Too Many Requests");
        if (body != "pin=" + m_pin.toLatin1()) {
            // Guessing gets a new PIN and a wait, whoever is guessing.
            if (++m_wrong >= MaxTries) {
                m_wrong = 0;
                m_lockedUntil = now + m_lockoutMs;
                newPin();
            }
            return respond(socket, "401 Unauthorized");
        }
        m_wrong = 0;
        quint32 random[4];
        QRandomGenerator::system()->fillRange(random);
        const QByteArray token = QByteArray(reinterpret_cast<const char *>(random), sizeof random).toHex();
        m_tokens.insert(token);
        return respond(socket, "204 No Content", {},
                       "Set-Cookie: glass=" + token + "; HttpOnly; SameSite=Strict; Path=/\r\n");
    }
    if (method == "GET" && path.startsWith("/stream")) {
        if (!paired)
            return respond(socket, "401 Unauthorized");
        if (m_viewers.size() >= MaxViewers)
            return respond(socket, "503 Service Unavailable");
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: multipart/x-mixed-replace; boundary=frame\r\n"
                      "Cache-Control: no-store\r\nConnection: close\r\n\r\n--frame\r\n");
        // A deep send buffer queues old pictures on slow Wi-Fi, and the pointer
        // trails behind. A shallow one makes late frames get skipped instead.
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        socket->setSocketOption(QAbstractSocket::SendBufferSizeSocketOption, 128 * 1024);
        m_viewers << socket;
        emit viewersChanged();
        return;
    }
    respond(socket, "404 Not Found");
}
