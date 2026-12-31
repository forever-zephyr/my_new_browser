"""Repeated clean starts of a test ZIP on a disposable Windows runner."""
import ctypes
from ctypes import wintypes as wt
import os
from pathlib import Path
import subprocess
import sys
import time
from windows_search import ui

def diagnostics(proc, folder):
    if proc.poll() is not None:
        print('Unexpected exit',proc.returncode,flush=True)
        return
    subprocess.run(["powershell.exe","-NoProfile","-Command",r"""
        $p=Get-Process -Id $env:BROWSER_TEST_PID
        $p | Select-Object Name,Id,CPU,Threads,Responding
        $p.Threads | Select-Object Id,ThreadState,WaitReason,TotalProcessorTime | Format-Table
        # Keep only aggregate flags, never command lines or profile paths.
        $children=@(Get-CimInstance Win32_Process -Filter "ParentProcessId = $($p.Id)" |
            Where-Object { $_.Name -eq "mybrowser.exe" -and $_.CommandLine })
        $heap=@($children | Where-Object { $_.CommandLine -match '(?:^|\s)--subprocess-heap-profiling(?:\s|$|=)' })
        Write-Host "Readable children:" $children.Count "Heap sampling switch present:" ($heap.Count -gt 0)
        $cdb="C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe"
        if (Test-Path $cdb) {
            & $cdb -pv -p $p.Id -c '~0k 30;~*k 8;q'
        }
    """],env=dict(os.environ,BROWSER_TEST_PID=str(proc.pid)),timeout=30)
    for name in ('startup.log','cef-test.log'):
        log=folder/name
        if log.exists():
            print(name,flush=True)
            for line in log.read_bytes().splitlines()[-12:]:
                print(ascii(line[:250]),flush=True)

def cycle(folder):
    app=subprocess.Popen([str(folder/'mybrowser.exe')],cwd=folder)
    try:
        start=time.monotonic()
        while time.monotonic()-start<15 and app.poll() is None:
            h=ui.FindWindowW("MyNewBrowser",None)
            pid=wt.DWORD()
            if h and ui.GetWindowThreadProcessId(h,ctypes.byref(pid)) and pid.value==app.pid:
                if ui.IsWindowVisible(wt.HWND(ui.GetDlgItem(h,124))):
                    print('Visible in',round(time.monotonic()-start,2),flush=True)
                    ui.PostMessageW(h,0x10,0,0)
                    return app.wait(25)==0
            time.sleep(.1)
        diagnostics(app,folder)
        return False
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(15)

if __name__=='__main__':
    folder=Path(sys.argv[1]).resolve()
    assert not (folder/'data/settings.json').exists()
    for attempt in range(10):
        print(time.strftime('%Y-%m-%d %H:%M:%S'),'Start',attempt+1,flush=True)
        assert cycle(folder)
