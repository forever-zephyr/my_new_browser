"""Test library editing and lazy restoration in two separate browser processes."""
import ctypes
from ctypes import wintypes as wt
import json
import os
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys
from threading import Thread
import time
from windows_search import ui
from windows_extension_ui import Controls, capture, text, visible, kind

folder=Path(sys.argv[1]).resolve()
settings=folder/"data/settings.json"
activity=folder/"data/activity.json"
assert not settings.exists()
requests=[]

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        requests.append(self.path)
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.end_headers()
        self.wfile.write(b"<title>Local library</title><p>Test</p>")

def measure():
    output=subprocess.check_output(["powershell.exe","-NoProfile","-Command", """
        $procs=@(Get-Process -Name mybrowser | Where-Object { $_.Path -eq $env:BROWSER_EXE })
        $procs.Count
        ($procs | Measure-Object -Property PrivateMemorySize64 -Sum).Sum
    """],env=dict(os.environ,BROWSER_EXE=str(folder/"mybrowser.exe")))
    return list(map(int,output.split()))

def check(restored):
    app=subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"browser")
        def send(command):
            assert ui.PostMessageW(main,0x111,command,0)
        def tabs(n):
            c.wait(lambda:ui.SendMessageW(ui.GetDlgItem(main,104),0x1304,0,0)==n,"tab count "+str(n))
        def field(h,identifier,value):
            buf=ctypes.create_unicode_buffer(value)
            assert ui.SendMessageW(ui.GetDlgItem(h,identifier),0xc,0,ctypes.addressof(buf))
        def visited(url):
            return activity.exists() and url in json.loads(activity.read_bytes())["history"]
        if not restored:
            c.wait(lambda:visited(first),"record first URL")
            preference=folder/"data/automatic-updates.txt"
            assert not preference.exists()
            send(140)
            c.dismiss(c.dialog("自动更新"),7)
            assert not preference.exists()
            ref=os.environ.get("GITHUB_REF_NAME","")
            if ref.startswith("v") and "-" not in ref and not os.environ.get("MB_TEST_VERSION"):
                # This official build is newer than the currently published release.
                send(139)
                def shown():
                    dialog=ui.FindWindowW("#32770","My Browser · 更新")
                    return dialog if dialog and ui.IsWindowVisible(dialog) and ui.GetDlgItem(dialog,1) else None
                helper=c.wait(shown,"manual release check")
                pid=wt.DWORD()
                ui.GetWindowThreadProcessId(helper,ctypes.byref(pid))
                assert pid.value and pid.value!=app.pid
                labels=[text(h) for h in visible(pid.value,helper) if kind(h)=="static"]
                assert any("最新正式版" in label for label in labels),ascii(labels)
                c.dismiss(helper,1)
                print("Packaged updater reached GitHub and found no newer release",flush=True)
            send(137)
            c.wait(lambda:(folder/"data/theme.txt").is_file(),"persist dark theme")
            assert (folder/"data/theme.txt").read_text()=="dark"
            send(109)
            c.wait(lambda:json.loads(settings.read_bytes())["bookmarks"]==[first],"bookmark")
            send(105)
            tabs(2)
            field(main,107,second)
            ui.PostMessageW(ui.GetDlgItem(main,107),0x100,13,1)
            c.wait(lambda:visited(second),"record second URL")
            send(106)
            tabs(1)
            send(135)
            tabs(2)
            c.wait(lambda:requests.count("/second")==2,"reopen over HTTP")
            send(134)
            h=c.dialog("历史记录")
            field(h,541,"SECOND")
            c.wait(lambda:text(ui.GetDlgItem(h,543))==second,"case-insensitive filter")
            assert ui.SendMessageW(ui.GetDlgItem(h,542),0x18b,0,0)==1
            c.click(h,547)
            c.wait(lambda:json.loads(activity.read_bytes())["restore"],"enable restore")
            capture(h,"history")
            c.dismiss(h,2)
        else:
            tabs(2)
            c.wait(lambda:"/second" in requests,"load only selected tab")
            time.sleep(.8)
            assert "/first" not in requests,requests
            assert ui.SendMessageW(ui.GetDlgItem(main,104),0x130b,0,0)==1
            send(200)
            c.wait(lambda:"/first" in requests,"wake background tab")
            send(105)
            tabs(3)
            capture(main,"night")
            before=measure()
            send(138)
            c.dismiss(c.dialog("休眠后台标签"),7)
            assert requests.count("/first")==1
            send(138)
            c.dismiss(c.dialog("休眠后台标签"),6)
            time.sleep(2)
            after=measure()
            print("Background sleep [processes, private bytes]",before,after,flush=True)
            assert requests.count("/first")==requests.count("/second")==1
            send(201)
            c.wait(lambda:requests.count("/second")==2,"reload released tab")
            send(136)
            c.wait(lambda:(folder/"data/theme.txt").read_text()=="light","light theme")
            send(126)
            h=c.dialog("我的书签")
            assert text(ui.GetDlgItem(h,543))==first
            c.click(h,544)
            c.wait(lambda:not json.loads(settings.read_bytes())["bookmarks"],"remove bookmark")
            c.dismiss(h,2)
            send(134)
            h=c.dialog("历史记录")
            c.click(h,546)
            c.click(h,547)
            c.click(h,545)
            c.dismiss(c.dialog("清空历史"),6)
            c.wait(lambda:not json.loads(activity.read_bytes())["history"],"history cleared")
            c.dismiss(h,2)
        ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
        saved=json.loads(activity.read_bytes())
        assert saved["tabs"]==([] if restored else [first,second]),saved
        assert saved["record"]!=restored and saved["restore"]!=restored
        print("Library check passed, restored",restored,"requests",requests,flush=True)
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Handler) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        first=f"http://127.0.0.1:{server.server_port}/first"
        second=first.replace("/first","/second")
        settings.write_text(json.dumps(dict(schema=1,bookmarks=[],javascript=True,zoom=100,home=first)))
        activity.write_text('{"schema":1,"restore":true,"selected":0,"record":true,"history":[],"tabs":["file:///invalid"]}')
        check(False)
        requests.clear()
        check(True)
    finally:
        server.shutdown()
        settings.unlink(missing_ok=True)
        activity.unlink(missing_ok=True)
        (folder/"data/theme.txt").unlink(missing_ok=True)
