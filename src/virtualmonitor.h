#pragma once

#include <QString>
#include <QStringList>

// A monitor that exists only in the compositor, for a paired device to show.
// Abstract so tests never add one to the real desktop.
class VirtualMonitor {
public:
    static QString name() { return "GLASS"; }
    virtual ~VirtualMonitor() = default;
    // Side is "right", "left", "up" or "down" of the other monitors.
    virtual bool create(const QString &side, const QString &size) = 0;
    virtual bool place(const QString &side, const QString &size) = 0;
    virtual void remove() = 0;
};

class HyprlandMonitor : public VirtualMonitor {
public:
    bool create(const QString &side, const QString &size) override;
    bool place(const QString &side, const QString &size) override;
    void remove() override;

private:
    static bool hyprctl(const QStringList &arguments);
};
