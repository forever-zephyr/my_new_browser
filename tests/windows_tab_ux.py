"""Drive the native tab strip, edit control and popup on an isolated Actions desktop."""
import ctypes
from ctypes import wintypes as wt
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import sys
from threading import Thread

from windows_extension_ui import Controls, kind, text, visible, capture
from windows_search import ui, send_checked

folder=Path(sys.argv[1]).resolve()
activity=folder/"data/activity.json"
seen=[]

class Article(BaseHTTPRequestHandler):
    def do_GET(self):
        seen.append(self.path)
        body=f"<title>Article &amp; {self.path}</title><p>Local page</p>".encode()
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.send_header("Content-Length",str(len(body)))
        self.end_headers()
        self.wfile.write(body)

def keys(*codes):
    try:
        for k in codes:ui.keybd_event(k,0,0,0)
    finally:
        for k in reversed(codes):ui.keybd_event(k,0,2,0)

def exercise(urls):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"window")
        strip=ui.GetDlgItem(main,104)
        addr=ui.GetDlgItem(main,107)
        ui.SetForegroundWindow(wt.HWND(main))
        assert ui.MoveWindow(wt.HWND(main),5,5,720,480,True)
        def selected(i,url):
            c.wait(lambda:send_checked(strip,0x130b,0,0)==i and text(addr)==url,"selection "+str(i))
        def count(n):
            c.wait(lambda:send_checked(strip,0x1304,0,0)==n,"tab count "+str(n))
        def menu(x,letter):
            assert ui.PostMessageW(strip,0x205,0,(20<<16)|x)
            def popup():
                return next((h for h in visible(app.pid) if kind(h)=="#32768"),None)
            c.wait(popup,"native tab menu")
            keys(ord(letter))
            c.wait(lambda:not popup(),"dismiss menu "+letter)
        selected(1,urls[1])
        c.wait(lambda:"/1" in seen,"HTTP article")
        send_checked(strip,0x202,0,(20<<16)|39)
        selected(0,urls[0])
        count(12)
        send_checked(strip,0x20a,(-60 & 65535)<<16,0)
        selected(0,urls[0])
        send_checked(strip,0x20a,(-60 & 65535)<<16,0)
        selected(1,urls[1])
        menu(80,"N")
        count(13)
        selected(2,"")
        menu(200,"L")
        count(12)
        selected(1,"")
        print("Verified compact pin, wheel, new on right and close left",flush=True)
        assert ui.PostMessageW(main,0x111,211,0)
        selected(11,urls[11])
        capture(main,"compact-tabs")
        send_checked(strip,0x202,0,(20<<16)|20)
        selected(0,urls[0])
        # Focus a native button, then click the edit once.
        send_checked(addr,0x100,9,1)
        send_checked(addr,0x201,1,(10<<16)|20)
        send_checked(addr,0x202,0,(10<<16)|20)
        assert send_checked(addr,0xb0,0,0)==len(urls[0])<<16
        buf=ctypes.create_unicode_buffer(urls[12])
        assert send_checked(addr,0xc,0,ctypes.addressof(buf))
        keys(0x12,13)
        count(13)
        selected(12,urls[12])
        c.wait(lambda:"/12" in seen,"Alt+Enter navigation")
        def focus():
            assert ui.PostMessageW(main,0x111,130,0)
            c.wait(lambda:send_checked(addr,0xb0,0,0)==len(text(addr))<<16,"select address")
        focus()
        keys(0x11,0x10,0x21)
        selected(11,urls[12])
        focus()
        keys(0x11,0x22)
        selected(12,urls[11])
        assert ui.PostMessageW(main,0x111,200,0)
        selected(0,urls[0])
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
        saved=json.loads(activity.read_bytes())
        assert saved["pinned"]==[0] and saved["tabs"][-2:]==[urls[12],urls[11]],saved
        assert "/8" not in seen
        print("Verified overflow, address selection, Alt+Enter, keyboard move and session",flush=True)
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Article) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    urls=[f"http://127.0.0.1:{server.server_port}/{i}" for i in range(13)]
    assert not activity.exists()
    try:
        activity.write_text(json.dumps(dict(schema=1,restore=True,selected=1,record=True,
                                            history=[],tabs=urls[:12],pinned=[0])))
        exercise(urls)
    finally:
        server.shutdown()
        activity.unlink(missing_ok=True)
