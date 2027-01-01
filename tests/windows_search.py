"""Run on a clean extracted browser in an isolated Windows Actions job."""
import ctypes
import os
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from threading import Event,Thread
from ctypes import wintypes as wt
from pathlib import Path
from urllib.parse import parse_qs,urlsplit
import subprocess
import sys
import time

ui = ctypes.windll.user32
ui.FindWindowW.restype = wt.HWND
ui.GetDlgItem.restype = wt.HWND
ui.GetDlgItem.argtypes = [wt.HWND, ctypes.c_int]
ui.SendMessageW.argtypes = ui.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
ui.GetWindowThreadProcessId.argtypes = [wt.HWND, ctypes.POINTER(wt.DWORD)]


def send_checked(hwnd, message, wparam, lparam):
    """Bound cross-process calls even when a renderer or the UI thread stalls."""
    result=ctypes.c_size_t()
    if not ui.SendMessageTimeoutW(wt.HWND(hwnd),wt.UINT(message),wt.WPARAM(wparam),wt.LPARAM(lparam),
                                  0x2,5000,ctypes.byref(result)):
        raise TimeoutError(f"Window message {message:#x} failed or timed out")
    return ctypes.c_ssize_t(result.value).value


def check_browser(folder, legacy):
    def wait_for(check, stage, timeout=30):
        print(time.strftime("%Y-%m-%d %H:%M:%S"), stage, flush=True)
        limit = time.monotonic()+timeout
        while time.monotonic() < limit:
            if app.poll() is not None:
                raise RuntimeError(f"{stage}: browser exit {app.returncode:#x}")
            result = check()
            if result:
                return result
            time.sleep(.12)
        if stage.startswith("Submit"):
            print("Address at timeout", ascii(text(address)), "edit", ascii(text(edit)), "focused", focused(edit), flush=True)
            callback = ctypes.WINFUNCTYPE(wt.BOOL,wt.HWND,wt.LPARAM)
            @callback
            def report(hwnd,child):
                pid = wt.DWORD()
                ui.GetWindowThreadProcessId(hwnd,ctypes.byref(pid))
                kind = ctypes.create_unicode_buffer(64)
                ui.GetClassNameW(wt.HWND(hwnd),kind,len(kind))
                if pid.value==app.pid and (child or kind.value=="#32770"):
                    print("Dialog",kind.value,ascii(text(hwnd)),flush=True)
                    if not child:
                        ui.EnumChildWindows(wt.HWND(hwnd),report,1)
                return True
            ui.EnumWindows(report,0)
            subprocess.run(["powershell.exe","-NoProfile","-Command", "Get-Process mybrowser | Select-Object Id,MainWindowTitle,Responding"])
        raise RuntimeError("Timeout at "+stage)

    def text(h):
        buf = ctypes.create_unicode_buffer(8193)
        send_checked(h, 0xD, len(buf), ctypes.addressof(buf))
        return buf.value

    def write(h, value):
        buf = ctypes.create_unicode_buffer(value)
        return send_checked(h, 0xC, 0, ctypes.addressof(buf))

    def click(h):
        assert h and ui.IsWindowVisible(wt.HWND(h))
        point = (10 << 16) | 25
        send_checked(h, 0x201, 1, point)
        send_checked(h, 0x202, 0, point)

    def window():
        h = ui.FindWindowW("MyNewBrowser", None)
        if not h:
            return None
        pid = wt.DWORD()
        ui.GetWindowThreadProcessId(h, ctypes.byref(pid))
        return h if pid.value == app.pid and ui.IsWindowVisible(wt.HWND(ui.GetDlgItem(h,124))) else None

    def focused(h):
        # GUITHREADINFO contains two DWORDs followed by the active and focus handles.
        buf = ctypes.create_string_buffer(8+6*ctypes.sizeof(wt.HWND)+ctypes.sizeof(wt.RECT))
        wt.DWORD.from_buffer(buf).value = len(buf)
        tid = ui.GetWindowThreadProcessId(main, None)
        return ui.GetGUIThreadInfo(tid, buf) and wt.HWND.from_buffer(buf, 8+ctypes.sizeof(wt.HWND)).value == h

    assert not (folder/"data/settings.json").exists()
    pristine=not (folder/"data").exists() and (folder/"libcef.dll").exists()
    (folder/"startup.log").unlink(missing_ok=True)
    if pristine and not legacy:
        app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
        try:
            main=wait_for(window,"Close initial home without starting Chromium")
            click(ui.GetDlgItem(main,124))
            assert write(ui.GetDlgItem(main,124),"本地草稿")
            stats=subprocess.check_output(["powershell.exe","-NoProfile","-Command",
                "$p=@(Get-Process mybrowser | Where-Object { $_.Path -eq $env:BROWSER_EXE }); "
                "$p.Count; ($p | Measure-Object PrivateMemorySize64 -Sum).Sum"],
                env=dict(os.environ,BROWSER_EXE=str(folder/"mybrowser.exe")),timeout=15)
            count,size=map(int,stats.split())
            print("Native first input processes and private bytes",count,size,flush=True)
            assert count==1 and size>0
            assert ui.PostMessageW(main,0x10,0,0)
            assert app.wait(15)==0 and not (folder/"data").exists()
        finally:
            if app.poll() is None:app.terminate();app.wait(10)
    app = subprocess.Popen([str(folder/"mybrowser.exe")],cwd=folder,env=dict(os.environ,MB_STARTUP_TRACE="1"))
    try:
        main = wait_for(window, "Clean first launch")
        address = ui.GetDlgItem(main, 107)
        search = ui.GetDlgItem(main, 124)
        edit = address if legacy else search
        for _ in range(3):
            click(search)
            wait_for(lambda: focused(edit), "Click homepage search and check focus", 5)
        if not legacy:
            name = ctypes.create_unicode_buffer(32)
            ui.GetClassNameW(wt.HWND(search),name,len(name))
            assert name.value.lower() == "edit"
            # Typing goes to the center field. Escape clears only that field.
            for char in "本地输入":
                send_checked(search,0x102,ord(char),1)
            assert text(search) == "本地输入" and text(address) == ""
            # During IME composition Return belongs to the input method.
            send_checked(search,0x10d,0,0)
            send_checked(search,0x100,13,1)
            send_checked(search,0x10e,0,0)
            time.sleep(.3)
            assert window() and text(address)=="" and text(search)=="本地输入"
            print("Composition Return kept the draft",flush=True)
            if pristine:
                stages=(folder/"startup.log").read_text()
                assert "native input" in stages and "initialized" not in stages,stages
                assert not (folder/"data/chromium").exists()
                send_checked(main,0x111,105,0)
                assert text(search)==""
                send_checked(main,0x111,106,0)
                assert text(search)=="本地输入" and not (folder/"data").exists()
                print("Verified typing and tab drafts before first engine load",flush=True)
            send_checked(search,0x100,27,1)
            assert text(search) == ""
            assert ui.GetDlgItem(main,129)
            send_checked(ui.GetDlgItem(main,129),0xf5,0,0)
            assert window() and focused(search)
        query = "浏览器 test"
        assert write(edit,query)
        assert text(edit) == query,ascii(text(edit))
        ui.PostMessageW(edit,0x100,13,1)
        ui.PostMessageW(edit,0x101,13,1)
        wait_for(lambda: text(address).startswith("https://duckduckgo.com/?q="), "Submit a UTF-8 search")
        if pristine and not legacy:
            assert (folder/"startup.log").read_text().count(" initialized")==1
        target = text(address)
        print("Search target", ascii(target), flush=True)
        assert parse_qs(urlsplit(target).query)["q"] == [query]
        time.sleep(3)
        ui.PostMessageW(main,0x111,105,0)
        wait_for(window, "Open a new tab after search")
        click(search)
        wait_for(lambda: focused(edit), "Refocus search on a new tab", 5)
        if not legacy:
            assert text(search) == ""
            assert write(search,"saved draft")
            send_checked(main,0x111,105,0)
            assert text(search) == ""
            send_checked(main,0x111,106,0)
            assert text(search) == "saved draft"
            for n in range(20):
                click(search)
                send_checked(search,0x203,1,(10<<16)|25)
                send_checked(search,0x202,0,(10<<16)|25)
                assert focused(search) and text(search)=="saved draft",n
                send_checked(main,0x111,105,0)
                assert write(search,"temporary")
                send_checked(main,0x111,106,0)
                assert text(search)=="saved draft",n
            print("20 double clicks with draft restore passed",flush=True)
            received=Event()
            class Target(BaseHTTPRequestHandler):
                def do_GET(self):
                    self.send_response(200)
                    self.send_header("Content-Type","text/html")
                    self.end_headers()
                    self.wfile.write(b"<title>Search arrow</title>")
                    if self.path=="/test":
                        received.set()
            with ThreadingHTTPServer(("127.0.0.1",0),Target) as server:
                Thread(target=server.serve_forever,daemon=True).start()
                try:
                    url=f"http://127.0.0.1:{server.server_port}/test"
                    assert write(search,"  "+url+"  ")
                    arrow=ui.GetDlgItem(main,129)
                    send_checked(arrow,0x201,1,(10<<16)|25)
                    send_checked(arrow,0x202,0,(10<<16)|90)
                    assert not received.wait(.25) and text(address)==""
                    click(arrow)
                    wait_for(lambda: text(address)==url and received.is_set(),"Submit URL with arrow and verify HTTP")
                finally:
                    server.shutdown()
        ui.PostMessageW(main,0x10,0,0)
        assert app.wait(timeout=40) == 0
    except (TimeoutError, RuntimeError, subprocess.TimeoutExpired):
        from windows_startup import diagnostics
        diagnostics(app,folder)
        raise
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(timeout=10)


if __name__ == "__main__":
    check_browser(Path(sys.argv[1]).resolve(), "--legacy" in sys.argv)
