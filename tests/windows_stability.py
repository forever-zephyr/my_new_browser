"""Exercise real navigation on each launch of a clean, verified Windows ZIP."""
import ctypes
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import json
import os
from pathlib import Path
from statistics import median
import subprocess
import tempfile
from threading import Thread
import time
from zipfile import ZipFile
from windows_extension_ui import kind,visible
from windows_search import ui,send_checked
from windows_startup import diagnostics

edition=os.environ.get("EDITION","cef")
assert edition in ("cef","compact")
events={}
class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass
    def do_GET(self):
        data=b""
        key=self.path.rsplit("/",1)[-1]
        if self.path.startswith("/open/") and key.isdigit():
            data=f"""<!doctype html><title>Startup {key}</title>
              <input id="field"><script>
              const input=document.getElementById("field");
              input.value="{key}";
              if(input.value==="{key}")fetch("/ready/{key}");
              </script>""".encode()
        arrived=time.monotonic()
        self.send_response(200 if data else 204)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.send_header("Content-Length",str(len(data)))
        self.end_headers()
        if data:self.wfile.write(data)
        # Keep the request-arrival metric but let the server finish replying
        # before the UI thread observes /ready and closes the browser.
        events.setdefault(self.path,[]).append(arrived)

def run(folder,base,row):
    number=row["number"]
    url=base+f"/open/{number}"
    direct=row["mode"]=="home"
    if direct:
        (folder/"data").mkdir(exist_ok=True)
        (folder/"data/settings.json").write_text(json.dumps(dict(schema=1,home=url,zoom=100,
                                                       javascript=True,bookmarks=[])))
    stages=folder/"startup.log"
    stages.unlink(missing_ok=True)
    started=time.monotonic()
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    h=None
    phase="window"
    try:
        while time.monotonic()-started<30:
            if app.poll() is not None:raise AssertionError(("early exit",app.returncode))
            if not h:
                h=next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None)
                if h:
                    row["window_ms"]=round((time.monotonic()-started)*1000)
                    if not direct:
                        search=row["mode"]=="search"
                        phase="search" if search else "address"
                        addr=ui.GetDlgItem(h,124 if search else 107)
                        assert addr and ui.IsWindowVisible(addr)
                        if search:
                            point=(10<<16)|25
                            send_checked(addr,0x201,1,point)
                            send_checked(addr,0x202,0,point)
                        buf=ctypes.create_unicode_buffer(url)
                        assert send_checked(addr,0xc,0,ctypes.addressof(buf))
                        if search:
                            assert ui.PostMessageW(addr,0x100,13,1)
                            assert ui.PostMessageW(addr,0x101,13,1)
                        else:
                            assert ui.PostMessageW(h,0x111,108,0)
                    phase="request"
            if h and f"/open/{number}" in events:
                phase="script"
                row["document_ms"]=round((events[f"/open/{number}"][0]-started)*1000)
            if h and f"/ready/{number}" in events:
                assert len(events[f"/open/{number}"])==len(events[f"/ready/{number}"])==1
                row["ready_ms"]=round((events[f"/ready/{number}"][0]-started)*1000)
                phase="exit"
                assert ui.PostMessageW(h,0x10,0,0)
                assert app.wait(25)==0
                row["result"]="passed"
                return
            time.sleep(.05)
        raise AssertionError("30 second deadline")
    except (AssertionError,TimeoutError,subprocess.TimeoutExpired) as exc:
        detail=f"Exit timeout after {exc.timeout} seconds" if isinstance(exc,subprocess.TimeoutExpired) else str(exc)[:160]
        row.update(result="failed",phase=phase,detail=detail)
        try:diagnostics(app,folder)
        except (subprocess.TimeoutExpired,OSError) as e:print("Diagnostic error",type(e).__name__)
    finally:
        if stages.exists():row["stages"]=stages.read_text().splitlines()
        if app.poll() is None:
            app.terminate()
            app.wait(15)

def extract(root):
    folder=f"mybrowser-windows-{edition}-x64"
    with ZipFile(folder+".zip") as bundle:bundle.extractall(root)
    path=root/folder
    info=json.loads((path/"BUILDINFO.json").read_bytes())
    assert info["version"]==os.environ["RELEASE"] and info["target"]==edition
    return path

modes=("fresh","reused","home","search")
rows=[]
with ThreadingHTTPServer(("127.0.0.1",0),Fixture) as server,tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        base=f"http://127.0.0.1:{server.server_port}"
        profiles={mode:extract(Path(tmp)/mode) for mode in modes if mode!="fresh"}
        for iteration in range(10):
            for mode in modes:
                assert not ui.FindWindowW("MyNewBrowser",None)
                row=dict(edition=edition,version=os.environ["RELEASE"],number=len(rows)+1,mode=mode,round=iteration+1)
                with tempfile.TemporaryDirectory(dir=tmp,ignore_cleanup_errors=True) as fresh:
                    folder=extract(Path(fresh)) if mode=="fresh" else profiles[mode]
                    run(folder,base,row)
                rows.append(row)
                Path("stability.json").write_text(json.dumps(rows,indent=2))
                print(time.strftime("%Y-%m-%d %H:%M:%S"),"Launch",json.dumps(row),flush=True)
    finally:
        server.shutdown()
for mode in modes:
    passed=[row["ready_ms"] for row in rows if row["mode"]==mode and row["result"]=="passed"]
    print("Summary",mode,len(passed),"of 10, median launch-to-script ms",median(passed) if passed else None)
assert len(rows)==10*len(modes) and all(row["result"]=="passed" for row in rows)
