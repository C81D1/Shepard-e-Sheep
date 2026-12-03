#!/usr/bin/env python3
"""Check "Let me help" on the pet: the bubble, its button and the rules.

Loads the real Sheep.qml in PySide6 with tools/fake_backend.FakeBackend and
checks that the bubble names the top item with one "Show me" button, that
clicking the sheep moves to the next item without answering, that "Show me"
re-checks the item before opening the right Shepard page, that an expired
bubble can never be answered, and that the bubble stays up while hovered.
The items are made up by this script.

    python tools/help_check.py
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

ITEMS = [
    {"key": "flag:C:/d/invoice.pdf.exe|double", "kind": "security", "page": 4, "index": 0, "tone": "concerned",
     "text": "invoice.pdf.exe looks suspicious. Want a look?"},
    {"key": "tidy:4", "kind": "tidy", "page": 2, "index": 0, "tone": "curious",
     "text": "Move 3 .pdf files to Documents?"},
]


def check(ok: bool, message: str) -> None:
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
    pet_win = next(w for w in QGuiApplication.topLevelWindows()
                   if w.title() == "eSheep Shepard" and w.width() < 400)

    def reset() -> None:
        ev("hideBubble(); bubbleQueue = []; shepard.hide(); shepard.currentIndex = 0")
        QTest.qWait(260)

    def buttons() -> list:
        return evj("bubble.shownActions.map(function(a){ return a.label })")

    # ---- nothing to do ----
    ev("handleMenuAction('help')")
    QTest.qWait(80)
    check(("helpOptions",) in backend.calls, "the menu's 'Let me help' asks the backend for options")
    check(ev("bubbleText") == "All tidy! Nothing needs me right now.", "with nothing to do the sheep says so")
    check(buttons() == [], "an 'All tidy' bubble has no buttons")
    reset()

    # ---- the top item ----
    backend.help_items = ITEMS
    ev("offerHelp()")
    QTest.qWait(300)
    check(ev("bubbleText") == ITEMS[0]["text"], "the bubble names the top item")
    check(buttons() == ["Show me"], "it offers one 'Show me' button")
    check(ev("bubbleKind") == "concerned", "a security item uses the concerned bubble")
    check(ev("bubbleTimer.interval") >= 15000, "an action bubble stays up at least 15 seconds")
    check(ev("bubble.height") > 0 and ev("bubble.y") >= 0, "the bubble with its button fits in the window")

    # ---- clicking the sheep: next item, nothing answered ----
    calls_before = len(backend.calls)
    ev("petSheep()")
    QTest.qWait(80)
    check(ev("bubbleText") == ITEMS[1]["text"], "clicking the sheep moves to the next item")
    check(ev("helpIndex") == 1 and ev("shepard.visible") is False, "moving on opens nothing")
    check(all(c[0] == "helpOptions" for c in backend.calls[calls_before:]), "moving on answers nothing")
    ev("petSheep()")
    QTest.qWait(80)
    check(ev("bubbleText") == "That's everything for now.", "after the last item the sheep says that's all")
    check(buttons() == [], "the closing line has no button")
    reset()

    # ---- "Show me" with the real mouse: opens the right page ----
    ev("offerHelp()")
    QTest.qWait(320)
    pet_win.requestActivate()
    QTest.qWait(100)
    pos = evj("(function(){ var b = %s; var q = b.mapToItem(null, b.width / 2, b.height / 2);"
              " return [Math.round(q.x), Math.round(q.y)] })()"
              % "(function(){ var out = []; function walk(it){ if (!it) return; if (it.text === 'Show me' && it.primary !== undefined) out.push(it);"
                " for (var i = 0; i < it.children.length; i++) walk(it.children[i]) } walk(bubble); return out[0] })()")
    QTest.mouseClick(pet_win, Qt.LeftButton, Qt.NoModifier, QPoint(pos[0], pos[1]))
    QTest.qWait(150)
    check(ev("shepard.visible") is True, "clicking 'Show me' opens Shepard")
    check(ev("shepard.currentIndex") == 4, "it opens on the Security page for a security item")
    check(ev("helpIndex") == -1, "the help item is finished")
    reset()

    ev("offerHelp(); petSheep()")
    QTest.qWait(80)
    ev("bubbleAction('show')")
    QTest.qWait(100)
    check(ev("shepard.currentIndex") == 2, "a tidy item opens the Files page")
    reset()

    # ---- re-check: the item changed since the bubble appeared ----
    ev("offerHelp()")
    QTest.qWait(80)
    backend.help_items = ITEMS[1:]          # the warning is gone now
    ev("bubbleAction('show')")
    QTest.qWait(100)
    check(ev("shepard.visible") is False, "an item that has changed is not acted on")
    check(ev("bubbleText") == "That's changed since I mentioned it, so I'll leave it.", "the sheep says it changed")
    backend.help_items = ITEMS
    reset()

    # ---- an expired bubble is never an answer ----
    # Keep the pointer off the bubble: hovering it (correctly) stops expiry.
    QTest.mouseMove(pet_win, QPoint(2, pet_win.height() - 2))
    QTest.qWait(100)
    ev("offerHelp()")
    QTest.qWait(80)
    ev("bubbleTimer.interval = 50; bubbleTimer.restart()")
    for _ in range(20):
        QTest.qWait(50)
        if ev("bubbleShown") is False:
            break
    check(ev("bubbleShown") is False, "the bubble expires")
    ev("bubbleAction('show')")
    QTest.qWait(80)
    check(ev("shepard.visible") is False, "answering an expired bubble does nothing")
    check(evj("(function(){ var out = []; function walk(it){ if (!it) return; if (it.text === 'Show me' && it.primary !== undefined) out.push(it.enabled);"
              " for (var i = 0; i < it.children.length; i++) walk(it.children[i]) } walk(bubble); return out })()") in ([], [False]),
          "a fading bubble's button is disabled")
    reset()

    # ---- hovering keeps it up ----
    ev("offerHelp()")
    QTest.qWait(320)
    centre = evj("(function(){ var q = bubble.mapToItem(null, bubble.width / 2, 12); return [Math.round(q.x), Math.round(q.y)] })()")
    QTest.mouseMove(pet_win, QPoint(centre[0], centre[1]))
    QTest.qWait(150)
    check(ev("bubble.hovered") is True and ev("bubbleTimer.running") is False, "hovering the bubble keeps it up")
    QTest.mouseMove(pet_win, QPoint(2, pet_win.height() - 2))
    QTest.qWait(150)
    check(ev("bubbleTimer.running") is True and ev("bubbleTimer.interval") >= 6000,
          "leaving it gives a few more seconds")
    reset()

    # ---- an ordinary line never replaces a help bubble ----
    ev("offerHelp()")
    QTest.qWait(80)
    ev("say('Hello there.', 'happy', 2000)")
    check(ev("bubbleText") == ITEMS[0]["text"], "a new line waits; it does not replace the help bubble")
    reset()

    # ---- without a backend: the old lines ----
    for w in engine.rootObjects():
        w.close()
    engine2 = QQmlApplicationEngine()
    engine2.load(QUrl.fromLocalFile(QML))
    pet2 = engine2.rootObjects()[0]
    QTest.qWait(600)
    isolate_from_user(pet2)
    call_qml(pet2, "offerHelp()")
    check(call_qml(pet2, "helpLines.indexOf(bubbleText) >= 0 || bubbleQueue.length > 0"), "without a backend it says a help line")
    for w in engine2.rootObjects():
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
