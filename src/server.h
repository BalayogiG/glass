#pragma once

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>

// The smallest HTTP server that can show a screen: a page, a PIN exchange for a
// cookie, and the stream. It listens only while sharing.
class Server : public QObject {
    Q_OBJECT

public:
    static constexpr int MaxViewers = 5;
    static constexpr int MaxSockets = 32;
    static constexpr int MaxTries = 5;

    explicit Server(QObject *parent = nullptr) : QObject(parent) {}

    bool listen(const QList<QHostAddress> &addresses, quint16 port);
    void close();
    bool listening() const { return !m_listeners.isEmpty(); }
    quint16 port() const;

    void setPage(const QByteArray &html) { m_page = html; }
    QString pin() const { return m_pin; }
    void newPin();
    // Forgets every paired device and drops its stream.
    void revoke();
    QStringList viewers() const;
    void broadcast(const QByteArray &jpeg);
    void setLockout(int milliseconds) { m_lockoutMs = milliseconds; }

signals:
    void pinChanged();
    void viewersChanged();
    void visited();

private:
    void accept(QTcpServer *listener);
    void read(QTcpSocket *socket);
    void respond(QTcpSocket *socket, const QByteArray &status, const QByteArray &body = {},
                 const QByteArray &headers = {});

    QList<QTcpServer *> m_listeners;
    QHash<QTcpSocket *, QByteArray> m_pending;
    QSet<QTcpSocket *> m_sockets;
    QList<QTcpSocket *> m_viewers;
    struct Sent {
        QByteArray jpeg;
        qint64 at = 0;
    };
    QHash<QTcpSocket *, Sent> m_sent;
    QSet<QByteArray> m_tokens;
    QByteArray m_page;
    QString m_pin;
    int m_wrong = 0;
    int m_lockoutMs = 30000;
    qint64 m_lockedUntil = 0;
};
