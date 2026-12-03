#!/usr/bin/env python3
"""End-to-end check with real sound.

Starts the pet with dancing on, runs the real audio helper on live system audio
(WASAPI loopback), plays a test track out loud through the default speakers,
and checks that the sheep starts dancing in time and stops when the track ends.

    python tools/live_music_check.py [track.wav]   (default: build/music/rock.wav)

This plays sound through your speakers for about 12 seconds. Other sounds
playing at the same time will affect the result.
"""
from __future__ import annotations

import json
import os
import sys
import time
import winsound

from PySide6.QtCore import QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from music_bridge import MusicBridge, call_qml, isolate_from_user  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")

failures: list[str] = []


def check(ok: bool, message: str) -> None:
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


def main() -> int:
    track = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(REPO_ROOT, "build", "music", "rock.wav")
    if not os.path.exists(track):
        print("missing", track, "- run tools/make_test_music.py")
        return 1

    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])
    engine = QQmlApplicationEngine()
    engine.load(QUrl.fromLocalFile(QML))
    if not engine.rootObjects():
        print("Failed to load Sheep.qml")
        return 1
    pet = engine.rootObjects()[0]
    ev = lambda expr: call_qml(pet, expr)

    beats: list[float] = []
    feats: list[dict] = []

    def on_line(text: str) -> None:
        try:
            m = json.loads(text)
        except ValueError:
            return
        if m.get("t") == "beat":
            beats.append(time.monotonic())
        elif m.get("t") == "feat":
            feats.append(m)
        elif m.get("t") == "error":
            print("helper:", m.get("msg"))

    bridge = MusicBridge(pet, on_line=on_line)

    def run() -> None:
        QTest.qWait(700)
        isolate_from_user(pet)
        ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop()")
        ev("setMusicEnabled(true)")
        check(bridge.start(), "audio helper started")
        QTest.qWait(1500)
        check(ev("sheep.state") != "dancing", "not dancing before the music starts")

        print("playing", os.path.basename(track), "through the speakers...")
        winsound.PlaySound(track, winsound.SND_FILENAME | winsound.SND_ASYNC)
        started = time.monotonic()

        first_dance = None
        styles = set()
        for _ in range(100):   # up to 10 s
            QTest.qWait(100)
            if ev("sheep.state") == "dancing":
                styles.add(ev("musicStyle"))
                if first_dance is None:
                    first_dance = time.monotonic() - started
        winsound.PlaySound(None, 0)
        stopped = time.monotonic()

        live = [f for f in feats if f.get("active")]
        if live:
            last = live[-1]
            print("helper heard: bpm %.1f  energy %.2f  bass %.2f  bright %.2f  pulse %.2f"
                  % (last["bpm"], last["energy"], last["bass"], last["bright"], last.get("pulse", 0)))
        check(bool(live), "the helper heard the system audio")
        check(first_dance is not None, "the sheep started dancing to the real sound")
        if first_dance is not None:
            check(first_dance < 6.0, "it started within 6 s of the music (%.1f s)" % first_dance)
        print("styles seen:", sorted(styles))

        during = [b for b in beats if started <= b <= stopped]
        if len(during) >= 4:
            gaps = sorted(during[i + 1] - during[i] for i in range(len(during) - 1))
            median = gaps[len(gaps) // 2]
            print("beats heard: %d, median gap %.3f s (%.0f BPM)" % (len(during), median, 60.0 / median))
        check(len(during) >= 8, "beats came through while it played (%d)" % len(during))

        for _ in range(60):    # up to 6 s for it to wind down
            QTest.qWait(100)
            if ev("sheep.state") != "dancing":
                break
        check(ev("sheep.state") != "dancing", "it stopped dancing after the music ended")

        bridge.stop()
        check(not bridge.is_running(), "the helper exits when asked")
        app.quit()

    QTimer.singleShot(800, run)
    app.exec()
    print()
    print("RESULT:", "ALL PASSED" if not failures else "%d FAILED" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
