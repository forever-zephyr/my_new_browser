"""Windows Actions only. Compare a verified portable ZIP and runner Chrome."""
import ctypes
import json
import os
from pathlib import Path
import socket
from statistics import median
import subprocess
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from threading import Thread
import tempfile
import time
from urllib.request import Request,urlopen
from zipfile import ZipFile
from windows_extension_ui import Controls,kind,visible,text
from windows_search import ui

hits=[]
measurements=[]
folder="mybrowser-windows-cef-x64"

class Page(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass
    def do_GET(self):
        hits.append((self.path,time.monotonic()))
        if self.path.startswith("/page/"):
            n=int(self.path.rsplit("/",1)[1])
            body=("<!doctype html><title>Input test</title><input autofocus><main>"+
                  "<p>A short paragraph of local reading material.</p>"*400+
                  "</main><script>const i=document.querySelector('input');i.focus();"
                  "i.value='test';if(i.value==='test'&&document.activeElement===i)"
                  f"fetch('/ready/{n}')</script>").encode()
        else:
            body=b""
        self.send_response(200 if body else 204)
        self.send_header("Content-Type","text/html")
        self.send_header("Cache-Control","no-store")
        self.send_header("Content-Length",str(len(body)))
        self.end_headers()
        self.wfile.write(body)

def wait(fn,label,seconds=25):
    until=time.monotonic()+seconds
    while time.monotonic()<until:
        result=fn()
        if result:return result
        time.sleep(.04)
    raise AssertionError((label,hits[-12:]))

def ready(n,t0):
    at=wait(lambda:next((at for path,at in hits if at>=t0 and path==f"/ready/{n}"),None),"editable document")
    return round((at-t0)*1000)

def counters(exe):
    # Sample private bytes and cumulative CPU in the same query for all matching
    # processes on this isolated runner. Exclude the driver and the sampler.
    raw=subprocess.check_output(["powershell.exe","-NoProfile","-Command",r"""
        $p=@(Get-Process -Name $env:APP -ErrorAction SilentlyContinue)
        $p.Count
        ($p | Measure-Object PrivateMemorySize64 -Sum).Sum
        [long](($p | Measure-Object CPU -Sum).Sum * 1000)
    """],env=dict(os.environ,APP=exe),timeout=20)
    return list(map(int,raw.split()))

def sample(row,stage):
    time.sleep(1.5)
    name=row["exe"]
    n,b,cpu=counters(name)
    start=time.monotonic()
    time.sleep(2)
    n2,b2,cpu2=counters(name)
    elapsed=time.monotonic()-start
    assert n and n2
    row[stage+"_MiB"]=round(b2/1048576,2)
    row[stage+"_processes"]=n2
    if n==n2 and cpu2>=cpu:
        row[stage+"_cpu_ms_per_s"]=round((cpu2-cpu)/elapsed,2)
    print(time.strftime("%Y-%m-%d %H:%M:%S"),name,stage,n2,b2,cpu2-cpu,flush=True)

def workload(row,blank,visit,select):
    t=time.monotonic()
    visit(0)
    row["first_page_ms"]=ready(0,t)
    sample(row,"one")
    before=len(hits)
    for _ in range(8):blank()
    sample(row,"blank8")
    row["blank8_delta_MiB"]=round(row["blank8_MiB"]-row["one_MiB"],2)
    row["blank8_extra_documents"]=sum(p.startswith("/page/") for p,_ in hits[before:])
    assert row["blank8_extra_documents"]==0
    for i in range(1,10):
        if i<9:select(i)
        else:blank()
        t=time.monotonic()
        visit(i)
        ready(i,t)
    sample(row,"ten")
    row["ten_requests"]=len(hits)
    row["ten_documents"]=sum(p.startswith("/page/") for p,_ in hits)
    assert row["ten_documents"]==10

def native(root,row):
    with ZipFile(folder+".zip") as z:z.extractall(root)
    path=root/folder
    row["version"]=json.loads((path/"BUILDINFO.json").read_bytes())["version"]
    t=time.monotonic()
    app=subprocess.Popen([path/"mybrowser.exe"],cwd=path)
    try:
        c=Controls(app,None)
        h=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"
                         and ui.IsWindowVisible(ui.GetDlgItem(h,124))),None),"native home")
        row["native_home_ms"]=round((time.monotonic()-t)*1000)
        def cmd(n):
            ui.SendMessageW(h,0x111,n,0)
        def visit(i):
            value=ctypes.create_unicode_buffer(base+f"/page/{i}")
            assert ui.SendMessageW(ui.GetDlgItem(h,107),0xc,0,ctypes.addressof(value))
            cmd(108)
        workload(row,lambda:cmd(105),visit,lambda i:cmd(200+i))
        assert ui.SendMessageW(ui.GetDlgItem(h,104),0x1304,0,0)==10
        ui.PostMessageW(h,0x111,138,0)
        c.dismiss(c.dialog("休眠后台标签"),6)
        time.sleep(2)
        sample(row,"asleep")
        t=time.monotonic()
        cmd(200)
        row["wake_ms"]=ready(0,t)
        ui.PostMessageW(h,0x10,0,0)
        assert app.wait(30)==0
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

def chrome(root,row):
    with socket.socket() as local:
        local.bind(("127.0.0.1",0))
        port=local.getsockname()[1]
    driver=subprocess.Popen(["chromedriver",f"--port={port}"])
    def call(path,body=None,method=None):
        req=Request(f"http://127.0.0.1:{port}"+path,None if body is None else json.dumps(body).encode(),
                    {"Content-Type":"application/json"},method=method)
        with urlopen(req,timeout=40) as reply:return json.load(reply)["value"]
    def listening():
        try:return call("/status")["ready"]
        except OSError:return False
    session=None
    try:
        wait(listening,"ChromeDriver")
        caps=call("/session",{"capabilities":{"alwaysMatch":{"browserName":"chrome",
            "goog:chromeOptions":{"args":["--user-data-dir="+str(root/"profile"),"--window-size=1140,780",
                                           "--no-first-run","--no-default-browser-check"]}}}})
        row["version"]=caps["capabilities"]["browserVersion"]
        session="/session/"+caps["sessionId"]
        tabs=[call(session+"/window")]
        def select(i):call(session+"/window",{"handle":tabs[i]})
        def blank():
            tabs.append(call(session+"/window/new",{"type":"tab"})["handle"])
            select(len(tabs)-1)
        def visit(i):call(session+"/url",{"url":base+f"/page/{i}"})
        workload(row,blank,visit,select)
        assert len(call(session+"/window/handles"))==10
    finally:
        try:
            if session:call(session,method="DELETE")
        finally:
            driver.terminate()
            driver.wait(15)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    base=f"http://127.0.0.1:{server.server_port}"
    try:
        for run in range(5):
            for name,test in ([("mybrowser",native),("chrome",chrome)][::1 if run%2==0 else -1]):
                # Abort rather than accidentally include any unrelated process.
                assert counters(name)[0]==0
                hits.clear()
                row={"round":run+1,"exe":name}
                with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as root:
                    test(Path(root),row)
                measurements.append(row)
                Path("comparison.json").write_text(json.dumps(measurements,indent=2))
                print("Sample",json.dumps(row),flush=True)
                time.sleep(1)
    finally:
        server.shutdown()
for name in ("mybrowser","chrome"):
    rows=[r for r in measurements if r["exe"]==name]
    for metric in sorted(set.intersection(*(set(r) for r in rows))-{"version","round","exe"}):
        values=[r[metric] for r in rows]
        print("Summary",name,rows[0]["version"],metric,median(values),min(values),max(values),flush=True)
