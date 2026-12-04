#!/usr/bin/env python3
"""Make the screenshots and demo GIFs for the README and project page.

    python tools/readme_shots.py            (writes docs/media/)

Renders the real QML (src/ui/Sheep.qml and its windows) with the stand-in
backend from tools/fake_backend.py, filled with made-up example data. It
never reads your folders, your database or your audio, and it runs on Qt's
offscreen platform, so no window appears. Window sizes, data and timings are
fixed, so the pictures come out the same each time.

Needs PySide6 and Pillow.
"""
from __future__ import annotations

import os
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "software")
os.environ.setdefault("QT_QPA_FONTDIR", os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "Fonts"))

import json  # noqa: E402
from datetime import date, timedelta  # noqa: E402

from PIL import Image, ImageDraw, ImageFilter  # noqa: E402
from PySide6.QtCore import QBuffer, QByteArray, QIODevice, QTimer, QUrl  # noqa: E402
from PySide6.QtGui import QGuiApplication  # noqa: E402
from PySide6.QtQml import QQmlApplicationEngine  # noqa: E402
from PySide6.QtQuick import QQuickWindow  # noqa: E402
from PySide6.QtTest import QTest  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fake_backend import FakeBackend  # noqa: E402
from music_bridge import call_qml, isolate_from_user  # noqa: E402

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
QML = os.path.join(REPO_ROOT, "src", "ui", "Sheep.qml")
OUT = os.path.join(REPO_ROOT, "docs", "media")

HOME = "C:/Users/Example"
DL = HOME + "/Downloads"
DOCS = HOME + "/Documents"
PICS = HOME + "/Pictures"

PAPER = (251, 247, 238)
DESK_TOP = (196, 214, 226)
DESK_BOTTOM = (226, 234, 214)

# ---------------------------------------------------------------- example data

PATTERNS = [
    {"id": 4, "from": "pdf", "to": "Documents", "count": 9, "confidence": 0.83, "confirmed": True, "type": "pdf",
     "source": DL, "destination": DOCS, "score": 0.83, "verdict": "ask", "examples": 10, "accepts": 9,
     "canAutomate": False, "automated": False},
    {"id": 5, "from": "jpg", "to": "Pictures", "count": 12, "confidence": 0.92, "confirmed": True, "type": "jpg",
     "source": DL, "destination": PICS, "score": 0.92, "verdict": "act", "examples": 10, "accepts": 10,
     "canAutomate": True, "automated": True},
    {"id": 6, "from": "docx", "to": "Documents", "count": 2, "confidence": 0.67, "confirmed": False, "type": "docx",
     "source": DL, "destination": DOCS, "score": 0.67, "verdict": "ask", "examples": 1, "accepts": 1,
     "canAutomate": False, "automated": False},
]

GRAPH = {
    "truncated": False,
    "nodes": [
        {"id": "folder:" + DL, "kind": "folder", "label": "Downloads", "detail": DL, "x": 0.08, "y": 0.5, "weight": 6, "patterns": [4, 5, 6]},
        {"id": "type:pdf", "kind": "type", "label": ".pdf", "detail": ".pdf files", "x": 0.38, "y": 0.25, "weight": 3, "patterns": [4]},
        {"id": "type:jpg", "kind": "type", "label": ".jpg", "detail": ".jpg files", "x": 0.38, "y": 0.5, "weight": 2, "patterns": [5]},
        {"id": "type:docx", "kind": "type", "label": ".docx", "detail": ".docx files", "x": 0.38, "y": 0.75, "weight": 2, "patterns": [6]},
        {"id": "folder:" + DOCS, "kind": "folder", "label": "Documents", "detail": DOCS, "x": 0.68, "y": 0.4, "weight": 2, "patterns": [4, 6]},
        {"id": "folder:" + PICS, "kind": "folder", "label": "Pictures", "detail": PICS, "x": 0.68, "y": 0.7, "weight": 1, "patterns": [5]},
        {"id": "gap:9", "kind": "gap", "label": ".zip", "detail": "no rule: .zip in " + DL + " (3 times)", "x": 0.92, "y": 0.3, "weight": 1, "patterns": []},
        {"id": "correction:pdf", "kind": "correction", "label": ".pdf", "detail": "1 correction: .pdf from Downloads to Desktop", "x": 0.92, "y": 0.65, "weight": 1, "patterns": []},
    ],
    "edges": [
        {"id": "p4in", "from": "folder:" + DL, "to": "type:pdf", "kind": "pattern", "weight": 0.83, "patternId": 4},
        {"id": "p4out", "from": "type:pdf", "to": "folder:" + DOCS, "kind": "pattern", "weight": 0.83, "patternId": 4},
        {"id": "p5in", "from": "folder:" + DL, "to": "type:jpg", "kind": "pattern", "weight": 0.92, "patternId": 5},
        {"id": "p5out", "from": "type:jpg", "to": "folder:" + PICS, "kind": "pattern", "weight": 0.92, "patternId": 5},
        {"id": "p6in", "from": "folder:" + DL, "to": "type:docx", "kind": "pattern", "weight": 0.67, "patternId": 6},
        {"id": "p6out", "from": "type:docx", "to": "folder:" + DOCS, "kind": "pattern", "weight": 0.67, "patternId": 6},
        {"id": "g9", "from": "gap:9", "to": "folder:" + DL, "kind": "gap", "weight": 0.5, "patternId": -1},
        {"id": "c1", "from": "correction:pdf", "to": "type:pdf", "kind": "correction", "weight": 0.5, "patternId": -1},
    ],
}

