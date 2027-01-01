"""Check the native settings center on an isolated Windows Actions desktop."""
import ctypes
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import sys
from threading import Thread
import time
from windows_search import ui
from windows_extension_ui import Controls,kind,text,visible,capture

folder=Path(sys.argv[1]).resolve()
cef=sys.argv[2]=="cef"
data=folder/"data"
hits=[]
login_defaults={}
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        hits.append(self.path)
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.end_headers()
        self.wfile.write(b"<title>Startup preference</title><p>configured</p>")

def saved(name):
    path=data/(name+".json")
    return json.loads(path.read_bytes()) if path.exists() else {}

def exercise(mode,home):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"window")
        def send(cmd):
            assert ui.PostMessageW(main,0x111,cmd,0)
        def prefs():
            send(170)
            return c.dialog("浏览器设置")
        def check(id):
            return bool(ui.SendMessageW(ui.GetDlgItem(h,id),0xf0,0,0))
        def section(n,field):
            c.click(h,n)
            c.wait(lambda:ui.IsWindowVisible(ui.GetDlgItem(h,field)),f"section {n}")
        if mode=="home":
            c.wait(lambda:hits.count("/configured")==2,"saved home on restart")
            assert text(ui.GetDlgItem(main,107))==home
        else:
            assert ui.IsWindowVisible(ui.GetDlgItem(main,124))
            h=prefs()
            assert check(710) and not check(711) and not check(712)
            if mode=="initial":
                capture(h,"preferences")
                def edit(url):
                    buf=ctypes.create_unicode_buffer(url)
                    assert ui.SendMessageW(ui.GetDlgItem(h,714),0xc,0,ctypes.addressof(buf))
                    c.click(h,715)
                edit("file:///invalid")
                c.notice("无法保存设置","完整首页网址")
                assert not saved("settings")
                edit(home)
                c.wait(lambda:saved("settings").get("home")==home,"save home")
                assert check(710) and saved("activity")["startup"]=="local"
                c.click(h,712)
                c.wait(lambda:saved("activity")["restore"],"enable restore")
                c.click(h,710)
                c.wait(lambda:not saved("activity")["restore"],"prefer local")
                section(702,722)
                assert not check(720)
                theme=data/"theme.txt"
                for dark in (True,False):
                    c.click(h,720)
                    c.wait(lambda:check(720)==dark and theme.exists() and
                           theme.read_text()==("dark" if dark else "light"),"persist theme")
                    if dark:capture(h,"settings-night")
                for i in (721,722,723):
                    c.click(h,i)
                c.wait(lambda:saved("desktop").get("plain") and not saved("desktop")["showSites"],"appearance")
                assert saved("desktop")["bookmarkBar"]
                section(703,731)
                assert bool(ui.IsWindowVisible(ui.GetDlgItem(h,730)))==cef
                assert bool(ui.IsWindowVisible(ui.GetDlgItem(h,733)))==cef
                if cef:
                    assert not check(733)
                    c.click(h,733)
                    c.wait(lambda:saved("desktop").get("reuseSiteProcesses"),"save same-site reuse")
                    capture(h,"performance")
                    c.click(h,730)
                    c.wait(lambda:saved("desktop").get("lazyBackground"),"memory saver")
                section(704,740)
                assert bool(ui.IsWindowVisible(ui.GetDlgItem(h,741)))==cef
                for field in (744,745):
                    assert bool(ui.IsWindowVisible(ui.GetDlgItem(h,field)))==cef
                    if cef:
                        assert ui.IsWindowEnabled(ui.GetDlgItem(h,field))
                        login_defaults[field]=check(field)
                        c.click(h,field)
                        c.wait(lambda:check(field)!=login_defaults[field],"change Chromium boolean")
                if cef:capture(h,"login-preferences")
                c.click(h,740)
                c.wait(lambda:not saved("activity")["record"],"disable history")
                section(705,750)
                assert not check(750) and bool(ui.IsWindowVisible(ui.GetDlgItem(h,753)))==cef
                c.click(h,750)
                c.dismiss(c.dialog("自动更新"),7)
                c.wait(lambda:not check(750),"decline auto update")
                assert not (data/"automatic-updates.txt").exists()
                section(703,731)
                c.dismiss(h,734)
                c.notice("保留最近网页","没有可休眠")
                h=prefs()
                section(703,731)
                c.dismiss(h,731)
                c.dismiss(c.dialog("标签页资源"),2)
                assert not hits,hits
            else:
                assert text(ui.GetDlgItem(h,714))==home
                section(702,722)
                assert not check(720) and check(721) and check(722) and not check(723)
                if cef:
                    section(703,733)
                    assert check(733) and check(730)
                    c.click(h,733)
                    c.wait(lambda:"reuseSiteProcesses" not in saved("desktop"),"restore default process policy")
                    assert saved("desktop")["lazyBackground"]
                section(704,740)
                assert not check(740)
                for field,default in login_defaults.items():
                    assert check(field)!=default,("preference did not survive restart",field)
                    c.click(h,field)
                    c.wait(lambda:check(field)==default,"restore Chromium boolean")
                assert set(saved("settings"))=={"schema","bookmarks","javascript","zoom","home"}
                if cef:print("Verified login preference toggles persist outside shared settings",flush=True)
                section(701,711)
                c.click(h,711)
                c.wait(lambda:saved("activity").get("startup")=="home","choose home")
                c.dismiss(h,1)
                assert not hits,hits
                send(103)
                c.wait(lambda:hits.count("/configured")==1,"toolbar home")
        time.sleep(.4)
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
        assert saved("activity")["history"]==[] and saved("activity")["tabs"]==[]
        print("Verified settings",mode,hits,flush=True)
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    files=[data/(n+".json") for n in ("desktop","settings","activity")]
    assert not any(p.exists() for p in files)
    try:
        for mode in ("initial","local","home"):
            exercise(mode,f"http://127.0.0.1:{server.server_port}/configured")
    finally:
        server.shutdown()
        for p in files:p.unlink(missing_ok=True)
