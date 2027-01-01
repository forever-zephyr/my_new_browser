"""Export only disposable synthetic bookmarks using the runner's actual Chrome."""
import ctypes
from ctypes import wintypes as wt
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time
from urllib.request import Request,urlopen
from urllib.error import HTTPError
from windows_extension_ui import Controls,callback,kind,text,visible
from windows_search import ui

def export(target):
    assert os.environ.get("RUNNER_ENVIRONMENT")=="github-hosted"
    profile=target.parent/"synthetic-chrome"
    assert not profile.exists() and not target.exists()
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        port=sock.getsockname()[1]
    driver=subprocess.Popen(["chromedriver",f"--port={port}"])
    session=None
    def call(path,body=None,method=None):
        req=Request(f"http://127.0.0.1:{port}"+path,None if body is None else json.dumps(body).encode(),
                    {"Content-Type":"application/json"},method=method)
        try:
            with urlopen(req,timeout=30) as reply:return json.load(reply)["value"]
        except HTTPError as err:
            raise AssertionError(json.load(err)["value"]["message"][:300]) from err
    def listening():
        try:return call("/status")["ready"]
        except OSError:return False
    try:
        controls=Controls(driver,None)
        controls.wait(listening,"ChromeDriver")
        caps=call("/session",{"capabilities":{"alwaysMatch":{"browserName":"chrome",
            "goog:chromeOptions":{"args":["--user-data-dir="+str(profile),"--no-first-run","--no-default-browser-check"]}}}})
        print("Clean Chrome profile",caps["capabilities"]["browserVersion"],flush=True)
        session="/session/"+caps["sessionId"]
        call(session+"/url",{"url":"chrome://bookmarks/"})
        result=call(session+"/execute/async",{"args":[],"script":"""
          const done=arguments[0];
          (async()=>{
            const [root]=await chrome.bookmarks.getTree();
            const bar=root.children[0];
            if(bar.children.length)throw Error("expected an empty bookmark bar");
            const group=await chrome.bookmarks.create({parentId:bar.id,title:'中文 & 研究'});
            for(const [title,url] of [['资料库 & 示例','https://example.org/saved?a=1&b=2'],
                                      ['已收藏','https://example.org/one'],
                                      ['重复','https://example.org/saved?a=1&b=2'],
                                      ['设置','chrome://settings/']]){
              await chrome.bookmarks.create({parentId:group.id,title,url});
            }
            chrome.bookmarkManagerPrivate.export();
            done('export');
          })().catch(e=>done(String(e)));
        """})
        assert result=="export",ascii(result)
        # Chrome may host the file picker in a separate utility process.
        def picker():
            found=[]
            @callback
            def visit(h,_):
                if ui.IsWindowVisible(h) and kind(h)=="#32770":
                    pid=wt.DWORD()
                    ui.GetWindowThreadProcessId(h,ctypes.byref(pid))
                    for child in visible(pid.value,h):
                        if kind(child)=="edit" and text(child).lower().startswith("bookmarks"):
                            found.append((h,pid.value,text(child)))
                return True
            ui.EnumWindows(visit,0)
            return found[0] if len(found)==1 else None
        dlg,pid,suggested=controls.wait(picker,"Chrome export picker")
        class Picker:
            def poll(self):return driver.poll()
        picker_process=Picker()
        picker_process.pid=pid
        Controls(picker_process,None).select_file(dlg,target,suggested)
        controls.wait(lambda:target.exists() and target.read_bytes().rstrip().endswith(b"</DL><p>"),"complete HTML")
        raw=target.read_bytes()
        assert raw.count(b"<DT><A HREF=")==4 and b"saved?a=1&b=2" in raw
        print("Chrome exported",len(raw),"bytes, SHA-256",hashlib.sha256(raw).hexdigest(),flush=True)
    finally:
        try:
            if session:call(session,method="DELETE")
        finally:
            driver.terminate()
            driver.wait(15)

if __name__=="__main__":
    export(Path(sys.argv[1]).resolve())
