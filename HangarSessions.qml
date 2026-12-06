import QtQuick
import qs.Commons

// The panel's Sessions tab: every live shared session (hangar-session, in
// tmux) on the left with what its agent is doing, and the selected one's
// details and screen on the right. The keys live in Hangar.qml.
Item {
  id: view

  required property var hangar        // the Hangar root: colours, fonts, state
  property var sessions: []
  property int selectedIndex: 0
  property string screenText: ""
  readonly property var current: (selectedIndex >= 0 && selectedIndex < sessions.length) ? sessions[selectedIndex] : null

  function since(seconds) {
    var s = Math.max(0, Math.floor(seconds || 0))
    if (s < 60) return hangar.t("now")
    if (s < 3600) return hangar.t("minutes").arg(Math.floor(s / 60))
    if (s < 86400) return hangar.t("hours").arg(Math.floor(s / 3600))
    return hangar.t("days").arg(Math.floor(s / 86400))
  }

  function statusText(s) {
    if (!s) return ""
    if (s.status === "waiting") return hangar.t("waiting")
    if (s.status === "working") return hangar.t("working")
    return s.idle < 60 ? hangar.t("idle") : hangar.t("idleFor").arg(since(s.idle))
  }

  function statusColor(s) {
    return !s ? "transparent" : s.status === "waiting" ? hangar.warning
         : s.status === "working" ? hangar.ok : "transparent"
  }

  function who(s) {
    if (!s) return ""
    if (s.attached > 0 && s.phone) return hangar.t("deskAndPhone")
    if (s.attached > 0) return hangar.t("desk")
    if (s.phone) return hangar.t("phone")
    return hangar.t("nobody")
  }

  // ── left: sessions ──
  ListView {
    id: list
    anchors.left: parent.left
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    width: Math.round(parent.width * 0.42)
    clip: true
    model: view.sessions
    spacing: Style.spacing.xs
    currentIndex: view.selectedIndex
    highlightMoveDuration: 0
    boundsBehavior: Flickable.StopAtBounds

    delegate: Rectangle {
      id: row
      required property var modelData
      required property int index
      readonly property bool selected: index === view.selectedIndex
      width: list.width
      height: rowColumn.implicitHeight + Style.spacing.md * 2
      radius: Math.max(2, hangar.cornerRadius / 2)
      color: selected ? hangar.selectedBackground : "transparent"

      Rectangle {
        visible: row.selected
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(2, Style.space(3))
        height: parent.height - Style.spacing.md * 2
        radius: width / 2
        color: hangar.accent
      }

      Column {
        id: rowColumn
        anchors.left: parent.left
        anchors.leftMargin: Style.spacing.xxl
        anchors.right: pill.left
        anchors.rightMargin: Style.spacing.lg
        anchors.verticalCenter: parent.verticalCenter
        spacing: Style.spacing.xs
        Text {
          width: parent.width
          textFormat: Text.PlainText
          text: row.modelData.name
          color: row.selected ? hangar.accent : hangar.foreground
          font.family: hangar.fontFamily
          font.pixelSize: Style.font.subtitle
          font.bold: row.selected
          elide: Text.ElideRight
        }
        Text {
          width: parent.width
          textFormat: Text.PlainText
          text: view.who(row.modelData) + " · " + view.since(row.modelData.age)
          color: hangar.muted
          font.family: hangar.fontFamily
          font.pixelSize: Style.font.caption
          elide: Text.ElideRight
        }
      }

      Rectangle {
        id: pill
        anchors.right: parent.right
        anchors.rightMargin: Style.spacing.lg
        anchors.verticalCenter: parent.verticalCenter
        width: pillText.implicitWidth + Style.spacing.lg * 2
        height: pillText.implicitHeight + Style.spacing.xs * 2
        radius: Math.max(2, hangar.cornerRadius / 3)
        color: view.statusColor(row.modelData)
        border.width: row.modelData.status === "idle" ? 1 : 0
        border.color: Qt.alpha(hangar.muted, 0.6)
        Text {
          id: pillText
          anchors.centerIn: parent
          textFormat: Text.PlainText
          text: view.statusText(row.modelData)
          color: row.modelData.status === "idle" ? hangar.muted : hangar.background
          font.family: hangar.fontFamily
          font.pixelSize: Style.font.caption
          font.bold: true
        }
      }

      MouseArea {
        anchors.fill: parent
        onClicked: view.selectedIndex = row.index
        onDoubleClicked: hangar.joinSession(row.modelData)
      }
    }
  }

  Text {
    anchors.centerIn: list
    width: list.width - hangar.pad * 2
    visible: view.sessions.length === 0
    textFormat: Text.PlainText
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.Wrap
    text: hangar.t("noSessions")
    color: hangar.muted
    font.family: hangar.fontFamily
    font.pixelSize: Style.font.subtitle
  }

  Rectangle {
    id: divider
    anchors.left: list.right
    anchors.leftMargin: hangar.gap
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    width: 1
    color: hangar.border
    opacity: 0.25
  }

  // ── right: the selected session ──
  Item {
    id: detail
    anchors.left: divider.right
    anchors.leftMargin: hangar.gap
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    visible: view.current !== null
    readonly property var s: view.current || ({})

    Column {
      id: detailTop
      width: parent.width
      spacing: Style.spacing.md

      Row {
        spacing: Style.spacing.lg
        Text {
          textFormat: Text.PlainText
          text: detail.s.name || ""
          color: hangar.foreground
          font.family: hangar.fontFamily
          font.pixelSize: Style.font.display
          font.bold: true
        }
        Rectangle {
          anchors.verticalCenter: parent.verticalCenter
          width: detailPill.implicitWidth + Style.spacing.lg * 2
          height: detailPill.implicitHeight + Style.spacing.xs * 2
          radius: Math.max(2, hangar.cornerRadius / 3)
          color: view.statusColor(view.current)
          border.width: detail.s.status === "idle" ? 1 : 0
          border.color: Qt.alpha(hangar.muted, 0.6)
          Text {
            id: detailPill
            anchors.centerIn: parent
            textFormat: Text.PlainText
            text: detail.s.status === "waiting" ? hangar.t("waitingForYou") : view.statusText(view.current)
            color: detail.s.status === "idle" ? hangar.muted : hangar.background
            font.family: hangar.fontFamily
            font.pixelSize: Style.font.caption
            font.bold: true
          }
        }
      }
      Text {
        width: parent.width
        textFormat: Text.PlainText
        text: (detail.s.path || "").replace(hangar.home, "~") + " · " + (detail.s.agent || "")
              + " · " + hangar.t("started").arg(view.since(detail.s.age))
              + " · " + hangar.t("lastOutput").arg(view.since(detail.s.idle))
              + "\n" + hangar.t("onIt").arg(view.who(view.current))
        color: hangar.muted
        font.family: hangar.fontFamily
        font.pixelSize: Style.font.bodySmall
        wrapMode: Text.Wrap
      }
      Text {
        textFormat: Text.PlainText
        text: hangar.t("screen")
        color: hangar.foreground
        font.family: hangar.fontFamily
        font.pixelSize: Style.font.caption
        font.bold: true
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 1
        opacity: 0.7
      }
    }

    Rectangle {
      anchors.top: detailTop.bottom
      anchors.topMargin: Style.spacing.md
      anchors.bottom: parent.bottom
      width: parent.width
      radius: Math.max(2, hangar.cornerRadius / 2)
      // A shade darker than the panel, like a terminal sunk into it.
      color: Qt.darker(hangar.background, 1.35)
      border.width: 1
      border.color: Qt.alpha(hangar.border, 0.25)
      clip: true

      // The bottom of the screen is where the agent is, so it stays in view.
      Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Style.spacing.lg
        textFormat: Text.PlainText
        text: view.screenText
        color: hangar.foreground
        font.family: hangar.fontFamily
        font.pixelSize: Style.font.bodySmall
        elide: Text.ElideRight
        wrapMode: Text.NoWrap
      }
    }
  }
}