ACTIVITY = [
    {"id": 31, "time": "10:42", "text": "Moved holiday.jpg to Pictures", "kind": "tidy", "undone": False, "canUndo": True},
    {"id": 30, "time": "10:41", "text": "Moved beach.jpg to Pictures", "kind": "tidy", "undone": False, "canUndo": True},
    {"id": 29, "time": "10:15", "text": "Set aside a copy of photo (1).jpg for review", "kind": "tidy", "undone": False, "canUndo": True},
    {"id": 28, "time": "09:58", "text": "Moved notes.pdf to Desktop", "kind": "tidy", "undone": True, "canUndo": False},
    {"id": 27, "time": "09:30", "text": "Moved invoice-march.pdf to Documents", "kind": "tidy", "undone": False, "canUndo": True},
]


def example_data(backend: FakeBackend) -> None:
    backend.setSetting("watched_folders", [DL, DOCS])
    backend.setSetting("never_read_contents", False)
    backend.set_data(
        learnedPatterns=PATTERNS,
        learningConfidence=0.81, patternsThisWeek=3,
        recentActions=[{"id": a["id"], "time": a["time"], "text": a["text"], "kind": "done"} for a in ACTIVITY[:3]],
        activityLog=ACTIVITY,
        # The Ledger's "Today" filter compares with the real date.
        ledgerHistory=[
            {"day": "Today", "date": date.today().isoformat(), "items": [
                {k: a[k] for k in ("id", "time", "text", "undone", "canUndo")} for a in ACTIVITY]},
            {"day": "Yesterday", "date": (date.today() - timedelta(days=1)).isoformat(), "items": [
                {"id": 20, "time": "16:20", "text": "Moved budget.xlsx to Documents", "undone": False, "canUndo": True}]},
        ],
        toTidy=[
            {"id": 0, "patternId": 4, "type": "pdf", "from": "Downloads", "desc": "3 pdf files", "to": "Documents",
             "destination": DOCS, "paths": [DL + "/invoice-april.pdf", DL + "/tickets.pdf", DL + "/manual.pdf"], "score": 0.83},
            {"id": 1, "patternId": 6, "type": "docx", "from": "Downloads", "desc": "1 docx file", "to": "Documents",
             "destination": DOCS, "paths": [DL + "/cover-letter.docx"], "score": 0.67},
        ],
        looseFiles=[
            {"id": 0, "path": DL + "/song-draft.mp3", "name": "song-draft.mp3", "type": "mp3", "folder": "Downloads", "folderPath": DL},
            {"id": 1, "path": DL + "/archive.zip", "name": "archive.zip", "type": "zip", "folder": "Downloads", "folderPath": DL},
        ],
        duplicates=[{"id": 0, "a": "photo.jpg", "b": "photo (1).jpg", "size": "2.4 MB", "keep": PICS + "/photo.jpg",
                     "extras": [PICS + "/photo (1).jpg"]}],
        flaggedItems=[
            {"id": 0, "path": DL + "/invoice.pdf.exe", "name": "invoice.pdf.exe", "reason": "A .pdf that is really a .exe",
             "detail": "It's named like a .pdf, but it's a program. That's a common trick; don't open it unless you know where it came from.",
             "severity": "rose", "key": "k1"},
            {"id": 1, "path": DL + "/setup-tool.exe", "name": "setup-tool.exe", "reason": "A program in Downloads",
             "detail": "A .exe file can run on your computer. Fine if you meant to download it.", "severity": "wheat", "key": "k2"},
        ],
        healthScore=72,
        storage={"freeText": "41.3 GB free on C:", "usedText": "196.7 GB used of 238.0 GB", "usedFraction": 0.83},
        storageBreakdown=[
            {"label": "Pictures (412 files)", "value": "6.8 GB", "tone": "pasture"},
            {"label": "Videos (14 files)", "value": "4.1 GB", "tone": "wheat"},
            {"label": "Documents (233 files)", "value": "1.2 GB", "tone": "slate"},
            {"label": "Archives (9 files)", "value": "820.0 MB", "tone": "rose"},
        ],
        healthNotes=[
            {"text": "C: is getting full: 17% free.", "tone": "wheat"},
            {"text": "Big file: holiday-video.mp4 (2.1 GB) in Downloads", "tone": "wheat"},
            {"text": "6 programs set to start with Windows: Cloud Drive, Chat, Music, Updater and 2 more.", "tone": "slate"},
        ],
        startupApps=[{"name": n, "command": "", "scope": s} for n, s in
                     [("Cloud Drive", "you"), ("Chat", "you"), ("Music", "you"), ("Updater", "everyone"),
                      ("Printer Helper", "everyone"), ("Tablet", "everyone")]],
        statusRows=[
            {"label": "Free space", "value": "41.3 GB on C:", "tone": "wheat"},
            {"label": "Starts with Windows", "value": "6 programs", "tone": "slate"},
            {"label": "Caught my eye", "value": "2", "tone": "rose"},
            {"label": "Watching", "value": "2 folders, 1,284 files", "tone": "slate"},
        ],
        noticed=["2 files caught my eye.", "2 groups of files look ready to tidy.", "2 loose files I don't have homes for yet."],
        suggestions=[{"text": "Have a look at Security.", "tone": "rose", "page": 4},
                     {"text": "Tidy what's waiting in Files.", "tone": "pasture", "page": 2},
                     {"text": "Show me where a loose file goes (Files).", "tone": "wheat", "page": 2}],
        activitySummary=["Moved 4 files", "Set aside 1 file for review", "Put 1 file back when you asked"],
        gapLog=[{"id": 1, "kind": "no_rule", "detail": ".zip in Downloads", "count": 3, "when": "6 Mar"},
                {"id": 2, "kind": "refused", "detail": ".pdf to Documents: the file is in use", "count": 1, "when": "5 Mar"}],
    )
    backend.set_graph(GRAPH)
    backend.help_items = [
        {"key": "flag:k1", "kind": "security", "page": 4, "index": 0, "tone": "concerned",
         "text": "invoice.pdf.exe looks suspicious. Want a look?"},
        {"key": "tidy:4", "kind": "tidy", "page": 2, "index": 0, "tone": "curious", "text": "Move 3 .pdf files to Documents?"},
    ]


