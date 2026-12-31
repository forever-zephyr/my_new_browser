"""Run in the real CEF ZIP on the Windows Actions desktop."""
import ctypes
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import struct
import subprocess
import sys
from threading import Event, Thread
import time
import zlib

from windows_search import ui
from windows_extension_ui import Controls, visible, kind, text, capture

gate=Event()
requests=[]

def chunk(tag,data):
    return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))

icon=(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",16,16,8,2,0,0,0))+
      chunk(b"IDAT",zlib.compress((b"\x00"+bytes((181,17,206))*16)*16))+chunk(b"IEND",b""))

class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        requests.append(self.path)
        data=b"ok"
        if self.path=="/hold":
            gate.wait(25)
        elif self.path=="/start":
            data=b"<script>fetch('/hold').then(()=>location.replace('/landing'))</script>"
        elif self.path=="/brand.png":
            data=icon
        elif self.path=="/landing":
            data=b"""<title>Navigation</title><link rel="icon" href="/brand.png">
            <a href="/other" style="position:fixed;inset:0 50% 0 0">Editor</a>
            <a href="/deferred" style="position:fixed;inset:0 0 0 50%">Deferred</a>
            <script>onload=()=>fetch('/ready')</script>"""
        elif self.path=="/deferred":
            data=b"""<title>Deferred</title><script>onload=()=>fetch('/deferred-ready')</script>"""
        elif self.path=="/other":
            data=b"""<title>Editor</title><input style="position:fixed;inset:0;width:100%;height:100%">
            <script>window.addEventListener('mousedown',()=>{
              if(!navigator.userActivation.hasBeenActive)return;
              window.onbeforeunload=e=>{e.preventDefault();e.returnValue='';};fetch('/edited')
            })
            onload=()=>fetch('/editor-ready')</script>"""
        self.send_response(200)
        self.send_header("Content-Type","image/png" if data==icon else "text/html")
        self.send_header("Cache-Control","max-age=600" if data==icon else "no-store")
        self.send_header("Content-Length",str(len(data)))
        self.end_headers()
        self.wfile.write(data)

