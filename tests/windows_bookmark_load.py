"""Measure a verified Windows ZIP using 1000 synthetic local bookmark targets."""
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
from windows_extension_ui import Controls,kind,visible,text
from windows_search import ui,send_checked

hits=[]
class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def do_GET(self):
        hits.append(self.path)
        self.send_response(200)
        self.send_header("Content-Type","text/html")
        self.end_headers()
        self.wfile.write(b"<title>Bookmark target</title>")

def sample():
    time.sleep(1.5)
    # Use the same private-commit measure as the version comparison.
    out=subprocess.check_output(["powershell.exe","-NoProfile","-Command",r"""
        $p=@(Get-Process -Name mybrowser -ErrorAction Stop)
        $p.Count
        ($p | Measure-Object PrivateMemorySize64 -Sum).Sum
    """],timeout=20)
    count,size=map(int,out.split())
    return dict(processes=count,private_MiB=round(size/1048576,2))

def exercise(folder,bookmarks,report,restart):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"
                          and ui.IsWindowVisible(ui.GetDlgItem(h,124))),None),"local start")
        if not restart:
            report["empty"]=sample()
            assert ui.PostMessageW(main,0x111,177,0)
            c.select_file(c.dialog("选择 Chrome 书签文件"),bookmarks)
            preview=c.dialog("确认导入")
            assert "可新增 1000 个" in text(ui.GetDlgItem(preview,791))
            c.dismiss(preview,1)
            data=folder/"data"
            c.wait((data/"desktop.json").is_file,"persist titles")
            assert json.loads((data/"settings.json").read_bytes())["bookmarks"]==urls
            desktop=json.loads((data/"desktop.json").read_bytes())
            assert len(desktop["titles"])==len(desktop["folders"])==1000
            assert desktop["titles"][urls[-1]]=="测试文档0999"
            report["after_import"]=sample()
        else:
            report["restarted"]=sample()
        send_checked(main,0x111,130,0)
        address=ui.GetDlgItem(main,107)
        def lookup(query,expected):
            raw=ctypes.create_unicode_buffer(query)
            start=time.perf_counter_ns()
            assert send_checked(address,0xc,0,ctypes.addressof(raw))
            elapsed=(time.perf_counter_ns()-start)/1e6
            dropdown=ui.GetDlgItem(main,600)
            actual=send_checked(dropdown,0x18b,0,0) if dropdown and ui.IsWindowVisible(dropdown) else 0
            assert actual==expected,(actual,expected)
            return round(elapsed,3)
        lookup("测试文档",6)
        lookup("测试文档0999",1)
        timings={"last_ms":[],"miss_ms":[]}
        for _ in range(30):
            timings["miss_ms"].append(lookup("不存在的文档",0))
            timings["last_ms"].append(lookup("测试文档0999",1))
        stage="reopened" if restart else "imported"
        report[stage]=timings
        print(stage,"median synchronous edit ms",{k:median(v) for k,v in timings.items()},flush=True)
        assert not hits,hits
        if restart:
            send_checked(address,0x100,40,1)
            send_checked(address,0x100,13,1)
            c.wait(lambda:"/entry/999" in hits,"visit final result only on acceptance")
            assert [p for p in hits if p.startswith("/entry/")]==["/entry/999"]
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(25)==0
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

assert os.environ["RUNNER_ENVIRONMENT"]=="github-hosted"
assert not ui.FindWindowW("MyNewBrowser",None)
name="mybrowser-windows-compact-x64"
with tempfile.TemporaryDirectory() as tmp,ThreadingHTTPServer(("127.0.0.1",0),Fixture) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        root=Path(tmp)
        with ZipFile(name+".zip") as archive:archive.extractall(root)
        folder=root/name
        info=json.loads((folder/"BUILDINFO.json").read_bytes())
        assert info["version"]==os.environ["RELEASE"] and info["target"]=="compact"
        report=dict(version=info["version"],edition=info["target"],bookmarks=1000)
        urls=[f"http://127.0.0.1:{server.server_port}/entry/{i}" for i in range(1000)]
        bookmarks=root/"fixture.html"
        lines=["<!DOCTYPE NETSCAPE-Bookmark-file-1>","<DL><p>","<DT><H3>文档</H3>","<DL><p>"]
        lines += [f'<DT><A HREF="{url}">测试文档{i:04d}</A>' for i,url in enumerate(urls)]
        bookmarks.write_text("\n".join(lines+["</DL><p>","</DL><p>"]),encoding="utf-8")
        for restart in (False,True):exercise(folder,bookmarks,report,restart)
        report["target_requests"]=hits
        print("Memory",{k:report[k] for k in ("empty","after_import","restarted")},"requests",hits,flush=True)
        Path("bookmark-load.json").write_text(json.dumps(report,indent=2))
    finally:server.shutdown()
