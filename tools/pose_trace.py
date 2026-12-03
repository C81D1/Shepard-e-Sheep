#!/usr/bin/env python3
"""Print the sheep's pose values over time after a single dance beat.

This reads the real animated values (hop, head tilt, body lean, ...) rather than
judging screenshots, so it shows exactly what each dance does.

    python tools/pose_trace.py [style ...]       (default: all four)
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
from music_bridge import call_qml, isolate_from_user  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")
BPM = {"headbang": 140, "bounce": 128, "footwork": 100, "sway": 70}
FIELDS = ["hop", "headTilt", "bodyLean", "happy", "earLift", "squash", "mouthOpen"]

# The pose object is a child of the sheep, found by what it holds.
POSE = ("(function(){var d=sheep.data;for(var i=0;i<d.length;i++){if(d[i]&&d[i].headTilt!==undefined&&"
        "d[i].walkPhase!==undefined){return JSON.stringify({" + ",".join(
            "%s:+d[i].%s.toFixed(2)" % (f, f) for f in FIELDS) + "});}}return '{}';})()")


def read_pose(ev) -> dict:
    """Current animated pose values of the sheep, as a dict."""
    return json.loads(ev(POSE))


def main() -> int:
    styles = [s for s in sys.argv[1:] if not s.startswith("-")] or list(BPM)
    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])
    engine = QQmlApplicationEngine()
    engine.load(QUrl.fromLocalFile(QML))
    if not engine.rootObjects():
        print("Failed to load Sheep.qml")
        return 1
    pet = engine.rootObjects()[0]
    ev = lambda expr: call_qml(pet, expr)

    def run() -> None:
        QTest.qWait(700)
        isolate_from_user(pet)
        ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop(); hideBubble()")
        ev("setMusicEnabled(true)")
        for style in styles:
            ev("endMusic(false)")
            QTest.qWait(600)
            ev("beginDance('%s', %d)" % (style, BPM[style]))
            ev("sheep.setBeatPeriod(%d)" % BPM[style])
            QTest.qWait(1000)
            # settle: keep the fallback metronome quiet and let everything rest
            ev("sheep.fakeBeats = 99")
            QTest.qWait(1200)
            rest = json.loads(ev(POSE))
            print("\n== %s (%d BPM, beat = %d ms) ==" % (style, BPM[style], 60000 // BPM[style]))
            print("rest   ", rest)
            ev("sheep.danceBeat(1.0, false)")
            peaks = {f: 0.0 for f in FIELDS}
            for step in range(1, 13):
                QTest.qWait(30)
                pose = json.loads(ev(POSE))
                for f in FIELDS:
                    peaks[f] = max(peaks[f], abs(pose.get(f, 0) - rest.get(f, 0)))
                if step % 2 == 1:
                    print("+%3dms " % (step * 30), pose)
            print("largest swing from rest:", {k: round(v, 2) for k, v in peaks.items()})
        app.quit()

    QTimer.singleShot(800, run)
    app.exec()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
