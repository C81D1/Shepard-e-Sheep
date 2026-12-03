#!/usr/bin/env python3
"""Check the sheep's movement logic against the real Sheep.qml.

Runs three checks:
  1. Destination choice: bounds, kind mix, and how much of it is vertical or
     diagonal, over many picks.
  2. A diagonal move, sampled over time: x and y must both change and the
     window must end on target.
  3. A simulated drag: the cursor moves along a path in SCREEN coordinates
     (as a real mouse does) while the window moves underneath it. The window
     should end up displaced by the same amount as the cursor.

Usage:
    python tools/motion_check.py
"""
from __future__ import annotations

import json
import os
import sys
from collections import Counter

from PySide6.QtCore import QPoint, QTimer, QUrl, Qt
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine, QQmlEngine, QQmlExpression
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")

failures: list[str] = []


def check(ok: bool, message: str) -> None:
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


def main() -> int:
    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])
    engine = QQmlApplicationEngine()
    engine.load(QUrl.fromLocalFile(QML))
    if not engine.rootObjects():
        print("Failed to load Sheep.qml")
        return 1
    pet = engine.rootObjects()[0]
    # The component's own context, so QML ids (window, sheep, moveAnim) and the
    # QtQuick imports (Easing) resolve inside expressions.
    ctx = QQmlEngine.contextForObject(pet)
    pet_win = next(w for w in QGuiApplication.topLevelWindows() if w.title() == "eSheep Shepard" and w.width() < 400)

    def ev(expression: str):
        result = QQmlExpression(ctx, pet, expression).evaluate()
        return result[0] if isinstance(result, tuple) else result

    def run() -> None:
        QTest.qWait(600)

        # ---- 1. destination choice ----
        lo, hi = ev("minX()"), ev("maxX()")
        top, bottom = ev("minY()"), ev("maxY()")
        # Measure from the middle of the screen so no direction is favoured by the start spot.
        ev("x = (minX() + maxX()) / 2; y = (minY() + maxY()) / 2; homeX = x; homeY = y")
        picks = json.loads(ev("JSON.stringify(Array.from({length: 800}, () => pickDestination()))"))
        kinds = Counter(p["kind"] for p in picks)
        in_bounds = all(lo - 0.5 <= p["x"] <= hi + 0.5 and top - 0.5 <= p["y"] <= bottom + 0.5 for p in picks)
        print("destination kinds:", dict(kinds))
        check(in_bounds, "every destination is inside the screen bounds")
        check(len(kinds) >= 5, "at least five kinds of trip occur (%d)" % len(kinds))
        x0, y0 = ev("window.x"), ev("window.y")
        share = lambda f: sum(1 for p in picks if f(p["x"] - x0, p["y"] - y0)) / len(picks)
        left, right = share(lambda dx, dy: dx < -40), share(lambda dx, dy: dx > 40)
        up, down = share(lambda dx, dy: dy < -40), share(lambda dx, dy: dy > 40)
        # Every direction must happen. Up is about 15-18% on a typical screen
        # (there is less room above the start spot), so a 15% floor failed by
        # chance; 10% still catches a sheep that never walks one way.
        check(min(left, right, up, down) > 0.10, "it walks left %.0f%%, right %.0f%%, up %.0f%%, down %.0f%%" % (left * 100, right * 100, up * 100, down * 100))
        diagonal = sum(1 for p in picks if abs(p["y"] - y0) > 120 and abs(p["x"] - x0) > 120) / len(picks)
        check(diagonal > 0.2, "a good share are true diagonals (%.0f%%)" % (diagonal * 100))
        low_half = sum(1 for p in picks if p["y"] > (top + bottom) / 2) / len(picks)
        check(low_half > 0.5, "it favours the lower half of the screen (%.0f%%)" % (low_half * 100))

        # Away from home, it should sometimes head back.
        ev("homeX = minX(); homeY = maxY(); x = maxX(); y = minY()")
        away = json.loads(ev("JSON.stringify(Array.from({length: 400}, () => pickDestination()))"))
        went_home = sum(1 for p in away if p["kind"] == "home") / len(away)
        check(0.1 < went_home < 0.35, "when away from home it sometimes goes back (%.0f%%)" % (went_home * 100))
        edge_share = sum(1 for p in picks if p["kind"] == "edge") / len(picks)
        check(edge_share < 0.25, "edge trips are a fair share, not a default (%.0f%%)" % (edge_share * 100))
        # ---- 2. diagonal move over time ----
        ev("stopWander(); moveAnim.stop()")
        ev("window.x = minX() + 40; window.y = maxY() - 40")
        sx, sy = ev("window.x"), ev("window.y")
        tx, ty = hi - 40, top + 40
        ev("startMove(%f, %f, 400, Easing.InOutSine, 'settle', 300)" % (tx, ty))
        samples = []
        for _ in range(8):
            QTest.qWait(120)
            samples.append((ev("window.x"), ev("window.y")))
        for _ in range(100):  # wait for the move to finish (up to 10 s)
            if not ev("moveAnim.running"):
                break
            QTest.qWait(100)
        fx, fy = ev("window.x"), ev("window.y")
        xs = [s[0] for s in samples]
        ys = [s[1] for s in samples]
        check(max(xs) - min(xs) > 50 and max(ys) - min(ys) > 50, "x and y both change during a diagonal move")
        check(abs(fx - tx) < 2 and abs(fy - ty) < 2, "diagonal move ends on target (%.0f,%.0f vs %.0f,%.0f)" % (fx, fy, tx, ty))

        # ---- 3. simulated drag ----
        ev("window.x = %f; window.y = %f" % ((lo + hi) / 2, (top + bottom) / 2))
        QTest.qWait(300)
        win_x, win_y = ev("window.x"), ev("window.y")
        grab_local = QPoint(90, 150)  # on the sheep's body
        cursor = [win_x + grab_local.x(), win_y + grab_local.y()]  # fixed screen point
        dx_total, dy_total = 240, -130
        steps = 24
        QTest.mousePress(pet_win, Qt.LeftButton, Qt.NoModifier, grab_local)
        QTest.qWait(30)
        for i in range(1, steps + 1):
            cursor_x = win_x + grab_local.x() + dx_total * i / steps
            cursor_y = win_y + grab_local.y() + dy_total * i / steps
            # Real mice report the screen position; the local position is
            # whatever that is relative to the window's CURRENT position.
            local = QPoint(int(round(cursor_x - ev("window.x"))), int(round(cursor_y - ev("window.y"))))
            QTest.mouseMove(pet_win, local)
            QTest.qWait(16)
        held_x, held_y = ev("window.x"), ev("window.y")
        err_x = abs((held_x - win_x) - dx_total)
        err_y = abs((held_y - win_y) - dy_total)
        check(ev("window.isDragging") is True, "a drag starts from a press and move")
        check(err_x <= 6 and err_y <= 6, "window tracks the cursor 1:1 while dragging (error %.0f, %.0f px)" % (err_x, err_y))
        QTest.mouseRelease(pet_win, Qt.LeftButton, Qt.NoModifier, QPoint(int(cursor_x - held_x), int(cursor_y - held_y)))
        QTest.qWait(900)
        check(ev("window.isDragging") is False, "drag ends on release")
        end_x, end_y = ev("window.x"), ev("window.y")
        check(lo - 12 <= end_x <= hi + 12 + 10 and top - 12 <= end_y <= bottom + 12,
              "sheep settles inside the screen after release (%.0f,%.0f)" % (end_x, end_y))
        check(abs(ev("homeX") - end_x) < 3 and abs(ev("homeY") - end_y) < 3, "the drop spot becomes its new home")

        app.quit()

    QTimer.singleShot(800, run)
    app.exec()
    print()
    print("RESULT:", "ALL PASSED" if not failures else "%d FAILED" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
