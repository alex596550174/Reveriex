"""横屏模式 Phase 1 SDL 端到端窗口测试与原生 1216×684 截图采集。
Landscape Mode Phase 1 SDL end-to-end window tests and native 1216x684 screenshot capture."""
import os
import pathlib
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib


def pgm_to_png(pgm_path: pathlib.Path, png_path: pathlib.Path) -> tuple[int, int, bytes]:
    raw = pgm_path.read_bytes()
    header, pixels = raw.split(b"\n255\n", 1)
    lines = header.decode("ascii").splitlines()
    assert lines[0] == "P5", lines
    w, h = map(int, lines[1].split())
    assert len(pixels) == w * h, (w, h, len(pixels))

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    scanlines = bytearray()
    for y in range(h):
        scanlines.append(0)
        scanlines.extend(pixels[y * w : (y + 1) * w])
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(scanlines), 6))
        + chunk(b"IEND", b"")
    )
    png_path.parent.mkdir(parents=True, exist_ok=True)
    png_path.write_bytes(png)
    return w, h, pixels


def make_sample_txt(path: pathlib.Path) -> None:
    parts = []
    for ch in range(1, 4):
        parts.append(f"第{ch}章 山海游记与墨水屏横屏双栏排版\n\n")
        for p in range(1, 22):
            parts.append(
                f"天地玄黄，宇宙洪荒。日月盈昃，辰宿列张。寒来暑往，秋收冬藏。"
                f"第{ch}章第{p}段正文用于检验横屏单栏、横屏双栏通栏章头、竖排单栏以及竖排古籍左右摊开双栏（形态A）的真实排版与翻页效果。\n"
            )
        parts.append("\n")
    path.write_text("".join(parts), encoding="utf-8")


def make_sample_epub(path: pathlib.Path) -> None:
    body = "<h1>第一章 古籍双栏风物志</h1>" + (
        "<p>山高月小，水落石出。清风徐来，水波不兴。开卷有益，静以修身，淡泊明志。"
        "此段用于验证横屏双栏 EPUB 正文排版、通栏章头以及翻页与冷回翻闭环。</p>"
    ) * 45
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        z.writestr(
            "META-INF/container.xml",
            '<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
            '<rootfiles><rootfile full-path="OPS/book.opf" media-type="application/oebps-package+xml"/>'
            "</rootfiles></container>",
        )
        z.writestr(
            "OPS/book.opf",
            '<package xmlns="http://www.idpf.org/2007/opf" xmlns:d="http://purl.org/dc/elements/1.1/" '
            'version="2.0" unique-identifier="uid">'
            "<metadata><d:title>古籍双栏风物志</d:title><d:identifier id=\"uid\">land-epub-01</d:identifier></metadata>"
            '<manifest><item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/></manifest>'
            '<spine><itemref idref="c1"/></spine></package>',
        )
        z.writestr(
            "OPS/c1.xhtml",
            f'<html xmlns="http://www.w3.org/1999/xhtml"><body>{body}</body></html>',
        )


def run_sim(sim: str, extra_args: list[str], script_env: dict[str, str], frame_dir: pathlib.Path) -> tuple[subprocess.CompletedProcess, list[pathlib.Path]]:
    frame_dir.mkdir(parents=True, exist_ok=True)
    env = dict(
        os.environ,
        SDL_VIDEODRIVER="dummy",
        PN_SIM_CLOCK="12:34",
        PN_SIM_FRAME_DIR=str(frame_dir),
        **script_env,
    )
    res = subprocess.run([sim, *extra_args], capture_output=True, text=True, env=env, timeout=60)
    assert res.returncode == 0, (res.returncode, res.stdout, res.stderr)
    assert "used=0 live=0" in res.stdout, (res.stdout, res.stderr)
    frames = sorted(frame_dir.glob("frame-*.pgm"))
    assert frames, (res.stdout, res.stderr)
    return res, frames


