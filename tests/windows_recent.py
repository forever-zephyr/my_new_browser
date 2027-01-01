"""Exercise selective sleep with real restored tabs on a disposable Windows runner."""
import ctypes
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import subprocess
import sys
from threading import Thread
import time

from windows_extension_ui import Controls, kind, text, visible, capture
from windows_search import ui, send_checked

folder=Path(sys.argv[1]).resolve()
data=folder/"data"
activity=data/"activity.json"
desktop=data/"desktop.json"
cef=(folder/"libcef.dll").exists()
requests=[]

class Article(BaseHTTPRequestHandler):
    def do_GET(self):
        requests.append(self.path)
        body=b"<!doctype html><title>Article</title><p>Reading progress</p>"
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.send_header("Content-Length",str(len(body)))
        self.end_headers()
        self.wfile.write(body)

def exercise(urls,automatic=False):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"window")
        tabs=ui.GetDlgItem(main,104)
        addr=ui.GetDlgItem(main,107)
        def command(n):
            assert ui.PostMessageW(main,0x111,n,0)
        def select(i):
            command(200+i)
            c.wait(lambda:send_checked(tabs,0x130b,0,0)==i and text(addr)==urls[i],"select "+str(i))
        def history(i):
            return urls[i] in json.loads(activity.read_bytes())["history"]
        c.wait(lambda:history(0),"pinned page loaded")
        assert requests.count("/1")==0
        for i in range(1,6):
            select(i)
            c.wait(lambda:history(i),"restored page "+str(i))
        if cef:
            command(171)
            c.wait(lambda:"临时浏览" in text(main),"temporary tab")
            buf=ctypes.create_unicode_buffer(urls[6])
            assert send_checked(addr,0xc,0,ctypes.addressof(buf))
            command(108)
            c.wait(lambda:"/6" in requests,"temporary document")
        draft_index=6+int(cef)
        if automatic:
            command(172 if cef else 105)
            c.wait(lambda:send_checked(tabs,0x130b,0,0)==draft_index,"draft tab")
            buf=ctypes.create_unicode_buffer(urls[7])
            assert send_checked(addr,0xc,0,ctypes.addressof(buf))
            command(108)
            c.wait(lambda:history(7),"draft document")
            draft=ctypes.create_unicode_buffer("未提交的地址")
            assert send_checked(addr,0xc,0,ctypes.addressof(draft))
        # Make 4, 2 and 3 the latest. Only page 5 may sleep. This also checks
        # that the pinned, protected and temporary pages do not get discarded.
        for i in (4,2,3):select(i)
        def tidy(answer):
            command(174)
            prompt=c.dialog("保留最近网页")
            assert any("更早的 1 个后台网页" in text(w) for w in visible(app.pid,prompt) if kind(w)=="static")
            c.dismiss(prompt,answer)
        if automatic:
            def settings():
                command(170)
                prefs=c.dialog("浏览器设置")
                c.click(prefs,703)
                c.click(prefs,735)
                return prefs,c.dialog("自动休眠")
            prefs,idle=settings()
            assert send_checked(ui.GetDlgItem(idle,802),0xf0,0,0)==1
            c.click(idle,803)
            c.dismiss(idle,2)
            assert "sleepMinutes" not in json.loads(desktop.read_bytes())
            c.click(prefs,735)
            idle=c.dialog("自动休眠")
            c.click(idle,803)
            c.wait(lambda:send_checked(ui.GetDlgItem(idle,803),0xf0,0,0)==1,"one minute")
            capture(idle,"idle-sleep")
            start=time.monotonic()
            c.dismiss(idle,1)
            assert json.loads(desktop.read_bytes())["sleepMinutes"]==1
            c.dismiss(prefs,1)
            def memory():
                output=subprocess.check_output(["powershell.exe","-NoProfile","-Command",
                    "$p=@(Get-Process mybrowser | Where-Object { $_.Path -eq $env:BROWSER_EXE }); "
                    "$p.Count; ($p | Measure-Object PrivateMemorySize64 -Sum).Sum"],
                    env=dict(os.environ,BROWSER_EXE=str(folder/"mybrowser.exe")),timeout=15)
                return list(map(int,output.split()))
            def sleeping():
                command(149)
                manager=c.dialog("标签页资源")
                items=ui.GetDlgItem(manager,631)
                asleep=[]
                for i in range(draft_index+1):
                    line=ctypes.create_unicode_buffer(512)
                    assert 0<send_checked(items,0x18a,i,0)<len(line)
                    send_checked(items,0x189,i,ctypes.addressof(line))
                    if line.value.startswith("已休眠"):asleep.append(i)
                c.dismiss(manager,2)
                return asleep
            before=memory()
            time.sleep(max(0,start+50-time.monotonic()))
            assert sleeping()==[],"released before threshold"
            time.sleep(max(0,start+63-time.monotonic()))
            c.wait(lambda:sleeping()==[5],"automatic sleep at one minute")
            print("Verified real automatic sleep, private bytes before and after",before,memory(),flush=True)
            prefs,idle=settings()
            assert send_checked(ui.GetDlgItem(idle,803),0xf0,0,0)==1
            c.click(idle,802)
            c.dismiss(idle,1)
            c.dismiss(prefs,1)
            assert "sleepMinutes" not in json.loads(desktop.read_bytes())
            command(200+draft_index)
            c.wait(lambda:text(addr)==draft.value,"protected draft")
            assert requests.count("/7")==1
            select(3)
            command(300+draft_index)
            c.wait(lambda:send_checked(tabs,0x1304,0,0)==draft_index,"close draft tab")
            for i in (4,2,3):select(i)
            print("Verified automatic sleep preserves address drafts",flush=True)
        else:
            tidy(7)
            tidy(6)
        time.sleep(1)
        command(174)
        c.notice("保留最近网页","没有可休眠")
        for i in (0,1,4,2,3):select(i)
        if cef:select(6)
        select(5)
        c.wait(lambda:requests.count("/5")==2,"released page reload")
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
        assert [requests.count("/"+str(i)) for i in range(7)]==[1,1,1,1,1,2,int(cef)],requests
        saved=json.loads(activity.read_bytes())
        assert saved["tabs"]==urls[:6] and saved["pinned"]==[0] and urls[6] not in saved["history"]
        print("Verified selective sleep, cancellation, tab order, protection, reload and session",cef,flush=True)
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Article) as normal, ThreadingHTTPServer(("127.0.0.1",0),Article) as keep:
    for server in (normal,keep):
        Thread(target=server.serve_forever,daemon=True).start()
    protected=f"http://127.0.0.1:{keep.server_port}"
    urls=[f"http://127.0.0.1:{normal.server_port}/{i}" for i in range(8)]
    urls[1]=protected+"/1"
    assert not activity.exists() and not desktop.exists() and not (data/"settings.json").exists()
    try:
        activity.write_text(json.dumps(dict(schema=1,restore=True,selected=0,record=True,history=[],
                                            tabs=urls[:6],pinned=[0])))
        desktop.write_text(json.dumps(dict(schema=1,sites=[],folders={},bookmarkBar=False,
                                           showSites=True,plain=False,protectedSites=[protected])))
        exercise(urls)
        requests.clear()
        activity.write_text(json.dumps(dict(schema=1,restore=True,selected=0,record=True,history=[],
                                            tabs=urls[:6],pinned=[0])))
        exercise(urls,True)
    finally:
        normal.shutdown()
        keep.shutdown()
        activity.unlink(missing_ok=True)
        desktop.unlink(missing_ok=True)
