"""Runs the eSheepAudio helper and forwards its output to the pet window.

This does in Python what src/MusicBridge.cpp does in the real app: start the
helper, read one JSON line at a time from its stdout, and hand each line to the
QML function musicMessage(). It is used by run_preview.py (--music) and by the
end-to-end checks.
"""
from __future__ import annotations

import json
import os
from typing import Callable, Optional

from PySide6.QtCore import QObject, QProcess, Signal
from PySide6.QtQml import QQmlEngine, QQmlExpression

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_EXE = os.path.join(REPO_ROOT, "build", "audio", "eSheepAudio.exe")


def call_qml(root: QObject, expression: str):
    """Evaluate a JavaScript expression in the pet window's QML context."""
    context = QQmlEngine.contextForObject(root)
    result = QQmlExpression(context, root, expression).evaluate()
    return result[0] if isinstance(result, tuple) else result


def isolate_from_user(root: QObject) -> None:
    """Make the pet ignore the real mouse during automated checks.

    The test window opens where the real pet would, on the user's screen, so a
    stray click or drag would otherwise interrupt the check. Synthetic events
    sent with QTest still reach it.
    """
    call_qml(root, "window.flags = window.flags | Qt.WindowTransparentForInput")
    # The flag alone does not always take effect on a window that is already
    # shown, so also switch off input on the sheep itself.
    call_qml(root, "sheepHit.enabled = false")


class MusicBridge(QObject):
    line = Signal(str)

    def __init__(self, root: QObject, exe: str = DEFAULT_EXE, args: Optional[list[str]] = None,
                 on_line: Optional[Callable[[str], None]] = None) -> None:
        super().__init__(root)
        self._root = root
        self._exe = exe
        self._args = list(args or [])
        self._on_line = on_line
        self._buffer = b""
        self.lines_seen = 0
        self._proc = QProcess(self)
        self._proc.readyReadStandardOutput.connect(self._read)
        self._proc.readyReadStandardError.connect(self._read_err)

    def start(self) -> bool:
        if not os.path.exists(self._exe):
            print("eSheepAudio.exe not found at", self._exe, "- run tools/build_audio.ps1")
            return False
        self._proc.start(self._exe, ["--exit-on-stdin-close"] + self._args)
        return self._proc.waitForStarted(3000)

    def stop(self) -> None:
        if self._proc.state() == QProcess.NotRunning:
            return
        self._proc.closeWriteChannel()
        if not self._proc.waitForFinished(1500):
            self._proc.kill()
            self._proc.waitForFinished(1000)

    def is_running(self) -> bool:
        return self._proc.state() != QProcess.NotRunning

    def _read_err(self) -> None:
        text = bytes(self._proc.readAllStandardError()).decode("utf-8", "replace").strip()
        if text:
            print("eSheepAudio:", text)

    def _read(self) -> None:
        self._buffer += bytes(self._proc.readAllStandardOutput())
        while b"\n" in self._buffer:
            raw, self._buffer = self._buffer.split(b"\n", 1)
            text = raw.decode("utf-8", "replace").strip()
            if not text:
                continue
            self.lines_seen += 1
            self.line.emit(text)
            if self._on_line:
                self._on_line(text)
            call_qml(self._root, "musicMessage(" + json.dumps(text) + ")")
