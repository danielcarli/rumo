import QtQuick

// A pulso-style pill: a label and, beside it, the key that does the same.
Rectangle {
    id: pill
    property string text
    property string key
    property bool enabledLook: true
    signal clicked()

    implicitWidth: row.width + 24
    implicitHeight: 32
    radius: Math.min(height / 2, theme.radius)
    color: area.containsMouse && enabledLook ? Pal.line : Pal.panel
    border.color: Pal.line
    opacity: enabledLook ? 1 : 0.45

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 8
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: pill.text
            color: Pal.text
            font.family: Pal.label; font.weight: Font.DemiBold; font.pixelSize: 13
            font.letterSpacing: 1.2; font.capitalization: Font.AllUppercase
        }
        Text {
            visible: pill.key !== "" && !win.narrow
            anchors.verticalCenter: parent.verticalCenter
            text: pill.key
            color: Pal.faint
            font.family: Pal.mono; font.pixelSize: 11
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: if (pill.enabledLook) pill.clicked()
    }
}
