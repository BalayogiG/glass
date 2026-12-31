import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 760
    height: 680
    minimumWidth: 560
    minimumHeight: 600
    visible: true
    title: "Glass"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    function problemText(problem, detail) {
        switch (problem) {
        case "network": return qsTr("No Wi-Fi or wired network found.")
        case "port": return qsTr("Port %1 is already in use.").arg(detail)
        case "monitor": return qsTr("No monitor found to share.")
        case "capture": return qsTr("Screen capture stopped: %1 failed.").arg(detail)
        case "virtual": return qsTr("Couldn't add a virtual monitor.")
        }
        return ""
    }

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; onActivated: backend.toggle() }
    Shortcut { sequence: "M"; onActivated: backend.nextMonitor() }
    Shortcut { sequence: "E"; onActivated: backend.toggleExtend() }
    Shortcut { sequence: "S"; onActivated: backend.nextSide() }
    Shortcut { sequence: "Z"; onActivated: backend.nextSize() }

    function sideText(side) {
        switch (side) {
        case "left": return qsTr("Second monitor on the left")
        case "up": return qsTr("Second monitor above")
        case "down": return qsTr("Second monitor below")
        }
        return qsTr("Second monitor on the right")
    }
    Shortcut { sequence: "N"; onActivated: backend.newPin() }
    Shortcut { sequence: "D"; onActivated: backend.disconnectViewers() }
    Shortcut { sequence: "C"; onActivated: backend.copyFirewallCommand() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.centerIn: parent
            width: parent.width - 48
            spacing: 16

            Label {
                objectName: "status"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                font.pixelSize: 22
                text: !backend.sharing ? qsTr("Not sharing")
                    : backend.viewers.length === 0 ? qsTr("Waiting for a device")
                    : qsTr("%Ln devices watching", "", backend.viewers.length)
                color: backend.viewers.length > 0 ? theme.accent : theme.foreground
            }

            Image {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 200
                Layout.preferredHeight: 200
                visible: backend.sharing && backend.qr !== ""
                source: backend.qr
                smooth: false
                fillMode: Image.PreserveAspectFit
            }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: backend.sharing
                wrapMode: Text.Wrap
                text: qsTr("On a device on this network, open")
            }

            Label {
                objectName: "url"
                Layout.alignment: Qt.AlignHCenter
                visible: backend.sharing
                text: backend.url
                font.pixelSize: 24
            }

            Label {
                objectName: "pin"
                Layout.alignment: Qt.AlignHCenter
                visible: backend.sharing
                text: backend.pin
                color: theme.accent
                font.pixelSize: 48
                font.letterSpacing: 8
            }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: backend.viewers.length > 0
                wrapMode: Text.Wrap
                text: backend.viewers.join(", ")
            }

            // Omarchy's firewall blocks incoming connections; shown until a
            // device has got through.
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: backend.sharing && !backend.visited
                wrapMode: Text.Wrap
                opacity: 0.7
                text: qsTr("Page not loading? Allow it through the firewall (press C to copy):") + "\n" + backend.firewallCommand
            }

            Label {
                objectName: "problem"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: backend.problem !== ""
                wrapMode: Text.Wrap
                color: theme.colors.red || theme.accent
                text: win.problemText(backend.problem, backend.problemDetail)
            }

            Button {
                id: shareButton
                objectName: "shareButton"
                Layout.alignment: Qt.AlignHCenter
                text: backend.sharing ? qsTr("Stop sharing") : qsTr("Share screen")
                highlighted: true
                Material.roundedScale: theme.radius
                focusPolicy: Qt.NoFocus
                onClicked: backend.toggle()
                contentItem: Label {
                    text: shareButton.text
                    font: shareButton.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                opacity: 0.7
                text: (backend.extended ? win.sideText(backend.side) + " (" + backend.size + ")" : qsTr("Monitor: %1").arg(backend.monitor))
                    + " · " + qsTr("Not encrypted: use a network you trust")
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Start or stop sharing") },
                    { keys: "M", action: qsTr("Share the next monitor") },
                    { keys: "E", action: qsTr("Use the device as a second monitor") },
                    { keys: "S", action: qsTr("Move the second monitor to another side") },
                    { keys: "Z", action: qsTr("Change the second monitor's size") },
                    { keys: "N", action: qsTr("New PIN") },
                    { keys: "D", action: qsTr("Disconnect every device") },
                    { keys: "C", action: qsTr("Copy the firewall command") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
