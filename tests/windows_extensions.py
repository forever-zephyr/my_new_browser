"""Prove MV3 execution and removal across real CEF restarts with a local page."""
import json
import ctypes
import os
import hashlib
import faulthandler
import struct
import zlib
import subprocess
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread, Event
from windows_search import ui
from windows_startup import diagnostics
from windows_extension_ui import Manager, Controls, visible, kind, text, capture

folder=Path(sys.argv[1]).resolve()
data=folder/"data"
data.mkdir(exist_ok=True)
settings=data/"settings.json"
registry=data/"extensions.json"
assert not settings.exists() and not registry.exists() and not (data/"theme.txt").exists()
assert (folder/"examples/reading/manifest.json").is_file()
directory=folder/"本地 Test extension"
directory.mkdir()
script=directory/"mark.js"
script.write_text("document.documentElement.dataset.testExtension='ready';")
def chunk(tag,data):
    return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))

(directory/"icon.png").write_bytes(b"\x89PNG\r\n\x1a\n"+
    chunk(b"IHDR",struct.pack(">IIBBBBB",32,32,8,2,0,0,0))+
    chunk(b"IDAT",zlib.compress((b"\x00"+bytes((181,17,206))*32)*32))+chunk(b"IEND",b""))
(directory/"popup.html").write_text('<title>Waiting</title><script src="popup.js"></script>')
(directory/"popup.js").write_text("if(chrome.runtime.id===location.host)document.title='MV3 ready '+chrome.runtime.id;")
native=str(directory)
digest=hashlib.sha256((native[0].upper()+native[1:]).encode("utf-16-le")).hexdigest()[:32]
extension_id="".join(chr(97+int(n,16)) for n in digest)
(directory/"settings.html").write_text('<title>Waiting</title><script src="settings.js"></script>')
(directory/"settings.js").write_text("if(chrome.runtime.id===location.host)document.title='Settings '+chrome.runtime.id;")
manifest={"options_ui":{"page":"settings.html","open_in_tab":False},"action":{"default_title":"Test popup","default_popup":"popup.html","default_icon":{"32":"icon.png"}},
          "manifest_version":3,"name":"Local check","version":"1.0",
          "content_scripts":[{"matches":["http://127.0.0.1/*"],"js":["mark.js"],"run_at":"document_end"}]}
path=directory/"manifest.json"
path.write_text(json.dumps(manifest))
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

def check(expected,action=None):
    print(time.strftime("%Y-%m-%d %H:%M:%S"),"MV3 expected",expected,"next action",action,flush=True)
    faulthandler.dump_traceback_later(45,repeat=True)
    ready.clear()
    finished.clear()
    (folder/"startup.log").unlink(missing_ok=True)
    app=subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    try:
        if not finished.wait(30):
            diagnostics(app,folder)
            raise AssertionError(("No browser response",app.poll()))
        assert ready.is_set()==expected,("Unexpected extension state",ready.is_set(),app.poll())
        window=ui.FindWindowW("MyNewBrowser",None)
        assert window and ui.GetDlgItem(window,131)
        controls=Controls(app,window)
        button=ui.GetDlgItem(window,150)
        assert bool(button)==(expected and action!="standalone")
        def popup():
            assert text(button)=="Test popup"
            if ui.IsWindowVisible(button):controls.click(window,150)
            else:assert ui.PostMessageW(window,0x111,150,0)  # menu command for a hidden action
            h=controls.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mbaction"),None),"popup")
            try:
                controls.wait(lambda:text(h).endswith("MV3 ready "+extension_id),"extension runtime")
            except AssertionError:
                print("Popup title",ascii(text(h)),flush=True)
                raise
            print("Extension popup runtime ID matches Chromium path ID",flush=True)
            return h
        if expected and action!="standalone":
            assert bool(ui.IsWindowVisible(button))==(action!="pin")
            if action!="pin":capture(window,"extension-action")
            print("Opening action popup",flush=True)
            h=popup()
            ui.PostMessageW(h,0x10,0,0)
            controls.wait(lambda:not ui.IsWindow(h),"popup close")
        if action=="pin":
            manager=Manager(app,window)
            controls.dismiss(manager.h,509)
            options=controls.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mbaction"),None),"options")
            controls.wait(lambda:text(options).endswith("Settings "+extension_id),"options_ui runtime")
            assert ui.PostMessageW(options,0x10,0,0)
            controls.wait(lambda:not ui.IsWindow(options),"options closed")
            print("Verified options_ui runtime and extension origin",flush=True)
        if expected and action=="disable":
            # The same local MV3 fixture must run only in the ordinary profile.
            ready.clear()
            finished.clear()
            assert ui.PostMessageW(window,0x111,171,0)
            controls.wait(lambda:"临时浏览" in text(window),"temporary title")
            assert not ui.IsWindowVisible(button)
            manager=Manager(app,window)
            assert not ui.IsWindowEnabled(ui.GetDlgItem(manager.h,509))
            manager.close()
            url=ctypes.create_unicode_buffer(f"http://127.0.0.1:{server.server_port}/")
            assert ui.SendMessageW(ui.GetDlgItem(window,107),0xc,0,ctypes.addressof(url))
            assert ui.PostMessageW(window,0x111,108,0)
            assert finished.wait(20),"temporary page response"
            assert not ready.is_set(),"ordinary extension injected into temporary context"
            assert ui.PostMessageW(window,0x111,106,0)
            controls.wait(lambda:"临时浏览" not in text(window) and ui.IsWindowVisible(button),"return to normal profile")
            print("Verified regular MV3 content script absent in temporary profile",flush=True)
        if action in ("hide","pin"):
            pin=action=="pin"
            if pin:ui.SendMessageW(window,0x111,137,0)
            manager=Manager(app,window)
            handle=ui.GetDlgItem(manager.h,507)
            assert ui.IsWindowEnabled(handle) and text(handle)==("固定到工具栏" if pin else "从工具栏隐藏")
            capture(manager.h,"extensions-night" if pin else "extensions")
            if not pin:
                # Change the file while the manager is already open. A stale
                # "disable" action must not silently accept the new permissions.
                before=registry.read_bytes()
                original=path.read_bytes()
                path.write_text(json.dumps(dict(manifest,permissions=["storage"])))
                manager.click(manager.h,509)
                manager.notice("无法更新扩展","扩展选项不可用")
                assert not ui.IsWindowEnabled(ui.GetDlgItem(manager.h,509))
                manager.click(manager.h,504)
                manager.approve(False,"storage")
                assert registry.read_bytes()==before
                path.write_bytes(original)
            manager.click(manager.h,507)
            controls.wait(lambda:json.loads(registry.read_bytes())[0].get("pinned")==pin,"persist toolbar choice")
            assert json.loads(registry.read_bytes())[0]["enabled"]
            manager.close()
            controls.wait(lambda:bool(ui.IsWindowVisible(button))==pin,"toolbar updated after closing manager")
            if pin:
                ui.SendMessageW(window,0x111,136,0)
                capture(window,"extension-action")
            h=popup()
            assert ui.PostMessageW(h,0x10,0,0)
            controls.wait(lambda:not ui.IsWindow(h),"popup after pin change")
            print("Verified toolbar visibility and popup with pin",pin,flush=True)
        elif action=="standalone":
            manager=Manager(app,window)
            assert not ui.IsWindowEnabled(ui.GetDlgItem(manager.h,507))
            controls.dismiss(manager.h,509)
            options=controls.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mbaction"),None),"standalone options")
            controls.wait(lambda:text(options).endswith("Stored "+extension_id),"options_page storage.local")
            assert ui.PostMessageW(options,0x10,0,0)
            controls.wait(lambda:not ui.IsWindow(options),"standalone options closed")
            print("Verified options_page and storage without an action",flush=True)
        elif action:
            manager=Manager(app,window)
            if action=="add":
                manager.add(path,registry)
            elif action=="remove":
                manager.remove(path,registry)
            else:
                manager.toggle(action!="disable",registry,"storage" if action=="review" else None)
            manager.close()
        if action=="remove":
            popup()  # The startup snapshot is valid until the main window closes.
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
        faulthandler.cancel_dump_traceback_later()
        if app.poll() is None:
            app.terminate()
            app.wait(10)

