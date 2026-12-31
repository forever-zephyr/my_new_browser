"""Check native tab search and local suggestions with a fresh, offline test profile."""
import ctypes
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import sys
from threading import Thread
import time
from windows_search import ui
from windows_extension_ui import Controls, kind, text, visible, capture

requests=[]

class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        requests.append(self.path)
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.end_headers()
        self.wfile.write(b"<title>Switchable garden</title><p>Local content</p>")

def check(folder,base):
    settings=folder/"data/settings.json"
    activity=folder/"data/activity.json"
    assert not settings.exists() and not activity.exists()
    settings.write_text(json.dumps(dict(schema=1,bookmarks=[base+"/saved-only"],javascript=True,zoom=100,
                                        home="https://example.org/")))
    history=dict(schema=1,restore=False,selected=0,tabs=[],record=False,history=[base+"/hidden-only"])
    activity.write_text(json.dumps(history))
    app=subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder)
    try:
        c=Controls(app,None)
        h=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"main window")
        address=ui.GetDlgItem(h,107)
        tabs=ui.GetDlgItem(h,104)
        def field(edit,s):
            buf=ctypes.create_unicode_buffer(s)
            assert ui.SendMessageW(edit,0xc,0,ctypes.addressof(buf))
        def send(id):
            ui.SendMessageW(h,0x111,id,0)
        def key(code):
            ui.SendMessageW(address,0x100,code,1)
        def results():
            dropdown=ui.GetDlgItem(h,600)
            return ui.SendMessageW(dropdown,0x18b,0,0) if dropdown and ui.IsWindowVisible(dropdown) else 0
        c.wait(lambda:ui.IsWindowVisible(ui.GetDlgItem(h,124)),"bookmarks must not replace the local start page")
        desktop=folder/"data/desktop.json"
        c.click(h,147)
        edit=c.dialog("自定义新标签页")
        field(ui.GetDlgItem(edit,582),"本地收藏")
        field(ui.GetDlgItem(edit,583),base+"/shortcut")
        c.click(edit,585)
        c.wait(lambda:desktop.exists() and len(json.loads(desktop.read_bytes())["sites"])==1,"create shortcut")
        field(ui.GetDlgItem(edit,582),"测试站点")
        c.click(edit,585)
        c.wait(lambda:json.loads(desktop.read_bytes())["sites"][0]["name"]=="测试站点","rename shortcut")
        c.click(edit,588)
        c.dismiss(edit,1)
        c.wait(lambda:ui.IsWindowVisible(ui.GetDlgItem(h,610)),"visible site")
        assert text(ui.GetDlgItem(h,610))=="测试站点" and not requests
        capture(h,"shortcuts")
        assert json.loads(desktop.read_bytes())["plain"]
        send(148)
        assert ui.IsWindowVisible(ui.GetDlgItem(h,620))
        ui.PostMessageW(h,0x111,126,0)
        library=c.dialog("我的书签")
        field(ui.GetDlgItem(library,589),"研究")
        c.click(library,590)
        c.wait(lambda:json.loads(desktop.read_bytes())["folders"]=={base+"/saved-only":"研究"},"assign folder")
        c.dismiss(library,2)
        assert "研究" in text(ui.GetDlgItem(h,620))
        send(130)
        field(address,"hidden-only")
        time.sleep(.3)
        assert not results()
        field(address,"SAVED-only")
        c.wait(lambda:results()==1,"local bookmark suggestion")
        assert not requests,requests
        key(40)
        key(13)
        c.wait(lambda:"/saved-only" in requests and text(address)==base+"/saved-only","enter local suggestion")
        time.sleep(.7)
        send(105)
        field(address,"GARDEN")
        c.wait(lambda:results()==1,"match open tab title")
        key(40)
        capture(h,"local-suggestions")
        key(13)
        c.wait(lambda:ui.SendMessageW(tabs,0x130b,0,0)==0,"switch to tab")
        assert ui.SendMessageW(tabs,0x1304,0,0)==2
        assert requests.count("/saved-only")==1
        send(201)
        ui.PostMessageW(h,0x111,146,0)
        dialog=c.dialog("搜索标签页")
        field(ui.GetDlgItem(dialog,541),"garden")
        assert ui.SendMessageW(ui.GetDlgItem(dialog,542),0x18b,0,0)==1
        c.dismiss(dialog,1)
        c.wait(lambda:ui.SendMessageW(tabs,0x130b,0,0)==0,"tab search selection")
        assert requests.count("/saved-only")==1 and "/hidden-only" not in requests
        send(105)
        c.click(h,610)
        c.wait(lambda:requests.count("/shortcut")==1,"visit shortcut only on click")
        send(105)
        c.click(h,147)
        edit=c.dialog("自定义新标签页")
        ui.SendMessageW(ui.GetDlgItem(edit,581),0x186,0,0)
        ui.SendMessageW(edit,0x111,(1<<16)|581,ui.GetDlgItem(edit,581))
        c.click(edit,586)
        c.wait(lambda:not json.loads(desktop.read_bytes())["sites"],"delete shortcut")
        c.dismiss(edit,1)
        assert not ui.IsWindowVisible(ui.GetDlgItem(h,610))
        assert "folders" not in json.loads(settings.read_bytes())
        print("Verified native shortcuts, plain background and bookmark folder",flush=True)
        ui.PostMessageW(h,0x10,0,0)
        assert app.wait(25)==0
        print("Verified bookmark suggestion, disabled history, tab search and no prefetch",requests,flush=True)
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)
        settings.unlink(missing_ok=True)
        activity.unlink(missing_ok=True)
        (folder/"data/desktop.json").unlink(missing_ok=True)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        check(Path(sys.argv[1]).resolve(),f"http://127.0.0.1:{server.server_port}")
    finally:
        server.shutdown()
