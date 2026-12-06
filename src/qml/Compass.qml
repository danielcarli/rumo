import QtQuick

// rumo's mark: a compass whose needle points north in the status colour,
// green when nothing is left and amber while work is open. The same drawing
// as the bar widget and the app icon.
Canvas {
    id: compass
    property color ink: Pal.cream
    property color needle: Pal.green
    property color tail: Pal.taupe
    width: 28; height: 28
    renderStrategy: Canvas.Cooperative
    onInkChanged: requestPaint()
    onNeedleChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.scale(width / 22, height / 22)
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        // Ring and the four ticks.
        ctx.strokeStyle = ink
        ctx.lineWidth = 1.5
        ctx.beginPath(); ctx.arc(11, 11, 9.6, 0, Math.PI * 2); ctx.stroke()
        ctx.lineWidth = 1.2
        for (let i = 0; i < 4; ++i) {
            const a = i * Math.PI / 2
            ctx.beginPath()
            ctx.moveTo(11 + Math.cos(a) * 7.4, 11 + Math.sin(a) * 7.4)
            ctx.lineTo(11 + Math.cos(a) * 9.6, 11 + Math.sin(a) * 9.6)
            ctx.stroke()
        }

        // Needle, tilted a little toward north-east: the north half in the
        // status colour, the south half muted.
        ctx.save()
        ctx.translate(11, 11)
        ctx.rotate(Math.PI / 7)
        ctx.fillStyle = needle
        ctx.beginPath(); ctx.moveTo(0, -7.2); ctx.lineTo(2.4, 0); ctx.lineTo(-2.4, 0); ctx.closePath(); ctx.fill()
        ctx.fillStyle = tail
        ctx.beginPath(); ctx.moveTo(0, 7.2); ctx.lineTo(2.4, 0); ctx.lineTo(-2.4, 0); ctx.closePath(); ctx.fill()
        ctx.restore()
        ctx.fillStyle = ink
        ctx.beginPath(); ctx.arc(11, 11, 1.3, 0, Math.PI * 2); ctx.fill()
    }
}