# ---------------------------------------------------------------- helpers

def to_pil(qimage) -> Image.Image:
    data = QByteArray()
    buf = QBuffer(data)
    buf.open(QIODevice.WriteOnly)
    qimage.save(buf, "PNG")
    buf.close()
    from io import BytesIO
    return Image.open(BytesIO(bytes(data))).convert("RGBA")


def desk(size: tuple[int, int]) -> Image.Image:
    """A soft desktop-coloured background."""
    w, h = size
    img = Image.new("RGB", size, DESK_TOP)
    draw = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(DESK_TOP[i] + (DESK_BOTTOM[i] - DESK_TOP[i]) * t) for i in range(3))
        draw.line([(0, y), (w, y)], fill=c)
    return img.convert("RGBA")


def with_shadow(img: Image.Image, pad: int = 28) -> Image.Image:
    """A window on the desk, with a soft shadow."""
    w, h = img.size
    canvas = desk((w + pad * 2, h + pad * 2))
    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    alpha = img.split()[3].point(lambda a: 70 if a > 10 else 0)
    shadow.paste((40, 40, 40, 255), (pad + 4, pad + 8), alpha)
    shadow = shadow.filter(ImageFilter.GaussianBlur(10))
    canvas = Image.alpha_composite(canvas, shadow)
    canvas.alpha_composite(img, (pad, pad))
    return canvas


