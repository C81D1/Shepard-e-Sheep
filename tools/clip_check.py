#!/usr/bin/env python3
"""Check that no button in Shepard is cut off by a clipping parent.

Loads the real Sheep.qml in PySide6 with tools/fake_backend.FakeBackend, opens
Shepard at the minimum size (960x640) and at a large size, and for every
visible PaperButton measures how many pixels any `clip: true` ancestor cuts
off. Scrolling is not a bug, so page Flickables only count sideways (a card
wider than its page). Checked with the learning map empty and with data, and
with its card expanded, collapsed and mid-animation; also the Files page with
more than eight loose files (its "more" card clips too).

    python tools/clip_check.py          (add --report to print every button)
"""
from __future__ import annotations

import json
import os
import sys

from PySide6.QtCore import QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fake_backend import FakeBackend  # noqa: E402
from music_bridge import call_qml, isolate_from_user  # noqa: E402
from graph_check import GRAPH  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")
REPORT = "--report" in sys.argv
failures: list[str] = []

# Walks Shepard and returns every visible button that a clip cuts, with the
# number of pixels cut on each side, plus cards wider than their page.
PROBE = r"""(function(){
  var out = { cut: [], wide: [], buttons: 0 };
  function rect(it) { var p = it.mapToItem(null, 0, 0); return { x: p.x, y: p.y, w: it.width, h: it.height }; }
  function shown(it) {
    for (var a = it; a; a = a.parent) { if (!a.visible || a.opacity === 0) return false; }
    return true;
  }
  function isFlick(it) { return it.contentY !== undefined && it.flicking !== undefined; }
  function name(it) { return it.text !== undefined ? it.text : String(it); }
  function walk(it) {
    if (!it) return;
    var isButton = it.primary !== undefined && it.clicked !== undefined && it.text !== undefined;
    if (isButton && shown(it)) {
      out.buttons++;
      var b = rect(it);
      for (var a = it.parent; a; a = a.parent) {
        if (!a.clip) continue;
        var c = rect(a), flick = isFlick(a);
        var top = Math.max(0, c.y - b.y), bottom = Math.max(0, (b.y + b.h) - (c.y + c.h));
        var left = Math.max(0, c.x - b.x), right = Math.max(0, (b.x + b.w) - (c.x + c.w));
        var visibleV = b.y + b.h > c.y && b.y < c.y + c.h;
        var visibleH = b.x + b.w > c.x && b.x < c.x + c.w;
        if (!visibleV || !visibleH) break;           // scrolled out of view: not a cut
        if (flick) { top = 0; bottom = 0; }          // scrolling is fine; sideways is not
        if (top + bottom + left + right > 0.01)
          out.cut.push({ button: name(it), top: top, bottom: bottom, left: left, right: right,
                         clip: String(a).split("(")[0], clipY: c.y, buttonY: b.y });
      }
    }
    // Cards must fit their page sideways.
    if ((it.toggle !== undefined && it.title !== undefined) || (it.heading !== undefined && it.content !== undefined)) {
      if (shown(it)) {
        for (var f = it.parent; f; f = f.parent) {
          if (isFlick(f)) {
            var cr = rect(it), fr = rect(f);
            if (cr.x < fr.x - 0.01 || cr.x + cr.w > fr.x + fr.w + 0.01)
              out.wide.push({ card: it.title || it.heading || "", left: fr.x - cr.x, right: (cr.x + cr.w) - (fr.x + fr.w) });
            break;
          }
        }
      }
    }
    var kids = it.children;
    for (var i = 0; i < kids.length; i++) walk(kids[i]);
  }
  walk(shepard.contentItem);
  return out;
})()"""


def check(ok: bool, message: str) -> None:
    # Button labels include symbols such as the check mark; keep the console happy.
    message = message.encode("ascii", "backslashreplace").decode("ascii")
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


