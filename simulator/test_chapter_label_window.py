"""通过书库核对原文章号和断字章号的字面对齐。/ Verify original ordinal spelling and split-numeral alignment through the library UI."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

sim = sys.argv[1]
template = Path(__file__).resolve().parents[1] / "tests/fixtures/epub-compat/article/11-33-text.epub"
subtitle = "这狗腿是断了，但课还没完"
body = "机器狗的四条腿在讲桌上原地交替抬了两下。"

def sample(books, kind, ordinal):
    title = ordinal + " " + subtitle
    if kind == "txt":
        (books / "book.txt").write_text(title + "\n" + (body + "\n") * 20, encoding="utf8")
        return
    with ZipFile(template) as source, ZipFile(books / "book.epub", "w") as target:
        for entry in source.infolist():
            data = source.read(entry)
            if entry.filename == "OEBPS/Text/start.xhtml":
                head = data[:data.index(b"<body>")]
                data = head + ("<body><h1>" + title + "</h1>" + ("<p>" + body + "</p>") * 20 + "</body></html>").encode()
            target.writestr(entry, data)

def render(root, kind, ordinal, design, pick, large=False):
    folder = root / f"{kind}-{ordinal}-{design}-{large}"
    books, state, frames = (folder / name for name in ("books", "state", "frames"))
    for path in (books, state, frames):
        path.mkdir(parents=True)
    sample(books, kind, ordinal)
    scale = "tap:290:410," * 11 if large else ""
    script = "library,enter,styles,tap:500:420,tap:180:690," + scale + "tap:180:665," + pick + ",style-apply,window-close"
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", PN_SIM_CLOCK="12:00",
               PN_SIM_LIBRARY_SCRIPT=script, PN_SIM_FRAME_DIR=str(frames))
    run = subprocess.run([sim, "--library", str(books), "--state-dir", str(state),
                          "--font", str(template.parents[4] / "assets/fonts/read-pico-reading.ttf")],
                         capture_output=True, text=True, env=env, timeout=60, check=True)
    assert f"style_ui command={290 + design} status=0" in run.stdout and "used=0 live=0" in run.stdout
    displayed = sorted(frames.glob("frame-*.pgm"))
    setting = displayed[-4].read_bytes().split(b"255\n", 1)[1]
    if kind == "txt":
        # 空预览只剩一行正文示例。检查卡框内部的章号、题名和章饰占用高度。/ A missing specimen leaves one body line. Check the ink extent inside the preview card.
        ink_rows = [y for y in range(152, 285) if min(setting[y*684+53:y*684+631]) < 128]
        assert ink_rows and ink_rows[-1] - ink_rows[0] >= 30, (design, "empty settings preview")
    page = displayed[-2].read_bytes().split(b"255\n", 1)[1]
    return page, setting

def ink_bands(frame, left, right, top, bottom):
    bands = []
    for y in range(top, bottom):
        if min(frame[y*684+left:y*684+right]) >= 128:
            continue
        if bands and bands[-1][1] == y-1:
            bands[-1][1] = y
        else:
            bands.append([y, y])
    return bands

def check_split(frame, design, preview):
    # 分别量取数字与首行题名，排除短横和后续行。/ Measure the number and first title line separately, clear of rules and wrapped text.
    top, bottom = (157, 277) if preview else (40, 192)
    left = 62 if preview else 39
    right = 181 if preview else 143 if design == 14 else 119
    digits = ink_bands(frame, left, right, top, bottom)
    text = ink_bands(frame, 297 if preview else 232, 440, top, bottom)
    assert len(digits) == 2 and text, (design, digits, text)
    upper, lower = digits
    gap = lower[0] - upper[1] - 1
    assert 1 <= gap <= 5 and min(upper[1]-upper[0], lower[1]-lower[0]) >= 8
    assert abs(upper[0]+lower[1]-sum(text[0])) <= 6, (design, digits, text[0])
    if preview:
        # “03”的零在切口两侧应共用同一条左边线。/ Both halves of the specimen zero share a left edge at the cut.
        edges = [next(x for x in range(left, right) if frame[y*684+x] < 128) for y in (upper[1], lower[0])]
        assert abs(edges[0] - edges[1]) <= 2, (design, edges)

with tempfile.TemporaryDirectory() as tmp:
    for kind in ("txt", "epub"):
        for design, pick in [(11, "tap:480:412"), (25, "tap:540:1120,tap:540:1120,tap:480:918")]:
            bands = [render(Path(tmp), kind, label, design, pick)[0][32*684:82*684] for label in ("第55章", "第55回", "第055章")]
            assert len(set(bands)) == 3, (kind, design, "ordinal lost its suffix or leading zero")

        for design, pick in [(14, "tap:540:1120,tap:480:228"), (23, "tap:540:1120,tap:540:1120,tap:480:688")]:
            for ordinal, large in [("第55章", False), ("第1234章", True)]:
                page, setting = render(Path(tmp), kind, ordinal, design, pick, large)
                check_split(setting, design, True)
                check_split(page, design, False)
