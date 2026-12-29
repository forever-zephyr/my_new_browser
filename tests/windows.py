"""Drive the packaged Win32 window externally, including its normal exit path."""
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from threading import Thread
from pathlib import Path
from ctypes import wintypes as wt
import subprocess, sys, ctypes, time, json

requests=[]
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        requests.append(self.path)
        self.send_response(200)
        self.send_header('Content-Type','text/html')
        self.send_header('Cache-Control','no-store')
        self.end_headers()
        if self.path=='/index.html':
            self.wfile.write(b'<title>Local page</title><p>Win32 smoke</p><script>fetch("/v8-ready")</script>')

ui=ctypes.windll.user32
ui.FindWindowW.restype=wt.HWND
ui.GetDlgItem.restype=wt.HWND
ui.GetDlgItem.argtypes=[wt.HWND,ctypes.c_int]
ui.SendMessageW.argtypes=[wt.HWND,wt.UINT,wt.WPARAM,wt.LPARAM]
ui.PostMessageW.argtypes=[wt.HWND,wt.UINT,wt.WPARAM,wt.LPARAM]
folder=Path(sys.argv[2]).resolve()
cef=sys.argv[3]=="cef"
assert (folder/"mybrowser.dll").exists()==cef
assert (folder/"libcef.dll").exists()==cef
def wait_for(predicate,label,timeout=35):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline and proc.poll() is None:
        if predicate():return
        time.sleep(.2)
    raise AssertionError((label,proc.poll(),requests))

with ThreadingHTTPServer(('127.0.0.1',18123),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    root=folder/'data'
    root.mkdir()
    settings=root/'settings.json'
    settings.write_text(json.dumps(dict(schema=1,bookmarks=[],javascript=True,zoom=100,
                                        home='http://127.0.0.1:18123/index.html')))
    proc=subprocess.Popen([str(folder/'mybrowser.exe')],cwd=folder)
    try:
        def loaded(n):
            return requests.count('/index.html')>=n and (not cef or requests.count('/v8-ready')>=n)
        wait_for(lambda:loaded(1),'first navigation')
        h=ui.FindWindowW('MyNewBrowser',None)
        assert h
        title=ctypes.create_unicode_buffer(256)
        ui.GetWindowTextW(wt.HWND(h),title,256)
        print('Loaded',title.value.encode('utf-8'),flush=True)
        assert sys.argv[1] in title.value
        tabs=ui.GetDlgItem(h,104)
        assert tabs
        def count():return ui.SendMessageW(tabs,0x146,0,0)
        assert count()==1
        ui.PostMessageW(h,0x111,105,0)
        wait_for(lambda:loaded(2) and count()==2,'second tab')
        ui.PostMessageW(h,0x111,106,0)
        wait_for(lambda:count()==1,'close second tab')
        ui.PostMessageW(h,0x111,109,0)
        wait_for(lambda:bool(json.loads(settings.read_text())['bookmarks']),'bookmark first page')
        print('Verified tabs, bookmark and JS mode:',cef,flush=True)
        ui.PostMessageW(h,0x10,0,0)
        assert proc.wait(25)==0
    finally:
        if proc.poll() is None:proc.terminate()
        server.shutdown()
