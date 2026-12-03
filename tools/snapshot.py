#!/usr/bin/env python3
"""Render the eSheep windows to PNG files for visual checks.

Loads src/ui/Sheep.qml, opens the Shepard window, and uses
QQuickWindow.grabWindow() to save the pet and every Shepard page. This works
for transparent windows, unlike a screen capture.

Usage:
    python tools/snapshot.py [output_dir]      (default: tools/snapshots)
"""
from __future__ import annotations

import os
import sys

from PySide6.QtCore import QMetaObject, Qt, QTimer, QUrl, Q_ARG
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")
PAGES = ["home", "intelligence", "files", "system", "security", "activity", "settings"]


def main() -> int:
    out_dir = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(REPO_ROOT, "tools", "snapshots")
    os.makedirs(out_dir, exist_ok=True)

    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])
    engine = QQmlApplicationEngine()
    warnings: list[str] = []
    engine.warnings.connect(lambda ws: warnings.extend(w.toString() for w in ws))
    engine.load(QUrl.fromLocalFile(QML))
    if not engine.rootObjects():
        sys.stderr.write("Failed to load " + QML + "\n")
        return 1

    pet = engine.rootObjects()[0]
    state = {"step": -1, "shepard": None}

    def save(window, name):
        image = window.grabWindow()
        path = os.path.join(out_dir, name + ".png")
        image.save(path)
        print("saved", path, image.width(), "x", image.height())

    def find_shepard():
        for w in QGuiApplication.topLevelWindows():
            if w.title() == "eSheep Shepard" and w is not pet and w.width() > 600:
                return w
        return None

    def tick():
        step = state["step"]
        if step == -1:
            save(pet, "pet")
            QMetaObject.invokeMethod(pet, "openShepardWindow")
        else:
            if state["shepard"] is None:
                state["shepard"] = find_shepard()
                if state["shepard"] is None:
                    sys.stderr.write("Shepard window not found\n")
                    app.quit()
                    return
            if step < len(PAGES):
                if step > 0 or True:
                    save(state["shepard"], "shepard-" + PAGES[step])
                if step + 1 < len(PAGES):
                    state["shepard"].setProperty("currentIndex", step + 1)
            else:
                app.quit()
                return
        state["step"] += 1
        QTimer.singleShot(700, tick)

    QTimer.singleShot(1500, tick)
    code = app.exec()
    for w in warnings:
        sys.stderr.write("QML: " + w + "\n")
    return code


if __name__ == "__main__":
    raise SystemExit(main())
