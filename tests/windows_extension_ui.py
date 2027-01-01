"""Exercise the native manager and system file picker on an isolated Actions desktop."""
import ctypes
from ctypes import wintypes as wt
import json
import errno
import os
from pathlib import Path
import subprocess
import time
from windows_search import ui

ui.GetWindow.restype=ui.GetParent.restype=wt.HWND
ui.GetWindow.argtypes=[wt.HWND,wt.UINT]
ui.GetParent.argtypes=[wt.HWND]
ui.IsWindowVisible.argtypes=ui.IsWindowEnabled.argtypes=ui.IsWindow.argtypes=[wt.HWND]
callback=ctypes.WINFUNCTYPE(wt.BOOL,wt.HWND,wt.LPARAM)


def kind(hwnd):
    buf=ctypes.create_unicode_buffer(128)
    ui.GetClassNameW(wt.HWND(hwnd),buf,len(buf))
    return buf.value.lower()


def text(hwnd):
    buf=ctypes.create_unicode_buffer(8192)
    copied=ctypes.c_size_t()
    if not ui.SendMessageTimeoutW(wt.HWND(hwnd),0xd,wt.WPARAM(len(buf)),wt.LPARAM(ctypes.addressof(buf)),
                                  0x2,5000,ctypes.byref(copied)):
        if not ui.IsWindow(hwnd):return ""
        raise AssertionError(("WM_GETTEXT timeout",kind(hwnd)))
    return buf.value


def visible(pid,parent=None):
    result=[]
    @callback
    def visit(h,_):
        source=wt.DWORD()
        ui.GetWindowThreadProcessId(h,ctypes.byref(source))
        if source.value==pid and ui.IsWindowVisible(h):
            result.append(h)
        return True
    if parent:
        ui.EnumChildWindows(wt.HWND(parent),visit,0)
    else:
        ui.EnumWindows(visit,0)
    return result


def capture(h,name):
    subprocess.run(["powershell.exe","-NoProfile","-File","tests/window_capture.ps1",str(h),name],check=True,timeout=30)


class Controls:
    def __init__(self,app,main):
        self.app=app
        self.main=main

    def wait(self,fn,label):
        end=time.monotonic()+15
        while time.monotonic()<end:
            if self.app.poll() is not None:
                raise AssertionError((label,"exit",self.app.returncode))
            try:
                result=fn()
            except PermissionError as exc:
                # An atomic MoveFileEx replacement can briefly deny a file
                # probe. Keep the original deadline and report persistent locks.
                code=getattr(exc,"winerror",None)
                if not exc.filename or not (code in (5,32,33) or (code is None and exc.errno==errno.EACCES)):
                    raise
                if time.monotonic()+.08>=end:raise
                print("Retrying file probe during replacement",Path(exc.filename).name,code or exc.errno,flush=True)
                result=None
            if result:
                return result
            time.sleep(.08)
        for h in visible(self.app.pid):
            if kind(h)=="#32770":
                print("Dialog",ascii(text(h)),[(kind(c),ui.GetDlgCtrlID(wt.HWND(c))) for c in visible(self.app.pid,h)],flush=True)
        raise AssertionError("Timeout: "+label)

    def dialog(self,title):
        return self.wait(lambda:next((h for h in visible(self.app.pid)
            if h!=getattr(self,"h",None) and kind(h)=="#32770" and ui.IsWindowEnabled(h) and text(h)==title),None),ascii(title))

    def click(self,parent,identifier):
        handle=self.wait(lambda:ui.GetDlgItem(parent,identifier),f"control {identifier}")
        self.wait(lambda:ui.IsWindowEnabled(handle) and ui.IsWindowVisible(handle),f"enabled {identifier}")
        assert ui.PostMessageW(handle,0xf5,0,0)

    def dismiss(self,h,button):
        self.click(h,button)
        self.wait(lambda:not ui.IsWindow(h),"close modal dialog")

    def notice(self,title,expected):
        dialog=self.dialog(title)
        controls=visible(self.app.pid,dialog)
        buttons=[h for h in controls if kind(h)=="button"]
        message=" ".join(text(h) for h in controls if kind(h)=="static")
        assert len(buttons)==1 and expected in message,ascii(message)
        assert ui.PostMessageW(buttons[0],0xf5,0,0)
        self.wait(lambda:not ui.IsWindow(dialog),"dismiss single-button notice")

    def pick(self,path):
        self.click(self.h,503)
        dlg=self.dialog("选择已解压扩展的 manifest.json")
        self.select_file(dlg,path)

    def select_file(self,dlg,path,suggested=None):
        def edit():
            for c in visible(self.app.pid,dlg):
                if kind(c)=="edit" and (kind(ui.GetParent(c))=="combobox" or ui.GetDlgCtrlID(wt.HWND(c))==1152):
                    return c
        field=self.wait(edit,"filename edit")
        if suggested:
            # IFileSaveDialog initializes the suggested name asynchronously.
            self.wait(lambda:text(field) in (suggested,Path(suggested).stem),"suggested Save As name")
            ui.SendMessageW(field,0xb1,0,-1)
            for char in str(path):
                ui.SendMessageW(field,0x102,ord(char),1)
            time.sleep(.4)
        else:
            filename=ctypes.create_unicode_buffer(str(path))
            assert ui.SendMessageW(field,0xc,0,ctypes.addressof(filename))
        assert text(field)==str(path),ascii(text(field))
        self.click(dlg,1)
        self.wait(lambda:not ui.IsWindow(dlg),"accept selected file")

