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
from windows_search import ui,send_checked
from windows_startup import diagnostics

hits=[]
origins=[]
measurements=[]
folder="mybrowser-windows-cef-x64"

class Page(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass
    def do_GET(self):
        if self.path.startswith(("/page/","/ready/")):
            origins.append((self.path,self.headers.get("Host")))
        hits.append((self.path,time.monotonic()))
        if self.path=="/links":
            body=("<!doctype html><style>body{margin:0}a{display:block;height:48px}</style>"+
                  "".join(f'<a href="/article/{i}">Article {i}</a>' for i in range(1,10))+
                  "<script>onload=()=>fetch('/links-ready')</script>").encode()
        elif self.path.startswith("/article/"):
            n=int(self.path.rsplit("/",1)[1])
            body=("<!doctype html><title>Article</title><main>"+
                  "<p>A short paragraph of local reading material.</p>"*400+
                  f"</main><script>onload=()=>fetch('/loaded/{n}')</script>").encode()
        elif self.path.startswith("/page/"):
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
    row["first_http_ms"]=round(1000*(next(at for path,at in hits if path=="/page/0")-t))
    if "native_home_ms" in row:
        row["start_to_page_ms"]=row["native_home_ms"]+row["first_page_ms"]
    later=[]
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
        later.append(ready(i,t))
    row["later_pages_ms"]=median(later)
    sample(row,"ten")
    row["ten_requests"]=len(hits)
    documents=sorted(p for p,_ in hits if p.startswith("/page/"))
    assert documents==[f"/page/{n}" for n in range(10)],documents
    assert sorted(p for p,_ in hits if p.startswith("/ready/"))==[f"/ready/{n}" for n in range(10)]
    row["ten_documents"]=len(documents)
    expected=[(f"/{kind}/{i}",authority) for i,authority in enumerate(authorities) for kind in ("page","ready")]
    assert sorted(origins)==sorted(expected),origins
    row["distinct_hosts"]=len({authority for _,authority in origins})

def native(root,row):
    archive=Path(folder+".zip")
    if row["mode"]=="baseline":archive=Path("baseline")/archive
    with ZipFile(archive) as z:z.extractall(root)
    path=root/folder
    row["version"]=json.loads((path/"BUILDINFO.json").read_bytes())["version"]
    if row["mode"] in ("default","reuse"):
        # Older releases ignore this preference, which would invalidate the comparison.
        assert tuple(map(int,row["version"].split("-")[0].removeprefix("v").split(".")))>=(0,9,0),"Unsupported build"
        (path/"data").mkdir()
        (path/"data/desktop.json").write_text(json.dumps(dict(schema=1,sites=[],folders={},
            bookmarkBar=False,showSites=True,plain=False,reuseSiteProcesses=row["mode"]=="reuse")))
    tracing=row["mode"] in ("baseline","candidate")
    env=dict(os.environ,MB_STARTUP_TRACE="1") if tracing else os.environ
    tick=ctypes.windll.kernel32.GetTickCount64
    tick.restype=ctypes.c_ulonglong
    start_tick=tick()
    t=time.monotonic()
    app=subprocess.Popen([path/"mybrowser.exe"],cwd=path,env=env)
    try:
        c=Controls(app,None)
        h=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"
                         and ui.IsWindowVisible(ui.GetDlgItem(h,124))),None),"native home")
        row["native_home_ms"]=round((time.monotonic()-t)*1000)
        def cmd(n):
            send_checked(h,0x111,n,0)
        def visit(i):
            value=ctypes.create_unicode_buffer(f"http://{authorities[i]}/page/{i}")
            assert send_checked(ui.GetDlgItem(h,107),0xc,0,ctypes.addressof(value))
            cmd(108)
        workload(row,lambda:cmd(105),visit,lambda i:cmd(200+i))
        assert send_checked(ui.GetDlgItem(h,104),0x1304,0,0)==10
        if tracing:
            timestamps={}
            for line in (path/"startup.log").read_text().splitlines():
                when,stage=line.split(" ",1)
                timestamps.setdefault(stage,int(when))
            row["prepare_total_ms"]=timestamps["prepared"]-start_tick
            row["init_ms"]=timestamps["initialized"]-timestamps["prepared"]
            if "native input" in timestamps:
                row["widgets_ms"]=timestamps["native input"]-timestamps["native start"]
                row["native_input_ms"]=timestamps["native input"]-start_tick
                row["waiting_for_command_ms"]=timestamps["dispatch"]-timestamps["native input"]
            else:
                row["widgets_ms"]=timestamps["message loop"]-timestamps["initialized"]
            if "host entry" in timestamps:
                row["pre_host_ms"]=timestamps["host entry"]-start_tick
                row["execute_ms"]=timestamps["browser process"]-timestamps.get("dispatch",timestamps["host entry"])
                row["paths_ms"]=timestamps["paths"]-timestamps["browser process"]
                row["file_access_ms"]=timestamps["prepared"]-timestamps["paths"]
            # Revisit an early tab. Selection order, not strip position, decides who stays.
            cmd(201)
            for choice in (7,6):
                assert ui.PostMessageW(h,0x111,174,0)
                prompt=c.dialog("保留最近网页")
                assert any("7 个后台网页" in text(x) for x in visible(app.pid,prompt) if kind(x)=="static")
                c.dismiss(prompt,choice)
            time.sleep(2)
            sample(row,"recent3")
            assert ui.PostMessageW(h,0x111,149,0)
            manager=c.dialog("标签页资源")
            listing=ui.GetDlgItem(manager,631)
            def asleep():
                indices=[]
                for i in range(10):
                    size=send_checked(listing,0x18a,i,0)
                    assert 0<size<32768
                    line=ctypes.create_unicode_buffer(size+1)
                    send_checked(listing,0x189,i,ctypes.addressof(line))
                    if line.value.startswith("已休眠"):indices.append(i)
                return indices
            assert asleep()==[0,2,3,4,5,6,7],asleep()
            c.dismiss(manager,2)
            for i in (8,1,9):cmd(200+i)
            assert sum(p.startswith("/page/") for p,_ in hits)==10
            row["recent3_saved_MiB"]=round(row["ten_MiB"]-row["recent3_MiB"],2)
        ui.PostMessageW(h,0x111,138,0)
        c.dismiss(c.dialog("休眠后台标签"),6)
        time.sleep(2)
        sample(row,"asleep")
        t=time.monotonic()
        cmd(200)
        row["wake_ms"]=ready(0,t)
        ui.PostMessageW(h,0x10,0,0)
        assert app.wait(30)==0
    except (AssertionError,TimeoutError,subprocess.TimeoutExpired):
        diagnostics(app,path)
        raise
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

