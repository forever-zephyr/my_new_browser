"""Prove MV3 execution and removal across real CEF restarts with a local page."""
import json
import os
import subprocess
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread, Event
from windows_search import ui

folder=Path(sys.argv[1]).resolve()
data=folder/"data"
data.mkdir(exist_ok=True)
settings=data/"settings.json"
registry=data/"extensions.json"
assert not settings.exists() and not registry.exists()
assert (folder/"examples/reading/manifest.json").is_file()
directory=folder/"Test extension"
directory.mkdir()
script=directory/"mark.js"
script.write_text("document.documentElement.dataset.testExtension='ready';")
manifest={"manifest_version":3,"name":"Local check","version":"1.0",
          "content_scripts":[{"matches":["http://127.0.0.1/*"],"js":["mark.js"],"run_at":"document_end"}]}
ready=Event()
finished=Event()

class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.end_headers()
        if self.path=="/":
            self.wfile.write(b"""<title>Local check</title><script>
              window.onload=()=>setTimeout(()=>fetch(document.documentElement.dataset.testExtension
                ==='ready'?'/extension-ready':'/plain'),800);
            </script>""")
        if self.path=="/extension-ready":
            ready.set()
            finished.set()
        if self.path=="/plain":
            finished.set()

def check(enabled,expected,version=3,changed=False):
    print(time.strftime("%Y-%m-%d %H:%M:%S"),"MV3 check",enabled,expected,version,changed,flush=True)
    ready.clear()
    finished.clear()
    doc=dict(manifest,manifest_version=version)
    approval=json.dumps(doc,separators=(",",":"),sort_keys=True)
    if changed:
        doc["permissions"]=["storage"]
    (directory/"manifest.json").write_text(json.dumps(doc))
    registry.write_text(json.dumps([dict(path=directory.name,enabled=enabled,manifest=approval)]))
    app=subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder,env=dict(os.environ,MB_CEF_TEST_LOG="1"))
    try:
        assert finished.wait(30),("No browser response",app.poll())
        assert ready.is_set()==expected,("Unexpected extension state",ready.is_set(),app.poll())
        window=ui.FindWindowW("MyNewBrowser",None)
        assert window and ui.GetDlgItem(window,131)
        ui.PostMessageW(window,0x10,0,0)
        assert app.wait(30)==0
    except BaseException:
        stages=folder/"startup.log"
        if stages.exists():
            print("Host checkpoints",stages.read_text(),flush=True)
        log=folder/"cef-test.log"
        if log.exists():
            lines=[line[:350] for line in log.read_bytes().splitlines() if any(term in line.lower() for term in (b"extension", b":fatal:", b":error:"))]
            for line in lines[-25:]:
                print(ascii(line),flush=True)
        raise
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        settings.write_text(json.dumps(dict(schema=1,bookmarks=[],javascript=True,zoom=100,
            home=f"http://127.0.0.1:{server.server_port}/")))
        check(True,True)
        check(False,False)
        check(True,False,changed=True)
        check(True,False,version=2)
    finally:
        server.shutdown()
        settings.unlink(missing_ok=True)
        registry.unlink(missing_ok=True)
