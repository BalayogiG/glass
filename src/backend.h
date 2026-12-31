#pragma once

#include <QHostAddress>
#include <QObject>
#include <QStringList>

#include "capture.h"
#include "server.h"
#include "virtualmonitor.h"

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool sharing READ sharing NOTIFY sharingChanged)
    Q_PROPERTY(QString url READ url NOTIFY sharingChanged)
    Q_PROPERTY(QString firewallCommand READ firewallCommand NOTIFY sharingChanged)
    Q_PROPERTY(QString qr READ qr NOTIFY qrChanged)
    Q_PROPERTY(QString pin READ pin NOTIFY pinChanged)
    Q_PROPERTY(QStringList viewers READ viewers NOTIFY viewersChanged)
    Q_PROPERTY(bool visited READ visited NOTIFY visitedChanged)
    Q_PROPERTY(QString monitor READ monitor NOTIFY monitorChanged)
    Q_PROPERTY(int monitorCount READ monitorCount NOTIFY monitorChanged)
    Q_PROPERTY(bool extended READ extended NOTIFY extendChanged)
    Q_PROPERTY(QString side READ side NOTIFY extendChanged)
    Q_PROPERTY(QString size READ size NOTIFY extendChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(QString problemDetail READ problemDetail NOTIFY problemChanged)

public:
    struct Network {
        QHostAddress address;
        QString subnet; // "192.168.1.0/24", for the firewall rule.
    };

    // Network, monitors and capture are handed in, so tests use loopback and fakes.
    Backend(Capture *capture, VirtualMonitor *virtualMonitor, const QList<Network> &networks, const QStringList &monitors, quint16 port = 4747,
            QObject *parent = nullptr);

    ~Backend() override;

    static QList<Network> localNetworks();

    bool sharing() const { return m_server.listening(); }
    QString url() const;
    QString firewallCommand() const;
    QString qr() const { return m_qr; }
    QString pin() const { return sharing() ? m_server.pin() : QString(); }
    QStringList viewers() const { return m_server.viewers(); }
    bool visited() const { return m_visited; }
    QString monitor() const { return m_extended ? VirtualMonitor::name() : m_monitors.value(m_monitor); }
    bool extended() const { return m_extended; }
    QString side() const { return m_side; }
    QString size() const { return m_size; }
    int monitorCount() const { return int(m_monitors.size()); }
    // "network", "port", "monitor" or "capture"; QML words it, so it follows
    // the language.
    QString problem() const { return m_problem; }
    QString problemDetail() const { return m_detail; }
    Server *server() { return &m_server; }

    void setNetworks(const QList<Network> &networks) { m_networks = networks; }
    void rereadNetworks(bool on) { m_reread = on; }

    Q_INVOKABLE void toggle();
    Q_INVOKABLE void nextMonitor();
    Q_INVOKABLE void toggleExtend();
    Q_INVOKABLE void nextSide();
    Q_INVOKABLE void nextSize();
    Q_INVOKABLE void newPin();
    Q_INVOKABLE void disconnectViewers();
    Q_INVOKABLE void copyFirewallCommand();
    void retranslatePage();

signals:
    void sharingChanged();
    void qrChanged();
    void pinChanged();
    void viewersChanged();
    void visitedChanged();
    void monitorChanged();
    void extendChanged();
    void problemChanged();

private:
    void setProblem(const QString &problem, const QString &detail = {});
    void makeQr();
    void arrange();

    Server m_server;
    Capture *m_capture;
    VirtualMonitor *m_virtual;
    bool m_extended = false;
    QString m_side = "right";
    QString m_size = "1920x1080";
    QList<Network> m_networks;
    QStringList m_monitors;
    int m_monitor = 0;
    quint16 m_port;
    bool m_visited = false;
    bool m_reread = false;
    QString m_qr, m_problem, m_detail;
};
