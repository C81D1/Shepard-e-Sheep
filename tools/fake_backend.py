"""A stand-in for the C++ Backend, for QML checks run in PySide6.

It has the same QML-facing interface as src/Backend.h: the permission level,
the model properties (docs/UI_INTEGRATION.md section 5.1), the settings map,
and the actions. Calls are recorded in `calls` so checks can see what the UI
asked for. Data is whatever the check puts in; nothing here is real.
"""
from __future__ import annotations

from PySide6.QtCore import Property, QObject, Signal, Slot

LEVELS = ["observe", "suggest", "approve", "automate"]

# Same keys and defaults as src/core/UiSettings.cpp.
DEFAULT_SETTINGS = {
    "wander": True, "sleep_when_idle": True, "react_to_clicks": True, "sit_when_panel_opens": False,
    "animation_frequency": 1, "blinking": True, "movement": 1, "step_aside_fullscreen": True,
    "calm_motion": False, "proactiveness": 1, "learn_from_moves": True, "suggest_destinations": True,
    "always_ask": True, "speech_bubbles": True, "sounds": False, "quiet_hours": True, "chatter": 1,
    "keep_local": True, "never_read_contents": True, "forget_after_30_days": False,
    "character_size": 1, "sheep_name": "Shepard", "watched_folders": [],
}


