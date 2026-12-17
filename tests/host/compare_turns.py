# SPDX-License-Identifier: Apache-2.0
"""Run the same fixture with two bench_turns binaries. The first is the pre-change build."""
from pathlib import Path
import csv
import statistics
import subprocess
import sys
import tempfile
import zipfile


def fixture(p):
    txt = ''.join('第%d行，' % i+'山间的河流绕过青石古桥，水面上落满月光。'*6+'\n' for i in range(800))
    (p/'book.txt').write_text(txt)
    with zipfile.ZipFile(p/'book.epub','w') as z:
        z.writestr('mimetype','application/epub+zip')
        z.writestr('META-INF/container.xml','<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0"><rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        z.writestr('book.opf','<package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="bid"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="bid">test</dc:identifier><dc:title>test</dc:title><dc:language>zh</dc:language></metadata><manifest><item id="a" href="a.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="a"/></spine></package>')
        z.writestr('a.xhtml','<html xmlns="http://www.w3.org/1999/xhtml"><head><title>book</title></head><body>'+''.join('<p>'+line+'</p>' for line in txt.splitlines()[:260])+'</body></html>',compress_type=8)


def compare(d, fmt, old, new, case):
    samples = [[], []]
    reference = None
    for run in range(5):
        for k in ([0, 1] if run % 2 == 0 else [1, 0]):
            state = d / f"{fmt}-{case}-{run}-{k}"
            state.mkdir()
            result = subprocess.check_output(
                [sys.argv[k+1], d / f"book.{fmt}", state, str((old, new)[k]), "40"],
                text=True)
            rows = list(csv.DictReader(result.splitlines()))
            assert len(rows) == 40
            checks = [row["checksum"] for row in rows]
            if reference is None:
                reference = checks
            assert reference == checks, (fmt, case, run, k)
            samples[k].extend(rows)
    for k, rows in enumerate(samples):
        fg = sorted(int(r["foreground_us"]) for r in rows)
        idle = statistics.median(int(r["idle_us"]) for r in rows)
        ready = sum(int(r["completed"]) for r in rows[39::40])
        print(fmt, case, ("base", "new")[k], "idle median", idle,
              "foreground median", statistics.median(fg), "P95", fg[189], "completed", ready)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        fixture(root)
        for kind in ("txt", "epub"):
            compare(root, kind, 1 if kind == "txt" else 32, 128, "single")
            compare(root, kind, 0, 0, "none")
            compare(root, kind, 128, 128, "equal")

