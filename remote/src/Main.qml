import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// Hangar Remote's one window: the project list, and a project's session on
// top of it once opened. Sized for a phone; the phone's compositor gives the
// window the whole screen anyway.
ApplicationWindow {
    id: win
    width: 320
    height: 568
    visible: true
    title: "Hangar"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property color muted: theme.colors["muted"]
    readonly property color surface: Qt.tint(theme.background, Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06))
    readonly property color line: Qt.tint(theme.background, Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.14))
    readonly property color warning: theme.colors["yellow"]
    readonly property color danger: theme.colors["red"]
    readonly property string mono: "JetBrainsMono Nerd Font"

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: ProjectsPage {}
    }

    Connections {
        target: remote
        function onOpened() {
            if (stack.depth === 1) stack.push(sessionPage)
        }
    }

    Component {
        id: sessionPage
        SessionPage {
            onBack: { stack.pop(); remote.close() }
        }
    }

    // Poll only while the session is in front and the screen is on.
    Binding {
        target: remote
        property: "polling"
        value: stack.depth > 1 && win.active && remote.live
    }

    Component.onCompleted: remote.refresh()
    onActiveChanged: if (active && stack.depth === 1) remote.refresh()
}
