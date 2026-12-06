import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The projects on the computer, most recently active first. A tap opens the
// project's shared session (starting the agent if none runs); "live" marks
// the ones with a session already running, from here or from the desk.
Page {
    id: page
    background: Rectangle { color: theme.background }

    header: Rectangle {
        height: 52
        color: theme.background
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 6
            spacing: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Hangar")
                    font.pixelSize: 20
                    font.bold: true
                    color: theme.foreground
                }
                Label {
                    Layout.fillWidth: true
                    text: remote.configured ? remote.host : qsTr("Not set up")
                    font.pixelSize: 12
                    color: win.muted
                    elide: Text.ElideRight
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
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: win.line }
    }

    // Not set up, can't connect, or nothing there: one plain message.
    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 48
        spacing: 12
        visible: list.count === 0 && !remote.loading
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: remote.error ? win.danger : win.muted
            font.pixelSize: 15
            text: !remote.configured
                  ? qsTr("Set your computer in %1, then tap Try again.").arg(remote.configPath)
                  : remote.error ? remote.error
                  : qsTr("No projects on %1.").arg(remote.host)
        }
        Button {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Try again")
            onClicked: remote.refresh()
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: remote.projects
        boundsBehavior: Flickable.DragOverBounds
        // Pull down past the top to refresh.
        onDragEnded: if (contentY < -70) remote.refresh()

        header: Label {
            width: list.width
            visible: remote.error !== "" && list.count > 0
            height: visible ? implicitHeight + 16 : 0
            padding: 8
            leftPadding: 16
            wrapMode: Text.Wrap
            color: win.danger
            font.pixelSize: 13
            text: remote.error
        }

        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: list.width
            height: 64
            enabled: !remote.opening
            onClicked: remote.open(modelData.path, modelData.name)

            contentItem: ColumnLayout {
                spacing: 2
                RowLayout {
                    spacing: 6
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        font.pixelSize: 16
                        font.bold: true
                        color: theme.foreground
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        visible: row.modelData.live
                        radius: 4
                        color: theme.accent
                        implicitWidth: liveText.implicitWidth + 10
                        implicitHeight: liveText.implicitHeight + 4
                        Label {
                            id: liveText
                            anchors.centerIn: parent
                            text: qsTr("live")
                            font.pixelSize: 11
                            font.bold: true
                            color: theme.accentForeground
                        }
                    }
                }
                RowLayout {
                    spacing: 6
                    Label {
                        visible: row.modelData.changed > 0
                        text: "●"
                        font.pixelSize: 10
                        color: win.warning
                    }
                    Label {
                        Layout.fillWidth: true
                        text: [row.modelData.branch, row.modelData.lastSubject].filter(function (s) { return s }).join(" · ")
                              || (row.modelData.git ? "" : qsTr("Not a git repository"))
                        font.pixelSize: 12
                        color: win.muted
                        elide: Text.ElideRight
                    }
                    Label {
                        text: row.modelData.lastWhen
                        font.pixelSize: 11
                        color: win.muted
                    }
                }
            }
            Rectangle { anchors.bottom: parent.bottom; x: 16; width: parent.width - 16; height: 1; color: win.line }
        }
    }
}
