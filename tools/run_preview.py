#!/usr/bin/env python3
"""Run the eSheep desktop pet live, without compiling the C++ app.

The pet is pure QML, so the PySide6 QML runtime (the same one used for
qmllint) can render it directly. Handy for iterating on the look and feel.

Usage:
    python tools/run_preview.py [path/to/Some.qml] [--selftest]

    --selftest   load, print any QML warnings, and exit after 3 seconds
                 (useful for a quick "does it still parse/run" check)
    --music      turn on dancing and listen to what the computer is playing
                 (needs build/audio/eSheepAudio.exe: tools/build_audio.ps1)

Requires:
    pip install PySide6-Essentials

Controls once running:
    hover        the sheep looks at your cursor (and wakes if napping)
    left click   pet / confused / celebrate / alert reaction
    right click  the petal menu (Open Shepard, Let me help, Activity,
                 Settings, Take a nap, Exit)
    drag         move it; after ~80s idle it falls asleep
"""
from __future__ import annotations

import os
import sys

from PySide6.QtCore import QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")


def main() -> int:
    qml = DEFAULT_QML
    for arg in sys.argv[1:]:
        if not arg.startswith("-"):
            qml = os.path.abspath(arg)

    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])
    engine = QQmlApplicationEngine()

    def on_warnings(warnings):
        for warning in warnings:
            sys.stderr.write("QML: " + warning.toString() + "\n")

    engine.warnings.connect(on_warnings)
    engine.load(QUrl.fromLocalFile(qml))

    if not engine.rootObjects():
        sys.stderr.write("Failed to load " + qml + "\n")
        return 1

    print("Loaded " + qml)

    bridge = None
    if "--music" in sys.argv:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        from music_bridge import MusicBridge, call_qml

        root = engine.rootObjects()[0]
        bridge = MusicBridge(root)
        if bridge.start():
            call_qml(root, "setMusicEnabled(true)")
            print("Listening to the computer's audio. Play some music.")
        app.aboutToQuit.connect(bridge.stop)

    if "--selftest" in sys.argv:
        QTimer.singleShot(3000, app.quit)

    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
