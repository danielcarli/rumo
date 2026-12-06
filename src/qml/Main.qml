import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180
    height: 760
    minimumWidth: 560
    minimumHeight: 480
    visible: true
    title: "rumo"
    color: Pal.bg

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    // Tiled beside another window the app is often under 900 px wide: the
    // sidebar shrinks and the four tiles wrap into two rows.
    readonly property bool narrow: width < 900
    property int selected: 0          // the selected item's number
    property int editing: 0           // the item being renamed, if any
    property int confirmRemove: 0
    readonly property var project: workspace.current >= 0 ? workspace.projects[workspace.current] : null
    readonly property bool typing: addField.activeFocus || (editLoader.item && editLoader.item.activeFocus)
    readonly property bool overlay: helpVisible || confirmRemove > 0

    // The checklist as shown: hiding done items also hides headings left empty.
    readonly property var rows: {
        const all = workspace.items
        if (!workspace.hideDone) return all
        let shown = [], heading = null
        for (const row of all) {
            if (row.kind === "section") { heading = row; continue }
            if (row.done) continue
            if (heading) { shown.push(heading); heading = null }
            shown.push(row)
        }
        return shown
    }
    readonly property var itemRows: rows.filter(r => r.kind === "item")

    onRowsChanged: {
        // Keep the selection on a visible item after any change.
        if (!itemRows.some(r => r.number === selected))
            selected = itemRows.length ? (itemRows.find(r => !r.done) || itemRows[0]).number : 0
    }

    function move(step) {
        if (!itemRows.length) return
        let i = itemRows.findIndex(r => r.number === selected)
        i = Math.max(0, Math.min(itemRows.length - 1, i < 0 ? 0 : i + step))
        selected = itemRows[i].number
        const listIndex = rows.findIndex(r => r.kind === "item" && r.number === selected)
        if (listIndex >= 0) checklist.positionViewAtIndex(listIndex, ListView.Contain)
    }
    function pickProject(index) {
        if (index < 0 || index >= workspace.projects.length) return
        editing = 0
        workspace.current = index
        projectList.positionViewAtIndex(index, ListView.Contain)
    }
    function itemText(number) {
        const row = workspace.items.find(r => r.kind === "item" && r.number === number)
        return row ? row.text : ""
    }
    // "2 h ago", from a commit's seconds since the epoch.
    function ago(seconds) {
        translator.language
        if (!seconds) return ""
        const s = Math.max(0, Date.now() / 1000 - seconds)
        if (s < 60) return qsTr("just now")
        if (s < 3600) return qsTr("%n min ago", "", Math.floor(s / 60))
        if (s < 86400) return qsTr("%n h ago", "", Math.floor(s / 3600))
        if (s < 86400 * 45) return qsTr("%n days ago", "", Math.floor(s / 86400))
        return new Date(seconds * 1000).toLocaleDateString(Qt.locale(), Locale.ShortFormat)
    }
    function ciText(state) {
        return state === "success" ? qsTr("Passing") : state === "failure" ? qsTr("Failing")
             : state === "running" ? qsTr("Running") : state === "cancelled" ? qsTr("Cancelled")
             : state === "error" ? qsTr("Unavailable") : state === "none" ? qsTr("No runs")
             : state === "loading" ? qsTr("Checking…") : qsTr("Off")
    }

    // Letter keys stand down while a text field has the keyboard.
    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut
        onActivated: { win.helpVisible = false; win.confirmRemove = 0; win.editing = 0; addField.text = ""; checklist.forceActiveFocus() } }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequences: ["Down", "J"]; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: win.move(1) }
    Shortcut { sequences: ["Up", "K"]; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: win.move(-1) }
    Shortcut { sequences: ["Ctrl+Down", "Tab"]; context: Qt.ApplicationShortcut; enabled: !win.overlay; onActivated: win.pickProject(workspace.current + 1) }
    Shortcut { sequences: ["Ctrl+Up", "Backtab"]; context: Qt.ApplicationShortcut; enabled: !win.overlay; onActivated: win.pickProject(workspace.current - 1) }
    Repeater {
        model: 9
        Item { Shortcut { sequence: String(index + 1); context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: win.pickProject(index) } }
    }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && win.selected > 0; onActivated: workspace.toggle(win.selected) }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && win.project !== null; onActivated: addField.forceActiveFocus() }
    Shortcut { sequences: ["Return", "E"]; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && win.selected > 0; onActivated: win.editing = win.selected }
    Shortcut { sequences: ["Del", "X"]; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && win.selected > 0; onActivated: win.confirmRemove = win.selected }
    Shortcut { sequences: [StandardKey.Undo]; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: workspace.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: workspace.redo() }
    Shortcut { sequence: "C"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && win.project !== null; onActivated: workspace.openClaude(win.selected) }
    Shortcut { sequence: "Shift+C"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && win.project !== null; onActivated: workspace.openClaude(0) }
    Shortcut { sequence: "T"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: workspace.openTodo() }
    Shortcut { sequence: "G"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: workspace.openGitHub() }
    Shortcut { sequence: "I"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay && workspace.ciEnabled; onActivated: workspace.openCi() }
    Shortcut { sequence: "Shift+I"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: workspace.ciEnabled = !workspace.ciEnabled }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: workspace.openFolder() }
    Shortcut { sequence: "H"; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: workspace.hideDone = !workspace.hideDone }
    Shortcut { sequences: ["R", "F5"]; context: Qt.ApplicationShortcut; enabled: !win.typing && !win.overlay; onActivated: workspace.refresh() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Title bar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 56
                color: Pal.bg
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 18; anchors.rightMargin: 14; spacing: 12
                    Compass { needle: Pal.openColor(workspace.totalOpen) }
                    Text { text: "rumo"; color: Pal.text; font.family: Pal.ui; font.weight: Font.Bold; font.pixelSize: 20 }
                    Text { text: qsTr("projects"); color: Pal.muted; font.family: Pal.ui; font.pixelSize: 15; Layout.leftMargin: -6 }
                    Item { Layout.fillWidth: true }

                    // CI tracking switch: off, rumo never calls GitHub.
                    Rectangle {
                        implicitWidth: ciRow.width + 20; implicitHeight: 32; radius: Math.min(height / 2, theme.radius)
                        color: Pal.panel; border.color: Pal.line
                        Row {
                            id: ciRow; anchors.centerIn: parent; spacing: 4
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Track CI")
                                color: workspace.ciEnabled ? Pal.text : Pal.muted
                                font.family: Pal.label; font.weight: Font.DemiBold; font.pixelSize: 13; font.letterSpacing: 1.2; font.capitalization: Font.AllUppercase
                            }
                            Switch {
                                id: ciSwitch
                                anchors.verticalCenter: parent.verticalCenter
                                height: 30
                                focusPolicy: Qt.NoFocus
                                checked: workspace.ciEnabled
                                onToggled: workspace.ciEnabled = checked
                            }
                        }
                    }
                    Rectangle {
                        implicitWidth: totalRow.width + 26; implicitHeight: 32; radius: Math.min(height / 2, theme.radius)
                        color: Pal.panel; border.color: Pal.line
                        Row {
                            id: totalRow; anchors.centerIn: parent; spacing: 9
                            Rectangle { width: 9; height: 9; radius: 4.5; anchors.verticalCenter: parent.verticalCenter; color: Pal.openColor(workspace.totalOpen) }
                            Text {
                                text: workspace.totalOpen > 0 ? qsTr("%n open", "", workspace.totalOpen) : qsTr("All clear")
                                color: Pal.text; font.family: Pal.label; font.weight: Font.DemiBold; font.pixelSize: 13; font.letterSpacing: 1.2; font.capitalization: Font.AllUppercase
                            }
                        }
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Pal.lineSoft }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Sidebar: every project under the root.
                ColumnLayout {
                    readonly property int sideWidth: win.narrow ? 200 : win.width < 1100 ? 240 : 290
                    Layout.preferredWidth: sideWidth
                    Layout.minimumWidth: sideWidth
                    Layout.maximumWidth: sideWidth
                    Layout.fillHeight: true
                    spacing: 8
                    SectionLabel {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16; Layout.rightMargin: 16; Layout.topMargin: 14
                        text: qsTr("Projects · %1").arg(workspace.root.replace(/^\/home\/[^/]+/, "~"))
                        elide: Text.ElideRight
                    }
                    ListView {
                        id: projectList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        leftMargin: 14; rightMargin: 14; bottomMargin: 14
                        spacing: 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: workspace.projects
                        delegate: ProjectCard {
                            width: projectList.width - 28
                            project: modelData
                            number: index + 1
                            selected: index === workspace.current
                            onPicked: win.pickProject(index)
                        }
                    }
                    Text {
                        visible: workspace.projects.length === 0
                        Layout.margins: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: qsTr("No git repositories in %1.").arg(workspace.root)
                        color: Pal.amber; font.family: Pal.ui; font.pixelSize: 13
                    }
                }
                Rectangle { Layout.fillHeight: true; width: 1; color: Pal.lineSoft }

                // The selected project.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: 16
                    spacing: 12
                    visible: win.project !== null

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        spacing: 10
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: false
                            spacing: 0
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                                text: win.project ? win.project.name : ""
                                color: Pal.text; font.family: Pal.ui; font.weight: Font.Bold; font.pixelSize: 28; font.letterSpacing: -0.5
                            }
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideMiddle; textFormat: Text.PlainText
                                text: win.project ? win.project.path : ""
                                color: Pal.faint; font.family: Pal.mono; font.pixelSize: 11
                            }
                        }
                        Pill { text: "Claude"; key: "C"; onClicked: workspace.openClaude(win.selected) }
                        Pill { text: "TODO.md"; key: "T"; onClicked: workspace.openTodo() }
                        Pill { text: qsTr("Terminal"); key: "F"; visible: win.width > 1100; onClicked: workspace.openFolder() }
                        Pill { text: "GitHub"; key: "G"; enabledLook: win.project && win.project.github !== ""; onClicked: workspace.openGitHub() }
                    }

                    // Progress, git, last commit, CI.
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        columns: win.narrow ? 2 : 4
                        rowSpacing: 12
                        columnSpacing: 12

                        Rectangle {
                            Layout.preferredWidth: win.narrow ? 0 : 220
                            Layout.fillWidth: win.narrow
                            Layout.preferredHeight: 104
                            radius: theme.radius; color: Pal.cream
                            readonly property int open: win.project ? win.project.open : 0
                            readonly property int done: win.project ? win.project.done : 0
                            Text {
                                x: 16; y: 12; text: qsTr("Open"); color: Pal.inkMuted
                                font.family: Pal.label; font.weight: Font.DemiBold; font.pixelSize: 12; font.letterSpacing: 1.7; font.capitalization: Font.AllUppercase
                            }
                            Row {
                                x: 14; y: 26; spacing: 8
                                Text { id: bigOpen; text: win.project && win.project.hasTodo ? parent.parent.open : "—"; color: Pal.ink; font.family: Pal.ui; font.weight: Font.DemiBold; font.pixelSize: 50; font.letterSpacing: -2 }
                                Rectangle { visible: win.project && win.project.hasTodo; width: 10; height: 10; radius: 5; anchors.baseline: bigOpen.baseline; anchors.baselineOffset: -12; color: Pal.openColor(parent.parent.open) }
                            }
                            Text {
                                anchors.right: parent.right; anchors.rightMargin: 16; y: 12
                                text: qsTr("%1 of %2 done").arg(parent.done).arg(parent.open + parent.done)
                                color: Pal.inkMuted; font.family: Pal.mono; font.pixelSize: 11
                            }
                            Rectangle {
                                x: 16; width: parent.width - 32; height: 6; radius: Math.min(3, theme.radius)
                                anchors.bottom: parent.bottom; anchors.bottomMargin: 14
                                color: Pal.cream2
                                Rectangle {
                                    height: parent.height; radius: parent.radius; color: Pal.ink
                                    width: parent.width * (parent.parent.open + parent.parent.done ? parent.parent.done / (parent.parent.open + parent.parent.done) : 0)
                                    Behavior on width { NumberAnimation { duration: 300 } }
                                }
                            }
                        }

                        Repeater {
                            model: 3
                            Rectangle {
                                Layout.fillWidth: true; Layout.preferredWidth: 0; Layout.preferredHeight: 104
                                radius: theme.radius; color: Pal.panel; border.color: Pal.lineSoft
                                readonly property var p: win.project || {}
                                SectionLabel {
                                    x: 16; y: 12; width: parent.width - 32; elide: Text.ElideRight
                                    text: [qsTr("Git"), qsTr("Last commit"), qsTr("CI")][index]
                                }
                                Row {
                                    x: 16; y: 34; spacing: 8; width: parent.width - 32
                                    Rectangle {
                                        visible: index === 2 && p.ciState !== "off"
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 9; height: 9; radius: 4.5; color: Pal.ciColor(p.ciState)
                                    }
                                    Text {
                                        width: parent.width - (index === 2 ? 17 : 0); elide: Text.ElideRight; textFormat: Text.PlainText
                                        text: index === 0 ? (p.branch || "—")
                                            : index === 1 ? (p.lastSubject || "—")
                                            : p.ciState === "none" && !p.github ? "—" : win.ciText(p.ciState)
                                        color: index === 2 && p.ciState === "off" ? Pal.faint : Pal.text
                                        font.family: Pal.ui; font.weight: Font.DemiBold; font.pixelSize: index === 1 ? 15 : 19
                                    }
                                }
                                Text {
                                    x: 16; y: 68; width: parent.width - 32; elide: Text.ElideRight; textFormat: Text.PlainText
                                    color: index === 0 && (p.changes || p.ahead) ? Pal.amber : Pal.muted
                                    font.family: Pal.mono; font.pixelSize: 11
                                    text: {
                                        if (index === 0) {
                                            if (!p.gitKnown) return ""
                                            if (p.gitError) return p.gitError
                                            let parts = []
                                            if (p.ahead) parts.push(qsTr("%n to push", "", p.ahead))
                                            if (p.behind) parts.push(qsTr("%n to pull", "", p.behind))
                                            if (p.changes) parts.push(qsTr("%n changed", "", p.changes))
                                            return parts.length ? parts.join(" · ") : p.upstream ? qsTr("up to date") : qsTr("no upstream")
                                        }
                                        if (index === 1) return win.ago(p.lastTime)
                                        if (p.ciState === "off") return qsTr("Switched off")
                                        if (p.ciState === "error" || p.ciState === "none") return p.ciMessage || (p.github ? "" : qsTr("Not on GitHub"))
                                        return [p.ciWorkflow, p.ciBranch].filter(s => s).join(" · ")
                                    }
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    visible: index === 2 && p.ciState !== "off"
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: workspace.openCi()
                                }
                            }
                        }
                    }

                    // The checklist.
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: theme.radius; color: Pal.bg2; border.color: Pal.lineSoft

                        RowLayout {
                            id: listHeader
                            x: 16; y: 12; width: parent.width - 32
                            SectionLabel { text: qsTr("To do"); Layout.fillWidth: true }
                            Text {
                                text: workspace.hideDone ? qsTr("Show done  H") : qsTr("Hide done  H")
                                color: Pal.muted; font.family: Pal.mono; font.pixelSize: 11
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: workspace.hideDone = !workspace.hideDone }
                            }
                        }

                        ListView {
                            id: checklist
                            anchors.fill: parent
                            anchors.topMargin: 38; anchors.bottomMargin: 64
                            clip: true
                            focus: true
                            boundsBehavior: Flickable.StopAtBounds
                            model: win.rows
                            ScrollBar.vertical: ScrollBar {}

                            delegate: Item {
                                id: row
                                width: checklist.width
                                height: modelData.kind === "section" ? 38 : Math.max(36, label.implicitHeight + 14)
                                readonly property bool isSelected: modelData.kind === "item" && modelData.number === win.selected

                                SectionLabel {
                                    visible: modelData.kind === "section"
                                    x: 16; anchors.bottom: parent.bottom; anchors.bottomMargin: 8
                                    width: parent.width - 32; elide: Text.ElideRight
                                    text: modelData.text
                                    color: Pal.taupe
                                }

                                Rectangle {
                                    visible: modelData.kind === "item"
                                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
                                    radius: Math.min(4, theme.radius)
                                    color: row.isSelected ? Pal.panel : "transparent"
                                    Rectangle {
                                        visible: row.isSelected
                                        width: 3; height: parent.height - 12; anchors.verticalCenter: parent.verticalCenter
                                        radius: Math.min(1.5, theme.radius); color: theme.accent
                                    }
                                }

                                // Checkbox
                                Rectangle {
                                    id: box
                                    visible: modelData.kind === "item"
                                    x: 22 + (modelData.depth || 0) * 22; y: 9
                                    width: 18; height: 18; radius: Math.min(4, theme.radius)
                                    color: modelData.done ? theme.accent : "transparent"
                                    border.color: modelData.done ? theme.accent : Pal.taupe
                                    border.width: 1.5
                                    Text {
                                        anchors.centerIn: parent
                                        visible: modelData.done === true
                                        text: "✓"; color: theme.accentForeground
                                        font.family: Pal.ui; font.weight: Font.Bold; font.pixelSize: 13
                                    }
                                    MouseArea {
                                        anchors.fill: parent; anchors.margins: -6
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: { win.selected = modelData.number; workspace.toggle(modelData.number) }
                                    }
                                }

                                Text {
                                    id: label
                                    visible: modelData.kind === "item" && win.editing !== modelData.number
                                    anchors.left: box.right; anchors.leftMargin: 12
                                    anchors.right: parent.right; anchors.rightMargin: 52
                                    y: 7
                                    wrapMode: Text.Wrap; textFormat: Text.PlainText
                                    text: modelData.text || ""
                                    color: modelData.done ? Pal.faint : Pal.text
                                    font.strikeout: modelData.done === true
                                    font.family: Pal.ui; font.pixelSize: 14
                                    lineHeight: 1.15
                                }
                                Text {
                                    visible: modelData.kind === "item"
                                    anchors.right: parent.right; anchors.rightMargin: 20; y: 10
                                    text: modelData.number || ""
                                    color: Pal.faint; font.family: Pal.mono; font.pixelSize: 11
                                }
                                MouseArea {
                                    visible: modelData.kind === "item" && win.editing !== modelData.number
                                    anchors.fill: label
                                    onClicked: { win.selected = modelData.number; checklist.forceActiveFocus() }
                                    onDoubleClicked: win.editing = modelData.number
                                }
                            }
                        }

                        // Inline rename, over the item being edited.
                        Loader {
                            id: editLoader
                            active: win.editing > 0
                            x: 50; width: parent.width - 110
                            y: {
                                const i = win.rows.findIndex(r => r.kind === "item" && r.number === win.editing)
                                const item = i >= 0 ? checklist.itemAtIndex(i) : null
                                return item ? item.mapToItem(parent, 0, 0).y - 8 : -100
                            }
                            sourceComponent: TextField {
                                text: win.itemText(win.editing)
                                font.family: Pal.ui; font.pixelSize: 14
                                Component.onCompleted: { forceActiveFocus(); selectAll() }
                                Keys.onReturnPressed: { workspace.rename(win.editing, text); win.editing = 0; checklist.forceActiveFocus() }
                                Keys.onEnterPressed: { workspace.rename(win.editing, text); win.editing = 0; checklist.forceActiveFocus() }
                                onActiveFocusChanged: if (!activeFocus) win.editing = 0
                            }
                        }

                        // Empty states
                        Column {
                            anchors.centerIn: parent
                            spacing: 14
                            visible: win.project !== null && win.rows.length === 0
                            width: Math.min(420, parent.width - 40)
                            Compass { anchors.horizontalCenter: parent.horizontalCenter; width: 44; height: 44; ink: Pal.faint; tail: Pal.lineSoft; needle: win.project && win.project.hasTodo ? Pal.green : Pal.faint }
                            Text {
                                width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                                text: !win.project || !win.project.hasTodo ? qsTr("This project has no TODO.md yet.")
                                    : workspace.items.length ? qsTr("Everything here is done.") : qsTr("Nothing to do yet.")
                                color: Pal.text; font.family: Pal.ui; font.pixelSize: 16; font.weight: Font.DemiBold
                            }
                            Text {
                                width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                                text: qsTr("Press N to add the first item, or C to ask Claude where the project stands.")
                                color: Pal.muted; font.family: Pal.ui; font.pixelSize: 13
                            }
                            Button {
                                visible: win.project !== null && !win.project.hasTodo
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: qsTr("Create TODO.md"); highlighted: true
                                Material.roundedScale: theme.radius
                                onClicked: workspace.createTodo()
                            }
                        }

                        // New item
                        RowLayout {
                            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                            anchors.margins: 12
                            spacing: 10
                            TextField {
                                id: addField
                                Layout.fillWidth: true
                                placeholderText: qsTr("New item (N)")
                                font.family: Pal.ui; font.pixelSize: 14
                                Material.roundedScale: theme.radius
                                function submit() {
                                    if (text.trim() === "") return
                                    const added = text.trim().replace(/\s+/g, " ")
                                    if (workspace.add(text, sectionBox.visible ? sectionBox.currentText : "")) {
                                        text = ""
                                        // Select what was just added, so Space or C acts on it.
                                        const hit = workspace.items.filter(r => r.kind === "item" && !r.done && r.text === added).pop()
                                        if (hit) win.selected = hit.number
                                    }
                                }
                                Keys.onReturnPressed: submit()
                                Keys.onEnterPressed: submit()
                            }
                            ComboBox {
                                id: sectionBox
                                visible: workspace.sections.length > 1
                                Layout.preferredWidth: 220
                                model: workspace.sections
                                focusPolicy: Qt.NoFocus
                                Material.roundedScale: theme.radius
                                font.family: Pal.ui; font.pixelSize: 13
                            }
                        }
                    }
                }

                Item { visible: win.project === null; Layout.fillWidth: true; Layout.fillHeight: true }
            }

            // Status bar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 26
                color: "#0e0e0d"
                Rectangle { width: parent.width; height: 1; color: Pal.lineSoft }
                Row {
                    anchors.verticalCenter: parent.verticalCenter; x: 16; spacing: 18
                    Text { text: qsTr("%n projects", "", workspace.projects.length); color: Pal.muted; font.family: Pal.ui; font.pixelSize: 12 }
                    Text {
                        text: workspace.message
                        color: Pal.amber; font.family: Pal.ui; font.pixelSize: 12
                        MouseArea { anchors.fill: parent; onClicked: workspace.dismissMessage() }
                    }
                }
                Text { anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter; text: qsTr("v%1  ·  ? shortcuts").arg(Qt.application.version); color: Pal.muted; font.family: Pal.ui; font.pixelSize: 12 }
            }
        }

        // Confirm removing an item.
        Rectangle {
            anchors.fill: parent
            visible: win.confirmRemove > 0
            color: "#b3000000"
            MouseArea { anchors.fill: parent; onClicked: win.confirmRemove = 0 }
            Rectangle {
                anchors.centerIn: parent
                width: 400; height: removeCol.height + 40; radius: theme.radius; color: Pal.panel; border.color: Pal.line
                Column {
                    id: removeCol
                    x: 20; y: 20; width: parent.width - 40; spacing: 14
                    Text { width: parent.width; wrapMode: Text.WordWrap; text: qsTr("Remove this item?"); color: Pal.text; font.family: Pal.ui; font.weight: Font.DemiBold; font.pixelSize: 18 }
                    Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: win.itemText(win.confirmRemove); color: Pal.muted; font.family: Pal.ui; font.pixelSize: 13 }
                    Text { width: parent.width; wrapMode: Text.WordWrap; text: qsTr("It leaves TODO.md along with its sub-items. Ctrl+Z brings it back."); color: Pal.faint; font.family: Pal.ui; font.pixelSize: 12 }
                    Row {
                        spacing: 10; anchors.right: parent.right
                        Button { text: qsTr("Cancel"); flat: true; onClicked: win.confirmRemove = 0 }
                        Button {
                            id: removeButton
                            text: qsTr("Remove"); highlighted: true
                            onClicked: { workspace.remove(win.confirmRemove); win.confirmRemove = 0 }
                        }
                    }
                }
            }
            Shortcut { sequences: ["Return", "Y"]; enabled: win.confirmRemove > 0; context: Qt.ApplicationShortcut; onActivated: removeButton.clicked() }
        }

        // Shortcut overlay
        Rectangle {
            anchors.fill: parent
            visible: win.helpVisible
            color: "#cc000000"
            MouseArea { anchors.fill: parent; onClicked: win.helpVisible = false }
            Rectangle {
                anchors.centerIn: parent
                width: 460; height: helpCol.height + 40; radius: theme.radius; color: Pal.panel; border.color: Pal.line
                Column {
                    id: helpCol
                    x: 20; y: 20; width: parent.width - 40; spacing: 7
                    SectionLabel { text: qsTr("Shortcuts"); bottomPadding: 6 }
                    Repeater {
                        model: [
                            ["↑ ↓  J K", qsTr("Move between items")],
                            ["Tab  1–9", qsTr("Switch project")],
                            ["Space", qsTr("Mark done or open")],
                            ["N", qsTr("New item")],
                            ["Enter  E", qsTr("Rename the item")],
                            ["Del  X", qsTr("Remove the item")],
                            ["Ctrl+Z", qsTr("Undo, Ctrl+Shift+Z redoes")],
                            ["C", qsTr("Claude Code on the selected item")],
                            ["Shift+C", qsTr("Claude Code on the whole project")],
                            ["T", qsTr("Open TODO.md in the editor")],
                            ["F", qsTr("Terminal in the project")],
                            ["G  I", qsTr("GitHub, latest CI run")],
                            ["Shift+I", qsTr("Turn CI tracking on or off")],
                            ["H", qsTr("Hide or show done items")],
                            ["R", qsTr("Refresh git and CI")],
                            ["?", qsTr("Show or hide this help")],
                            ["Q", qsTr("Quit")]
                        ]
                        Row {
                            spacing: 14
                            Rectangle { width: 92; height: 24; radius: Math.min(6, theme.radius); color: Pal.bg2; border.color: Pal.line
                                Text { anchors.centerIn: parent; text: modelData[0]; color: Pal.text; font.family: Pal.mono; font.pixelSize: 12 } }
                            Text { anchors.verticalCenter: parent.verticalCenter; text: modelData[1]; color: Pal.muted; font.family: Pal.ui; font.pixelSize: 13 }
                        }
                    }
                }
            }
        }
    }
}
