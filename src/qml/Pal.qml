pragma Singleton
import QtQuick

// Palette and type shared with pulso and gt1-editor: graphite hardware,
// cream faceplates, taupe and amber info blocks. The accent comes from the
// Omarchy theme.
QtObject {
    readonly property color bg: "#151413"
    readonly property color bg2: "#1c1b19"
    readonly property color panel: "#211f1d"
    readonly property color line: "#34312d"
    readonly property color lineSoft: "#2a2825"
    readonly property color text: "#f1ece2"
    readonly property color muted: "#8f887c"
    readonly property color faint: "#5e5850"
    readonly property color cream: "#ece6d8"
    readonly property color cream2: "#ddd5c3"
    readonly property color taupe: "#a69b8a"
    readonly property color ink: "#1b1917"
    readonly property color inkMuted: "#6d6558"
    readonly property color amber: "#f4b860"
    readonly property color yellow: "#f2c94c"
    readonly property color red: "#e5484d"
    readonly property color green: "#45d483"
    readonly property color tile: "#e8e5df"

    readonly property string ui: "Space Grotesk"
    readonly property string label: "Barlow Condensed"
    readonly property string mono: "IBM Plex Mono"

    // Green when nothing is left, yellow while work is open: the same two
    // colours as the dot in the bar.
    function openColor(n) { return n > 0 ? yellow : green }
    function ciColor(state) {
        return state === "success" ? green : state === "failure" || state === "error" ? red
             : state === "running" ? amber : faint
    }
}
