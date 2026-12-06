import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A sheet from the bottom that asks before something can't be undone.
Popup {
    id: sheet
    property string title
    property string body
    property string confirmText
    signal confirmed()

    parent: Overlay.overlay
    modal: true
    dim: true
    x: 0
    width: parent ? parent.width : 320
    y: parent ? parent.height - height : 0
    padding: 20
    topPadding: 10
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.65) }

    background: Rectangle {
        color: win.surface
        radius: 16
        border.width: 1
        border.color: win.line
        // Square off the bottom corners: the sheet sits on the screen's edge.
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 16; color: win.surface }
    }

    contentItem: ColumnLayout {
        spacing: 10
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 36; height: 4; radius: 2
            color: win.line
        }
        Label {
            Layout.fillWidth: true
            text: sheet.title
            font.pixelSize: 18
            font.bold: true
            color: theme.foreground
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            text: sheet.body
            font.pixelSize: 13
            color: win.muted
            wrapMode: Text.Wrap
        }
        Item { implicitHeight: 4 }
        KeyButton {
            Layout.fillWidth: true
            implicitHeight: 46
            text: sheet.confirmText
            family: ""
            pixelSize: 15
            accent: true
            accentColor: win.danger
            onClicked: { sheet.close(); sheet.confirmed() }
        }
        KeyButton {
            Layout.fillWidth: true
            implicitHeight: 46
            text: qsTr("Keep it running")
            family: ""
            pixelSize: 15
            onClicked: sheet.close()
        }
    }
}
