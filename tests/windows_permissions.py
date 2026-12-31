"""Real CEF permissions on two isolated loopback ports. Never request hardware access."""
import ctypes
import os
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys
from threading import Thread
import time
from windows_search import ui
from windows_extension_ui import Controls,kind,text,visible,capture

folder=Path(sys.argv[1]).resolve()
activity=folder/"data/activity.json"
reports=[]
documents=[]
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        data=b""
        if self.path.startswith("/state/"):
            reports.append((self.server.server_port,self.path))
        elif self.path.startswith("/fixture"):
            documents.append((self.server.server_port,self.path))
            data=b"""<!doctype html><title>Test site</title><script>
              onload=()=>fetch('/state/'+Notification.permission);
            </script>"""
        self.send_response(200 if data else 204)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.send_header("Content-Length",str(len(data)))
        self.end_headers()
        self.wfile.write(data)

def exercise(restart,primary,other):
    trace=folder/"startup.log"
    trace.unlink(missing_ok=True)
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"window")
        def send(n):
            assert ui.PostMessageW(main,0x111,n,0)
        def origin(port):
            return f"http://127.0.0.1:{port}"
        def visit(port,expected):
            before=len(reports)
            addr=ctypes.create_unicode_buffer(origin(port)+f"/fixture?run={before}")
            field=ui.GetDlgItem(main,107)
            ui.SendMessageW(main,0x111,130,0)
            assert ui.SendMessageW(field,0xc,0,ctypes.addressof(addr))
            assert text(field)==addr.value,("entered address",ascii(text(field)))
            send(108)
            c.wait(lambda:(port,f"/fixture?run={before}") in documents,f"document {before}")
            c.wait(lambda:len(reports)>before,"Notification.permission")
            assert reports[-1][0]==port
            if expected:assert reports[-1][1]=="/state/"+expected,reports
            time.sleep(.35)
        def inspect(port,settings=False):
            if settings:
                send(170)
                h=c.dialog("浏览器设置")
                c.click(h,704)
                c.dismiss(h,743)
            else:send(173)
            h=c.dialog("网站权限")
            assert text(ui.GetDlgItem(h,761))==origin(port)
            return h
        if not restart:
            visit(primary,"default")
            for n in range(3):
                h=inspect(primary,n==0)
                assert text(ui.GetDlgItem(h,762+n))=="询问"
                c.dismiss(h,765+n)
                time.sleep(.2)
            visit(primary,"denied")
            h=inspect(primary)
            for n in range(3):
                assert text(ui.GetDlgItem(h,762+n))=="已阻止"
                assert not ui.IsWindowEnabled(ui.GetDlgItem(h,765+n))
            capture(h,"permissions")
            c.dismiss(h,2)
            visit(other,"default")
            h=inspect(other)
            assert all(text(ui.GetDlgItem(h,762+n))=="询问" for n in range(3))
            c.dismiss(h,2)
        else:
            visit(primary,"denied")
            for n in range(3):
                h=inspect(primary)
                assert text(ui.GetDlgItem(h,762+n))=="已阻止"
                c.dismiss(h,768+n)
                time.sleep(.2)
            visit(primary,"default")
            h=inspect(primary)
            assert all(text(ui.GetDlgItem(h,762+n))=="询问" for n in range(3))
            c.dismiss(h,2)
            original_url=text(ui.GetDlgItem(main,107))
            send(171)
            c.wait(lambda:"临时浏览" in text(main),"temporary permissions")
            # Chromium can restrict notification prompts in incognito. Exercise
            # the per-context camera setting without requesting an actual device.
            visit(other,None)
            h=inspect(other)
            assert "临时" in text(ui.GetDlgItem(h,771))
            c.dismiss(h,767)
            time.sleep(.3)
            h=inspect(other)
            assert text(ui.GetDlgItem(h,764))=="已阻止"
            c.dismiss(h,2)
            send(106)
            c.wait(lambda:"临时浏览" not in text(main) and
                   text(ui.GetDlgItem(main,107))==original_url and
                   ui.SendMessageW(ui.GetDlgItem(main,104),0x1304,0,0)==1,"ordinary tab and address restored")
            visit(other,"default")
            h=inspect(other)
            assert text(ui.GetDlgItem(h,764))=="询问"
            c.dismiss(h,2)
            print("Verified temporary permission did not change regular website settings",flush=True)
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
        print("Verified CEF content settings, restart",restart,reports,flush=True)
    except BaseException:
        print("Fixture requests",documents,"reports",reports,flush=True)
        if trace.exists():print("Navigation stages",trace.read_text(),flush=True)
        raise
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as a,ThreadingHTTPServer(("127.0.0.1",0),Page) as b:
    for server in (a,b):Thread(target=server.serve_forever,daemon=True).start()
    assert not activity.exists()
    try:
        for restart in (False,True):exercise(restart,a.server_port,b.server_port)
    finally:
        for server in (a,b):server.shutdown()
        activity.unlink(missing_ok=True)