def verify_landscape_pgm(pgm: pathlib.Path) -> bytes:
    raw = pgm.read_bytes()
    header, pixels = raw.split(b"\n255\n", 1)
    assert header.decode("ascii").splitlines() == ["P5", "1216 684"], header
    assert len(pixels) == 1216 * 684
    assert pixels.count(0) > 200 or pixels.count(255) < len(pixels), f"blank frame: {pgm}"
    return pixels


def main() -> None:
    sim = sys.argv[1]
    shot_dir_env = os.environ.get("PN_LANDSCAPE_SHOT_DIR", "").strip()
    shot_dir = pathlib.Path(shot_dir_env) if shot_dir_env else None

    def save_shot(pgm: pathlib.Path, name: str) -> bytes:
        px = verify_landscape_pgm(pgm)
        if shot_dir is not None:
            pgm_to_png(pgm, shot_dir / name)
        return px

    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        books = root / "books"
        books.mkdir()
        txt_book = books / "01_shanhai.txt"
        epub_book = books / "02_guji.epub"
        make_sample_txt(txt_book)
        make_sample_epub(epub_book)
        # Add extra books so the 5-column landscape shelf grid looks rich
        for i in range(3, 8):
            (books / f"0{i}_sample_{i}.txt").write_text(f"第1章 示例书籍 {i}\n" + "开卷有益。\n" * 40, encoding="utf-8")
        state = root / "state"
        state.mkdir()

        # 1. Landscape Shelf + Home + Settings Root + Orientation Modal + Persisted PNDO save
        _, f_shelf = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(books), "--state-dir", str(state)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,quit"},
            root / "f_shelf",
        )
        save_shot(f_shelf[0], "02b_landscape_home.png")
        save_shot(f_shelf[-1], "02_landscape_shelf.png")

        # Open Settings via script command, tap Portrait option (x=760, y=476) to open confirm modal,
        # then cancel (x=468, y=422), then exit cleanly.
        _, f_set = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(books), "--state-dir", str(state)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,settings,tap:760:476,tap:468:422,back,window-close"},
            root / "f_set",
        )
        assert len(f_set) >= 4, len(f_set)
        save_shot(f_set[2], "01_landscape_settings.png")
        save_shot(f_set[3], "01b_landscape_orient_modal.png")

        # Confirm switching orientation persists display_orient.{a,b} (PNDO) cleanly
        state_orient = root / "state_orient"
        state_orient.mkdir()
        run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(books), "--state-dir", str(state_orient)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,settings,tap:760:476,tap:748:422,window-close"},
            root / "f_orient_confirm",
        )
        orient_files = list(state_orient.glob("display_orient.*"))
        assert orient_files, list(state_orient.iterdir())
        assert any(b"PNDO" in p.read_bytes() for p in orient_files)

        # Dedicated single-book dirs so `library,enter` opens TXT / EPUB deterministically
        txt_dir = root / "txt_only"
        txt_dir.mkdir()
        make_sample_txt(txt_dir / "01_shanhai.txt")
        epub_dir = root / "epub_only"
        epub_dir.mkdir()
        make_sample_epub(epub_dir / "02_guji.epub")

        # 2. Horizontal Dual-Column TXT (default in landscape) + Full-Width Chapter Opener + Toolbar + Typeset Panel
        # Use `tools` to open toolbar, then tap 排版 button on toolbar (slot 3 of 8 -> x=532, y=580) to open Typeset Panel!
        _, f_hdual = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(txt_dir), "--state-dir", str(root / "st_hd1")],
            {"PN_SIM_LIBRARY_SCRIPT": "library,enter,tools,tap:532:580,style-cancel,window-close"},
            root / "f_hdual",
        )
        # Frames: 0=home, 1=library, 2=opener(hdual), 3=toolbar, 4=typeset, 5=opener, 6=return_shelf
        assert len(f_hdual) >= 6, len(f_hdual)
        px_hdual = save_shot(f_hdual[2], "06_horiz_dual_opener.png")
        save_shot(f_hdual[3], "03_landscape_toolbar.png")
        px_typeset = save_shot(f_hdual[4], "04_landscape_typeset.png")
        assert px_typeset != px_hdual

        # Also capture Horizontal Dual-Column page 2 (body spread after turning) + verify previous restores p1
        _, f_hdual_p2 = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(txt_dir), "--state-dir", str(root / "st_hd2")],
            {"PN_SIM_LIBRARY_SCRIPT": "library,enter,next,previous,next,window-close"},
            root / "f_hdual_p2",
        )
        assert len(f_hdual_p2) >= 6, len(f_hdual_p2)
        px_hdual_p2 = save_shot(f_hdual_p2[-2], "06b_horiz_dual_body.png")
        assert px_hdual_p2 != px_hdual
        assert verify_landscape_pgm(f_hdual_p2[-3]) == verify_landscape_pgm(f_hdual_p2[2])

        # 3. Switch to Horizontal Single-Column (tap 单栏 x=930,y=206 -> style-apply)
        st_hs = root / "st_hs"
        _, f_hsingle = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(txt_dir), "--state-dir", str(st_hs)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,enter,styles,tap:930:206,style-apply,window-close"},
            root / "f_hsingle",
        )
        px_hsingle = save_shot(f_hsingle[-2], "05_horiz_single.png")
        assert px_hsingle != px_hdual

        # 4. Switch to Vertical Single-Column (tap 竖排 x=746,y=206 + 单栏 x=930,y=206 -> style-apply)
        st_vs = root / "st_vs"
        _, f_vsingle = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(txt_dir), "--state-dir", str(st_vs)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,enter,styles,tap:746:206,tap:930:206,style-apply,window-close"},
            root / "f_vsingle",
        )
        px_vsingle = save_shot(f_vsingle[-2], "07_vert_single.png")
        assert px_vsingle != px_hsingle

        # 5. Switch to Vertical Dual-Column Form A + Classic Woodblock Double-Line Divider (古籍双线)
        # (tap 竖排 x=746,y=206 + 双栏 x=1100,y=206 + Style tab x=360,y=546 + 古籍双线 x=900,y=626 -> style-apply -> next)
        st_vd = root / "st_vd"
        _, f_vdual = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(txt_dir), "--state-dir", str(st_vd)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,enter,styles,tap:746:206,tap:1100:206,tap:360:546,tap:900:626,style-apply,next,window-close"},
            root / "f_vdual",
        )
        assert len(f_vdual) >= 8, len(f_vdual)
        px_vdual_opener = save_shot(f_vdual[-3], "08_vert_dual_form_a.png")
        px_vdual_body = save_shot(f_vdual[-2], "08b_vert_dual_form_a_p2.png")
        assert px_vdual_opener != px_vsingle
        assert px_vdual_body != px_vdual_opener

        # 6. EPUB Horizontal Dual-Column reading + page turn + back-turn
        # EPUB shows an opening splash frame before page 1:
        # 0=home, 1=library, 2=opening splash, 3=EPUB page 1, 4=EPUB page 2, 5=EPUB back to page 1, 6=return shelf
        st_epub = root / "st_epub"
        _, f_epub = run_sim(
            sim,
            ["--orientation", "landscape-r", "--library", str(epub_dir), "--state-dir", str(st_epub)],
            {"PN_SIM_LIBRARY_SCRIPT": "library,enter,next,previous,window-close"},
            root / "f_epub",
        )
        assert len(f_epub) >= 7, len(f_epub)
        px_epub_p1 = save_shot(f_epub[3], "09_epub_horiz_dual.png")
        px_epub_p2 = save_shot(f_epub[4], "09b_epub_horiz_dual_p2.png")
        assert px_epub_p2 != px_epub_p1
        assert verify_landscape_pgm(f_epub[5]) == px_epub_p1

    print("landscape_window: 1216x684 shelf/settings/modal/toolbar/typeset + 4-combo TXT + EPUB dual-column ALL PASSED")


if __name__ == "__main__":
    main()
