"""Exercise Chromium's real Save As dialog, native manager and downloaded bytes."""
import ctypes
import json
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys
from threading import Thread, Event
import time
from windows_search import ui
from windows_startup import diagnostics
from windows_extension_ui import Controls, visible, kind, text, capture

payload=bytes(range(256))*8192
started=Event()
gates={url:Event() for url in ("/save","/cancel","/decline","/parallel")}

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path not in gates:
            self.send_response(200)
            self.send_header("Content-Type","text/html")
            self.end_headers()
            self.wfile.write(b"<title>File test</title><body>Download test</body>")
            if self.path=="/":
                started.set()
            return
        self.send_response(200)
        self.send_header("Content-Type","application/octet-stream")
        self.send_header("Content-Disposition",'attachment; filename="fixture.txt"')
        self.send_header("Content-Length",str(len(payload)))
        self.end_headers()
        try:
            self.wfile.write(payload[:65536])
            if gates[self.path].wait(45):
                self.wfile.write(payload[65536:])
        except ConnectionError:
            pass

def exercise(folder,base):
    settings=folder/"data/settings.json"
    assert not settings.exists()
    settings.write_text(json.dumps(dict(schema=1,bookmarks=[],javascript=True,zoom=100,home=base+"/")))
    trace=folder/"startup.log"
    trace.unlink(missing_ok=True)
    app=subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    try:
        deadline=time.monotonic()+25
        while not started.wait(.1):
            if app.poll() is not None or time.monotonic()>=deadline:
                diagnostics(app,folder)
                raise AssertionError(("download fixture home request",app.poll()))
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"download window")
        c.main=main
        def start(route,target):
            print(time.strftime("%Y-%m-%d %H:%M:%S"),"Request",route,flush=True)
            address=ui.GetDlgItem(main,107)
            buf=ctypes.create_unicode_buffer(base+route)
            assert ui.SendMessageW(address,0xc,0,ctypes.addressof(buf))
            ui.PostMessageW(address,0x100,13,1)
            picker=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="#32770"
                and ui.IsWindowEnabled(h) and text(h)!="下载管理" and ui.GetDlgItem(h,1)),None),"Save As")
            if target:
                c.select_file(picker,target,"fixture.txt")
            else:
                c.dismiss(picker,2)
        def status(label):
            try:
                c.wait(lambda:label in text(ui.GetDlgItem(h,522)),ascii(label))
            except AssertionError:
                print("Last download status",ascii(text(ui.GetDlgItem(h,522))),flush=True)
                raise
        def count():
            return ui.SendMessageW(ui.GetDlgItem(h,521),0x18b,0,0)
        c.click(main,133)
        h=c.dialog("下载管理")
        assert count()==0 and not ui.IsWindowEnabled(ui.GetDlgItem(h,523))
        c.dismiss(h,1)
        target=folder/"下载 sample.txt"
        canceled=folder/"not-saved.txt"
        start("/save",target)
        time.sleep(.5)
        assert not any(text(h)=="下载管理" for h in visible(app.pid))
        c.click(main,133)
        h=c.dialog("下载管理")
        status("下载中")
        c.click(h,523)
        status("已暂停")
        assert text(ui.GetDlgItem(h,523))=="继续"
        capture(h,"downloads")
        c.click(h,523)
        status("下载中")
        # A newly inserted row must not redirect the user's pause/cancel action.
        parallel=folder/"second-active.txt"
        start("/parallel",parallel)
        # Save As returns activation to the browser. Bring the existing manager
        # back to the foreground before BM_CLICK on its modeless buttons.
        ui.SendMessageW(main,0x111,133,0)
        c.wait(lambda:ui.IsWindowEnabled(h),"reactivate manager")
        c.wait(lambda:count()==2,"second active row")
        c.wait(lambda:ui.SendMessageW(ui.GetDlgItem(h,521),0x188,0,0)==1,"retain selection by download id")
        assert str(target) in text(ui.GetDlgItem(h,522))
        c.click(h,523)
        status("已暂停")
        assert str(target) in text(ui.GetDlgItem(h,522))
        c.click(h,523)
        status("下载中")
        ui.SendMessageW(ui.GetDlgItem(h,521),0x186,0,0)
        ui.SendMessageW(h,0x111,(1<<16)|521,ui.GetDlgItem(h,521))
        c.wait(lambda:str(parallel) in text(ui.GetDlgItem(h,522)),"second file selected")
        c.click(h,524)
        status("已取消")
        gates["/parallel"].set()
        c.click(h,526)
        c.wait(lambda:count()==1 and str(target) in text(ui.GetDlgItem(h,522)),"remaining download")
        assert not parallel.exists()
        print("Verified stable selection and cancel across concurrent downloads",flush=True)
        gates["/save"].set()
        status("已完成")
        result=text(ui.GetDlgItem(h,522))
        print("Completed download",ascii(result),flush=True)
        assert Path(result.splitlines()[-1])==target,ascii(result)
        c.wait(target.is_file,"committed destination")
        assert target.read_bytes()==payload
        assert not ui.IsWindowEnabled(ui.GetDlgItem(h,524))
        assert ui.IsWindowEnabled(ui.GetDlgItem(h,525))
        c.dismiss(h,1)
        start("/cancel",canceled)
        c.click(main,133)
        h=c.dialog("下载管理")
        status("下载中")
        c.click(h,526)
        c.wait(lambda:count()==1,"keep only the active download")
        c.click(h,524)
        status("已取消")
        gates["/cancel"].set()
        c.click(h,526)
        c.wait(lambda:count()==0,"clear canceled item")
        c.dismiss(h,1)
        start("/decline",None)
        gates["/decline"].set()
        c.click(main,133)
        h=c.dialog("下载管理")
        status("已取消")
        c.dismiss(h,1)
        assert target.read_bytes()==payload and not canceled.exists()
        ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
        print("Save As, pause/resume, 2 MiB byte comparison, cancel, decline and clear passed",flush=True)
    except BaseException:
        if trace.exists():print("Download navigation stages",trace.read_text(),flush=True)
        raise
    finally:
        for gate in gates.values():
            gate.set()
        if app.poll() is None:
            app.terminate()
            app.wait(10)
        settings.unlink(missing_ok=True)

with ThreadingHTTPServer(("127.0.0.1",0),Handler) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        exercise(Path(sys.argv[1]).resolve(),f"http://127.0.0.1:{server.server_port}")
    finally:
        server.shutdown()
