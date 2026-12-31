#include "backend.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QNetworkInterface>
#include <QProcess>

Backend::Backend(Capture *capture, VirtualMonitor *virtualMonitor, const QList<Network> &networks, const QStringList &monitors, quint16 port,
                 QObject *parent)
    : QObject(parent), m_capture(capture), m_virtual(virtualMonitor), m_networks(networks), m_monitors(monitors),
      m_port(port) {
    retranslatePage();
    connect(&m_server, &Server::pinChanged, this, &Backend::pinChanged);
    connect(&m_server, &Server::visited, this, [this] {
        m_visited = true;
        emit visitedChanged();
    });
    // The screen is only grabbed while someone is watching.
    connect(&m_server, &Server::viewersChanged, this, [this] {
        if (m_server.viewers().isEmpty()) {
            m_capture->stop();
        } else if (!m_capture->running()) {
            setProblem({});
            m_capture->start(monitor());
        }
        emit viewersChanged();
    });
    connect(m_capture, &Capture::frame, &m_server, &Server::broadcast);
    connect(m_capture, &Capture::failed, this, [this](const QString &detail) {
        m_server.revoke();
        setProblem("capture", detail);
    });
}

QList<Backend::Network> Backend::localNetworks() {
    QList<Network> networks;
    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        const auto flags = interface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack))
            continue;
        // Wi-Fi and Ethernet only: containers, VMs and VPNs aren't "this network".
        if (interface.type() != QNetworkInterface::Wifi && interface.type() != QNetworkInterface::Ethernet)
            continue;
        const QString name = interface.name();
        if (name.startsWith("docker") || name.startsWith("veth") || name.startsWith("br-") || name.startsWith("virbr"))
            continue;
        for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol || entry.ip().isLinkLocal())
                continue;
            const int prefix = entry.prefixLength();
            const quint32 mask = prefix ? ~quint32(0) << (32 - prefix) : 0;
            networks << Network{entry.ip(), QHostAddress(entry.ip().toIPv4Address() & mask).toString() + "/"
                                                + QString::number(prefix)};
        }
    }
    return networks;
}

QString Backend::url() const {
    if (!sharing() || m_networks.isEmpty())
        return {};
    return "http://" + m_networks.first().address.toString() + ":" + QString::number(m_server.port());
}

QString Backend::firewallCommand() const {
    if (!sharing() || m_networks.isEmpty())
        return {};
    return "sudo ufw allow from " + m_networks.first().subnet + " to any port " + QString::number(m_server.port())
           + " proto tcp";
}

void Backend::toggle() {
    if (sharing()) {
        m_server.close();
        m_capture->stop();
        if (m_extended) {
            m_virtual->remove();
            m_extended = false;
            emit extendChanged();
            emit monitorChanged();
        }
        m_qr.clear();
        m_visited = false;
        setProblem({});
        emit sharingChanged();
        emit pinChanged();
        emit qrChanged();
        emit visitedChanged();
        return;
    }
    // The network may have changed since the app opened.
    if (m_reread)
        m_networks = localNetworks();
    if (m_monitors.isEmpty())
        return setProblem("monitor");
    if (m_networks.isEmpty())
        return setProblem("network");
    if (!m_server.listen({m_networks.first().address}, m_port))
        return setProblem("port", QString::number(m_port));
    setProblem({});
    emit sharingChanged();
    emit pinChanged();
    // Clears one left behind by a crash; holding the port means it isn't in use.
    m_virtual->remove();
    makeQr();
}

void Backend::nextMonitor() {
    if (m_extended || m_monitors.size() < 2)
        return;
    m_monitor = (m_monitor + 1) % int(m_monitors.size());
    if (m_capture->running())
        m_capture->start(monitor());
    emit monitorChanged();
}

void Backend::newPin() {
    if (sharing())
        m_server.newPin();
}

void Backend::disconnectViewers() {
    if (!sharing())
        return;
    m_server.revoke();
    m_server.newPin();
}

void Backend::copyFirewallCommand() {
    if (sharing())
        QGuiApplication::clipboard()->setText(firewallCommand());
}

void Backend::retranslatePage() {
    QFile file(":/viewer.html");
    if (!file.open(QIODevice::ReadOnly))
        return;
    QString page = QString::fromUtf8(file.readAll());
    page.replace("{{enter}}", tr("Enter the PIN shown on the other screen").toHtmlEscaped());
    page.replace("{{connect}}", tr("Connect").toHtmlEscaped());
    page.replace("{{wrong}}", tr("That PIN didn't work").toHtmlEscaped());
    page.replace("{{wait}}", tr("Too many tries. Wait half a minute.").toHtmlEscaped());
    page.replace("{{lost}}", tr("Sharing stopped").toHtmlEscaped());
    page.replace("{{full}}", tr("Tap the picture for full screen").toHtmlEscaped());
    m_server.setPage(page.toUtf8());
}

void Backend::setProblem(const QString &problem, const QString &detail) {
    m_problem = problem;
    m_detail = detail;
    emit problemChanged();
}

void Backend::makeQr() {
    auto *process = new QProcess(this);
    const QString address = url();
    connect(process, &QProcess::finished, this, [this, process, address] {
        if (address == url() && process->exitCode() == 0) {
            m_qr = "data:image/png;base64," + QString::fromLatin1(process->readAllStandardOutput().toBase64());
            emit qrChanged();
        }
        process->deleteLater();
    });
    // Without qrencode the address is still there to type.
    connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            process->deleteLater();
    });
    process->start("qrencode", {"-t", "PNG", "-s", "8", "-m", "2", "-o", "-", address});
}

Backend::~Backend() {
    if (m_extended)
        m_virtual->remove();
}

void Backend::toggleExtend() {
    if (!sharing())
        return;
    if (m_extended) {
        m_virtual->remove();
        m_extended = false;
    } else if (m_virtual->create(m_side, m_size)) {
        m_extended = true;
    } else {
        return setProblem("virtual");
    }
    setProblem({});
    if (m_capture->running())
        m_capture->start(monitor());
    emit extendChanged();
    emit monitorChanged();
}

void Backend::nextSide() {
    const QStringList sides{"right", "down", "left", "up"};
    m_side = sides[(sides.indexOf(m_side) + 1) % sides.size()];
    arrange();
}

void Backend::nextSize() {
    m_size = m_size == "1920x1080" ? "1280x720" : "1920x1080";
    arrange();
}

// A change of place or size applies at once to a monitor that is already there.
void Backend::arrange() {
    if (m_extended && !m_virtual->place(m_side, m_size)) {
        m_virtual->remove();
        m_extended = false;
        if (m_capture->running())
            m_capture->start(monitor());
        setProblem("virtual");
        emit monitorChanged();
    }
    emit extendChanged();
}
