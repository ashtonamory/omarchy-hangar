import QtQuick
import QtQuick.Controls

// A flat key for the pad: no shadows or ripples, which cost the 5s's GPU,
// and a clear pressed state for a thumb.
AbstractButton {
    id: key
    property bool accent: false
    property color accentColor: theme.accent
    property string family: win.mono
    property int pixelSize: 16
    implicitHeight: 40
    padding: 0
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: 6
        color: key.accent ? (key.down ? Qt.darker(key.accentColor, 1.3) : key.accentColor)
                          : (key.down ? win.line : win.surface)
        border.width: key.accent ? 0 : 1
        border.color: win.line
        opacity: key.enabled ? 1 : 0.4
    }
    contentItem: Text {
        text: key.text
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.family: key.family
        font.pixelSize: key.pixelSize
        font.bold: key.accent
        color: key.accent ? theme.accentForeground : theme.foreground
        opacity: key.enabled ? 1 : 0.5
    }
}
