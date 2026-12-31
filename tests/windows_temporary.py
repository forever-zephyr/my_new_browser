"""Exercise CEF storage separation with synthetic markers on an isolated loopback origin."""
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
data=folder/"data"
activity=data/"activity.json"
reports=[]
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        data=b""
        if self.path.startswith("/report/"):
            reports.append(self.path)
        elif self.path!="/favicon.ico":
            data=b"""<!doctype html><title>Storage boundary</title>
                <a href="/private-child" style="position:fixed;inset:0">Child page</a>
                <script>
                const key='fixture', page=location.pathname;
                const marker=localStorage.getItem(key)||'none';
                const cookie=document.cookie.includes('fixture=normal')?'normal':
                     document.cookie.includes('fixture=temporary')?'temporary':'none';
                if(page==='/normal'||page==='/private-write'){
                    const next=page==='/normal'?'normal':'temporary';
                    localStorage.setItem(key,next);
                    document.cookie='fixture='+next+'; Path=/; SameSite=Strict';
                }
                onload=()=>fetch('/report'+page+'/'+marker+'/'+cookie)
                </script>"""
        self.send_response(200 if data else 204)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.send_header("Content-Length",str(len(data)))
        self.end_headers()
        self.wfile.write(data)

def exercise(base):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"window")
        tabs=ui.GetDlgItem(main,104)
        address=ui.GetDlgItem(main,107)
        def send(n):
            assert ui.PostMessageW(main,0x111,n,0)
        def count(n):
            c.wait(lambda:ui.SendMessageW(tabs,0x1304,0,0)==n,f"{n} tabs")
        def navigate(page,marker):
            value=ctypes.create_unicode_buffer(base+"/"+page)
            assert ui.SendMessageW(address,0xc,0,ctypes.addressof(value))
            send(108)
            report(page,marker)
        def report(page,marker):
            c.wait(lambda:any(r.startswith("/report/"+page+"/") for r in reports),page)
            assert reports[-1]==f"/report/{page}/{marker}/{marker}",reports
        def temp(n):
            send(171)
            count(n)
            c.wait(lambda:"临时浏览" in text(main),"temporary indicator")
            assert not ui.IsWindowEnabled(ui.GetDlgItem(main,109))
        def persisted():
            record=json.loads(activity.read_bytes())
            assert "private-" not in str(record),record
            return record
        navigate("normal","none")
        temp(2)
        capture(main,"temporary")
        navigate("private-write","none")
        time.sleep(.8)
        assert persisted()["tabs"]==[base+"/normal"]
        assert not (data/"settings.json").exists()
        widgets=[w for w in visible(app.pid,main) if kind(w).startswith("chrome_widgetwin")]
        assert len(widgets)==1
        for msg,flags in [(0x200,0),(0x207,16),(0x208,0)]:
            assert ui.PostMessageW(widgets[0],msg,flags,(120<<16)|180)
            time.sleep(.08)
        count(3)
        report("private-child","temporary")
        send(202)
        c.wait(lambda:text(address)==base+"/private-child","temporary child")
        assert "临时浏览" in text(main)
        send(105)
        count(4)
        navigate("private-other","temporary")
        send(172)
        count(5)
        assert "临时浏览" not in text(main)
        navigate("ordinary","normal")
        time.sleep(1)
        record=persisted()
        assert record["tabs"]==[base+"/normal",base+"/ordinary"] and record["selected"]==1,record
        assert len(record["history"])==2
        for n in (3,2,1):
            send(300+n)
            count(n+1)
        send(135)
        time.sleep(.4)
        count(2)
        temp(3)
        navigate("private-fresh","none")
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(30)==0
        record=persisted()
        assert record["tabs"]==[base+"/normal",base+"/ordinary"] and record["selected"]==0
        print("Verified independent storage, child navigation, last close, reopen and filtered session",reports,flush=True)
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    assert not activity.exists() and not (data/"settings.json").exists()
    activity.write_text(json.dumps(dict(schema=1,restore=True,selected=0,tabs=[],record=True,history=[])))
    try:
        exercise(f"http://127.0.0.1:{server.server_port}")
    finally:
        server.shutdown()
        activity.unlink(missing_ok=True)
