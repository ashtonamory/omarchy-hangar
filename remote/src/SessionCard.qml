import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One live session on the home screen: what the agent is doing (the pill and
// a line from its screen), who is on it, and End.
ItemDelegate {
    id: card
    required property var session
    signal end()

    readonly property string status: session.status
    padding: 0
    implicitHeight: body.implicitHeight + 20
    onClicked: remote.open(session.path, session.name)

    background: Rectangle {
        radius: 10
        color: card.down ? win.line : win.surface
        border.width: 1
        border.color: card.status === "waiting" ? Qt.alpha(win.warning, 0.6) : win.line
    }

    contentItem: ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 10
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                text: card.session.name
                font.pixelSize: 16
                font.bold: true
                color: theme.foreground
                elide: Text.ElideRight
            }
            Rectangle {
                radius: 5
                implicitWidth: pill.implicitWidth + 14
                implicitHeight: pill.implicitHeight + 4
                color: card.status === "waiting" ? win.warning : card.status === "working" ? win.ok : "transparent"
                border.width: card.status === "idle" ? 1 : 0
                border.color: win.line
                Label {
                    id: pill
                    anchors.centerIn: parent
                    text: card.status === "waiting" ? qsTr("waiting for you")
                        : card.status === "working" ? qsTr("working")
                        : card.session.idle < 60 ? qsTr("idle") : qsTr("idle %1").arg(win.since(card.session.idle))
                    font.pixelSize: 11
                    font.bold: true
                    color: card.status === "idle" ? win.muted : theme.background
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: card.session.preview
            textFormat: Text.PlainText
            font.family: win.mono
            font.pixelSize: 11
            color: card.status === "waiting" ? theme.foreground : win.muted
            elide: Text.ElideRight
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                text: {
                    const s = card.session
                    const who = s.attached > 0 && s.phone ? qsTr("desk + phone")
                              : s.attached > 0 ? qsTr("desk")
                              : s.phone ? qsTr("phone") : qsTr("nobody attached")
                    return s.age < 60 ? qsTr("%1 · started just now").arg(who)
                                      : qsTr("%1 · started %2 ago").arg(who).arg(win.since(s.age))
                }
                font.pixelSize: 11
                color: win.muted
                elide: Text.ElideRight
            }
            // A bigger target than the word, for a thumb.
            Label {
                text: qsTr("End")
                font.pixelSize: 12
                font.bold: true
                color: win.danger
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -12
                    onClicked: card.end()
                }
            }
        }
    }
}
