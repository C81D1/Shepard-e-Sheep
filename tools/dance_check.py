#!/usr/bin/env python3
"""Check the sheep's dancing against the real Sheep.qml.

Feeds the pet the same JSON lines the audio helper produces and checks what the
sheep does with them: when it starts, which dance it picks, how it reacts to
beats, how it avoids flip-flopping, and when it stops.

    python tools/dance_check.py

Movement is judged from the animated pose values, not screenshots.
"""
from __future__ import annotations

import json
import os
import sys

from PySide6.QtCore import QTimer, QUrl
from PySide6.QtGui import QGuiApplication, QImage
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from music_bridge import call_qml, isolate_from_user  # noqa: E402
from pose_trace import read_pose  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")

# What the audio helper reported for the four synthetic test tracks.
TRACKS = {
    "rock": dict(bpm=140.0, energy=0.76, bass=0.50, bright=1.00),
    "calm": dict(bpm=132.0, energy=0.50, bass=0.10, bright=0.02),
    "latin": dict(bpm=100.0, energy=0.55, bass=0.38, bright=0.30),
    "dance": dict(bpm=128.0, energy=0.73, bass=0.86, bright=1.00),
}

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
    pet_win = next(w for w in QGuiApplication.topLevelWindows()
                   if w.title() == "eSheep Shepard" and w.width() < 400)

    def ev(expr: str):
        return call_qml(pet, expr)

    def send(msg: dict) -> None:
        ev("musicMessage(" + json.dumps(json.dumps(msg)) + ")")

    def feat(track: dict, active: int = 1) -> None:
        send({"t": "feat", "ts": 0, "active": active, "onset": 3.0, **track})

    def play(track: dict, seconds: float, with_beats: bool = True) -> None:
        """Send features every 250 ms and beats on the tempo, for `seconds`."""
        period_ms = 60000.0 / track["bpm"] if track["bpm"] > 0 else 500.0
        elapsed = 0
        next_beat = 0.0
        while elapsed < seconds * 1000:
            if elapsed % 250 == 0:
                feat(track)
            if with_beats and elapsed >= next_beat:
                send({"t": "beat", "ts": 0, "s": 0.8})
                next_beat += period_ms
            QTest.qWait(50)
            elapsed += 50

    def snapshot() -> QImage:
        return pet_win.grabWindow()

    def swing(period_ms: float) -> dict:
        """Largest move away from the starting pose over two beats."""
        rest = read_pose(ev)
        peak = {k: 0.0 for k in rest}
        for _ in range(2):
            send({"t": "beat", "ts": 0, "s": 1.0})
            for _ in range(max(4, int(period_ms / 30))):
                QTest.qWait(30)
                now = read_pose(ev)
                for k in peak:
                    peak[k] = max(peak[k], abs(now[k] - rest[k]))
        return peak
    def run() -> None:
        QTest.qWait(700)
        isolate_from_user(pet)
        ev("stopWander()")
        ev("wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop()")

        # ---- off by default, and ignored while off ----
        check(ev("musicEnabled") is False, "music is off by default")
        play(TRACKS["rock"], 2.2)
        check(ev("sheep.state") != "dancing", "music is ignored while the feature is off")

        # ---- turning it on ----
        ev("setMusicEnabled(true)")
        check(ev("musicEnabled") is True, "turning it on sets musicEnabled")
        QTest.qWait(300)

        # ---- takes a moment to start, not a single blip ----
        play(TRACKS["rock"], 0.9)
        check(ev("sheep.state") != "dancing", "does not start dancing for under a second of music")
        play(TRACKS["rock"], 1.4)
        check(ev("sheep.state") == "dancing", "starts dancing once the music has been going a moment")
        check(ev("musicStyle") == "headbang", "loud, bright, guitar-like sound gets headbanging (got %s)" % ev("musicStyle"))


        # ---- each style, with a contact sheet ----
        expected = {"rock": "headbang", "calm": "sway", "latin": "footwork", "dance": "bounce"}
        for name in ("calm", "latin", "dance", "rock"):
            ev("musicStyle = ''; endMusic(false)")
            QTest.qWait(400)
            ev("musicSince = 0")
            # sEnergy etc are smoothed from the first tick, so start fresh
            play(TRACKS[name], 2.2)
            got = ev("musicStyle")
            check(got == expected[name], "%s music gets '%s' (got '%s')" % (name, expected[name], got))
            check(ev("sheep.state") == "dancing", "%s: still dancing" % name)
            field, need = {"headbang": ("headTilt", 10.0), "bounce": ("hop", 0.4),
                           "footwork": ("hop", 0.3), "sway": ("bodyLean", 4.0)}[expected[name]]
            moved = swing(60000.0 / TRACKS[name]["bpm"])
            check(moved[field] >= need, "%s: a beat moves %s by %.2f (needs %.2f)" % (expected[name], field, moved[field], need))

        # ---- no flip-flopping on a brief change ----
        ev("endMusic(false)")
        QTest.qWait(300)
        play(TRACKS["rock"], 2.4)
        check(ev("musicStyle") == "headbang", "back to headbanging")
        play(TRACKS["calm"], 1.0)
        check(ev("musicStyle") == "headbang", "a one-second change does not switch the dance")
        # Smoothing takes about 1.8 s to settle on the new style, then the
        # switch waits musicSwitchDelay (2.5 s): about 4.3 s in all. 3.2 s here
        # (4.2 s in all) passed only when the loop ran slower than real time.
        play(TRACKS["calm"], 4.0)
        check(ev("musicStyle") == "sway", "a lasting change does switch it (got %s)" % ev("musicStyle"))

        # ---- stops when the music stops ----
        QTest.qWait(3600)
        check(ev("sheep.state") != "dancing", "stops dancing a few seconds after the music stops")

        # ---- quiet / inactive features do not start it ----
        for _ in range(12):
            feat(TRACKS["rock"], active=0)
            QTest.qWait(250)
        check(ev("sheep.state") != "dancing", "an inactive signal does not start a dance")

        # ---- a nap means not now ----
        ev("takeNap()")
        QTest.qWait(300)
        play(TRACKS["rock"], 2.4)
        check(ev("sheep.state") != "dancing", "after telling it to nap, music does not wake it to dance")
        ev("musicQuietUntil = 0")
        ev("sheep.wake()")
        QTest.qWait(400)

        # ---- the menu keeps it from dancing ----
        ev("openMenu()")
        QTest.qWait(300)
        play(TRACKS["rock"], 2.4)
        check(ev("sheep.state") != "dancing", "does not start dancing while the menu is open")
        ev("closeMenu()")
        QTest.qWait(300)

        # ---- turning it off stops it at once ----
        play(TRACKS["rock"], 2.4)
        check(ev("sheep.state") == "dancing", "dancing again after the menu closes")
        ev("setMusicEnabled(false)")
        QTest.qWait(300)
        check(ev("sheep.state") != "dancing", "turning the feature off stops the dance")

        # ---- garbage input is harmless ----
        ev("setMusicEnabled(true)")
        ev("musicMessage('not json at all')")
        ev("musicMessage('{\"t\":\"nonsense\"}')")
        ev("musicMessage('')")
        check(ev("ready") is True, "garbage lines are ignored without breaking anything")

        app.quit()

    QTimer.singleShot(800, run)
    app.exec()
    print()
    print("RESULT:", "ALL PASSED" if not failures else "%d FAILED" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
