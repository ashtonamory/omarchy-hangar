import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One project's shared session: the agent's screen as it is on the computer,
// a pad of the keys an agent asks for (answers, Esc, arrows, Enter), and a
// box to dictate a message into. The phone has no keyboard of its own, so
// everything here is a tap.
Page {
    id: page
    signal back()
    background: Rectangle { color: theme.background }

    Settings {
        id: settings
        category: "session"
        property int fontSize: 11
    }

    FontMetrics {
        id: metrics
        font.family: win.mono
        font.pixelSize: settings.fontSize
    }

    // Size the window on the computer to what fits here, so the agent draws
    // for this screen instead of the desk's.
    function fit() {
        const cols = Math.floor((screenView.width - 8) / metrics.averageCharacterWidth)
        const rows = Math.floor((screenView.height - 8) / metrics.lineSpacing)
        if (cols > 0 && rows > 0) remote.setViewport(cols, rows)
    }
    Timer { id: fitLater; interval: 200; onTriggered: page.fit() }
    onWidthChanged: fitLater.restart()
    Component.onCompleted: fitLater.restart()

    header: Rectangle {
        height: 48
        color: theme.background
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 2
            anchors.rightMargin: 2
            spacing: 0
            ToolButton {
                text: "‹"
                font.pixelSize: 28
                onClicked: page.back()
                Accessible.name: qsTr("Back")
            }
            Label {
                Layout.fillWidth: true
                text: remote.currentName
                font.pixelSize: 17
                font.bold: true
                color: theme.foreground
                elide: Text.ElideRight
            }
            Rectangle {
                width: 8; height: 8; radius: 4
                color: remote.error ? win.danger : remote.live ? theme.accent : win.muted
                Layout.rightMargin: 4
            }
            ToolButton {
                text: "⋯"
                font.pixelSize: 22
                onClicked: menu.open()
                Accessible.name: qsTr("More")
                Menu {
                    id: menu
                    y: parent.height
                    MenuItem {
                        text: qsTr("Larger text")
                        onTriggered: { settings.fontSize = Math.min(18, settings.fontSize + 1); fitLater.restart() }
                    }
                    MenuItem {
                        text: qsTr("Smaller text")
                        onTriggered: { settings.fontSize = Math.max(7, settings.fontSize - 1); fitLater.restart() }
                    }
                    MenuItem {
                        text: qsTr("Keyboard")
                        onTriggered: { message.forceActiveFocus(); remote.toggleKeyboard() }
                    }
                    MenuItem {
                        text: qsTr("Open in terminal")
                        onTriggered: remote.openTerminal()
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("End session")
                        onTriggered: { remote.stop(); page.back() }
                    }
                }
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: win.line }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ── the agent's screen ──
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.background

            Flickable {
                id: screenView
                anchors.fill: parent
                anchors.margins: 4
                clip: true
                contentWidth: Math.max(width, screenText.implicitWidth)
                contentHeight: Math.max(height, screenText.implicitHeight)
                boundsBehavior: Flickable.StopAtBounds
                onHeightChanged: fitLater.restart()

                Text {
                    id: screenText
                    textFormat: Text.RichText
                    text: remote.screenHtml
                    color: theme.foreground
                    font.family: win.mono
                    font.pixelSize: settings.fontSize
                }
            }

            Label {
                anchors.centerIn: parent
                visible: remote.screenHtml === "" && remote.live
                text: qsTr("Connecting…")
                color: win.muted
            }

            // The agent quit, so the session is over.
            ColumnLayout {
                anchors.centerIn: parent
                visible: !remote.live && remote.currentPath !== ""
                spacing: 12
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("The session ended.")
                    color: theme.foreground
                    font.pixelSize: 16
                }
                Button {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Start a new one")
                    onClicked: remote.open(remote.currentPath, remote.currentName)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: remote.error !== ""
            text: remote.error
            color: win.danger
            font.pixelSize: 12
            wrapMode: Text.Wrap
            leftPadding: 8
            rightPadding: 8
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: win.line }

        // ── keys ──
        GridLayout {
            Layout.fillWidth: true
            Layout.margins: 4
            columns: 6
            rowSpacing: 4
            columnSpacing: 4
            enabled: remote.live

            Repeater {
                model: [
                    { label: "Esc", keys: ["Escape"] },
                    { label: "⇥", keys: ["Tab"], name: qsTr("Tab") },
                    { label: "⇤", keys: ["BTab"], name: qsTr("Shift+Tab: mode") },
                    { label: "↑", keys: ["Up"], name: qsTr("Up") },
                    { label: "↓", keys: ["Down"], name: qsTr("Down") },
                    { label: "⏎", keys: ["Enter"], name: qsTr("Enter"), accent: true },
                    { label: "1", keys: ["1"] },
                    { label: "2", keys: ["2"] },
                    { label: "3", keys: ["3"] },
                    { label: "←", keys: ["Left"], name: qsTr("Left") },
                    { label: "→", keys: ["Right"], name: qsTr("Right") },
                    { label: "^C", keys: ["C-c"], name: qsTr("Control+C") }
                ]
                delegate: KeyButton {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 40
                    text: modelData.label
                    accent: !!modelData.accent
                    autoRepeat: modelData.keys[0] === "Up" || modelData.keys[0] === "Down"
                    Accessible.name: modelData.name || modelData.label
                    onClicked: remote.press(modelData.keys)
                }
            }
        }

        // ── message ──
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            Layout.bottomMargin: 4
            spacing: 4
            enabled: remote.live

            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(96, Math.max(44, message.implicitHeight))
                TextArea {
                    id: message
                    // Focused from the start, so dictation (the side switch,
                    // or the mic here) types straight into it.
                    focus: true
                    wrapMode: TextEdit.Wrap
                    placeholderText: qsTr("Dictate a message")
                    font.pixelSize: 15
                    Component.onCompleted: forceActiveFocus()
                }
            }
            KeyButton {
                Layout.preferredWidth: 44
                Layout.preferredHeight: 44
                text: "\uf130"
                pixelSize: 18
                Accessible.name: qsTr("Dictate")
                onClicked: { message.forceActiveFocus(); remote.toggleDictation() }
            }
            KeyButton {
                Layout.preferredWidth: 60
                Layout.preferredHeight: 44
                accent: true
                family: ""
                pixelSize: 15
                text: qsTr("Send")
                onClicked: {
                    remote.send(message.text, true)
                    message.clear()
                    message.forceActiveFocus()
                }
            }
        }
    }
}