with ThreadingHTTPServer(("127.0.0.1",0),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    try:
        settings.write_text(json.dumps(dict(schema=1,bookmarks=[],javascript=True,zoom=100,
            home=f"http://127.0.0.1:{server.server_port}/")))
        check(False,"add")
        # Exercise backward compatibility with the pre-pin extension registry.
        old,=json.loads(registry.read_bytes())
        old.pop("pinned",None)
        registry.write_text(json.dumps([old]))
        check(True,"hide")
        check(True,"pin")
        check(True,"disable")
        check(False,"enable")
        (directory/"worker.js").write_text("""
          chrome.runtime.onMessage.addListener((message,sender,reply)=>{
            if(message!=='fixture'||sender.id!==chrome.runtime.id)return;
            chrome.storage.local.set({example:'ok'}).then(()=>reply('stored'));
            return true;
          });
        """)
        (directory/"popup.js").write_text("""
          async function probe(){
            if(chrome.runtime.id!==location.host)throw Error('runtime');
            const result=await chrome.runtime.sendMessage('fixture');
            const row=await chrome.storage.local.get('example');
            if(result!=='stored'||row.example!=='ok')throw Error('storage');
            document.title='MV3 ready '+chrome.runtime.id;
          }
          probe().catch(e=>document.title='Probe failed '+e.message);
        """)
        path.write_text(json.dumps(dict(manifest,permissions=["storage"],background={"service_worker":"worker.js"})))
        check(False,"review")
        check(True,"remove")
        print("Verified MV3 service worker, runtime messaging and storage.local",flush=True)
        check(False)
        standalone=dict(manifest,options_page="settings.html",permissions=["storage"])
        del standalone["action"],standalone["options_ui"]
        (directory/"settings.js").write_text("""
          (async()=>{
            await chrome.storage.local.set({optionsValue:42});
            if ((await chrome.storage.local.get('optionsValue')).optionsValue===42)
              document.title='Stored '+chrome.runtime.id;
          })();
        """)
        assert json.loads(registry.read_bytes())==[]
        registry.unlink()
        path.write_text(json.dumps(standalone))
        check(False,"add")
        check(True,"standalone")
        # An older registry entry cannot opt a V2 manifest into loading.
        legacy=dict(manifest,manifest_version=2)
        path.write_text(json.dumps(legacy))
        registry.write_text(json.dumps([dict(path=directory.name,enabled=True,
            manifest=json.dumps(legacy,separators=(",",":"),sort_keys=True))]))
        check(False)
    finally:
        server.shutdown()
        settings.unlink(missing_ok=True)
        registry.unlink(missing_ok=True)
        (data/"theme.txt").unlink(missing_ok=True)
