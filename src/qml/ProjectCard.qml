import QtQuick

// One project in the sidebar: its open count in the status colour, the
// branch and what git has not shipped yet, and the latest CI run. The
// selected one is a cream faceplate, like pulso's temperature card.
Rectangle {
    id: card
    property var project
    property bool selected: false
    property int number: 0
    signal picked()

    readonly property color fg: selected ? Pal.ink : Pal.text
    readonly property color fgMuted: selected ? Pal.inkMuted : Pal.muted

    height: column.height + 22
    radius: theme.radius
    color: selected ? Pal.cream : area.containsMouse ? Pal.panel : Pal.bg2
    border.color: selected ? Pal.cream : Pal.lineSoft

    function gitLine() {
        const p = project
        if (!p.gitKnown) return "…"
        if (p.gitError) return p.gitError
        let parts = [p.branch]
        if (p.ahead) parts.push("↑" + p.ahead)
        if (p.behind) parts.push("↓" + p.behind)
        if (p.changes) parts.push(qsTr("%n changed", "", p.changes))
        if (!p.ahead && !p.behind && !p.changes) parts.push(p.upstream ? qsTr("up to date") : qsTr("no upstream"))
        return parts.join("  ")
    }

    Column {
        id: column
        x: 14; y: 11; width: parent.width - 28; spacing: 4

        Item {
            width: parent.width; height: 26
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - count.width - 12
                elide: Text.ElideRight; textFormat: Text.PlainText
                text: card.project.name
                color: card.fg; font.family: Pal.ui; font.weight: Font.DemiBold; font.pixelSize: 16
            }
            Row {
                id: count
                anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 8; height: 8; radius: 4
                    visible: card.project.hasTodo
                    color: Pal.openColor(card.project.open)
                }
                Text {
                    text: card.project.hasTodo ? card.project.open : "—"
                    color: card.fg; font.family: Pal.ui; font.weight: Font.DemiBold; font.pixelSize: 20
                }
            }
        }
        Text {
            width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText
            text: card.gitLine()
            color: card.project.changes || card.project.ahead ? (card.selected ? "#9a6a1d" : Pal.amber) : card.fgMuted
            font.family: Pal.mono; font.pixelSize: 11
        }
        Row {
            visible: card.project.ciState !== "off" && card.project.ciState !== "none" && card.project.ciState !== "loading"
            spacing: 6
            width: parent.width
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 7; height: 7; radius: 3.5
                color: Pal.ciColor(card.project.ciState)
                SequentialAnimation on opacity {
                    running: card.project.ciState === "running"; loops: Animation.Infinite
                    NumberAnimation { to: 0.25; duration: 600 } NumberAnimation { to: 1; duration: 600 }
                }
            }
            Text {
                width: parent.width - 14; elide: Text.ElideRight; textFormat: Text.PlainText
                text: "CI · " + (card.project.ciWorkflow || card.project.ciMessage || "…")
                color: card.fgMuted; font.family: Pal.label; font.weight: Font.DemiBold; font.pixelSize: 12
                font.letterSpacing: 1.1; font.capitalization: Font.AllUppercase
            }
        }
    }

    Text {
        visible: card.number > 0 && card.number < 10 && area.containsMouse
        anchors.right: parent.right; anchors.rightMargin: 14; anchors.bottom: parent.bottom; anchors.bottomMargin: 8
        text: card.number
        color: card.fgMuted; font.family: Pal.mono; font.pixelSize: 10
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: card.picked()
    }
}
