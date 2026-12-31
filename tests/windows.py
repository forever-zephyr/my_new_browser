"""Drive the packaged Win32 window externally, including its normal exit path."""
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from threading import Thread
from pathlib import Path
from ctypes import wintypes as wt
from windows_search import send_checked
import subprocess, sys, ctypes, time, json, os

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
cef=sys.argv[3] in ("cef","compact")
assert (folder/"mybrowser.dll").exists()==cef
assert (folder/"libcef.dll").exists()==cef
if cef:
    origin = json.loads((folder/"ENGINE.json").read_text(encoding="utf-8"))
    pin = Path("ci/source-sdk.json")
    if os.environ.get("ENGINE_INPUT"):
        pin = Path(os.environ["ENGINE_INPUT"])/"source-sdk.json"
    assert origin == {"origin": "source-build", **json.loads(pin.read_text())}
    print("Packaged engine:",origin["origin"],origin["sha256"],flush=True)

def startup_dialogs():
    callback = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    @callback
    def report(hwnd, child):
        pid = wt.DWORD()
        ui.GetWindowThreadProcessId(wt.HWND(hwnd), ctypes.byref(pid))
        if pid.value == proc.pid:
            caption = ctypes.create_unicode_buffer(2048)
            kind = ctypes.create_unicode_buffer(100)
            ui.GetClassNameW(wt.HWND(hwnd), kind, len(kind))
            ui.GetWindowTextW(wt.HWND(hwnd), caption, len(caption))
            if child or kind.value == "#32770" or ui.IsWindowVisible(wt.HWND(hwnd)):
                print("Browser window", kind.value, ascii(caption.value), flush=True)
            if kind.value == "#32770":
                ui.EnumChildWindows(wt.HWND(hwnd), report, 1)
        return True
    ui.EnumWindows(report, 0)


def wait_for(predicate,label,timeout=65):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline and proc.poll() is None:
        if predicate():return
        time.sleep(.2)
    if cef:
        from windows_startup import diagnostics
        diagnostics(proc,folder)
    startup_dialogs()
    stages=folder/"startup.log"
    if stages.exists():
        print("Host checkpoints",stages.read_text(),flush=True)
    subprocess.run(["powershell.exe","-NoProfile","-Command",r"""
      Get-CimInstance Win32_Process -Filter "Name='mybrowser.exe'" |
        ForEach-Object { [regex]::Matches($_.CommandLine,'--(type|utility-sub-type|service-sandbox-type)=[^ ]+') |
          ForEach-Object { $_.Value } }
    """],timeout=15)
    for log in folder.rglob("*.log"):
        if log.name.lower() in ("debug.log", "chrome_debug.log", "cef-test.log", "renderer.log"):
            lines = log.read_bytes().splitlines()
            events = [line for line in lines if any(term in line.lower() for term in
                      (b":fatal:", b":error:", b":warning:", b"danglingptr", b"denied", b"exit_code", b"cannot access", b"renderer error", b"launch failed"))]
            print("CEF diagnostic", log.name, len(events), "events", flush=True)
            for line in events[:45]+lines[-12:]:
                print(ascii(line[:480]), flush=True)
    raise AssertionError((label,proc.poll(),requests))

def sample():
    command = """$browser = @(Get-Process -Name mybrowser | Where-Object { $_.Path -eq $env:BROWSER_EXE })
    if (!$browser.Count) { throw 'No browser processes' }
    Write-Output $browser.Count
    Write-Output ($browser | Measure-Object -Sum PrivateMemorySize64).Sum"""
    data=subprocess.check_output(["powershell.exe","-NoProfile","-Command",command],
        env=dict(os.environ,BROWSER_EXE=str(folder/'mybrowser.exe')),text=True)
    return list(map(int,data.split()))

with ThreadingHTTPServer(('127.0.0.1',18123),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    root=folder/'data'
    print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Starting packaged window',flush=True)
    proc=subprocess.Popen([str(folder/'mybrowser.exe')],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    try:
        def fresh():
            h=ui.FindWindowW('MyNewBrowser',None)
            return h and ui.IsWindowVisible(wt.HWND(ui.GetDlgItem(h,124))) and h
        # SearchBox is the native start page control, visible only without a URL.
        wait_for(fresh,'fresh profile start page')
        ui.PostMessageW(fresh(),0x10,0,0)
        assert proc.wait(25)==0
    except BaseException:
        server.shutdown()
        raise
    finally:
        if proc.poll() is None:proc.terminate()
    root.mkdir(exist_ok=True)
    settings=root/'settings.json'
    settings.write_text(json.dumps(dict(schema=1,bookmarks=[],javascript=True,zoom=100,
                                        home='http://127.0.0.1:18123/index.html')))
    print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Starting packaged window',flush=True)
    proc=subprocess.Popen([str(folder/'mybrowser.exe')],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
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
        def count():return send_checked(tabs,0x1304,0,0)
        assert count()==1
        time.sleep(2)
        if cef:
            subprocess.run(["powershell.exe","-NoProfile","-File","tests/window_capture.ps1",str(h)],check=True)
            (Path(os.environ["RUNNER_TEMP"])/"new-tab.png").replace(Path(os.environ["RUNNER_TEMP"])/"loaded-page.png")
        start=sample()
        for n in range(2,10):
            send_checked(ui.GetDlgItem(h,105),0xf5,0,0)
            wait_for(lambda:count()==n,'open tab')
        time.sleep(3)
        end=sample()
        stats=dict(version=sys.argv[1],flavor=sys.argv[3],initial=start,final=end,
                   extra_home_requests=requests.count('/index.html')-1,
                   private_delta_MiB=round((end[1]-start[1])/1048576,2))
        print('Tab measurements',stats,flush=True)
        with open(os.environ['GITHUB_STEP_SUMMARY'],'a') as report:
            print('Eight new tabs, [processes, private bytes] ·',stats,file=report)
        assert stats["extra_home_requests"]==0
        for n in range(8,1,-1):
            ui.PostMessageW(h,0x111,106,0)
            wait_for(lambda:count()==n,'close tab')
        subprocess.run(["powershell.exe","-NoProfile","-File","tests/window_capture.ps1",str(h)],check=True)
        def index():return send_checked(tabs,0x130B,0,0)
        def tab_click(x,button):
            ui.PostMessageW(tabs,button,0,(20<<16)|x)
        tab_click(50,0x202)
        wait_for(lambda:index()==0,'select first tab')
        tab_click(280,0x202)
        wait_for(lambda:index()==1,'select local tab')
        send_checked(ui.GetDlgItem(h,103),0xf5,0,0)
        wait_for(lambda:loaded(2),'navigate local tab to homepage')
        tab_click(280,0x208)
        wait_for(lambda:count()==1,'middle-click to close loaded tab')
        ui.PostMessageW(h,0x111,109,0)
        wait_for(lambda:bool(json.loads(settings.read_text())['bookmarks']),'bookmark first page')
        print('Verified tabs, bookmark and JS mode:',cef,flush=True)
        ui.PostMessageW(h,0x10,0,0)
        assert proc.wait(25)==0
    except (TimeoutError,subprocess.TimeoutExpired):
        from windows_startup import diagnostics
        diagnostics(proc,folder)
        raise
    finally:
        if proc.poll() is None:proc.terminate()
        server.shutdown()
