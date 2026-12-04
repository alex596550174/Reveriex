"""SDL设置页：翻页开关保存与重开、子页跳转。 / SDL settings page: page-turn switches saved across restarts and sub-page jumps."""
import os,pathlib,subprocess,sys,tempfile
with tempfile.TemporaryDirectory() as folder:
    root=pathlib.Path(folder);books=root/'books';books.mkdir();(books/'a.txt').write_text('设置窗口测试。\n'*200,encoding='utf-8')
    state=root/'state';state.mkdir();fonts=root/'fonts';fonts.mkdir()
    def run(script,*extra):
        r=subprocess.run([sys.argv[1],'--library',str(books),'--state-dir',str(state),*extra],env=dict(os.environ,SDL_VIDEODRIVER='dummy',PN_SIM_LIBRARY_SCRIPT="library,"+script+",window-close"),capture_output=True,text=True,timeout=120)
        assert r.returncode==0,(r.stdout,r.stderr)
        assert 'used=0 live=0' in r.stdout,r.stdout
        return r.stdout
    # 从当前手势页配置翻页方式并检查持久记录。/ Set turn methods through the current gesture pages and check the journal.
    out=run('settings,tap:100:660,tap:200:390,tap:560:170,back,tap:200:480,tap:150:1020,back,back,back')
    assert 'settings command=498 status=0' in out and 'settings command=486 status=0' in out,out
    assert 'settings closed request=0' in out and list(state.glob('gestures.[ab]')),out
    # 日期页在关于页内，PC联网按钮禁用，返回层级不跳回书架。 / The date page is inside About; PC network action is disabled and Back preserves hierarchy.
    out=run('settings,tap:100:950,tap:100:750,tap:100:740,back,back,back,quit')
    assert 'settings command=29 status=0' in out and 'settings command=30' not in out and 'settings command=31' not in out,out
    assert out.count('settings command=1 status=0')==3,out
    # WiFi网络：屏幕键盘输入名称ab与密码12345678；PC不能测试连接，选择仍然保存后写入状态目录。/ WiFi: type the name ab and password 12345678; the PC cannot test the connection, so saving anyway writes the state directory.
    out=run('settings,tap:100:850,tap:510:571,tap:78:948,tap:403:1044,tap:550:632,tap:46:756,tap:111:756,tap:176:756,tap:241:756,tap:306:756,tap:371:756,tap:436:756,tap:501:756,tap:550:632,tap:300:536,back,back,quit')
    assert 'settings command=37 status=0' in out and 'settings command=225 status=0' in out and 'settings command=226 status=0' in out and out.count('settings command=40 status=0')==2 and 'settings wifi_test status=0' in out and 'settings command=48 status=0' in out,out
    assert (state/'network.a').exists() or (state/'network.b').exists(),out
    # 不能关掉全部翻页方式。/ All page-turn methods cannot be switched off.
    out=run('settings,tap:100:660,tap:200:570,tap:580:230,back,back,back')
    assert 'settings command=441 status=4' in out,out
    # 子页：字体管理在给出--font-dir时打开。/ Sub-page: font management opens when --font-dir is given.
    # 字体管理返回设置页（不是书架），再返回才到书架。/ Back from font management returns to Settings, not the shelf; one more Back reaches the shelf.
    out=run('settings,tap:100:220,back,back,quit','--font-dir',str(fonts));assert 'settings closed request=3' in out and 'font_manage command=1 status=0 screen=0 active=0' in out and 'settings closed request=0' in out.split('font_manage command=1')[1],out
    # 验证刷新周期、锁屏恢复和从持久配置读取新档位。/ Verify refresh policies, lock/wake and persisted levels.
    out=run('settings,tap:100:740,tap:100:240,back,back,library,enter,next,previous,lock,lock,back')
    assert 'settings command=13 status=0 flags=208' in out and 'lock_preview wake status=0' in out,out
    out=run('settings,tap:100:740,tap:560:240,back,back')
    assert 'settings open status=0 flags=208' in out and 'settings command=14 status=0 flags=224' in out,out
    # 上下两分方案重开后可在下半屏前翻，在上半屏回到起点。/ Test the persisted top/bottom tap scheme on real reader pages.
    out=run('settings,tap:100:660,tap:200:480,tap:500:250,back,back,back')
    assert 'settings command=481 status=0' in out,out
    out=run('enter,tap:340:900,tap:340:200,back')
    assert out.count('library_turn pointer=1 status=0')==2 and 'library_confirmed offset=0' in out.split('library_turn pointer=1 status=0')[2],out
    out=run('settings,tap:100:660,tap:200:480,tap:160:250,back,back,back')
    assert 'settings command=480 status=0' in out,out
    # 中键与手势分别锁屏，书签手势存入后可以直接在正文打开书签列表。/ Lock via both bindings and inspect the bookmark directly from the body.
    out=run('settings,tap:100:660,tap:200:390,tap:342:500,tap:342:710,tap:342:700,tap:342:968,back,back,back')
    assert 'settings command=426 status=0' in out and 'settings command=430 status=0' in out,out
    out=run('enter,press:340:800,release:340:440,bookmarks,mark-back,press:340:420,release:340:810,enter,key-middle-long,enter,back')
    assert 'bookmark_ui open status=0 mode=1 count=1' in out and out.count('lock_preview wake status=0')==2,out
    # 同一组绑定在四个一级页的真实触控入口生效。/ Exercise both bindings on each root using ordinary pointer events.
    run('settings,tap:100:660,tap:200:390,tap:342:500,tap:342:842,tap:342:700,tap:342:968,back,back,back')
    for tab,view in ((80,16),(255,17),(428,11),(596,8)):
        out=run(f'tap:{tab}:1150,press:340:800,release:340:440,press:340:420,release:340:810,enter,press:340:800,release:340:440')
        refresh=[line for line in out.splitlines() if line.startswith('root full refresh')]
        assert refresh==[f'root full refresh view={view} status=0']*2,out
        assert out.count('lock_preview status=0')==1 and out.count('lock_preview wake status=0')==1,out
print('settings window: gesture persistence, vertical taps, refresh levels, lock/wake, all-off refusal and sub-page navigation passed')
