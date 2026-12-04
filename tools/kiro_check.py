#!/usr/bin/env python3
"""Check the "Ask Kiro" part of the Intelligence page.
Loads the real Sheep.qml in PySide6 with tools/fake_backend.FakeBackend, opens
Shepard on Intelligence and walks through every Kiro state the backend can be
in: idle, starting, working, not installed, blocked, failed and done. For each
it checks what the user can see and what a click asks the backend to do. Kiro's
words must be shown as plain text, never as markup.
    python tools/kiro_check.py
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
from fake_backend import FakeBackend  # noqa: E402
from music_bridge import call_qml, isolate_from_user  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")
failures: list[str] = []

INSTALL = "irm 'https://cli.kiro.dev/install.ps1' | iex"
STEPS = "Kiro isn't installed on this computer yet. To add it (Windows 11):\n1. Open PowerShell.\n2. Paste: " + INSTALL


def check(ok: bool, message: str) -> None:
    message = message.encode("ascii", "backslashreplace").decode("ascii")
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


# Finds a named item inside Shepard and reports what the user would see of it.
def find(name: str) -> str:
    return ("(function(){ var found = null; function walk(it){ if (!it || found) return;"
            " if (it.objectName === '%s') { found = it; return }"
            " for (var i = 0; i < it.children.length; i++) walk(it.children[i]) }"
            " walk(shepard.contentItem); return found })()") % name


def state_of(ev, name: str) -> dict:
    expr = find(name)
    raw = ev("(function(){ var it = %s; if (!it) return JSON.stringify({ found: false });"
             " var shown = true; for (var a = it; a; a = a.parent) { if (!a.visible) { shown = false; break } }"
             " return JSON.stringify({ found: true, shown: shown && it.height > 0, text: it.text === undefined ? '' : it.text,"
             " format: it.textFormat === undefined ? -1 : it.textFormat, w: it.width, h: it.height }) })()" % expr)
    return json.loads(raw)


def run() -> None:
    app = QGuiApplication.instance()
    backend = FakeBackend("approve")
    engine = QQmlApplicationEngine()
    engine.rootContext().setContextProperty("Backend", backend)
    engine.load(QUrl.fromLocalFile(QML))
    pet = engine.rootObjects()[0]
    ev = lambda e: call_qml(pet, e)  # noqa: E731
    QTest.qWait(700)
    isolate_from_user(pet)
    ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop()")
    ev("shepard.show(); shepard.currentIndex = 1")
    QTest.qWait(300)

    def settle(state: dict) -> None:
        backend.set_kiro(state)
        QTest.qWait(120)

    # ---- idle ----
    btn = state_of(ev, "askKiroButton")
    check(btn["found"] and btn["shown"], "the Ask Kiro button is on the Intelligence page")
    check(btn["text"] == "Ask Kiro", "idle: the button says Ask Kiro (%r)" % btn["text"])
    check(not state_of(ev, "kiroStatus")["shown"], "idle: no status line")
    check(not state_of(ev, "kiroInstall")["shown"], "idle: no install steps")
    check(not state_of(ev, "kiroExplanation")["shown"], "idle: no explanation")
    backend.calls.clear()
    ev("(function(){ var it = %s; it.clicked() })()" % find("askKiroButton"))
    check(("askKiro",) in backend.calls, "clicking the button asks the backend to start Kiro")

    # ---- starting: the user is told Kiro is opening ----
    settle({"state": "starting", "message": "Kiro is opening now..."})
    st = state_of(ev, "kiroStatus")
    check(st["shown"] and "opening now" in st["text"], "starting: the user sees 'Kiro is opening now' (%r)" % st["text"])
    check(state_of(ev, "askKiroButton")["text"] == "Stop", "starting: the button turns into Stop")
    backend.calls.clear()
    ev("(function(){ var it = %s; it.clicked() })()" % find("askKiroButton"))
    check(("cancelKiro",) in backend.calls and ("askKiro",) not in backend.calls, "clicking Stop cancels instead of asking again")

    # ---- working ----
    settle({"state": "working", "message": "Kiro is open now. It's reading my notes and thinking..."})
    st = state_of(ev, "kiroStatus")
    check(st["shown"] and "thinking" in st["text"], "working: the status line follows (%r)" % st["text"])
    check(state_of(ev, "askKiroButton")["text"] == "Stop", "working: the button stays Stop")

    # ---- not installed: the steps and the way to the download page ----
    settle({"state": "notInstalled", "message": STEPS, "installCommand": INSTALL,
            "installPage": "https://kiro.dev/downloads/"})
    inst = state_of(ev, "kiroInstall")
    check(inst["shown"], "not installed: the install steps are shown")
    check(not state_of(ev, "kiroStatus")["shown"], "not installed: the steps are not shown twice")
    shown_text = ev("(function(){ var it = %s; var out = []; function walk(x){ if (!x) return;"
                    " if (x.text !== undefined && x.visible) out.push(String(x.text));"
                    " for (var i = 0; i < x.children.length; i++) walk(x.children[i]) } walk(it);"
                    " return JSON.stringify(out) })()" % find("kiroInstall"))
    texts = json.loads(shown_text)
    check(any("isn't installed" in t and INSTALL in t for t in texts), "not installed: the text names the install line")
    check(any("Open Kiro" in t for t in texts), "not installed: a button opens Kiro's download page")
    check(state_of(ev, "askKiroButton")["text"] == "Ask Kiro", "not installed: the user can try again after installing")
    QGuiApplication.clipboard().setText("before")
    ev("(function(){ var it = %s; it.clicked() })()" % find("copyInstallButton"))
    QTest.qWait(100)
    check(QGuiApplication.clipboard().text() == INSTALL, "not installed: 'Copy the install line' copies the line (%r)" % QGuiApplication.clipboard().text())

    # ---- blocked by the privacy setting ----
    settle({"state": "blocked", "message": "\"Keep everything on this machine\" is on, so I won't send my notes to Kiro."})
    st = state_of(ev, "kiroStatus")
    check(st["shown"] and "Keep everything on this machine" in st["text"], "blocked: the reason is shown")
    check(not state_of(ev, "kiroInstall")["shown"], "blocked: no install steps")

    # ---- failed ----
    settle({"state": "failed", "message": "Kiro needs you to sign in first. Open PowerShell, type kiro-cli login."})
    st = state_of(ev, "kiroStatus")
    check(st["shown"] and "sign in" in st["text"], "failed: the reason is shown")

    # ---- done, with an explanation that tries to be markup ----
    hostile = "I'd file PDFs in Documents. <b>bold</b> <a href='http://example.com'>click</a> <img src='x'>"
    settle({"state": "done", "message": "Kiro suggested 1 rule(s) and they passed practice.", "explanation": hostile, "ruleCount": 1})
    ex = state_of(ev, "kiroExplanation")
    check(ex["shown"], "done: Kiro's explanation is shown")
    check(ex["format"] == 0, "done: the explanation is plain text, not markup (textFormat %s)" % ex["format"])
    check("<b>bold</b>" in ex["text"] and "PDFs in Documents" in ex["text"], "done: the words arrive unchanged")
    st = state_of(ev, "kiroStatus")
    check(st["shown"] and st["format"] == 0, "done: the status line is plain text too")

    # ---- done with nothing to suggest ----
    settle({"state": "done", "message": "Kiro doesn't have any rules to suggest yet.", "explanation": "", "ruleCount": 0})
    check(state_of(ev, "kiroStatus")["shown"] and not state_of(ev, "kiroExplanation")["shown"],
          "done with no rules: only the short message shows")

    # ---- the file chooser is still there for people who have their own file ----
    names = ev("(function(){ var out = []; function walk(x){ if (!x) return; if (x.text !== undefined && x.visible && x.primary !== undefined)"
               " out.push(String(x.text)); for (var i = 0; i < x.children.length; i++) walk(x.children[i]) }"
               " walk(shepard.contentItem); return JSON.stringify(out) })()")
    check(any("Choose a file" in n for n in json.loads(names)), "the file chooser is still available")

    for w in engine.rootObjects():
        w.close()
    app.quit()


def main() -> int:
    # Never open a visible window for a check.
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    os.environ.setdefault("QT_QUICK_BACKEND", "software")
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
