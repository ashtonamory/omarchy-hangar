import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Home: the live sessions on the computer first, each with what its agent is
// doing and End, then every project, most recently active first. A tap on
// either opens the project's shared session (starting one if none runs).
Page {
    id: page
    background: Rectangle { color: theme.background }

    // Sessions nobody is on that are idle: what "End idle" ends.
    readonly property var idleSessions: remote.sessions.filter(function (s) {
        return s.status === "idle" && s.attached === 0 && !s.phone
    })

    // Pills and previews keep up while home is in front.
    Timer {
        interval: 4000
        repeat: true
        running: page.StackView.status === StackView.Active && win.active && remote.configured
        onTriggered: remote.refreshSessions()
    }

    ConfirmSheet {
        id: confirm
        property string path
        property bool idle: false
        confirmText: idle ? qsTr("End %n session(s)", "", page.idleSessions.length) : qsTr("End session")
        onConfirmed: idle ? remote.endIdle() : remote.endSession(path)
    }

    function askEnd(session) {
        confirm.idle = false
        confirm.path = session.path
        confirm.title = qsTr("End %1's session?").arg(session.name)
        confirm.body = qsTr("%1 stops on %2, and any terminal on it closes.")
                       .arg(session.agent === "claude" ? "Claude" : qsTr("The agent")).arg(page.hostName)
        confirm.open()
    }

    function askEndIdle() {
        confirm.idle = true
        confirm.title = qsTr("End %n idle session(s)?", "", page.idleSessions.length)
        confirm.body = page.idleSessions.map(function (s) { return s.name }).join(", ")
                       + "\n" + qsTr("Each one is idle, with nobody on it.")
        confirm.open()
    }

    readonly property string hostName: remote.host.split("@").pop()

    header: Rectangle {
        height: 62
        color: theme.background
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 6
            spacing: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: qsTr("Hangar")
                    font.pixelSize: 22
                    font.bold: true
                    color: theme.foreground
                }
                RowLayout {
                    spacing: 6
                    Rectangle {
                        width: 7; height: 7; radius: 3.5
                        color: !remote.configured ? win.muted : remote.error ? win.danger : win.ok
                    }
                    Label {
                        Layout.fillWidth: true
                        text: remote.configured ? page.hostName : qsTr("Not set up")
                        font.pixelSize: 12
                        color: win.muted
                        elide: Text.ElideRight
                    }
                }
            }
            BusyIndicator {
                running: remote.loading || remote.opening
                visible: running
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
            }
            ToolButton {
                text: "↻"
                font.pixelSize: 22
                enabled: !remote.loading
                onClicked: remote.refresh()
                Accessible.name: qsTr("Refresh")
            }
        }
    }

    // Not set up, can't connect, or nothing there: one plain message.
    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 48
        spacing: 12
        visible: remote.projects.length === 0 && remote.sessions.length === 0 && !remote.loading
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: remote.error ? win.danger : win.muted
            font.pixelSize: 15
            text: !remote.configured
                  ? qsTr("Set your computer in %1, then tap Try again.").arg(remote.configPath)
                  : remote.error ? remote.error
                  : qsTr("No projects on %1.").arg(page.hostName)
        }
        KeyButton {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 120
            implicitHeight: 42
            family: ""
            pixelSize: 15
            text: qsTr("Try again")
            onClicked: remote.refresh()
        }
    }

    // A plain column rather than a ListView with a header: a ListView jumps
    // to its first row when the list changes, which scrolled the sessions
    // off the top. About forty rows is nothing to lay out.
    Flickable {
        id: list
        anchors.fill: parent
        clip: true
        contentHeight: column.implicitHeight + 12
        boundsBehavior: Flickable.DragOverBounds
        // Pull down past the top to refresh.
        onDragEnded: if (contentY < -70) remote.refresh()

        ColumnLayout {
            id: column
            width: list.width
            spacing: 0

            Label {
                Layout.fillWidth: true
                visible: remote.error !== "" && remote.projects.length > 0
                padding: 8
                leftPadding: 16
                wrapMode: Text.Wrap
                color: win.danger
                font.pixelSize: 13
                text: remote.error
            }

            // ── live sessions ──
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 4
                Layout.bottomMargin: 8
                visible: remote.sessions.length > 0
                Label {
                    Layout.fillWidth: true
                    text: qsTr("LIVE SESSIONS · %1").arg(remote.sessions.length)
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1
                    color: win.muted
                }
                Label {
                    visible: page.idleSessions.length > 0
                    text: qsTr("End idle")
                    font.pixelSize: 12
                    font.bold: true
                    color: theme.accent
                    MouseArea { anchors.fill: parent; anchors.margins: -12; onClicked: page.askEndIdle() }
                }
            }
            Repeater {
                model: remote.sessions
                delegate: SessionCard {
                    required property var modelData
                    session: modelData
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    Layout.bottomMargin: 8
                    enabled: !remote.opening
                    onEnd: page.askEnd(modelData)
                }
            }

            // ── projects ──
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.topMargin: remote.sessions.length > 0 ? 12 : 4
                Layout.bottomMargin: 4
                visible: remote.projects.length > 0
                text: qsTr("PROJECTS")
                font.pixelSize: 11
                font.bold: true
                font.letterSpacing: 1
                color: win.muted
            }
            Repeater {
                model: remote.projects
                delegate: ItemDelegate {
                    id: row
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredHeight: 58
                    enabled: !remote.opening
                    onClicked: remote.open(modelData.path, modelData.name)
                    leftPadding: 16
                    rightPadding: 16

                    contentItem: ColumnLayout {
                        spacing: 3
                        RowLayout {
                            spacing: 8
                            Label {
                                Layout.fillWidth: true
                                text: row.modelData.name
                                font.pixelSize: 15
                                font.bold: true
                                color: theme.foreground
                                elide: Text.ElideRight
                            }
                            Label {
                                text: row.modelData.active > 0 ? win.since(Date.now() / 1000 - row.modelData.active) : ""
                                font.pixelSize: 11
                                color: win.muted
                            }
                        }
                        RowLayout {
                            spacing: 6
                            Rectangle {
                                visible: row.modelData.changed > 0
                                width: 6; height: 6; radius: 3
                                color: win.warning
                            }
                            Label {
                                Layout.fillWidth: true
                                text: [row.modelData.branch, row.modelData.lastSubject].filter(function (s) { return s }).join(" \u00b7 ")
                                      || (row.modelData.git ? "" : qsTr("Not a git repository"))
                                font.pixelSize: 12
                                color: win.muted
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }
}
