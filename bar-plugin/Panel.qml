import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui

// A compass with a status dot, fed by `rumo watch`: one small process that
// prints a JSON line whenever a project's TODO.md changes and exits when the
// shell goes away. Green: nothing open anywhere. Yellow: some project has
// work left. Left click opens rumo; right click shows or hides the count.
BarWidget {
  id: root
  moduleName: "rumo.bar"

  property int open: 0
  property var projects: []
  property bool known: false
  property bool missing: false
  property bool showCount: setting("showCount", false)

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  readonly property color baseColor: bar ? bar.barForeground : Commons.Color.foreground
  // The same green and yellow as the rumo window.
  readonly property color dotColor: !known ? Qt.rgba(baseColor.r, baseColor.g, baseColor.b, 0.4)
                                  : open > 0 ? "#f2c94c" : "#45d483"

  function apply(line) {
    var data
    try { data = JSON.parse(String(line)) } catch (e) { return }
    if (!data || typeof data !== "object") return
    root.open = Math.max(0, Number(data.open) || 0)
    root.projects = Array.isArray(data.projects) ? data.projects : []
    root.known = true
    root.missing = false
  }

  readonly property string tooltip: {
    if (missing) return strings.t("tooltip.missing")
    if (!known) return "rumo"
    if (open === 0) return strings.t("tooltip.clear")
    var lines = [strings.tn("tooltip.open", open).arg(open)]
    var busy = projects.filter(function(p) { return p.open > 0 })
    busy.sort(function(a, b) { return b.open - a.open })
    for (var i = 0; i < busy.length; ++i)
      lines.push(busy[i].name + "  " + busy[i].open)
    return lines.join("\n")
  }

  // With rumo uninstalled the widget hides rather than sit there broken.
  visible: !missing
  implicitWidth: missing ? 0 : button.implicitWidth
  implicitHeight: button.implicitHeight

  Process {
    id: feed
    command: ["rumo", "watch"]
    running: true
    stdout: SplitParser { onRead: function(line) { root.apply(line) } }
    onExited: function(code) {
      // 127: no rumo on PATH. Anything else: try again shortly.
      root.missing = code === 127
      restart.interval = root.missing ? 60000 : 10000
      restart.start()
    }
  }
  Timer { id: restart; interval: 10000; onTriggered: { restart.interval = 10000; feed.running = true } }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    slotSize: Style.bar.statusSlot + (root.showCount && root.open > 0 && !root.vertical ? label.implicitWidth + Style.space(3) : 0) + icon.width - Style.bar.iconSize
    tooltipText: root.tooltip
    iconComponent: Component { Item {} }
    onPressed: function(code) {
      if (code === Qt.RightButton) root.showCount = !root.showCount
      else if (root.bar) root.bar.run("omarchy-launch-or-focus rumo 'uwsm-app -- rumo open'")
    }
  }

  Row {
    x: Math.round((button.width - width) / 2)
    y: Math.round((button.height - height) / 2)
    spacing: Style.space(3)
    scale: button.pressScale

    Item {
      width: 16; height: 16
      anchors.verticalCenter: parent.verticalCenter

      // Compass in the bar's colour so it sits with the other icons.
      Canvas {
        id: icon
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        property color ink: root.baseColor
        onInkChanged: requestPaint()
        onPaint: {
          var ctx = getContext("2d")
          ctx.reset()
          ctx.scale(width / 22, height / 22)
          ctx.lineCap = "round"
          ctx.strokeStyle = ink
          ctx.lineWidth = 1.7
          ctx.beginPath(); ctx.arc(11, 11, 9.4, 0, Math.PI * 2); ctx.stroke()
          ctx.save()
          ctx.translate(11, 11)
          ctx.rotate(Math.PI / 7)
          ctx.fillStyle = ink
          ctx.beginPath(); ctx.moveTo(0, -7); ctx.lineTo(2.6, 0); ctx.lineTo(-2.6, 0); ctx.closePath(); ctx.fill()
          ctx.globalAlpha = 0.45
          ctx.beginPath(); ctx.moveTo(0, 7); ctx.lineTo(2.6, 0); ctx.lineTo(-2.6, 0); ctx.closePath(); ctx.fill()
          ctx.restore()
        }
      }

      // The status dot, on the compass's lower right, ringed in the bar's
      // background so it reads on any theme.
      Rectangle {
        width: 8; height: 8; radius: 4
        x: parent.width - 6; y: parent.height - 6
        color: root.dotColor
        border.width: 1.5
        border.color: Commons.Color.bar.background
      }
    }

    Text {
      id: label
      visible: root.showCount && root.open > 0 && !root.vertical
      anchors.verticalCenter: parent.verticalCenter
      textFormat: Text.PlainText
      text: root.open
      color: root.baseColor
      font.family: root.bar ? root.bar.fontFamily : Style.font.family
      font.pixelSize: Style.bar.iconFont
      renderType: Text.NativeRendering
    }
  }
}