class Manager(Controls):
    def __init__(self,app,main):
        super().__init__(app,main)
        self.click(main,131)
        self.h=self.dialog("本地扩展")

    def approve(self,yes,extra=None):
        dlg=self.dialog("确认本地扩展权限")
        review=text(ui.GetDlgItem(dlg,502))
        assert "Local check" in review and "http://127.0.0.1/*" in review and "本地 Test extension" in review,ascii(review)
        if extra:
            assert extra in review
        self.dismiss(dlg,6 if yes else 2)
        self.wait(lambda:ui.IsWindowEnabled(self.h),"return from approval")

    def count(self):
        return ui.SendMessageW(ui.GetDlgItem(self.h,501),0x18b,0,0)

    def add(self,path,registry):
        print("Test cancel, approval, duplicate folder and portable record",flush=True)
        assert self.count()==0 and not ui.IsWindowEnabled(ui.GetDlgItem(self.h,504))
        original=path.read_bytes()
        # Invalid version and a manifest edited during review must leave no entry.
        for version in ["0.0","1.02","65536","1.2.3.4.5"]:
            path.write_text(json.dumps(dict(json.loads(original),version=version)))
            self.pick(path)
            self.notice("无法更新扩展","版本号无效")
            assert not registry.exists() and self.count()==0
        path.write_bytes(original)
        self.pick(path)
        prompt=self.dialog("确认本地扩展权限")
        path.write_text(json.dumps(dict(json.loads(original),permissions=["alarms"])))
        self.dismiss(prompt,6)
        self.notice("无法更新扩展","确认期间清单已更改")
        assert not registry.exists() and self.count()==0
        print("Rejected four invalid versions and edits during approval",flush=True)
        path.write_bytes(original)
        self.pick(path)
        self.approve(False)
        assert not registry.exists() and self.count()==0
        self.pick(path)
        self.approve(True)
        self.wait(lambda:self.count()==1,"registered extension")
        record,=json.loads(registry.read_bytes())
        assert record["path"]==path.parent.name and record["enabled"]
        assert json.loads(record["manifest"])==json.loads(path.read_bytes())
        assert "重启" in text(ui.GetDlgItem(self.h,506)) or "退出" in text(ui.GetDlgItem(self.h,506))
        assert not ui.IsWindowEnabled(ui.GetDlgItem(self.h,507))
        assert not ui.IsWindowEnabled(ui.GetDlgItem(self.h,509))
        self.pick(path)
        self.notice("本地扩展","已经登记")
        assert self.count()==1

    def toggle(self,enabled,registry,extra=None):
        print("Toggle through manager",enabled,extra,flush=True)
        self.click(self.h,504)
        if enabled:
            self.approve(True,extra)
        self.wait(lambda:json.loads(registry.read_bytes())[0]["enabled"]==enabled and
                  (not extra or extra in json.loads(registry.read_bytes())[0]["manifest"]),"toggle saved")

    def remove(self,path,registry):
        print("Cancel removal, then remove registration only",flush=True)
        self.click(self.h,505)
        self.dismiss(self.dialog("移除记录"),7)
        assert self.count()==1
        self.click(self.h,505)
        self.dismiss(self.dialog("移除记录"),6)
        self.wait(lambda:self.count()==0,"empty after removal")
        assert json.loads(registry.read_bytes())==[] and path.is_file()

    def close(self):
        self.dismiss(self.h,1)
        self.wait(lambda:ui.IsWindowEnabled(self.main),"return to browser")
