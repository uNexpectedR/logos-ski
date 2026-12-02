// Logos Ski: the view. logos_ski_core (on gamekit) runs the slope; this draws what it sends, with
// draw.js, and steers. Every core call is asynchronous.
import QtQuick 2.15
import "palette.js" as Palette
import "draw.js" as Draw

Item {
    id: root
    anchors.fill: parent
    implicitWidth: 960
    implicitHeight: 640
    focus: true
    activeFocusOnTab: true

    property var pal: Palette.tokens()
    property string screen: "start"     // start | starting | ski | over
    property var info: null             // newGame's reply
    property var fr: null               // the last frame
    property var held: ({ left: false, right: false, up: false, down: false, shift: false })
    property double hopUntil: 0         // a hop is sent for a moment, so a quick tap isn't lost between frames
    property bool stopping: false
    property int inFlight: 0
    property int seq: 0
    property int drawn: 0
    property var scores: null           // leaderboard()
    property string posted: ""          // "" | posting | posted | skipped | why not
    property string message: ""
    property bool nameLoaded: false
    readonly property bool activeNow: Qt.application.state === Qt.ApplicationActive && root.visible
    readonly property var check: fr && fr.check ? fr.check : ({})
    readonly property bool checked: screen === "over" && check.state === "done" && !!check.result && check.result.ok === true
    readonly property var summary: checked ? check.result.summary : null
    readonly property bool askName: checked && info.claimable && summary.score > 0 && (posted === "" || posted === "posting")

    function call(method, args, cb) {
        function deliver(raw) {
            var v = raw
            for (var i = 0; i < 3 && typeof v === "string"; i++) {
                try { v = JSON.parse(v) } catch (e) { v = null }
            }
            if (cb) cb(v && typeof v === "object" ? v : { ok: false, error: "logos_ski_core did not answer" })
        }
        if (typeof logos === "undefined" || !logos || typeof logos.callModuleAsync !== "function") { Qt.callLater(deliver, ""); return }
        logos.callModuleAsync("logos_ski_core", method, args, deliver, 30000)
    }

    function start() {
        if (screen === "starting" || (screen === "over" && check.state !== "done")) return
        forceActiveFocus()
        held = { left: false, right: false, up: false, down: false, shift: false }
        screen = "starting"   // before posted: or the name card comes back for a moment and takes the keys
        hopUntil = 0; stopping = false; posted = ""; message = ""
        call("newGame", ["{\"scored\":true}"], function (r) {
            if (!r.ok) { screen = "start"; message = r.error || "could not start"; return }
            info = r
            fr = null
            screen = "ski"
            forceActiveFocus()
        })
    }

    function tick() {
        if (!info || inFlight >= 3) return
        var n = ++seq
        var id = info.gameId
        var input = { left: held.left, right: held.right, up: held.up, down: held.down, shift: held.shift,
                      hop: Date.now() < hopUntil, stop: stopping }
        inFlight++
        call("frame", [id, JSON.stringify(input)], function (f) {
            inFlight--
            if (!f.ok || n < drawn || !info || info.gameId !== id) return
            drawn = n
            fr = f
            canvas.requestPaint()
            if (f.over) screen = "over"
        })
    }

    function refreshBoard() {
        call("leaderboard", [], function (r) {
            if (!r.ok) return
            scores = r
            if (!nameLoaded) { nameLoaded = true; nameField.text = r.nickname || "" }
        })
    }

    function post() {
        if (!askName || posted === "posting") return
        posted = "posting"
        root.forceActiveFocus()
        call("setNickname", [nameField.text], function () {
            call("postScore", [info.gameId], function (r) {
                posted = r.ok ? "posted" : (r.error || "not posted")
                refreshBoard()
            })
        })
    }

    function boardText() {
        if (!scores) return "LEADERBOARD\n—"
        var out = "LEADERBOARD"
        if (scores.status !== "online") out += "\n" + scores.status
        var e = scores.entries || []
        for (var i = 0; i < e.length; i++) out += "\n" + e[i].rank + "  " + (e[i].name || "anonymous") + "  " + e[i].score
        return e.length ? out : out + "\n—"
    }

    function overText() {
        if (!checked) return check.state === "done" ? "The run doesn't check:\n" + (check.result ? check.result.reason : "?") : "checking the run…"
        var how = fr.why === "stopped" ? "FINISHED" : fr.why === "time" ? "TIME" : "CAUGHT"
        var out = how + "\n" + summary.score + " pts\nλ " + summary.lambdas + " proven"
        if (summary.lost > 0) out += "\n" + summary.lost + " pts not proven in time"
        if (posted === "posted") out += "\nposted"
        else if (posted !== "" && posted !== "posting" && posted !== "skipped") out += "\nnot posted: " + posted
        else if (!info.claimable) out += "\noffline run, not for the board"
        return out + "\nR restart"
    }

    function handleKey(event, down) {
        event.accepted = true
        if (event.isAutoRepeat) return
        var k = event.key
        var h = held
        if (k === Qt.Key_Left) h.left = down
        else if (k === Qt.Key_Right) h.right = down
        else if (k === Qt.Key_Up) h.up = down
        else if (k === Qt.Key_Down) h.down = down
        else if (k === Qt.Key_Shift) h.shift = down
        else if (down && k === Qt.Key_Space) { if (screen === "start") start(); else hopUntil = Date.now() + 90 }
        else if (down && k === Qt.Key_R) { if (screen === "ski") stopping = true; else if (!askName) start() }
        else event.accepted = false
    }

    Keys.enabled: !nameField.activeFocus
    Keys.onPressed: function (event) { handleKey(event, true) }
    Keys.onReleased: function (event) { handleKey(event, false) }

    Timer {
        interval: 16; repeat: true
        running: root.activeNow && (root.screen === "ski" || (root.screen === "over" && root.check.state !== "done"))
        onTriggered: root.tick()
    }
    Timer {
        interval: root.screen === "ski" ? 15000 : 4000; repeat: true; triggeredOnStart: true
        running: root.activeNow
        onTriggered: root.refreshBoard()
    }
    onAskNameChanged: if (askName) Qt.callLater(function () { if (askName) { nameField.forceActiveFocus(); nameField.selectAll() } })

    Image { id: mark; source: "lambda.png"; visible: false; onStatusChanged: canvas.requestPaint() }

    Rectangle { anchors.fill: parent; color: root.pal.snowShade }

    // The slope is the same size for everyone; only its picture is scaled.
    Canvas {
        id: canvas
        readonly property real k: Math.min(root.width / 1200, (root.height - 32) / 720)
        width: 1200 * k
        height: 720 * k
        x: (root.width - width) / 2
        y: (root.height - 32 - height) / 2
        antialiasing: true
        onKChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.scale(k, k)
            if (root.fr) Draw.paint(ctx, root.fr.state, 1200, 720, mark.status === Image.Ready ? mark : null)
            else Draw.drawSlope(ctx, { travel: 0 }, 1200, 720, root.pal)
        }
    }

    MouseArea {
        anchors.fill: parent
        onPressed: {
            if (root.askName) { nameField.forceActiveFocus(); return }
            root.forceActiveFocus()
            if (root.screen === "start") root.start()
        }
    }

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 58
        color: root.pal.paper
        opacity: 0.94
        Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 8; color: root.pal.signal }
        Image {
            id: brand
            anchors.left: parent.left; anchors.leftMargin: 16; anchors.verticalCenter: parent.verticalCenter
            width: 42; height: 42
            source: "logo.png"
            fillMode: Image.PreserveAspectFit
        }
        Text {
            anchors.left: brand.right; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter
            text: "LOGOS SKI"
            color: root.pal.ink
            font.pixelSize: 18; font.bold: true; font.family: "monospace"
        }
        Text {
            anchors.centerIn: parent
            text: (root.fr ? root.fr.score : 0) + " pts"
            color: root.pal.ink
            font.pixelSize: 22; font.bold: true; font.family: "monospace"
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 18; anchors.verticalCenter: parent.verticalCenter
            visible: !!root.fr
            text: root.fr ? "λ " + root.fr.lambdas + " proven" + (root.fr.pending > 0 && root.screen === "ski" ? ", proving +" + root.fr.pending + "…" : "") : ""
            color: root.pal.steel
            font.pixelSize: 14; font.family: "monospace"
        }
    }

    Rectangle {
        anchors.top: parent.top; anchors.topMargin: 70
        anchors.right: parent.right; anchors.rightMargin: 12
        width: 228
        height: Math.min(topText.implicitHeight + 16, root.height - 120)
        color: root.pal.paper
        opacity: 0.92
        border.color: root.pal.steel
        clip: true
        Text {
            id: topText
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 8
            text: root.boardText()
            textFormat: Text.PlainText
            color: root.pal.ink
            font.pixelSize: 13; font.family: "monospace"
            wrapMode: Text.Wrap
        }
    }

    Rectangle {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 32
        color: root.pal.ink
        Text {
            anchors.centerIn: parent
            text: root.screen === "start" || root.screen === "starting" ? "click the slope to ski"
                : "left / right steer    up slow    down fast    space jump    shift+left/right dash    R finish / restart"
            color: root.pal.paper
            font.pixelSize: 13; font.family: "monospace"
        }
    }

    Rectangle {
        visible: root.screen !== "ski" && !root.askName
        anchors.centerIn: parent
        width: 360
        height: cardText.implicitHeight + 56
        color: root.pal.paper
        border.color: root.pal.ink
        border.width: 2
        Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 8; color: root.pal.signal }
        Text {
            id: cardText
            anchors.centerIn: parent
            width: parent.width - 56
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: root.screen === "over" ? root.overText() : root.screen === "starting" ? "a new slope…" : root.message !== "" ? root.message : "click to ski"
            color: root.pal.ink
            font.pixelSize: 18; font.bold: true; font.family: "monospace"
        }
    }

    Rectangle {
        visible: root.askName
        anchors.centerIn: parent
        width: 360
        height: 220
        color: root.pal.paper
        border.color: root.pal.ink
        border.width: 2
        Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 8; color: root.pal.signal }
        Text {
            id: nameTitle
            anchors.top: parent.top; anchors.topMargin: 18; anchors.horizontalCenter: parent.horizontalCenter
            horizontalAlignment: Text.AlignHCenter
            text: root.summary ? root.summary.score + " pts for the board" + (root.summary.lost > 0 ? "\n(" + root.summary.lost + " not proven in time)" : "") : ""
            color: root.pal.ink
            font.pixelSize: 18; font.bold: true; font.family: "monospace"
        }
        Rectangle {
            anchors.top: nameTitle.bottom; anchors.topMargin: 16; anchors.horizontalCenter: parent.horizontalCenter
            width: 240; height: 36
            color: root.pal.paper
            border.color: root.pal.steel
            TextInput {
                id: nameField
                anchors.fill: parent; anchors.margins: 6
                color: root.pal.ink
                font.pixelSize: 16; font.family: "monospace"
                maximumLength: 24
                selectByMouse: true
                clip: true
                onAccepted: root.post()
            }
        }
        Text {
            anchors.bottom: parent.bottom; anchors.bottomMargin: 18; anchors.left: parent.left; anchors.leftMargin: 28
            text: root.posted === "posting" ? "saving…" : "save"
            color: root.pal.ink
            font.pixelSize: 16; font.bold: true; font.family: "monospace"
            MouseArea { anchors.fill: parent; anchors.margins: -8; onClicked: root.post() }
        }
        Text {
            anchors.bottom: parent.bottom; anchors.bottomMargin: 18; anchors.right: parent.right; anchors.rightMargin: 28
            text: "skip"
            color: root.pal.steel
            font.pixelSize: 16; font.family: "monospace"
            MouseArea { anchors.fill: parent; anchors.margins: -8; onClicked: { root.posted = "skipped"; root.forceActiveFocus() } }
        }
    }
}
