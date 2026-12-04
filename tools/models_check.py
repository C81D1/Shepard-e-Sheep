#!/usr/bin/env python3
"""Check that Shepard, the Notebook and the Ledger show backend data.

Loads the real Sheep.qml in PySide6 with tools/fake_backend.FakeBackend (the
same QML interface as src/Backend.h) and checks that:
  - with an empty backend, every card shows its empty state and no demo text;
  - backend data appears in the three windows;
  - buttons, toggles, sliders and the name go to the backend;
  - a setting changed in one window shows in the other.

    python tools/models_check.py
"""
from __future__ import annotations

import json
import os
import sys
from datetime import date, timedelta

from PySide6.QtCore import Qt, QTimer, QUrl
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


def check(ok: bool, message: str) -> None:
    print(("PASS  " if ok else "FAIL  ") + message)
    if not ok:
        failures.append(message)


def finder(window_id: str, test: str) -> str:
    return """(function(){
  var out = [];
  function walk(it) {
    if (!it) return;
    if (%s) out.push(it);
    var kids = it.children;
    for (var i = 0; i < kids.length; i++) walk(kids[i]);
  }
  walk(%s.contentItem);
  return out;
})()""" % (test, window_id)


def run() -> None:
    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication.instance()
    backend = FakeBackend("observe")
    engine = QQmlApplicationEngine()
    engine.rootContext().setContextProperty("Backend", backend)
    engine.load(QUrl.fromLocalFile(QML))
    pet = engine.rootObjects()[0]
    ev = lambda e: call_qml(pet, e)  # noqa: E731

    def evj(expr: str):
        """Evaluate and return a JS array or object as Python data."""
        return json.loads(ev("JSON.stringify(" + expr + ")"))
    QTest.qWait(700)
    isolate_from_user(pet)
    ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop()")
    ev("shepard.show(); notebook.show(); ledger.show()")
    QTest.qWait(300)

    def texts(window_id: str, visible_only: bool = True) -> list:
        cond = "it.text !== undefined && typeof it.text === 'string' && it.text.length > 0"
        if visible_only:
            cond += " && it.visible"
        return evj(finder(window_id, cond) + ".map(function(t){ return t.text })")

    def shepard_page(i: int) -> list:
        ev("shepard.currentIndex = %d" % i)
        QTest.qWait(120)
        return texts("shepard")

    def notebook_page(i: int) -> list:
        ev(finder("notebook", "it.currentIndex !== undefined && it.model !== undefined && it.rowHeight !== undefined")
           + "[0].currentIndex = %d" % i)
        QTest.qWait(120)
        return texts("notebook")

    # ---------------------------------------------------------------- empty
    print("-- empty backend --")
    home = shepard_page(0)
    for words in ("I haven't checked the computer yet.", "Nothing so far. I'll mention anything worth knowing.",
                  "No suggestions right now.", "Nothing yet. My doings will show up here.",
                  "Not watching any folders yet.", "0 patterns learned",
                  "Nothing learned yet. I'll pick things up as you go."):
        check(words in home, "Home shows %r" % words)
    system = shepard_page(3)
    for words in ("Not checked yet", "I haven't had a look at the computer yet.",
                  "I haven't looked at storage yet.", "Nothing to report."):
        check(words in system, "System shows %r" % words)
    check(not any("GB" in t for t in system), "System shows no made-up storage figures")
    check("All tidy! Nothing left for now." in shepard_page(2), "Files shows its empty state")
    check("All clear." in shepard_page(4), "Security shows its empty state")
    check("Nothing's happened yet today." in shepard_page(5), "Activity shows its empty state")
    fold = notebook_page(0)
    check("No folders yet. I won't look anywhere until you add one." in fold, "Notebook shows no folders")
    learned = notebook_page(3)
    check("Nothing learned yet. I'll write things down as I notice them." in learned, "Notebook shows nothing learned")
    check("Nothing yet. I'll write down everything I do." in texts("ledger"), "Ledger shows its empty state")
    all_text = " ".join(texts("shepard", False) + texts("notebook", False) + texts("ledger", False))
    for demo in ("invoice_copy.exe", "64% free", "Moved 12 screenshots", "C:/Users/you", "Tidy 14 files", "report (1).pdf"):
        check(demo not in all_text, "no demo text %r anywhere" % demo)

    # ----------------------------------------------------------------- data
    print("-- backend with data --")
    today = date.today().isoformat()
    old = (date.today() - timedelta(days=20)).isoformat()
    backend.set_data(
        learnedPatterns=[
            {"id": 11, "from": "pdf", "to": "Documents", "count": 8, "confidence": 0.8, "confirmed": True},
            {"id": 12, "from": "png", "to": "Pictures", "count": 3, "confidence": 0.4, "confirmed": False},
        ],
        learningConfidence=0.6, patternsThisWeek=2,
        recentActions=[{"id": 1, "time": "09:14", "text": "Moved report.pdf to Documents", "kind": "done"}],
        activityLog=[{"id": 1, "time": "09:14", "text": "Moved report.pdf to Documents", "kind": "tidy",
                      "undone": False, "canUndo": False}],
        ledgerHistory=[
            {"day": "Today", "date": today, "items": [
                {"id": 1, "time": "09:14", "text": "Moved report.pdf to Documents", "undone": False, "canUndo": False}]},
            {"day": "Earlier", "date": old, "items": [
                {"id": 2, "time": "10:00", "text": "Moved old.txt to Archive", "undone": True, "canUndo": False}]},
        ],
    )
    backend.setSetting("watched_folders", ["C:/Users/me/Downloads"])
    QTest.qWait(150)
    home = shepard_page(0)
    check("2 patterns learned" in home, "Home counts the backend's patterns")
    check("2 this week" in home, "Home shows patterns this week")
    check("Confidence 60% \u2014 still learning your habits." in home, "Home shows the backend's confidence")
    check("Moved report.pdf to Documents" in home, "Home lists the backend's recent action")
    check("Watching 1 folder." in home, "Home counts the watched folders")
    intel = shepard_page(1)
    check("pdf  \u2192  Documents" in intel and "png  \u2192  Pictures" in intel, "Intelligence lists both patterns")
    activity = shepard_page(5)
    check("Moved report.pdf to Documents" in activity, "Activity lists the backend's entry")
    undo_enabled = evj(finder("shepard", "it.text === 'Undo' && it.primary !== undefined") + ".map(function(b){ return b.enabled })")
    check(list(undo_enabled) == [False], "Undo is disabled while the backend cannot undo (%s)" % undo_enabled)
    learned = notebook_page(3)
    check("pdf  \u2192  Documents" in learned, "Notebook lists the backend's patterns")
    check("I'm fairly sure about this one." in learned and "I'm not sure yet about this one." in learned,
          "Notebook words the confidence")
    fold = notebook_page(0)
    check("C:/Users/me/Downloads" in fold, "Notebook lists the watched folder")
    ledger_text = texts("ledger")
    check("Moved report.pdf to Documents" in ledger_text, "Ledger 'Today' shows today's entry")
    check("Moved old.txt to Archive" not in ledger_text, "Ledger 'Today' hides older entries")
    ev("ledger.filterIndex = 2")
    QTest.qWait(80)
    check("Moved old.txt to Archive" in texts("ledger"), "Ledger 'Everything' shows older entries")
    ev("ledger.filterIndex = 1")
    QTest.qWait(80)
    check("Moved old.txt to Archive" not in texts("ledger"), "Ledger 'This week' hides a 20-day-old entry")
    ev("ledger.filterIndex = 3")
    QTest.qWait(80)
    lt = texts("ledger")
    check("Moved old.txt to Archive" in lt and "Moved report.pdf to Documents" not in lt, "Ledger 'Undone' shows only undone")
    ev("ledger.filterIndex = 0")

    # ---------------------------------------------------------------- files
    print("-- files --")
    files_page = shepard_page(2)
    check(any("not comparing files" in t and "Never read file contents" in t for t in files_page),
          "Files explains that duplicates are off while contents may not be read")
    check("Duplicate check is off." in files_page, "the duplicates card does not claim everything is clean")
    backend.set_data(scanning=True)
    QTest.qWait(80)
    check("Looking through your folders\u2026" in shepard_page(2), "Files shows that a scan is running")
    backend.setSetting("never_read_contents", False)
    backend.set_data(
        scanning=False, filesMessage="",
        toTidy=[{"id": 0, "from": "Downloads", "desc": "2 pdf files", "to": "Documents",
                 "destination": "C:/x/Documents", "paths": ["a", "b"]}],
        duplicates=[{"id": 0, "a": "photo.jpg", "b": "photo (1).jpg", "size": "1.2 MB",
                     "keep": "C:/x/photo.jpg", "extras": ["C:/x/photo (1).jpg"]}],
    )
    QTest.qWait(80)
    files_page = shepard_page(2)
    check("Downloads" in files_page and "2 pdf files" in files_page and "\u2192 Documents" in files_page,
          "Ready to tidy shows the backend's group")
    check("photo.jpg" in files_page and "photo (1).jpg" in files_page and "1.2 MB" in files_page,
          "Duplicates shows the backend's group")
    ev(finder("shepard", "it.text === 'Tidy' && it.primary !== undefined") + "[0].clicked()")
    check(("tidyGroup", 0) in backend.calls, "'Tidy' calls tidyGroup(0)")
    ev(finder("shepard", "it.text === 'Set aside' && it.primary !== undefined") + "[0].clicked()")
    check(("setAsideDuplicates", 0) in backend.calls, "'Set aside' calls setAsideDuplicates(0)")
    ev(finder("shepard", "it.text === 'Keep both' && it.primary !== undefined") + "[0].clicked()")
    check(("keepBoth", 0) in backend.calls, "'Keep both' calls keepBoth(0)")
    msg = "the file is in use or couldn't be moved; I left it where it was"
    backend.set_data(filesMessage=msg)
    QTest.qWait(80)
    check(msg in shepard_page(2), "Files shows the backend's message")
    backend.set_data(
        activityLog=[{"id": 7, "time": "09:30", "text": "Moved photo.jpg to Pictures", "kind": "tidy",
                      "undone": False, "canUndo": True}],
        ledgerHistory=[{"day": "Today", "date": today, "items": [
            {"id": 7, "time": "09:30", "text": "Moved photo.jpg to Pictures", "undone": False, "canUndo": True}]}])
    QTest.qWait(80)
    shepard_page(5)
    undo = finder("shepard", "it.text === 'Undo' && it.primary !== undefined")
    check(evj(undo + ".map(function(b){ return b.enabled })") == [True], "Undo is enabled for a completed move")
    ev(undo + "[0].clicked()")
    check(("undoAction", 7) in backend.calls, "Activity 'Undo' calls undoAction(7)")
    before_undo = len(backend.calls)
    ev(finder("ledger", "it.text === 'Undo' && it.primary !== undefined && it.visible && it.enabled") + "[0].clicked()")
    check(("undoAction", 7) in backend.calls[before_undo:], "Ledger 'Undo' calls undoAction(7)")

    # -------------------------------------------------------------- actions
    print("-- actions --")
    shepard_page(1)
    ev(finder("shepard", "it.text === \"That's right\" && it.primary !== undefined") + "[0].clicked()")
    check(("confirmPattern", 12) in backend.calls, "'That's right' calls confirmPattern with the pattern id")
    ev(finder("shepard", "it.text === 'Forget' && it.primary !== undefined") + "[1].clicked()")
    check(("forgetPattern", 12) in backend.calls, "'Forget' calls forgetPattern with the pattern id")
    QTest.qWait(100)
    check("1 pattern learned" in shepard_page(0), "the list updates after forgetting")
    notebook_page(0)
    ev(finder("notebook", "it.text === 'Remove' && it.primary !== undefined") + "[0].clicked()")
    check(("removeWatchedFolder", "C:/Users/me/Downloads") in backend.calls, "Notebook 'Remove' calls removeWatchedFolder")
    notebook_page(3)
    ev(finder("notebook", "it.text === 'Forget everything' && it.primary !== undefined") + "[0].clicked()")
    check(("forgetEverything",) in backend.calls, "Notebook 'Forget everything' calls forgetEverything")

    # ------------------------------------------------- monitors (Phase 8)
    print("-- monitors --")
    backend.set_data(
        healthScore=62, storage={"freeText": "40.0 GB free on C:", "usedText": "200.0 GB used of 240.0 GB",
                                 "usedFraction": 0.83},
        storageBreakdown=[{"label": "Pictures (12 files)", "value": "1.2 GB", "tone": "pasture"}],
        healthNotes=[{"text": "C: is getting full: 17% free.", "tone": "wheat"}],
        startupApps=[{"name": "OneDrive", "command": "x", "scope": "you"}],
        statusRows=[{"label": "Free space", "value": "40.0 GB on C:", "tone": "wheat"}],
        flaggedItems=[{"id": 0, "path": "C:/d/invoice.pdf.exe", "name": "invoice.pdf.exe",
                       "reason": "A .pdf that is really a .exe", "detail": "It's named like a .pdf.",
                       "severity": "rose", "key": "k"}],
        noticed=["One file caught my eye."],
        suggestions=[{"text": "Have a look at Security.", "tone": "rose", "page": 4},
                     {"text": "Free up some room; System lists the big files.", "tone": "rose", "page": 3},
                     {"text": "Add a folder in the Notebook so I can help.", "tone": "slate", "page": -2},
                     {"text": "An old suggestion with no place to go.", "tone": "slate"}],
        activitySummary=["Moved 3 files"])
    QTest.qWait(80)
    system = shepard_page(3)
    check("Could be tidier \u2014 62/100" in system, "System shows the health score with a matching label")
    check("40.0 GB free on C:" in system and "Pictures (12 files)" in system, "System shows storage and the breakdown")
    check("C: is getting full: 17% free." in system, "System lists the health note")
    check("OneDrive" in system and "just you" in system, "System lists startup programs")
    home = shepard_page(0)
    check("Free space" in home and "One file caught my eye." in home and "Have a look at Security." in home,
          "Home shows status, noticed and suggestions")
    # "Let me help" on a suggestion goes to the page that deals with it.
    buttons = finder("shepard", "it.objectName === 'letMeHelpButton'")
    shown = json.loads(ev("JSON.stringify(" + buttons + ".map(function(b){ return b.visible }))"))
    check(shown == [True, True, True, False], "Let me help is shown only for suggestions that say where to go (%s)" % shown)
    for index, page, label in [(0, 4, "Security"), (1, 3, "System")]:
        ev("shepard.currentIndex = 0")
        QTest.qWait(80)
        ev(buttons + "[%d].clicked()" % index)
        QTest.qWait(80)
        check(int(ev("shepard.currentIndex")) == page, "Let me help on the %s suggestion opens that page" % label)
    ev("shepard.currentIndex = 0")
    ev("notebookOpen = false")
    ev(buttons + "[2].clicked()")
    QTest.qWait(150)
    check(ev("notebookOpen") is True, "Let me help on the folder suggestion opens the Notebook")
    ev("notebookOpen = false")
    ev("shepard.currentIndex = 0")
    ev("shepard.helpWith({ text: 'x', page: 99 })")
    ev("shepard.helpWith({ text: 'x' })")
    check(int(ev("shepard.currentIndex")) == 0, "an unknown or missing page changes nothing")
    security = shepard_page(4)
    check("invoice.pdf.exe" in security and "A .pdf that is really a .exe" in security, "Security lists the flag")
    ev(finder("shepard", "it.text === 'Set aside' && it.primary !== undefined && it.visible") + "[0].clicked()")
    check(("setAsideFlag", 0) in backend.calls, "'Set aside' on a flag calls setAsideFlag(0)")
    ev(finder("shepard", "it.text === 'Leave it' && it.primary !== undefined && it.visible") + "[0].clicked()")
    check(("dismissFlag", 0) in backend.calls, "'Leave it' calls dismissFlag(0)")
    check("Moved 3 files" in shepard_page(5) and "In the last day:" in shepard_page(5),
          "Activity shows the last day's summary")
    backend.set_data(healthScore=-1, storage={}, storageBreakdown=[], healthNotes=[], startupApps=[], statusRows=[],
                     flaggedItems=[], noticed=[], suggestions=[], activitySummary=[])
    QTest.qWait(50)

    # ------------------------------------------------- learning from moves
    print("-- learning from moves --")
    check("Loose files" not in shepard_page(2), "the Loose files card is hidden with no loose files")
    backend.set_data(
        looseFiles=[{"id": 0, "path": "C:/x/report.pdf", "name": "report.pdf", "type": "pdf",
                     "folder": "x", "folderPath": "C:/x"}],
        toTidy=[{"id": 0, "patternId": 4, "from": "Downloads", "desc": "2 pdf files", "to": "Documents",
                 "destination": "C:/x/Documents", "paths": ["a", "b"], "score": 2.0 / 3.0}])
    QTest.qWait(80)
    files_page = shepard_page(2)
    check("Loose files" in files_page and "report.pdf  \u00b7  in x" in files_page, "Loose files lists the backend's file")
    check("I'd move these to Documents.  \u00b7  score 0.67" in files_page, "Ready to tidy shows the score")
    check(len(evj(finder("shepard", "it.text === 'Put it in\u2026' && it.primary !== undefined && it.visible")
                  + ".map(function(b){ return b.text })")) == 1, "each loose file has a 'Put it in\u2026' button")
    ev("shepard.moveLoose(0, 'file:///C:/x/Documents')")
    check(("moveLooseFile", 0, "file:///C:/x/Documents") in backend.calls,
          "choosing a folder calls moveLooseFile(0, folder)")
    # Expandable cards: details of a Ready-to-tidy group open and close.
    details = finder("shepard", "it.toggle !== undefined && it.title === 'Details' && it.visible")
    check("pattern #4" in " ".join(files_page) and "Destination: C:/x/Documents" not in files_page,
          "Ready to tidy details start closed")
    ev(details + "[0].toggle()")
    QTest.qWait(350)
    files_page = shepard_page(2)
    check("Destination: C:/x/Documents" in files_page and "Score: 0.67" in files_page and "\u2022 a" in files_page,
          "opening Ready to tidy details shows the destination, score and every file")
    ev(details + "[0].toggle()")
    QTest.qWait(350)
    check("Destination: C:/x/Documents" not in shepard_page(2), "clicking again closes them")
    # Keyboard: Space toggles a focused header.
    shepard_win = next(w for w in QGuiApplication.topLevelWindows()
                       if w.title() == "eSheep Shepard" and w.width() >= 900)
    shepard_win.requestActivate()
    QTest.qWait(150)
    ev(details + "[0].forceActiveFocus()")
    QTest.keyClick(shepard_win, Qt.Key_Space)
    QTest.qWait(350)
    check(ev(details + "[0].expanded") is True, "Space on a focused header opens it")
    ev(details + "[0].toggle()")
    # More than eight loose files: the rest only show when expanded.
    many = [{"id": i, "path": "C:/x/f%d.txt" % i, "name": "f%d.txt" % i, "type": "txt", "folder": "x",
             "folderPath": "C:/x"} for i in range(11)]
    backend.set_data(looseFiles=many)
    QTest.qWait(80)
    files_page = shepard_page(2)
    check("f7.txt  \u00b7  in x" in files_page and "f8.txt  \u00b7  in x" not in files_page,
          "only eight loose files show before expanding")
    check("3 more loose file(s)" in files_page, "a header says how many more there are")
    more = finder("shepard", "it.toggle !== undefined && it.title === '3 more loose file(s)'")
    ev(more + "[0].toggle()")
    QTest.qWait(350)
    files_page = shepard_page(2)
    check("f8.txt  \u00b7  in x" in files_page and "f10.txt  \u00b7  in x" in files_page,
          "expanding shows the loose files past the eighth")
    check(ev(finder("shepard", "it.fileIndex !== undefined && it.visible")
             + ".map(function(r){ return r.fileIndex }).join(',')") == ",".join(str(i) for i in range(11)),
          "every loose file keeps its own index, past the eighth too")
    backend.set_data(looseFiles=[])
    QTest.qWait(50)

    # ------------------------------------------------------------- learning
    print("-- learning --")
    intel = shepard_page(1)
    check("Nothing so far. I'll note anything I can't sort out." in intel, "the gap log shows its empty state")
    shepard_page(2)
    ev(finder("shepard", "it.text === 'Not there' && it.primary !== undefined") + "[0].clicked()")
    check(("notThere", 0) in backend.calls, "'Not there' calls notThere(0)")
    backend.set_data(
        learnedPatterns=[{"id": 21, "from": "pdf", "to": "Documents", "count": 12, "confidence": 0.92,
                          "confirmed": False, "verdict": "ask", "canAutomate": True, "automated": False,
                          "type": "pdf", "source": "C:/x", "destination": "C:/x/Documents"}],
        gapLog=[{"id": 1, "kind": "no_rule", "detail": ".zip in Downloads", "count": 3, "when": "1 Mar"}])
    QTest.qWait(80)
    intel = shepard_page(1)
    check("No rule yet" in intel and "1 entry" in intel and "No rule yet: .zip in Downloads" not in intel,
          "gaps are grouped by kind, closed at first")
    gap_group = finder("shepard", "it.toggle !== undefined && it.title === 'No rule yet'")
    ev(gap_group + "[0].toggle()")
    QTest.qWait(350)
    intel = shepard_page(1)
    check("No rule yet: .zip in Downloads" in intel, "opening a gap group lists the backend's gap")
    check(any("I'll ask first" in t for t in intel), "a pattern shows its DecisionEngine verdict")
    ev(finder("shepard", "it.text === 'Let it act' && it.primary !== undefined && it.visible") + "[0].clicked()")
    check(("allowAutomation", 21) in backend.calls, "'Let it act' calls allowAutomation(21)")

    # Edit a rule (Shepard): type field, folder, Save calls setPatternRule.
    ev(finder("shepard", "it.text === 'Edit' && it.primary !== undefined && it.visible") + "[0].clicked()")
    QTest.qWait(80)
    type_box = finder("shepard", "it.selectByMouse !== undefined && it.maximumLength === 24 && it.visible")
    check(ev(type_box + "[0].text") == "pdf", "Edit fills the type field with the rule's type")
    ev(type_box + "[0].text = ' .DOCX'")
    ev(finder("shepard", "it.begin !== undefined && it.saveRequested !== undefined && it.visible")
       + "[0].folder = 'file:///C:/x/Papers'")
    backend.rule_ok, backend.rule_error = False, "That folder is outside the folders I look after."
    ev(finder("shepard", "it.text === 'Save' && it.primary === true && it.visible") + "[0].clicked()")
    QTest.qWait(80)
    check(("setPatternRule", 21, " .DOCX", "file:///C:/x/Papers") in backend.calls,
          "Shepard 'Save' calls setPatternRule with the typed type and chosen folder")
    check(backend.rule_error in shepard_page(1), "a refused edit shows the backend's reason and stays open")
    backend.rule_ok = True
    ev(finder("shepard", "it.text === 'Save' && it.primary === true && it.visible") + "[0].clicked()")
    QTest.qWait(80)
    check(ev("shepard.editingPatternId") == -1, "a saved edit closes the editor")
    ev(finder("shepard", "it.text === 'Edit' && it.primary !== undefined && it.visible") + "[0].clicked()")
    ev(finder("shepard", "it.text === 'Cancel' && it.primary !== undefined && it.visible") + "[0].clicked()")
    check(ev("shepard.editingPatternId") == -1, "Cancel closes the editor")
    # Edit a rule (Notebook).
    notebook_page(3)
    ev(finder("notebook", "it.text === 'Edit' && it.primary !== undefined && it.visible") + "[0].clicked()")
    QTest.qWait(80)
    nb_type = finder("notebook", "it.selectByMouse !== undefined && it.maximumLength === 24 && it.visible")
    ev(nb_type + "[0].text = 'jpg'")
    ev(finder("notebook", "it.text === 'Save' && it.primary === true && it.visible") + "[0].clicked()")
    check(("setPatternRule", 21, "jpg", "C:/x/Documents") in backend.calls,
          "Notebook 'Save' calls setPatternRule (keeping the destination)")
    backend.search_hits = [{"kind": "activity", "id": 3, "text": "Moved invoice.pdf to Documents", "when": "1 Mar"}]
    search_box = finder("shepard", "it.selectByMouse !== undefined && it.maximumLength === 120")
    ev(search_box + "[0].text = 'invoice'; " + search_box + "[0].accepted()")
    QTest.qWait(80)
    check(("search", "invoice") in backend.calls, "pressing Enter in search calls search('invoice')")
    check(any("Moved invoice.pdf to Documents" in t for t in shepard_page(1)), "search results are listed")
    backend.search_hits = []
    ev(search_box + "[0].text = 'nothing here'; " + search_box + "[0].accepted()")
    QTest.qWait(80)
    check("Nothing in my notes matches all of those words." in shepard_page(1), "an empty search says so")
    ev(finder("shepard", "it.text === 'Write Kiro handoff' && it.primary !== undefined") + "[0].clicked()")
    check(("writeHandoff",) in backend.calls, "'Write Kiro handoff' calls writeHandoff()")
    check(not evj(finder("shepard", "it.text === 'Open file' && it.primary !== undefined && it.visible")
                  + ".map(function(b){ return b.text })"), "no 'Open file' before a handoff is written")
    # Handoff preview: empty state, then sample text, shown as plain text only.
    preview = finder("shepard", "it.text === 'Preview' && it.primary !== undefined && it.visible")
    ev(preview + "[0].clicked()")
    QTest.qWait(80)
    check("No handoff to show yet." in shepard_page(1), "the handoff preview shows its empty state")
    ev(finder("shepard", "it.text === 'Hide preview' && it.primary !== undefined") + "[0].clicked()")
    backend.handoff_text = "# eSheep handoff for Kiro\n\n<b>not bold</b> [link](http://x)"
    backend.handoff_path = "C:/Users/me/AppData/Roaming/eSheep/kiro-handoff.md"
    ev(preview + "[0].clicked()")
    QTest.qWait(80)
    intel = shepard_page(1)
    check(any(t.startswith("# eSheep handoff for Kiro") and "<b>not bold</b>" in t for t in intel),
          "the handoff preview shows the backend's text unchanged")
    fmt = ev(finder("shepard", "it.readOnly === true && it.textFormat !== undefined && it.visible")
             + ".map(function(t){ return t.textFormat === TextEdit.PlainText })[0]")
    check(fmt is True, "the handoff preview is read-only plain text")
    ev(finder("shepard", "it.text === 'Write Kiro handoff' && it.primary !== undefined") + "[0].clicked()")
    QTest.qWait(50)
    check(len(evj(finder("shepard", "it.text === 'Open file' && it.primary !== undefined && it.visible")
                  + ".map(function(b){ return b.text })")) == 1, "'Open file' appears once a handoff is written")
    check(ev("shepard.handoffPath") == backend.handoff_path, "'Open file' uses the path writeHandoff() returned")
    ev("shepard.handoffShown = false")
    backend.set_import({"state": "rejected", "errors": ["Rule 1: unknown key \"exec\"."], "names": [],
                        "ruleCount": 0, "matches": 0}, "I didn't learn those rules; see the problems listed.")
    QTest.qWait(80)
    intel = shepard_page(1)
    check("\u2022 Rule 1: unknown key \"exec\"." in intel, "import errors are listed")
    check("Approve" not in intel, "no Approve button for rejected rules")
    backend.set_import({"state": "ready", "errors": [], "names": ["PDFs to Documents"], "ruleCount": 1,
                        "matches": 2}, "1 rule(s) passed practice. They would tidy 2 file(s). Approve to learn them.")
    QTest.qWait(80)
    intel = shepard_page(1)
    check("\u2022 PDFs to Documents" in intel and "Approve" in intel, "checked rules wait for approval")
    ev(finder("shepard", "it.text === 'Approve' && it.primary !== undefined && it.visible") + "[0].clicked()")
    check(("approveImport",) in backend.calls, "'Approve' calls approveImport()")
    ev(finder("shepard", "it.text === 'Cancel' && it.primary !== undefined && it.visible") + "[0].clicked()")
    check(("cancelImport",) in backend.calls, "'Cancel' calls cancelImport()")
    backend.set_import({"state": "none"})
    QTest.qWait(50)

    # ------------------------------------------------------------- settings
    print("-- settings --")
    shepard_page(6)
    before = len(backend.calls)
    toggles = ev(finder("shepard", "it.checked !== undefined && it.toggled !== undefined") + ".length")
    # Click the first behaviour toggle ("Let the sheep wander").
    ev("(function(){ var t = %s[0]; t.checked = !t.checked; t.toggled(t.checked) })()"
       % finder("shepard", "it.checked !== undefined && it.toggled !== undefined"))
    check(("setSetting", "wander", False) in backend.calls[before:], "a Shepard toggle calls setSetting('wander', false)")
    QTest.qWait(50)
    wander = ev(finder("shepard", "it.checked !== undefined && it.toggled !== undefined") + "[0].checked")
    check(wander is False, "the toggle shows the stored value")
    check(toggles >= 16, "all Shepard settings toggles found (%s)" % toggles)
    chatter = finder("shepard", "it.stops !== undefined && it.stops[0] === 'Seldom'")
    ev(chatter + "[0].selected(2)")
    check(("setSetting", "chatter", 2) in backend.calls, "Shepard's chatter slider calls setSetting('chatter', 2)")
    QTest.qWait(50)
    nb_chatter = ev(finder("notebook", "it.stops !== undefined && it.stops[0] === 'Seldom'") + "[0].currentIndex")
    check(nb_chatter == 2, "the Notebook's chatter slider shows the same setting (%s)" % nb_chatter)
    notebook_page(2)
    nb_toggles = evj(finder("notebook", "it.checked !== undefined && it.toggled !== undefined") + ".map(function(t){ return t.checked })")
    check(list(nb_toggles) == [True, False, False, True], "Notebook toggles show the defaults (%s)" % nb_toggles)
    ev("(function(){ var t = %s[1]; t.checked = !t.checked; t.toggled(t.checked) })()"
       % finder("notebook", "it.checked !== undefined && it.toggled !== undefined"))
    check(("setSetting", "sounds", True) in backend.calls, "the Notebook 'Sound' toggle calls setSetting('sounds', true)")
    QTest.qWait(50)
    shared = ev("shepard.settingValue('sounds', false)")
    check(shared is True, "Shepard sees the sound setting changed in the Notebook")
    notebook_page(4)
    ev(finder("notebook", "it.selectByMouse !== undefined && it.maximumLength === 40")
       + "[0].text = 'Dolly'; " + finder("notebook", "it.selectByMouse !== undefined && it.maximumLength === 40")
       + "[0].editingFinished()")
    check(("setSetting", "sheep_name", "Dolly") in backend.calls, "the name field calls setSetting('sheep_name', 'Dolly')")

    # ---------------------------------------------- no backend still works
    print("-- without a backend --")
    for w in engine.rootObjects():
        w.close()
    engine2 = QQmlApplicationEngine()
    engine2.load(QUrl.fromLocalFile(QML))
    pet2 = engine2.rootObjects()[0]
    QTest.qWait(500)
    isolate_from_user(pet2)
    check(call_qml(pet2, "shepard.learnedPatterns.length") == 0, "without a backend the lists are empty")
    call_qml(pet2, "shepard.putSetting('wander', false)")
    check(call_qml(pet2, "shepard.settingValue('wander', true)") is False, "without a backend settings last for the session")
    for w in engine2.rootObjects():
        w.close()
    app.quit()


def main() -> int:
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
