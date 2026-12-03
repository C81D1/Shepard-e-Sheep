#!/usr/bin/env python3
"""Check that the pet, Shepard and Settings all follow one permission level.

Runs the real Sheep.qml in PySide6 twice:
  1. With no Backend (as tools/run_preview.py does): everything starts at
     "observe".
  2. With a stand-in Backend that has the same interface as src/Backend.h
     (charm, charmLevels, setCharm). Checks that all three windows show the
     backend's level, that Shepard's slider and Settings' "Choose" buttons go
     through setCharm, and that a change made in the backend reaches all three.

This covers the QML half of the Phase 1 charm wiring. The C++ half is covered
by tests/security/tst_permissionpolicy.cpp.

    python tools/charm_check.py
"""
from __future__ import annotations

import os
import sys

from PySide6.QtCore import QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from music_bridge import call_qml, isolate_from_user  # noqa: E402
from fake_backend import LEVELS, FakeBackend  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")

failures: list[str] = []


def check(ok: bool, message: str) -> None:
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


# The stand-in has the same QML-facing interface as src/Backend.h.


# JavaScript that searches a window's items. The internal ids of Shepard.qml
# and Settings.qml are not visible from outside, so the items are found by
# what they are.
def find(window_id: str, test: str) -> str:
    return """(function(){
  var out = [];
  function walk(it) {
    if (!it) return;
    if (%s) out.push(it);
    var kids = it.children;
    for (var i = 0; i < kids.length; i++) walk(kids[i]);
  }
  walk(%s.contentItem);
  return out;
})()""" % (test, window_id)


# The four permission cards in Settings.qml.
FIND_CARDS = find("notebook", "it.isCurrent !== undefined && it.modelData !== undefined")
# The collar slider in Shepard's Appearance card.
FIND_SLIDER = find("shepard", "it.stops !== undefined && it.stops.length === 4 && it.stops[0] === 'Observe'")


def states(pet, shepard, notebook) -> dict:
    cards = call_qml(pet, FIND_CARDS + ".map(function(c){ return c.modelData.name.toLowerCase() + '=' + c.isCurrent }).join(',')")
    current = [c.split("=")[0] for c in cards.split(",") if c.endswith("=true")]
    return {
        "window": call_qml(pet, "window.charm"),
        "collar": call_qml(pet, "sheep.charm"),
        "shepard": call_qml(pet, "shepard.charm"),
        "slider": call_qml(pet, FIND_SLIDER + "[0].currentIndex"),
        "settings": call_qml(pet, "notebook.charm"),
        "settingsCurrent": current,
    }


def all_show(s: dict, level: str) -> bool:
    return (s["window"] == level and s["collar"] == level and s["shepard"] == level
            and s["settings"] == level and s["slider"] == LEVELS.index(level)
            and s["settingsCurrent"] == [level])


def run_case(app: QGuiApplication, backend: FakeBackend | None) -> None:
    engine = QQmlApplicationEngine()
    if backend is not None:
        engine.rootContext().setContextProperty("Backend", backend)
    engine.load(QUrl.fromLocalFile(QML))
    if not engine.rootObjects():
        check(False, "Sheep.qml loads")
        return
    pet = engine.rootObjects()[0]
    QTest.qWait(700)
    isolate_from_user(pet)
    call_qml(pet, "stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop()")
    shepard = call_qml(pet, "shepard")
    notebook = call_qml(pet, "notebook")

    if backend is None:
        check(call_qml(pet, "hasBackend") is False, "without a Backend, the UI knows it is running alone")
        s = states(pet, shepard, notebook)
        check(all_show(s, "observe"), "without a Backend, everything starts at observe (%s)" % s)
        call_qml(pet, "setCharm('approve')")
        s = states(pet, shepard, notebook)
        check(all_show(s, "approve"), "without a Backend, a choice still reaches all three (%s)" % s)
    else:
        check(call_qml(pet, "hasBackend") is True, "the UI finds the Backend")
        s = states(pet, shepard, notebook)
        check(all_show(s, "approve"), "all three show the backend's saved level, approve (%s)" % s)

        # Shepard's slider goes through setCharm
        check(call_qml(pet, FIND_SLIDER + ".length") == 1, "found Shepard's collar slider")
        call_qml(pet, FIND_SLIDER + "[0].selected(3)")
        QTest.qWait(50)
        check(backend.calls[-1:] == [("setCharm", "automate")], "Shepard's slider calls Backend.setCharm('automate') (%s)" % backend.calls)
        s = states(pet, shepard, notebook)
        check(all_show(s, "automate"), "the pet's collar and Settings follow the slider (%s)" % s)

        # Settings' "Choose" button goes through setCharm
        clicked = call_qml(pet, FIND_CARDS + """
            .filter(function(c){ return c.modelData.name === 'Suggest' })
            .map(function(c){
              for (var i = 0; i < c.children.length; i++) {
                var k = c.children[i];
                if (k.primary !== undefined && k.text !== undefined) { k.clicked(); return true }
              }
              return false
            })[0]""")
        QTest.qWait(50)
        check(clicked is True, "found Settings' Choose button for Suggest")
        check(backend.calls[-1:] == [("setCharm", "suggest")], "Settings' Choose button calls Backend.setCharm('suggest') (%s)" % backend.calls)
        s = states(pet, shepard, notebook)
        check(all_show(s, "suggest"), "the collar and Shepard follow Settings (%s)" % s)

        # The backend changing the level on its own reaches everything
        backend.setCharm("observe")
        QTest.qWait(50)
        s = states(pet, shepard, notebook)
        check(all_show(s, "observe"), "a change made in the backend reaches all three (%s)" % s)

        # QML does not validate or store anything itself
        before = len(backend.calls)
        call_qml(pet, "setCharm('root')")
        QTest.qWait(50)
        check(backend.calls[before:] == [("setCharm", "root")], "QML passes the choice to the backend to validate")
        s = states(pet, shepard, notebook)
        check(all_show(s, "observe"), "an invalid level is refused and nothing changes (%s)" % s)

    for w in engine.rootObjects():
        w.close()
    engine.deleteLater()
    QTest.qWait(200)


def main() -> int:
    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])

    def run() -> None:
        try:
            print("-- without a Backend --")
            run_case(app, None)
            print("-- with a Backend at approve --")
            run_case(app, FakeBackend("approve"))
        except Exception as exc:  # report, never hang
            check(False, "check crashed: %r" % exc)
        finally:
            app.quit()

    QTimer.singleShot(300, run)
    app.exec()
    print()
    print("RESULT:", "ALL PASSED" if not failures else "%d FAILED" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