def blank(img: Image.Image) -> bool:
    lo, hi = img.convert("L").getextrema()
    return hi - lo < 10


def save(img: Image.Image, name: str) -> str:
    if blank(img):
        raise SystemExit("blank image: " + name)
    path = os.path.join(OUT, name)
    img.convert("RGB").save(path, optimize=True)
    print("saved", os.path.relpath(path, REPO_ROOT), img.size)
    return path


def save_gif(frames: list[Image.Image], name: str, ms: list[int] | int) -> None:
    pal = [f.convert("RGB").quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE) for f in frames]
    path = os.path.join(OUT, name)
    pal[0].save(path, save_all=True, append_images=pal[1:], duration=ms, loop=0, optimize=True, disposal=1)
    print("saved", os.path.relpath(path, REPO_ROOT), frames[0].size, len(frames), "frames",
          "%.0f KB" % (os.path.getsize(path) / 1024))


# ---------------------------------------------------------------- the run

def run() -> None:
    os.makedirs(OUT, exist_ok=True)
    app = QGuiApplication.instance()
    backend = FakeBackend("approve")
    example_data(backend)
    engine = QQmlApplicationEngine()
    warnings: list[str] = []
    engine.warnings.connect(lambda ws: warnings.extend(w.toString() for w in ws))
    engine.rootContext().setContextProperty("Backend", backend)
    engine.load(QUrl.fromLocalFile(QML))
    pet = engine.rootObjects()[0]
    ev = lambda e: call_qml(pet, e)  # noqa: E731
    QTest.qWait(900)
    isolate_from_user(pet)
    ev("stopWander(); wanderTimer.stop(); chatterTimer.stop(); greetTimer.stop(); hideBubble(); bubbleQueue = []")
    ev("window.x = 400; window.y = 300")

    def window(title: str, wide: bool):
        for w in QGuiApplication.topLevelWindows():
            if w.title() == title and (w.width() >= 600) == wide:
                return w
        raise SystemExit("window not found: " + title)

    pet_win = window("eSheep Shepard", False)

    # ---- Shepard, every page ----
    ev("shepard.show(); shepard.width = 1040; shepard.height = 720")
    QTest.qWait(600)
    shep = window("eSheep Shepard", True)
    pages = ["home", "intelligence", "files", "system", "security", "activity", "settings"]
    tour = []
    for i, page in enumerate(pages):
        ev("shepard.currentIndex = %d" % i)
        QTest.qWait(700)
        img = to_pil(shep.grabWindow())
        save(with_shadow(img), "shepard-%s.png" % page)
        tour.append(img)

    # Intelligence with a pattern's details open on the learning map.
    ev("shepard.currentIndex = 1")
    QTest.qWait(300)
    ev("""(function(){ var out = []; function walk(it){ if (!it) return; if (it.select !== undefined && it.shownNodes !== undefined) out.push(it);
          for (var i = 0; i < it.children.length; i++) walk(it.children[i]) } walk(shepard.contentItem); out[0].select('folder:%s') })()""" % DL)
    QTest.qWait(500)
    save(with_shadow(to_pil(shep.grabWindow())), "shepard-learning-map.png")
    ev("shepard.currentIndex = 0")
    ev("shepard.hide()")

    # ---- the Notebook and the Ledger ----
    ev("openNotebook()")
    QTest.qWait(600)
    nb = window("The Notebook", True)
    save(with_shadow(to_pil(nb.grabWindow())), "notebook.png")
    ev("closePanels(); openLedger()")
    QTest.qWait(600)
    ledger = next(w for w in QGuiApplication.topLevelWindows() if w.isVisible() and w.title() not in
                  ("eSheep Shepard", "The Notebook") and w.width() > 300)
    save(with_shadow(to_pil(ledger.grabWindow())), "ledger.png")
    ev("closePanels()")
    QTest.qWait(300)

    # ---- the pet ----
    def pet_frame(scale: float = 1.0) -> Image.Image:
        img = to_pil(pet_win.grabWindow())
        canvas = desk((420, 340))
        x = (canvas.width - img.width) // 2
        canvas.alpha_composite(img, (x, canvas.height - img.height - 12))
        return canvas if scale == 1.0 else canvas.resize((int(canvas.width * scale), int(canvas.height * scale)), Image.LANCZOS)

    ev("offerHelp()")
    QTest.qWait(600)
    save(pet_frame(), "pet-help.png")
    ev("hideBubble()")
    QTest.qWait(300)
    ev("openMenu()")
    QTest.qWait(600)
    img = to_pil(pet_win.grabWindow())
    canvas = desk((img.width + 80, img.height + 40))
    canvas.alpha_composite(img, (40, 20))
    save(canvas, "pet-menu.png")
    ev("closeMenu()")
    QTest.qWait(400)

    # ---- the pet GIF: noticing, helping, tidying, dancing ----
    frames, delays = [], []

    def record(seconds: float, step_ms: int = 90) -> None:
        for _ in range(int(seconds * 1000 / step_ms)):
            QTest.qWait(step_ms)
            frames.append(pet_frame(1.0))
            delays.append(step_ms)

    def hold(seconds: float) -> None:
        QTest.qWait(80)
        frames.append(pet_frame(1.0))
        delays.append(int(seconds * 1000))

    ev("hideBubble(); sheep.lookAround()")
    record(1.6)
    ev("sheep.pet(); say('Hehe.', 'happy', 1800)")
    record(1.4)
    ev("hideBubble(); offerHelp()")
    record(0.6)
    hold(2.2)
    ev("petSheep()")              # on to the next thing, nothing answered
    record(0.5)
    hold(2.0)
    ev("hideBubble(); taskCompleted('Moved 3 files.')")
    record(2.0)
    ev("hideBubble(); setMusicEnabled(true)")
    track = {"bpm": 128.0, "energy": 0.73, "bass": 0.86, "bright": 1.0}
    period = 60000.0 / track["bpm"]
    elapsed, next_beat = 0, 0.0
    dance_still = None
    while elapsed < 5200:
        if elapsed % 270 == 0:
            ev("musicMessage(%s)" % json.dumps(json.dumps({"t": "feat", "ts": 0, "active": 1, "onset": 3.0, **track})))
        if elapsed >= next_beat:
            ev("musicMessage(%s)" % json.dumps(json.dumps({"t": "beat", "ts": 0, "s": 0.9})))
            next_beat += period
        QTest.qWait(90)
        elapsed += 90
        if elapsed > 1700:
            frames.append(pet_frame(1.0))
            delays.append(90)
            if dance_still is None and elapsed > 3500 and ev("sheep.state") == "dancing" and abs(ev("sheep.danceSide")) == 1 \
                    and ev("Math.abs(sheep.children[0].headTilt || 0) < 4"):
                dance_still = frames[-1]
    ev("endMusic(false); setMusicEnabled(false)")
    save_gif(frames, "demo-pet.gif", delays)
    save(dance_still or frames[len(frames) - 10], "pet-dancing.png")

    # ---- the tour GIF: every Shepard page, smaller ----
    small = [with_shadow(img, 16).resize((820, int(820 * (img.height + 32) / (img.width + 32))), Image.LANCZOS)
             for img in tour]
    save_gif(small, "demo-tour.gif", 1800)

    # ---- the overview: Shepard with the pet in front ----
    home = tour[0]
    sheep = pet_frame(1.0)
    ev("offerHelp()")
    QTest.qWait(600)
    pet_img = to_pil(pet_win.grabWindow())
    canvas = desk((home.width + 300, home.height + 120))
    shadowed = with_shadow(home, 0)
    canvas.alpha_composite(shadowed, (30, 30))
    canvas.alpha_composite(pet_img, (canvas.width - pet_img.width - 20, canvas.height - pet_img.height - 10))
    save(canvas, "overview.png")
    del sheep

    for w in warnings:
        print("QML warning:", w)
    for w in engine.rootObjects():
        w.close()
    app.quit()


def main() -> int:
    QQuickWindow.setDefaultAlphaBuffer(True)
    app = QGuiApplication(sys.argv[:1])
    result = {"code": 0}

    def guarded() -> None:
        try:
            run()
        except SystemExit as exc:
            print("FAILED:", exc)
            result["code"] = 1
            app.quit()
        except Exception as exc:  # report, never hang
            print("FAILED: crashed:", repr(exc))
            result["code"] = 1
            app.quit()

    QTimer.singleShot(300, guarded)
    app.exec()
    return result["code"]


if __name__ == "__main__":
    raise SystemExit(main())
