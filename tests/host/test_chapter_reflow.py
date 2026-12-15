"""改字号与多章翻页夹具 / Build identical multi-chapter reflow fixtures."""
from pathlib import Path
import struct
import zlib
import subprocess
import sys
import tempfile
from zipfile import ZipFile

titles = ["第一章 春雨", "第二章 远山"]
line = "雨过天晴，远山渐渐清晰。她停下来翻开书，读完这一段，再向前走。"
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    txt = root / "book.txt"
    txt.write_text("".join(t + "\n" + (line + "\n") * 18 for t in titles), encoding="utf-8")
    epub = root / "book.epub"
    with ZipFile(epub, "w") as z:
        z.writestr("mimetype", "application/epub+zip")
        z.writestr("META-INF/container.xml", '<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0"><rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        z.writestr("book.opf", '<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="uid"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="uid">chapter-pages</dc:identifier><dc:title>换章</dc:title><dc:language>zh</dc:language></metadata><manifest><item id="a" href="a.xhtml" media-type="application/xhtml+xml"/><item id="n" href="nav.xhtml" properties="nav" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="a"/></spine></package>')
        z.writestr("a.xhtml", '<html xmlns="http://www.w3.org/1999/xhtml"><body>' +
                   "".join(f'<h1 id="c{i}">{t}</h1>' + f"<p>{line}</p>" * 18 for i, t in enumerate(titles)) + "</body></html>")
        z.writestr("nav.xhtml", '<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><body><nav epub:type="toc"><ol>' +
                   "".join(f'<li><a href="a.xhtml#c{i}">{t}</a></li>' for i, t in enumerate(titles)) + "</ol></nav></body></html>")
    for book in (txt, epub):
        subprocess.run([sys.argv[1], str(book)], check=True)
    # 同样的章节跨两个 spine，另测单页书和没有目录的 EPUB。/ Repeat across spines and with one-page books without a TOC.
    multi = root / "split.epub"
    with ZipFile(epub) as original, ZipFile(multi, "w") as z:
        for name in ("mimetype", "META-INF/container.xml"):
            z.writestr(name, original.read(name))
        opf = original.read("book.opf").decode()
        z.writestr("book.opf", opf.replace("</manifest>", '<item id="b" href="b.xhtml" media-type="application/xhtml+xml"/></manifest>').replace("</spine>", '<itemref idref="b"/></spine>'))
        z.writestr("nav.xhtml", original.read("nav.xhtml").replace(b'a.xhtml#c1', b'b.xhtml#c1'))
        for i, name in enumerate(("a.xhtml", "b.xhtml")):
            z.writestr(name, '<html xmlns="http://www.w3.org/1999/xhtml"><body>' + f'<h1 id="c{i}">{titles[i]}</h1>' + f"<p>{line}</p>" * 18 + "</body></html>")
    subprocess.run([sys.argv[1], str(multi)], check=True)
    short = root / "short.txt"
    short.write_text("春雨。", encoding="utf-8-sig")
    single = root / "short.epub"
    with ZipFile(epub) as original, ZipFile(single, "w") as z:
        for name in ("mimetype", "META-INF/container.xml"):
            z.writestr(name, original.read(name))
        z.writestr("book.opf", original.read("book.opf").replace(b'<item id="n" href="nav.xhtml" properties="nav" media-type="application/xhtml+xml"/>', b''))
        z.writestr("a.xhtml", '<html xmlns="http://www.w3.org/1999/xhtml"><body><p>春雨。</p></body></html>')
    for book in (short, single):
        subprocess.run([sys.argv[1], str(book), "single"], check=True)

    # 两个等权节，长段跨页、中文、粗体和内嵌图片。/ Equal-weight sections with long CJK runs, bold and an inline image.

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 96, 64, 8, 0, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress((b"\0" + bytes(range(96))) * 64)) + chunk(b"IEND", b""))
    for mode in range(5):
        jump = root / f"jump{mode}.epub"
        with ZipFile(multi) as original, ZipFile(jump, "w") as z:
            for name in ("mimetype", "META-INF/container.xml", "nav.xhtml"):
                z.writestr(name, original.read(name))
            z.writestr("book.opf", original.read("book.opf").replace(
                b"</manifest>", b'<item id="pic" href="pic.png" media-type="image/png"/></manifest>'))
            z.writestr("pic.png", png)
            for i, name in enumerate(("a.xhtml", "b.xhtml")):
                z.writestr(name, '<html xmlns="http://www.w3.org/1999/xhtml"><body>'
                           + f'<h1 id="c{i}">{titles[i]}</h1><p><strong>{line*50}</strong>'
                           + f'<img src="pic.png"/>{line*54}</p></body></html>')
        subprocess.run([sys.argv[1], str(jump), f"j{mode}"], check=True)

    # 同一 XHTML 内的两个目录章共用一张跨章页。/ Two TOC chapters share a page within one XHTML resource.
    shared = root / "shared.epub"
    with ZipFile(epub) as original, ZipFile(shared, "w") as z:
        for name in ("mimetype", "META-INF/container.xml", "book.opf", "nav.xhtml"):
            z.writestr(name, original.read(name))
        z.writestr("a.xhtml", '<html xmlns="http://www.w3.org/1999/xhtml"><body>' +
                   "".join(f'<h1 id="c{i}">{t}</h1><p><strong>{line*50}</strong>{line*54}</p>'
                           for i, t in enumerate(titles)) + "</body></html>")
    subprocess.run([sys.argv[1], str(shared), "j0"], check=True)