class FakeBackend(QObject):
    charmChanged = Signal()
    memoryChanged = Signal()
    settingsChanged = Signal()

    def __init__(self, level: str = "observe") -> None:
        super().__init__()
        self._level = level
        self.calls: list = []
        self.data = {
            "learnedPatterns": [], "activityLog": [], "recentActions": [], "ledgerHistory": [],
            "toTidy": [], "duplicates": [], "flaggedItems": [], "statusRows": [],
            "storageBreakdown": [], "healthNotes": [], "suggestions": [], "noticed": [],
            "activitySummary": [], "gapLog": [], "looseFiles": [], "startupApps": [],
        }
        self.import_state = {"state": "none"}
        self.kiro_state = {"state": "idle"}
        self.learning_message = ""
        self.search_hits = []
        self.handoff_text = ""
        self.handoff_path = ""
        self.rule_ok = True
        self.rule_error = ""
        self.graph = {"nodes": [], "edges": [], "truncated": False}
        self.help_items = []
        self.numbers = {"learningConfidence": 0.0, "patternsThisWeek": 0, "healthScore": -1}
        self.files_state = {"scanning": False, "filesMessage": ""}
        self.storage_map: dict = {}
        self._settings = dict(DEFAULT_SETTINGS)

    # ---- charm (Phase 1) ----
    def _get_charm(self) -> str:
        return self._level

    charm = Property(str, _get_charm, notify=charmChanged)
    charmLevels = Property("QStringList", lambda self: LEVELS, constant=True)

    @Slot(str, result=bool)
    def setCharm(self, level: str) -> bool:
        self.calls.append(("setCharm", level))
        if level not in LEVELS:
            return False
        if level != self._level:
            self._level = level
            self.charmChanged.emit()
        return True

    # ---- data ----
    def set_data(self, **lists) -> None:
        for k, v in lists.items():
            if k in self.data:
                self.data[k] = v
            elif k in self.numbers:
                self.numbers[k] = v
            elif k in self.files_state:
                self.files_state[k] = v
            elif k == "storage":
                self.storage_map = v
            else:
                raise KeyError(k)
        self.memoryChanged.emit()

    def _list(name, changed=memoryChanged):  # noqa: N805 - property factory
        return Property("QVariantList", lambda self: self.data[name], notify=changed)

    learnedPatterns = _list("learnedPatterns")
    activityLog = _list("activityLog")
    recentActions = _list("recentActions")
    ledgerHistory = _list("ledgerHistory")
    toTidy = _list("toTidy")
    duplicates = _list("duplicates")
    looseFiles = _list("looseFiles")
    startupApps = _list("startupApps")
    flaggedItems = _list("flaggedItems")
    statusRows = _list("statusRows")
    storageBreakdown = _list("storageBreakdown")
    healthNotes = _list("healthNotes")
    suggestions = _list("suggestions")
    noticed = _list("noticed")
    activitySummary = _list("activitySummary")
    learningConfidence = Property(float, lambda self: self.numbers["learningConfidence"], notify=memoryChanged)
    patternsThisWeek = Property(int, lambda self: self.numbers["patternsThisWeek"], notify=memoryChanged)
    healthScore = Property(int, lambda self: self.numbers["healthScore"], notify=memoryChanged)
    storage = Property("QVariantMap", lambda self: self.storage_map, notify=memoryChanged)
    scanning = Property(bool, lambda self: self.files_state["scanning"], notify=memoryChanged)
    filesMessage = Property(str, lambda self: self.files_state["filesMessage"], notify=memoryChanged)
    duplicateCheckOff = Property(bool, lambda self: bool(self._settings["never_read_contents"]),
                                 notify=settingsChanged)

    # ---- settings ----
    settings = Property("QVariantMap", lambda self: self._settings, notify=settingsChanged)
    watchedFolders = Property(
        "QVariantList",
        lambda self: [{"path": p, "note": ""} for p in self._settings["watched_folders"]],
        notify=settingsChanged)

    @Slot(str, "QVariant", result=bool)
    def setSetting(self, key, value) -> bool:
        self.calls.append(("setSetting", key, value))
        if key not in DEFAULT_SETTINGS:
            return False
        self._settings = dict(self._settings)
        self._settings[key] = value
        self.settingsChanged.emit()
        return True

    @Slot(str, result=bool)
    def removeWatchedFolder(self, path) -> bool:
        self.calls.append(("removeWatchedFolder", path))
        folders = [p for p in self._settings["watched_folders"] if p != path]
        return self.setSetting("watched_folders", folders)

    # ---- actions ----
    @Slot("QVariant", result=bool)
    def confirmPattern(self, pid) -> bool:
        self.calls.append(("confirmPattern", int(pid)))
        return True

    @Slot("QVariant", result=bool)
    def forgetPattern(self, pid) -> bool:
        self.calls.append(("forgetPattern", int(pid)))
        self.data["learnedPatterns"] = [p for p in self.data["learnedPatterns"] if p["id"] != int(pid)]
        self.memoryChanged.emit()
        return True

    @Slot(result=bool)
    def forgetEverything(self) -> bool:
        self.calls.append(("forgetEverything",))
        self.data["learnedPatterns"] = []
        self.memoryChanged.emit()
        return True

    @Slot("QVariant", result=bool)
    def tidyGroup(self, i) -> bool:
        self.calls.append(("tidyGroup", int(i)))
        return True

    @Slot("QVariant", result=bool)
    def setAsideDuplicates(self, i) -> bool:
        self.calls.append(("setAsideDuplicates", int(i)))
        return True

    @Slot("QVariant", result=bool)
    def keepBoth(self, i) -> bool:
        self.calls.append(("keepBoth", int(i)))
        return True

    @Slot("QVariant", result=bool)
    def undoAction(self, aid) -> bool:
        self.calls.append(("undoAction", int(aid)))
        return True

    @Slot(str, result=bool)
    def addWatchedFolder(self, path) -> bool:
        self.calls.append(("addWatchedFolder", path))
        return True

    @Slot()
    def rescan(self) -> None:
        self.calls.append(("rescan",))

    @Slot()
    def refresh(self) -> None:
        self.calls.append(("refresh",))

    @Slot(str)
    def notifyTaskCompleted(self, summary: str) -> None:
        pass

    # ---- learning (Phase 5) ----
    importChanged = Signal()
    petSay = Signal(str, str)

    learningGraph = Property("QVariantMap", lambda self: self.graph, notify=memoryChanged)

    def set_graph(self, graph: dict) -> None:
        self.graph = graph
        self.memoryChanged.emit()

    gapLog = _list("gapLog")
    pendingImport = Property("QVariantMap", lambda self: self.import_state, notify=importChanged)
    learningMessage = Property(str, lambda self: self.learning_message, notify=importChanged)

    kiroChanged = Signal()
    kiro = Property("QVariantMap", lambda self: self.kiro_state, notify=kiroChanged)

    def set_kiro(self, state: dict) -> None:
        self.kiro_state = dict(state)
        self.kiroChanged.emit()

    @Slot(result=bool)
    def askKiro(self) -> bool:
        self.calls.append(("askKiro",))
        return True

    @Slot()
    def cancelKiro(self) -> None:
        self.calls.append(("cancelKiro",))
    def set_import(self, state: dict, message: str = "") -> None:
        self.import_state = state
        self.learning_message = message
        self.importChanged.emit()

    @Slot("QVariant", str, str, result=bool)
    def setPatternRule(self, pid, file_type, folder) -> bool:
        self.calls.append(("setPatternRule", int(pid), file_type, folder))
        if not self.rule_ok:
            self.set_import(self.import_state, self.rule_error)
        return self.rule_ok

    @Slot(result="QVariantList")
    def helpOptions(self):
        self.calls.append(("helpOptions",))
        return self.help_items

    @Slot("QVariant", result=bool)
    def dismissFlag(self, i) -> bool:
        self.calls.append(("dismissFlag", int(i)))
        return True

    @Slot("QVariant", result=bool)
    def setAsideFlag(self, i) -> bool:
        self.calls.append(("setAsideFlag", int(i)))
        return True

    @Slot("QVariant", str, result=bool)
    def moveLooseFile(self, i, folder) -> bool:
        self.calls.append(("moveLooseFile", int(i), folder))
        return True

    @Slot("QVariant", result=bool)
    def notThere(self, i) -> bool:
        self.calls.append(("notThere", int(i)))
        return True

    @Slot(str, result="QVariantList")
    def search(self, query):
        self.calls.append(("search", query))
        return self.search_hits

    @Slot(str, result=bool)
    def importRules(self, path) -> bool:
        self.calls.append(("importRules", path))
        return True

    @Slot(result=bool)
    def approveImport(self) -> bool:
        self.calls.append(("approveImport",))
        return True

    @Slot()
    def cancelImport(self) -> None:
        self.calls.append(("cancelImport",))

    @Slot(result=str)
    def writeHandoff(self) -> str:
        self.calls.append(("writeHandoff",))
        return self.handoff_path

    @Slot(result=str)
    def handoffText(self) -> str:
        self.calls.append(("handoffText",))
        return self.handoff_text

    @Slot("QVariant", result=bool)
    def allowAutomation(self, pid) -> bool:
        self.calls.append(("allowAutomation", int(pid)))
        return True

    @Slot("QVariant", result=bool)
    def stopAutomation(self, pid) -> bool:
        self.calls.append(("stopAutomation", int(pid)))
        return True
