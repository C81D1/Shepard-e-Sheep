#!/usr/bin/env python3
"""Check that the sheep stays upright when it turns around.

Renders the real pet facing right and facing left and compares pixels:
facing left must be the left-right mirror of facing right (not a half turn),
and the sheep's ink must sit at the same height both ways.

    python tools/facing_check.py
"""
from __future__ import annotations

import os
import sys

from PySide6.QtCore import Qt, QTimer, QUrl
from PySide6.QtGui import QGuiApplication, QImage
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from music_bridge import call_qml, isolate_from_user  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")
failures: list[str] = []


def check(ok: bool, message: str) -> None:
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


def ink_rows(img: QImage, x0: int, x1: int) -> tuple[int, int, float]:
    """Top row, bottom row and mean row of opaque pixels between x0 and x1."""
    top, bottom, total, count = None, None, 0, 0
    for y in range(img.height()):
        for x in range(x0, x1, 2):
            if img.pixelColor(x, y).alpha() > 200:
                top = y if top is None else top
                bottom = y
                total += y
                count += 1
    return top or 0, bottom or 0, (total / count if count else 0.0)


def run() -> None:
    app = QGuiApplication.instance()
    engine = QQmlApplicationEngine()
    engine.load(QUrl.fromLocalFile(QML))
    pet = engine.rootObjects()[0]
    ev = lambda e: call_qml(pet, e)  # noqa: E731
    QTest.qWait(700)
    isolate_from_user(pet)
    ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop(); hideBubble()")
    ev("sheep.paused = true")
    win = next(w for w in QGuiApplication.topLevelWindows() if w.title() == "eSheep Shepard" and w.width() < 400)
    shots = {}
    for facing in (True, False):
        ev("sheep.facingRight = %s" % ("true" if facing else "false"))
        QTest.qWait(400)
        shots[facing] = win.grabWindow()
    right, left = shots[True], shots[False]
    check(right.width() > 0 and not right.isNull(), "the pet window renders")
    x0, x1 = 0, right.width()
    r_top, r_bottom, r_mean = ink_rows(right, x0, x1)
    l_top, l_bottom, l_mean = ink_rows(left, x0, x1)
    check(abs(r_mean - l_mean) < 3, "the sheep's ink sits at the same height both ways (%.1f vs %.1f)" % (r_mean, l_mean))
    check(abs(r_top - l_top) <= 3 and abs(r_bottom - l_bottom) <= 3,
          "top and bottom match both ways (%d-%d vs %d-%d)" % (r_top, r_bottom, l_top, l_bottom))
    # Facing left is the left-right mirror of facing right: compare opaque pixels.
    mirrored = left.flipped(Qt.Horizontal)

    def match(a: QImage, b: QImage) -> float:
        same = total = 0
        for y in range(0, a.height(), 2):
            for x in range(0, a.width(), 2):
                pa, pb = a.pixelColor(x, y).alpha() > 200, b.pixelColor(x, y).alpha() > 200
                if pa or pb:
                    total += 1
                    same += 1 if pa == pb else 0
        return same / total if total else 0.0

    # The window is not symmetric around the sheep, so line the two up first.
    def centred(img: QImage) -> QImage:
        xs = [x for x in range(img.width()) for y in range(0, img.height(), 4) if img.pixelColor(x, y).alpha() > 200]
        if not xs:
            return img
        cx = (min(xs) + max(xs)) // 2
        return img.copy(cx - img.width() // 2, 0, img.width(), img.height())

    m_mirror = match(centred(right), centred(mirrored))
    check(m_mirror > 0.9, "facing left is a left-right mirror (%.0f%% match)" % (m_mirror * 100))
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