def run() -> None:
    app = QGuiApplication.instance()
    backend = FakeBackend("approve")
    engine = QQmlApplicationEngine()
    engine.rootContext().setContextProperty("Backend", backend)
    engine.load(QUrl.fromLocalFile(QML))
    pet = engine.rootObjects()[0]
    ev = lambda e: call_qml(pet, e)  # noqa: E731
    evj = lambda e: json.loads(ev("JSON.stringify(" + e + ")"))  # noqa: E731
    QTest.qWait(700)
    isolate_from_user(pet)
    ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop()")
    ev("shepard.show(); shepard.currentIndex = 1")
    QTest.qWait(300)
    card = ("(function(){ var out = []; function walk(it){ if (!it) return; if (it.toggle !== undefined && it.title === 'Learning map') out.push(it);"
            " for (var i = 0; i < it.children.length; i++) walk(it.children[i]) } walk(shepard.contentItem); return out[0] })()")

    def probe(label: str) -> None:
        r = evj(PROBE)
        if REPORT:
            print("   %s: %d buttons" % (label, r["buttons"]))
        cuts = ["%s (%s: top %.1f, bottom %.1f, left %.1f, right %.1f)"
                % (c["button"], c["clip"], c["top"], c["bottom"], c["left"], c["right"]) for c in r["cut"]]
        check(not cuts, "%s: no button is cut off%s" % (label, "" if not cuts else " - " + "; ".join(cuts[:6])))
        wide = ["%s (left %.1f, right %.1f)" % (w["card"], w["left"], w["right"]) for w in r["wide"]]
        check(not wide, "%s: every card fits its page sideways%s" % (label, "" if not wide else " - " + "; ".join(wide[:4])))

    sizes = [("960x640", 960, 640), ("1600x1000", 1600, 1000)]
    for size, w, h in sizes:
        ev("shepard.width = %d; shepard.height = %d; shepard.currentIndex = 1" % (w, h))
        QTest.qWait(250)
        check(abs(ev("shepard.width") - w) < 1, "%s: Shepard takes the size" % size)

        backend.set_graph({"nodes": [], "edges": [], "truncated": False})
        QTest.qWait(150)
        probe("%s, empty map, expanded" % size)

        backend.set_data(learnedPatterns=[{"id": 4, "from": "pdf", "to": "Documents", "count": 3,
                                           "confidence": 0.75, "confirmed": False, "type": "pdf",
                                           "score": 0.75, "verdict": "ask"}])
        backend.set_graph(GRAPH)
        QTest.qWait(150)
        probe("%s, map with data, expanded" % size)

        ev(card + ".toggle()")          # close
        QTest.qWait(400)
        probe("%s, map collapsed" % size)
        ev(card + ".toggle()")          # open, and look while it animates
        QTest.qWait(90)
        mid = ev(card + ".height")
        probe("%s, map mid-animation (card %.0f px)" % (size, mid))
        QTest.qWait(400)
        check(ev(card + ".height") > mid, "%s: the card was still opening when checked" % size)
        probe("%s, map re-opened" % size)

        # The Files page: more than eight loose files fill the clipped "more" card.
        many = [{"id": i, "path": "C:/x/f%d.txt" % i, "name": "f%d.txt" % i, "type": "txt", "folder": "x",
                 "folderPath": "C:/x"} for i in range(11)]
        backend.set_data(looseFiles=many)
        ev("shepard.currentIndex = 2")
        QTest.qWait(150)
        more = ("(function(){ var out = []; function walk(it){ if (!it) return; if (it.toggle !== undefined && it.title === '3 more loose file(s)') out.push(it);"
                " for (var i = 0; i < it.children.length; i++) walk(it.children[i]) } walk(shepard.contentItem); return out[0] })()")
        ev(more + ".toggle()")
        QTest.qWait(400)
        probe("%s, Files page with loose files opened" % size)
        ev(more + ".toggle()")
        backend.set_data(looseFiles=[])
        ev("shepard.currentIndex = 1")
        QTest.qWait(150)

    for w in engine.rootObjects():
        w.close()
    app.quit()


def main() -> int:
    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])

    def guarded() -> None:
        try:
            run()
        except Exception as exc:  # report, never hang
            check(False, "check crashed: %r" % exc)
            app.quit()

    QTimer.singleShot(300, guarded)
    app.exec()
    print()
    print("RESULT:", "ALL PASSED" if not failures else "%d FAILED" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
