#include "virtualmonitor.h"

#include <QProcess>

// hyprctl answers in milliseconds, so waiting for it is simpler than a chain of
// callbacks, and removal still happens while the app is quitting.
bool HyprlandMonitor::hyprctl(const QStringList &arguments) {
    QProcess process;
    process.start("hyprctl", arguments);
    if (!process.waitForFinished(2000))
        return false;
    return process.exitCode() == 0 && process.readAllStandardOutput().trimmed() == "ok";
}

bool HyprlandMonitor::create(const QString &side, const QString &size) {
    // One left over from a crash would make creating it fail.
    remove();
    if (!hyprctl({"output", "create", "headless", name()}))
        return false;
    if (place(side, size))
        return true;
    remove();
    return false;
}

bool HyprlandMonitor::place(const QString &side, const QString &size) {
    return hyprctl({"eval", QString("hl.monitor({ output = \"%1\", mode = \"%2@60\", position = \"auto-%3\", scale = 1 })")
                                .arg(name(), size, side)});
}

void HyprlandMonitor::remove() {
    hyprctl({"output", "remove", name()});
}
