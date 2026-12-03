#!/usr/bin/env python3
"""Check the learning map on the Intelligence page.

Loads the real Sheep.qml in PySide6 with tools/fake_backend.FakeBackend and a
sample learningGraph, then checks the empty state, labels, real mouse clicks
and hovering on dots, the details panel with Edit and Forget, filters, zoom,
pan, and the expandable card around it. Data is made up by this script.

    python tools/graph_check.py
"""
from __future__ import annotations

import json
import os
import sys

from PySide6.QtCore import QPoint, Qt, QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fake_backend import FakeBackend  # noqa: E402
from music_bridge import call_qml, isolate_from_user  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")

failures: list[str] = []


def check(ok: bool, message: str) -> None:
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


def finder(test: str) -> str:
    return """(function(){
  var out = [];
  function walk(it) {
    if (!it) return;
    if (%s) out.push(it);
    var kids = it.children;
    for (var i = 0; i < kids.length; i++) walk(kids[i]);
  }
  walk(shepard.contentItem);
  return out;
})()""" % test


DL = "C:/Users/me/Downloads"
DOCS = "C:/Users/me/Documents"
GRAPH = {
    "truncated": False,
    "nodes": [
        {"id": "folder:" + DL, "kind": "folder", "label": "Downloads", "detail": DL, "x": 0.08, "y": 0.5,
         "weight": 2, "patterns": [4]},
        {"id": "type:pdf", "kind": "type", "label": ".pdf", "detail": ".pdf files", "x": 0.38, "y": 0.5,
         "weight": 3, "patterns": [4]},
        {"id": "folder:" + DOCS, "kind": "folder", "label": "Documents", "detail": DOCS, "x": 0.68, "y": 0.5,
         "weight": 1, "patterns": [4]},
        {"id": "gap:9", "kind": "gap", "label": ".zip", "detail": "no rule: .zip in " + DL + " (2 times)",
         "x": 0.92, "y": 0.33, "weight": 1, "patterns": []},
        {"id": "correction:pdf|a|b", "kind": "correction", "label": ".pdf", "detail": "1 correction: .pdf from a to b",
         "x": 0.92, "y": 0.66, "weight": 1, "patterns": []},
    ],
    "edges": [
        {"id": "pattern:4:in", "from": "folder:" + DL, "to": "type:pdf", "kind": "pattern", "weight": 0.75, "patternId": 4},
        {"id": "pattern:4:out", "from": "type:pdf", "to": "folder:" + DOCS, "kind": "pattern", "weight": 0.75,
         "patternId": 4},
        {"id": "edge:gap:9", "from": "gap:9", "to": "folder:" + DL, "kind": "gap", "weight": 0.5, "patternId": -1},
        {"id": "edge:correction", "from": "correction:pdf|a|b", "to": "type:pdf", "kind": "correction",
         "weight": 0.5, "patternId": -1},
    ],
}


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
    QTest.qWait(400)
    win = next(w for w in QGuiApplication.topLevelWindows() if w.title() == "eSheep Shepard" and w.width() >= 900)
    the_map = finder("it.zoomBy !== undefined && it.shownNodes !== undefined") + "[0]"

    def texts() -> list:
        return evj(finder("it.visible && typeof it.text === 'string' && it.text.length > 0")
                   + ".map(function(t){ return t.text })")

    def dot_center(node_id: str) -> QPoint:
        p = evj("(function(){ var d = %s[0]; var q = d.mapToItem(null, d.width / 2, d.height / 2);"
                " return [Math.round(q.x), Math.round(q.y)] })()"
                % finder("it.visible && it.modelData !== undefined && it.modelData.id === %s && it.radius !== undefined"
                         % json.dumps(node_id)))
        return QPoint(p[0], p[1])

    # ---- empty ----
    t = texts()
    check("Learning map" in t and "Nothing drawn yet" in t, "the map card sits on the Intelligence page")
    check("Nothing on the map yet." in t, "an empty graph shows the empty state")

    # ---- data ----
    backend.set_data(learnedPatterns=[{"id": 4, "from": "pdf", "to": "Documents", "count": 3, "confidence": 0.75,
                                       "confirmed": False, "type": "pdf", "source": DL, "destination": DOCS,
                                       "score": 0.75, "verdict": "ask"}])
    backend.set_graph(GRAPH)
    QTest.qWait(200)
    t = texts()
    check("Nothing on the map yet." not in t, "the empty state goes once there is data")
    check("5 things, and how they connect" in t, "the card subtitle counts the dots")
    labels = evj(finder("it.visible && it.modelData !== undefined && it.modelData.kind !== undefined && it.radius !== undefined")
                 + ".map(function(d){ return d.modelData.label })")
    check(sorted(labels) == sorted([".pdf", ".pdf", ".zip", "Documents", "Downloads"]), "every node is drawn (%s)" % labels)
    check(not any("/" in s for s in labels), "dot labels never show a full path")
    check(DL not in t, "the full path is not shown before a dot is clicked")
    check(ev(the_map + ".shownEdges.length") == 4, "all four edges are drawn")

    # ---- hover and click with the real mouse ----
    win.requestActivate()
    QTest.qWait(150)
    QTest.mouseMove(win, dot_center("folder:" + DL))
    QTest.qWait(120)
    check(ev(the_map + ".hoveredId") == "folder:" + DL, "hovering a dot highlights it")
    check(any(s.startswith("Downloads  \u00b7  Folder") for s in texts()), "hovering names the dot and its kind")
    QTest.mouseClick(win, Qt.LeftButton, Qt.NoModifier, dot_center("folder:" + DL))
    QTest.qWait(150)
    t = texts()
    check(ev(the_map + ".selectedId") == "folder:" + DL, "clicking a dot selects it")
    check(DL in t, "the details show the full path")
    check(any(".pdf \u2192 Documents" in s and "score 0.75" in s for s in t), "the details list the dot's patterns")
    edit = finder("it.visible && it.text === 'Edit' && it.primary !== undefined && it.parent && it.parent.parent"
                  " && it.parent.parent.info !== undefined")
    forget = edit.replace("'Edit'", "'Forget'")
    check(len(evj(edit + ".map(function(b){ return b.text })")) == 1, "the details offer Edit")
    check(len(evj(forget + ".map(function(b){ return b.text })")) == 1, "the details offer Forget")

    # ---- Edit from the map ----
    ev(edit + "[0].clicked()")
    QTest.qWait(100)
    type_box = finder("it.visible && it.selectByMouse !== undefined && it.maximumLength === 24")
    check(ev(type_box + "[0].text") == "pdf", "Edit from the map fills in the rule")
    ev(type_box + "[0].text = 'docx'")
    backend.rule_ok, backend.rule_error = False, "The review folder is only for duplicates."
    ev(finder("it.visible && it.text === 'Save' && it.primary === true") + "[0].clicked()")
    QTest.qWait(100)
    check(("setPatternRule", 4, "docx", DOCS) in backend.calls, "Save on the map calls setPatternRule")
    check(backend.rule_error in texts(), "a refused map edit shows the reason")
    backend.rule_ok = True
    ev(finder("it.visible && it.text === 'Save' && it.primary === true") + "[0].clicked()")
    QTest.qWait(100)
    check(ev(the_map + ".editingId") == -1, "a saved map edit closes the form")

    # ---- Forget from the map ----
    ev(forget + "[0].clicked()")
    QTest.qWait(100)
    check(("forgetPattern", 4) in backend.calls, "Forget on the map calls forgetPattern(4)")
    check(ev(the_map + ".selectedId") == "", "forgetting closes the details")

    # ---- filters ----
    gaps_chip = finder("it.visible && it.text === '\u2713 Gaps' && it.primary !== undefined")
    ev(gaps_chip + "[0].clicked()")
    QTest.qWait(100)
    check(ev(the_map + ".shownNodes.length") == 4 and ev(the_map + ".shownEdges.length") == 3,
          "the Gaps filter hides gap dots and their lines")
    ev(finder("it.visible && it.text === 'Gaps' && it.primary !== undefined") + "[0].clicked()")
    ev(finder("it.visible && it.text === '\u2713 Folders' && it.primary !== undefined") + "[0].clicked()")
    QTest.qWait(100)
    check(ev(the_map + ".shownEdges.length") == 1, "hiding folders hides every line to a folder")
    ev(finder("it.visible && it.text === 'Folders' && it.primary !== undefined") + "[0].clicked()")
    QTest.qWait(100)
    check(ev(the_map + ".shownNodes.length") == 5, "turning filters back on shows everything")

    # ---- zoom and pan ----
    ev(finder("it.visible && it.text === '+' && it.primary !== undefined") + "[0].clicked()")
    check(abs(ev(the_map + ".zoom") - 1.25) < 1e-6, "'+' zooms in")
    for _ in range(12):
        ev(finder("it.visible && it.text === '+' && it.primary !== undefined") + "[0].clicked()")
    check(abs(ev(the_map + ".zoom") - 3.0) < 1e-6, "zoom stops at 3x")
    ev(finder("it.visible && it.text === 'Reset' && it.primary !== undefined") + "[0].clicked()")
    check(ev(the_map + ".zoom") == 1 and ev(the_map + ".panX") == 0, "Reset restores the view")
    start = evj("(function(){ var v = %s[0]; var q = v.mapToItem(null, 30, v.height - 30);"
                " return [Math.round(q.x), Math.round(q.y)] })()"
                % finder("it.visible && it.clip === true && it.height === 300"))
    QTest.mousePress(win, Qt.LeftButton, Qt.NoModifier, QPoint(start[0], start[1]))
    for step in range(1, 6):
        QTest.mouseMove(win, QPoint(start[0] + step * 10, start[1] - step * 4))
        QTest.qWait(20)
    QTest.mouseRelease(win, Qt.LeftButton, Qt.NoModifier, QPoint(start[0] + 50, start[1] - 20))
    QTest.qWait(80)
    check(ev(the_map + ".panX") > 20 and ev(the_map + ".panY") < -5, "dragging the paper pans the map")

    # ---- the card around it ----
    card = finder("it.toggle !== undefined && it.title === 'Learning map'") + "[0]"
    check(ev(card + ".expanded") is True, "the map card starts open")
    ev(card + ".toggle()")
    QTest.qWait(350)
    check(ev(the_map + ".visible") is False, "closing the card hides the map")
    ev(card + ".toggle()")

    # ---- truncated ----
    backend.set_graph(dict(GRAPH, truncated=True))
    QTest.qWait(100)
    check("Showing the strongest patterns only." in texts(), "a truncated map says so")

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
