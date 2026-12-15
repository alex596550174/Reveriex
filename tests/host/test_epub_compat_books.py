"""逐本验证目录、显示回执与真实章节；固定版式和 SVG 也必须能翻到末章。
Verify TOC targets and presented chapter paths for the compatibility corpus, including fixed layout and SVG."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from urllib.parse import unquote
from xml.etree import ElementTree as ET
from zipfile import ZipFile

dump, capture = sys.argv[1:]
root = Path(__file__).resolve().parents[2]
books = sorted((root / "tests/fixtures/epub-compat/article").glob("*.epub"))
assert len(books) == 16

def targets(book):
    with ZipFile(book) as archive:
        container = ET.fromstring(archive.read("META-INF/container.xml"))
        package = Path(container.find(".//{*}rootfile").get("full-path"))
        opf = ET.fromstring(archive.read(package.as_posix()))
        items = {item.get("id"): item for item in opf.find("{*}manifest")}
        spine = opf.find("{*}spine")
        linear = [(package.parent / unquote(items[ref.get("idref")].get("href"))).as_posix()
                  for ref in spine if ref.get("linear") != "no"]
        nav = next((item for item in items.values() if "nav" in item.get("properties", "").split()), None)
        source = nav if nav is not None else items[spine.get("toc")]
        toc_path = package.parent / source.get("href")
        toc = ET.fromstring(archive.read(toc_path.as_posix()))
        if nav is not None:
            listing = next(node for node in toc.findall(".//{*}nav")
                           if "toc" in node.get("{http://www.idpf.org/2007/ops}type", "").split())
            links = [a.get("href") for a in listing.findall(".//{*}a")]
        else:
            links = [el.get("src") for el in toc.findall(".//{*}content")]
        return linear, [(toc_path.parent / unquote(link.partition("#")[0])).as_posix() for link in links]

with tempfile.TemporaryDirectory() as folder:
    frame = Path(folder) / "frame.pgm"
    for book in books:
        linear, links = targets(book)
        model = json.loads(subprocess.check_output([dump, book, "--toc"], timeout=30))
        assert [item["path"] for item in model["toc"]] == links
        actions = [(1, {}, linear[0]), (2, {}, linear[1])]
        actions.extend((1, {"PN_EPUB_APP_TOC": str(i)}, path) for i, path in enumerate(links))
        for page, extra, path in actions:
            result = subprocess.run([capture, book, root / "assets/fonts/read-pico-reading.ttf",
                                     str(page), frame, "36"], env={**os.environ, **extra},
                                    capture_output=True, text=True, encoding="utf8", timeout=50, check=True)
            assert f"path={path} element=" in result.stdout and "used=0 live=0" in result.stderr, (book, result)
            pixels = frame.read_bytes().split(b"\n", 3)[3]
            assert len(pixels) == 684 * 1216 and min(pixels[100*684:1100*684]) < 128, (book, path)
            if path.endswith(".svg"):
                # 实际画出跨越页面左右的星图，不能以单行占位通过。/ Require the wide star diagram, not a one-line placeholder.
                dark = [i % 684 for i, value in enumerate(pixels[120*684:460*684]) if value < 100]
                assert dark and max(dark) - min(dark) > 300, (book, path)

    # 同一状态目录中交替重开，检查旧书默认值和独立存储。/ Reopen alternating books in one state directory and check independent defaults.
    state = Path(folder) / "state"
    state.mkdir()
    for index, expected, change in [(0, 0, None), (0, 1, "simple"), (1, 0, None), (0, 1, None),
                                     (0, 0, "full"), (1, 0, None), (0, 0, None)]:
        env = dict(os.environ, PN_CAPTURE_EXPECT_SIMPLE=str(expected))
        if change:
            env["PN_CAPTURE_STYLE"] = change
        subprocess.run([capture, books[index], root / "assets/fonts/read-pico-reading.ttf",
                        "1", frame, "36", state], env=env, check=True, timeout=50)