def exercise(folder,base):
    trace=folder/"startup.log"
    trace.unlink(missing_ok=True)
    app=subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"main window")
        address=ui.GetDlgItem(main,107)
        tabs=ui.GetDlgItem(main,104)
        assert address and tabs and ui.IsWindowVisible(address)
        assert ui.SendMessageW(tabs,0x1304,0,0)==1
        assert ui.IsWindowVisible(ui.GetDlgItem(main,124))
        def write(s):
            data=ctypes.create_unicode_buffer(s)
            assert ui.SendMessageW(address,0xc,0,ctypes.addressof(data))
        def send(cmd):
            assert ui.PostMessageW(main,0x111,cmd,0)
        def visible_page():
            widgets=[(kind(h),h) for h in visible(app.pid,main) if kind(h).startswith("chrome_")]
            print("Visible page windows",widgets,flush=True)
            targets=[h for name,h in widgets if name.startswith("chrome_widgetwin")]
            assert len(targets)==1,("only the selected page may be visible",widgets)
            return targets[0]
        def click_page(middle=False,x=240):
            target=visible_page()
            point=(140<<16)|x if middle else (190<<16)|300
            for message,flags in [(0x200,0),(0x207,16),(0x208,0)] if middle else [(0x200,0),(0x201,1),(0x202,0)]:
                assert ui.PostMessageW(target,message,flags,point)
                time.sleep(.08)
        write(base+"/start")
        assert text(address)==base+"/start"
        send(108)
        c.wait(lambda:not ui.IsWindowVisible(ui.GetDlgItem(main,124)),"accepted first navigation")
        c.wait(lambda:"/hold" in requests,"server ready for navigation")
        ui.SendMessageW(main,0x111,130,0)
        write("待提交的中文地址")
        ui.SendMessageW(address,0xb1,1,4)
        gate.set()
        c.wait(lambda:"/ready" in requests and "/brand.png" in requests,"redirect with icon")
        time.sleep(.6)
        assert text(address)=="待提交的中文地址" and ui.SendMessageW(address,0xb0,0,0)==(4<<16)|1
        ui.SendMessageW(address,0x100,27,1)
        assert text(address)==base+"/landing",ascii(text(address))
        capture(main,"site-icon")
        print("Redirect kept the draft and selection. Website icon displayed.",flush=True)
        click_page(True)
        c.wait(lambda:"/editor-ready" in requests,"background navigation")
        assert ui.SendMessageW(tabs,0x1304,0,0)==2 and ui.SendMessageW(tabs,0x130b,0,0)==0
        assert text(address)==base+"/landing"
        # Default middle click has already loaded a page. Opt in and open
        # a distinct link, then repeat the editor link. Both must stay local.
        def lazy(enabled):
            send(149)
            manager=c.dialog("标签页资源")
            c.click(manager,635)
            c.wait(lambda:ui.SendMessageW(ui.GetDlgItem(manager,635),0xf0,0,0)==int(enabled),"change memory mode")
            c.dismiss(manager,2)
        lazy(True)
        time.sleep(.8)
        def deferred(x,path,signal,prior):
            click_page(True,x)
            c.wait(lambda:ui.SendMessageW(tabs,0x1304,0,0)==3,"deferred tab")
            time.sleep(1)
            assert requests.count(path)==requests.count(signal)==prior
            assert ui.SendMessageW(tabs,0x130b,0,0)==0 and text(address)==base+"/landing"
            send(202)
            c.wait(lambda:ui.SendMessageW(tabs,0x130b,0,0)==2,"select deferred tab")
            c.wait(lambda:text(address)==base+path,"deferred URL")
            c.wait(lambda:requests.count(path)>prior,"deferred document request")
            c.wait(lambda:requests.count(signal)>prior,"deferred script")
            assert requests.count(signal)==requests.count(path)==prior+1
            visible_page()
            send(106)
            c.wait(lambda:ui.SendMessageW(tabs,0x1304,0,0)==2,"close deferred page")
            send(200)
            c.wait(lambda:text(address)==base+"/landing","return to original page")
            time.sleep(.8)
        deferred(720,"/deferred","/deferred-ready",0)
        assert requests.count("/other")==1
        deferred(240,"/other","/editor-ready",1)
        # A protected origin bypasses deferred loading, even for a fresh link.
        def protect(enabled):
            send(149)
            manager=c.dialog("标签页资源")
            c.click(manager,632)
            expected="解除站点保护" if enabled else "保护此站点"
            c.wait(lambda:text(ui.GetDlgItem(manager,632))==expected,"site protection")
            c.dismiss(manager,2)
            time.sleep(.8)
        protect(True)
        click_page(True,720)
        c.wait(lambda:requests.count("/deferred-ready")==2,"protected background document")
        assert ui.SendMessageW(tabs,0x130b,0,0)==0 and requests.count("/deferred")==2
        send(302)
        c.wait(lambda:ui.SendMessageW(tabs,0x1304,0,0)==2,"close protected background tab")
        protect(False)
        lazy(False)
        print("Verified deferred links, repeated navigation and protected origin bypass",flush=True)
        send(201)
        c.wait(lambda:text(address)==base+"/other","activate middle-clicked page")
        time.sleep(.8)  # allow the newly visible renderer to publish its hit-test surface
        click_page()
        c.wait(lambda:"/edited" in requests,"user activation")
        def close(confirm):
            assert ui.PostMessageW(main,0x10,0,0)
            dialog=c.dialog(text(main))
            if confirm==7:c.dismiss(dialog,confirm)
            else:c.click(dialog,confirm)
        close(7)
        c.wait(lambda:ui.IsWindowEnabled(main),"return after canceled beforeunload")
        send(200)
        c.wait(lambda:requests.count("/ready")==2,"reload agreed-to-close tab")
        send(201)
        c.wait(lambda:text(address)==base+"/other","editor preserved")
        assert requests.count("/other")==2
        close(6)
        assert app.wait(25)==0
        print("Verified background open, canceled exit, reloaded first page and preserved editor",flush=True)
    finally:
        print("Navigation requests",requests,flush=True)
        if trace.exists():print("Navigation stages",trace.read_text(),flush=True)
        gate.set()
        if app.poll() is None:
            app.terminate()
            app.wait(10)
        (folder/"data/desktop.json").unlink(missing_ok=True)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        exercise(Path(sys.argv[1]).resolve(),f"http://127.0.0.1:{server.server_port}")
    finally:
        server.shutdown()
