"""Test library editing and lazy restoration in two separate browser processes."""
import ctypes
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
        self.wfile.write(b"<title>Local library</title><p>Needle one and NEEDLE two.</p>")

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
            # F3 must work in a native control even if a page does not handle keys.
            ui.SendMessageW(ui.GetDlgItem(main,107),0x100,0x72,1)
            find=c.wait(lambda:next((h for h in visible(app.pid,main)
                if kind(h)=="#32770" and ui.GetDlgItem(h,561)),None),"find strip")
            field(find,561,"needle")
            def result(expected):
                try:
                    c.wait(lambda:text(ui.GetDlgItem(find,562))==expected,ascii(expected))
                except AssertionError:
                    print("Find result",ascii(text(ui.GetDlgItem(find,562))),flush=True)
                    raise
            result("1 / 2")
            ui.SendMessageW(ui.GetDlgItem(find,561),0x100,13,1)
            result("2 / 2")
            c.click(find,563)
            result("1 / 2")
            capture(main,"find")
            # Use keyboard input on this disposable Actions desktop, with the
            # find field focused. A plain Escape must still dismiss it later.
            send(143)
            field_handle=ui.GetDlgItem(find,561)
            def focused():
                buf=ctypes.create_string_buffer(128)
                ctypes.c_ulong.from_buffer(buf).value=8+6*ctypes.sizeof(ctypes.c_void_p)+16
                tid=ui.GetWindowThreadProcessId(main,None)
                return ui.GetGUIThreadInfo(tid,buf) and ctypes.c_void_p.from_buffer(buf,8+ctypes.sizeof(ctypes.c_void_p)).value==field_handle
            ui.SetForegroundWindow(ctypes.c_void_p(main))
            c.wait(focused,"find field focus")
            try:
                ui.keybd_event(0x10,0,0,0)
                ui.keybd_event(0x1b,0,0,0)
            finally:
                ui.keybd_event(0x1b,0,2,0)
                ui.keybd_event(0x10,0,2,0)
            manager=c.dialog("标签页资源")
            assert ui.IsWindowVisible(find) and text(field_handle)=="needle"
            c.dismiss(manager,2)
            c.wait(focused,"restore find field focus")
            print("Verified Shift+Escape while finding and restored focus",flush=True)
            field(find,561,"absent-word")
            result("无匹配")
            ui.SendMessageW(ui.GetDlgItem(find,561),0x100,27,1)
            c.wait(lambda:not ui.IsWindow(find),"dismiss find strip")
            print("Verified F3, match count, next, previous, miss and Escape",flush=True)
            preference=folder/"data/automatic-updates.txt"
            assert not preference.exists()
            send(140)
            c.dismiss(c.dialog("自动更新"),7)
            c.wait(lambda:ui.IsWindowEnabled(main),"return from opt-in prompt")
            assert not preference.exists()
            ref=os.environ.get("GITHUB_REF_NAME","")
            if ref.startswith("v") and "-" not in ref and not os.environ.get("MB_TEST_VERSION"):
                # This official build is newer than the currently published release.
                ui.SendMessageW(main,0x111,139,0)
                c.notice("My Browser · 更新","最新正式版")
                print("Packaged updater reached GitHub and found no newer release",flush=True)
            send(137)
            c.wait(lambda:(folder/"data/theme.txt").is_file(),"persist dark theme")
            assert (folder/"data/theme.txt").read_text()=="dark"
            # A settings repaint must not overwrite an address draft or its selection.
            address=ui.GetDlgItem(main,107)
            field(main,107,"本地草稿")
            ui.SendMessageW(address,0xb1,1,3)
            send(109)
            c.wait(lambda:json.loads(settings.read_bytes())["bookmarks"]==[first],"bookmark")
            assert text(address)=="本地草稿"
            assert ui.SendMessageW(address,0xb0,0,0)==(3<<16)|1
            send(105)
            tabs(2)
            send(200)
            c.wait(lambda:text(address)=="本地草稿","per-tab omnibox draft")
            ui.SendMessageW(address,0x100,27,1)
            assert text(address)==first
            send(201)
            c.wait(lambda:text(address)=="","blank new tab")
            field(main,107,second)
            ui.PostMessageW(ui.GetDlgItem(main,107),0x100,13,1)
            try:
                c.wait(lambda:visited(second),"record second URL")
            except AssertionError:
                print("Local fixture after timeout",requests,ascii(text(address)),activity.read_bytes(),flush=True)
                raise
            strip=ui.GetDlgItem(main,104)
            def drag(x,y):
                ui.SendMessageW(strip,0x201,1,(20<<16)|x)
                ui.SendMessageW(strip,0x200,1,(20<<16)|y)
                ui.SendMessageW(strip,0x202,0,(20<<16)|y)
            drag(275,60)
            assert ui.SendMessageW(strip,0x130b,0,0)==0 and text(address)==second
            drag(60,275)
            assert ui.SendMessageW(strip,0x130b,0,0)==1 and text(address)==second
            print("Verified address draft, selection and native tab drag",flush=True)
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
            # Both fixture URLs share an origin. Protecting it blocks bulk
            # release and disabling protection restores the normal workflow.
            def resources():
                send(149)
                dialog=c.dialog("标签页资源")
                listing=ui.GetDlgItem(dialog,631)
                assert ui.SendMessageW(listing,0x18b,0,0)==3
                ui.SendMessageW(listing,0x186,1,0)
                ui.SendMessageW(dialog,0x111,(1<<16)|631,listing)
                return dialog
            manager=resources()
            c.wait(lambda:ui.IsWindowEnabled(ui.GetDlgItem(manager,633)),"background release available")
            c.click(manager,632)
            c.wait(lambda:not ui.IsWindowEnabled(ui.GetDlgItem(manager,633)),"protected page blocked")
            desktop=folder/"data/desktop.json"
            assert json.loads(desktop.read_bytes())["protectedSites"]==[first.rsplit("/",1)[0]]
            if (folder/"libcef.dll").exists():
                def measured():
                    listing=ui.GetDlgItem(manager,631)
                    size=ui.SendMessageW(listing,0x18a,1,0)
                    assert 0<size<32768
                    line=ctypes.create_unicode_buffer(size+1)
                    ui.SendMessageW(listing,0x189,1,ctypes.addressof(line))
                    assert len(line.value.split("\t"))==3,ascii(line.value)
                    if " MiB " not in line.value:return False
                    return int(line.value.split(" MiB ")[0].split()[-1])
                size=c.wait(measured,"positive CEF main task memory")
                print("Observed task footprint MiB",size,flush=True)
            capture(manager,"resources")
            c.dismiss(manager,2)
            send(138)
            c.dismiss(c.dialog("休眠后台标签"),6)
            time.sleep(.5)
            send(201)
            c.wait(lambda:text(ui.GetDlgItem(main,107))==second,"still available without reload")
            time.sleep(.5)
            assert requests.count("/second")==1
            send(202)
            c.wait(lambda:ui.SendMessageW(ui.GetDlgItem(main,104),0x130b,0,0)==2,"select local tab")
            manager=resources()
            assert not ui.IsWindowEnabled(ui.GetDlgItem(manager,633))
            c.click(manager,632)
            c.wait(lambda:ui.IsWindowEnabled(ui.GetDlgItem(manager,633)),"remove protection")
            assert "protectedSites" not in json.loads(desktop.read_bytes())
            c.dismiss(manager,2)
            desktop.unlink()
            print("Verified resource dialog, protected origin and bulk skip",flush=True)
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
