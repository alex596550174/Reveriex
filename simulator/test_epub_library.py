"""混合书架、EPUB续读/历史和内容改变。 / Mixed shelf, EPUB restore/history and changed content."""
import pathlib,tempfile,zipfile,subprocess,sys,os,re,hashlib
with tempfile.TemporaryDirectory() as folder:
 root=pathlib.Path(folder);books=root/'books';books.mkdir();book=books/'a.epub';state=root/'state'
 (books/'b.txt').write_text('阅读测试。\\n'*200,encoding='utf-8')
 with zipfile.ZipFile(book,'w',compression=zipfile.ZIP_DEFLATED) as z:
  z.writestr('mimetype','application/epub+zip',compress_type=zipfile.ZIP_STORED)
  z.writestr('META-INF/container.xml','<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OPS/book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
  z.writestr('OPS/book.opf','<package xmlns="http://www.idpf.org/2007/opf" xmlns:d="http://purl.org/dc/elements/1.1/" version="2.0" unique-identifier="uid"><metadata><d:title>测试书</d:title><d:identifier id="uid">test</d:identifier></metadata><manifest><item id="a" href="a.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="a"/></spine></package>')
  z.writestr('OPS/a.xhtml','<html xmlns="http://www.w3.org/1999/xhtml"><body>'+''.join(f'<p>阅读位置 {i:04d}，混合书架测试保留原文位置。</p>' for i in range(200))+'</body></html>')
 def run(script):
  r=subprocess.run([sys.argv[1],'--library',str(books),'--state-dir',str(state)],env=dict(os.environ,SDL_VIDEODRIVER='dummy',PN_SIM_LIBRARY_SCRIPT="library,"+script),capture_output=True,text=True,timeout=40)
  assert r.returncode==0,(r.stdout,r.stderr)
  assert 'used=0 live=0' in r.stdout,r.stdout
  return r
 r=run('enter,next,back,continue,back,quit')
 positions=re.findall(r'epub_library_position path=(\S+) element=(\d+) run=(\d+) offset=(\d+)',r.stdout)
 assert len(positions)==2 and positions[0]!=positions[1],r.stdout
 assert r.stdout.count('library_open name=a.epub')==2 and 'recent_identity status=0' in r.stdout,r.stdout
 r=run('continue,back,quit');assert re.findall(r'epub_library_position path=(\S+) element=(\d+) run=(\d+) offset=(\d+)',r.stdout)==[positions[1]],r.stdout
 r=run('enter,back,tap:300:500,next,back,tap:100:500,back,quit')
 assert r.stdout.count('library_open name=a.epub')==2 and 'library_open name=b.txt' in r.stdout,r.stdout
 before={p.name:p.read_bytes() for p in state.iterdir() if p.is_file()}
 with zipfile.ZipFile(book) as z:entries={n:z.read(n) for n in z.namelist()}
 entries['OPS/a.xhtml']=entries['OPS/a.xhtml'].replace('阅读位置'.encode(),'位置改变'.encode(),1)
 with zipfile.ZipFile(book,'w') as z:
  for n,data in entries.items():z.writestr(n,data,compress_type=zipfile.ZIP_STORED)
 r=run('continue,quit')
 assert 'recent_identity status=7' in r.stdout and 'library_open name=a.epub' not in r.stdout,r.stdout
 assert before=={p.name:p.read_bytes() for p in state.iterdir() if p.is_file()}
 print('EPUB library: mixed shelf, real reading/continue/process restore, recent identity and changed source rejection passed')

 # 从排版面板和工具栏实际点按。/ Click through the panel and toolbar in SDL.
 panel='enter,tools,tap:570:988,tap:500:418,'
 out=run(panel+'tap:606:992,tap:470:1144,window-close').stdout
 assert 'style_ui command=41 status=0' in out and 'style_ui command=2 status=3 active=1' in out,out
 entries['OPS/a.xhtml']=b'<html xmlns="http://www.w3.org/1999/xhtml"><body><img src="a.png"/></body></html>'
 entries['OPS/a.png']=(pathlib.Path(__file__).resolve().parents[1]/'tests/fixtures/image-black.png').read_bytes()
 with zipfile.ZipFile(book,'w') as z:
  for name,data in entries.items():z.writestr(name,data)
 out=run('enter,tools,tap:65:65,tools,tap:570:988,tap:500:418,tap:610:776,tap:420:985,tap:245:1030,tap:410:1030,tap:540:1030,tap:85:665,tap:490:1150,window-close').stdout
 for command in [649,640,642,644,645,650,2]:
  assert f'style_ui command={command} status=0' in out,out
 assert out.count('toolbar open status=0')==2,out
 print('Comic controls: toolbar, no-image notice and independent options passed')
