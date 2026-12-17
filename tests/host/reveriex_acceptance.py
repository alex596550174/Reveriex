"""Local acceptance. Never bundle book contents or fonts. Requires fontTools."""
import argparse
import io
import os
import re
import subprocess
import tempfile
import zipfile
import xml.etree.ElementTree as ET
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools import subset

parser = argparse.ArgumentParser()
parser.add_argument('probe')
parser.add_argument('book')
parser.add_argument('extension')
args = parser.parse_args()

def probe(book, *parts, **env):
    return subprocess.check_output([args.probe, str(book), *parts],
        env={**os.environ, **env}, text=True, timeout=180)

with zipfile.ZipFile(args.book) as z:
    paths = [p for p in z.namelist() if p.endswith(('.html','.xhtml')) and b'<table' in z.read(p)]
    print('table chapters',len(paths),'tables',sum(z.read(p).count(b'<table') for p in paths))
    print(probe(args.book,*paths,RV_SCAN='1'))
    for path,key in [('text/part0376.html','back53'),('text/part0376.html','back1'),('text/part0377_split_000.html','back56')]:
        el=ET.fromstring(z.read(path)).find(".//*[@id='%s']"%key)
        text=''.join(el.itertext()).strip()
        tail=re.sub(r'\s+', ' ',text)[-16:]
        print(probe(args.book,path+'#'+key,RV_VERIFY_TAIL=tail).strip(),'tail confirmed')
    rare=z.read('fonts/rare.ttf')
    cmap=set(TTFont(io.BytesIO(rare)).getBestCmap())
    resident=set(TTFont(Path(__file__).resolve().parents[2]/'assets/fonts/reverie-default.ttf').getBestCmap())
    target=next(cp for cp in sorted(cmap-resident) if cp>=0x3400)
    otf=TTFont(args.extension)
    assert target in otf.getBestCmap()
    sub=subset.Subsetter()
    sub.populate(unicodes=[target])
    sub.subset(otf)
    buf=io.BytesIO()
    otf.save(buf)
    with tempfile.TemporaryDirectory() as tmp:
        book=Path(tmp)/'probe.epub'
        for mode,data in [('valid',rare),('otf',buf.getvalue()),('corrupt',b'badfont'*10),('oversize',b'\0'*524289),('missing',None)]:
            fmt="otf" if mode=="otf" else "ttf"
            with zipfile.ZipFile(book,'w',compression=zipfile.ZIP_DEFLATED) as out:
                out.writestr('mimetype','application/epub+zip',compress_type=zipfile.ZIP_STORED)
                out.writestr('META-INF/container.xml','<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
                manifest='<item id="f" href="fonts/rare.ttf" media-type="font/ttf"/>'.replace('ttf',fmt) if data else ''
                out.writestr('book.opf','<package xmlns="http://www.idpf.org/2007/opf" xmlns:dc="http://purl.org/dc/elements/1.1/" version="3.0" unique-identifier="uid"><metadata><dc:title>Test</dc:title><dc:identifier id="uid">test</dc:identifier></metadata><manifest>'+manifest+'<item id="css" href="css/test.css" media-type="text/css"/><item id="x" href="x.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="x"/></spine></package>')
                out.writestr('css/test.css','@font-face{font-family:"ZLX-Rare";src:url(../fonts/rare.ttf)} .chapter p{text-indent:0;text-align:center} .chapter > p.test {font-family:"ZLX-Rare"; text-align:right!important}'.replace('.ttf','.'+fmt))
                out.writestr('x.xhtml','<html xmlns="http://www.w3.org/1999/xhtml"><head><link rel="stylesheet" href="css/test.css"/></head><body><div class="chapter"><p class="test" style="text-align:left">A'+chr(target)+'</p><p>'+chr(target)+'</p></div></body></html>')
                if data: out.writestr('fonts/rare.'+fmt,data)
            for ext in ['',args.extension]:
                opts={'RV_FONT':str(Path(ext).resolve())} if ext else {}
                result=probe(book,'x.xhtml',**opts)
                print(mode, bool(ext),result.splitlines()[-1])
                assert 'styled=2' in result
                assert ('rare=1 ' if mode in ('valid','otf') else 'rare=0 ') in result
                assert ('face=0 ' if mode in ('missing','oversize') else 'face=2 ') in result