def background(root,row):
    """Same public binary, same links, new profile each time. Only the preference changes."""
    with ZipFile(folder+".zip") as z:z.extractall(root)
    path=root/folder
    row["version"]=json.loads((path/"BUILDINFO.json").read_bytes())["version"]
    lazy=row["mode"]=="deferred"
    (path/"data").mkdir(exist_ok=True)
    (path/"data/desktop.json").write_text(json.dumps(dict(schema=1,sites=[],folders={},
        bookmarkBar=False,showSites=True,plain=False,lazyBackground=lazy)))
    app=subprocess.Popen([path/"mybrowser.exe"],cwd=path)
    try:
        c=Controls(app,None)
        h=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"
                         and ui.IsWindowVisible(ui.GetDlgItem(h,124))),None),"native home")
        tabs=ui.GetDlgItem(h,104)
        addr=ui.GetDlgItem(h,107)
        value=ctypes.create_unicode_buffer(base+"/links")
        assert send_checked(addr,0xc,0,ctypes.addressof(value))
        assert ui.PostMessageW(h,0x111,108,0)
        wait(lambda:any(p=="/links-ready" for p,_ in hits),"link page")
        sample(row,"before")
        def documents():
            return sorted(p for p,_ in hits if p.startswith("/article/"))
        for i in range(1,10):
            widgets=[w for w in visible(app.pid,h) if kind(w).startswith("chrome_widgetwin")]
            assert len(widgets)==1,widgets
            point=((i*48-24)<<16)|120
            for msg,flags in [(0x200,0),(0x207,16),(0x208,0)]:
                assert ui.PostMessageW(widgets[0],msg,flags,point)
                time.sleep(.08)
            wait(lambda:send_checked(tabs,0x1304,0,0)==i+1,f"middle click {i}")
            assert send_checked(tabs,0x130b,0,0)==0 and text(addr)==base+"/links"
            if not lazy:wait(lambda:any(p==f"/loaded/{i}" for p,_ in hits),f"background script {i}")
        sample(row,"nine")
        row["extra_MiB"]=round(row["nine_MiB"]-row["before_MiB"],2)
        row["background_documents"]=len(documents())
        assert documents()==([] if lazy else [f"/article/{i}" for i in range(1,10)]),hits
        t=time.monotonic()
        assert ui.PostMessageW(h,0x111,201,0)
        wait(lambda:text(addr)==base+"/article/1","selected address")
        if lazy:
            at=wait(lambda:next((at for p,at in hits if p=="/loaded/1" and at>=t),None),"selected document")
            row["first_activation_ms"]=round((at-t)*1000)
            assert documents()==["/article/1"],hits
        assert ui.PostMessageW(h,0x10,0,0)
        assert app.wait(30)==0
    except (AssertionError,TimeoutError,subprocess.TimeoutExpired):
        diagnostics(app,path)
        raise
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
        def visit(i):call(session+"/url",{"url":f"http://{authorities[i]}/page/{i}"})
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
    host="articles.browser.test" if os.environ.get("WORKLOAD") in ("domain","reuse") else "127.0.0.1"
    cross=os.environ.get("WORKLOAD") in ("cross","versions")
    hosts=[f"mb-site{i}.test" if cross else host for i in range(10)]
    assert all(socket.gethostbyname(h)=="127.0.0.1" for h in hosts)
    authorities=[f"{h}:{server.server_port}" for h in hosts]
    base="http://"+authorities[0]
    try:
        cases=[("mybrowser",native),("chrome",chrome)]
        if os.environ.get("WORKLOAD")=="background":
            cases=[("immediate",background),("deferred",background)]
        if os.environ.get("WORKLOAD")=="versions":
            cases=[("baseline",native),("candidate",native)]
        if os.environ.get("WORKLOAD")=="reuse":
            cases=[("default",native),("reuse",native)]
        for run in range(5):
            for mode,test in cases[::1 if run%2==0 else -1]:
                name="chrome" if test==chrome else "mybrowser"
                # Abort rather than accidentally include any unrelated process.
                assert counters(name)[0]==0
                hits.clear()
                origins.clear()
                row={"host":",".join(hosts) if cross else host,"round":run+1,"exe":name,"mode":mode}
                with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as root:
                    test(Path(root),row)
                measurements.append(row)
                Path("comparison.json").write_text(json.dumps(measurements,indent=2))
                print("Sample",json.dumps(row),flush=True)
                time.sleep(1)
    finally:
        server.shutdown()
for name,_ in cases:
    rows=[r for r in measurements if r["mode"]==name]
    for metric in sorted(set.intersection(*(set(r) for r in rows))-{"version","round","exe","mode","host"}):
        values=[r[metric] for r in rows]
        print("Summary",name,rows[0]["version"],metric,median(values),min(values),max(values),flush=True)
