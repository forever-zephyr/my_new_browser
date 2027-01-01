"""Real Win32 dialogs, portable profile restore, consent, rollback and restart."""
import ctypes
from ctypes import wintypes as wt
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from windows_extension_ui import Controls, kind, text, visible, capture
from windows_search import ui

folder=Path(sys.argv[1]).resolve()
data=folder/"data"
config,desktop,activity,theme=[data/name for name in ("settings.json","desktop.json","activity.json","theme.txt")]
one="https://example.org/one"
two="https://example.org/two"
old="https://example.org/old"
new="https://example.org/saved?a=1&b=2"
local=dict(schema=1,home="https://example.org/",bookmarks=[old,one],javascript=True,zoom=100)
layout=dict(schema=1,bookmarkBar=False,showSites=True,sites=[],plain=False,folders={one:"本机"})
record=dict(schema=1,restore=False,record=False,history=["https://example.org/private-history"],tabs=[],selected=0,startup="local")

def read(p):
    return json.loads(p.read_bytes())

def write(p,value):
    p.write_text(json.dumps(value),encoding="utf-8")

def snapshot():
    return [p.read_bytes() for p in (config,desktop,activity,theme)]

def exercise(tmp,restart):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        main=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"),None),"local home")
        def settings():
            assert ui.PostMessageW(main,0x111,170,0)
            return c.dialog("浏览器设置")
        def migrate(button,title,path,suggested=None):
            h=settings()
            c.click(h,706)
            c.wait(lambda:ui.IsWindowVisible(ui.GetDlgItem(h,780)),"transfer section")
            if button==780:capture(h,"transfer")
            c.dismiss(h,button)
            c.select_file(c.dialog(title),path,suggested)
        def preview():
            migrate(781,"选择桌面备份",backup)
            h=c.dialog("确认导入")
            assert ui.SendMessageW(ui.GetDlgItem(h,793),0xf0,0,0)==1
            return h
        if restart:
            h=settings()
            assert text(ui.GetDlgItem(h,714))=="https://example.org/imported"
            assert ui.SendMessageW(ui.GetDlgItem(h,710),0xf0,0,0)==1
            c.click(h,703)
            c.wait(lambda:"30 分钟" in text(ui.GetDlgItem(h,735)),"restored sleep preference")
            c.click(h,702)
            c.wait(lambda:ui.IsWindowVisible(ui.GetDlgItem(h,720)),"appearance")
            assert all(ui.SendMessageW(ui.GetDlgItem(h,i),0xf0,0,0)==1 for i in (720,721,722))
            c.dismiss(h,1)
            assert ui.IsWindowVisible(ui.GetDlgItem(main,610))
            assert ui.IsWindowVisible(ui.GetDlgItem(main,620))
            assert "中文" in text(ui.GetDlgItem(main,622))
            query=ctypes.create_unicode_buffer("资料库")
            assert ui.PostMessageW(main,0x111,126,0)
            library=c.dialog("我的书签")
            assert ui.SendMessageW(ui.GetDlgItem(library,541),0xc,0,ctypes.addressof(query))
            c.wait(lambda:text(ui.GetDlgItem(library,543))==new,"bookmark manager title match")
            c.dismiss(library,2)
            ui.SendMessageW(main,0x111,130,0)
            assert ui.SendMessageW(ui.GetDlgItem(main,107),0xc,0,ctypes.addressof(query))
            c.wait(lambda:ui.IsWindowVisible(ui.GetDlgItem(main,600)) and
                   ui.SendMessageW(ui.GetDlgItem(main,600),0x18b,0,0)==1,"address suggestion by title")
        else:
            backup=tmp/"desktop.json"
            shared=tmp/"shared.json"
            migrate(780,"备份桌面配置",backup,"mybrowser-desktop.json")
            c.wait(backup.exists,"desktop backup written")
            payload=read(backup)
            assert set(payload)=={"schema","format","desktop","settings","dark","homeOnStart"}
            assert payload["settings"]==local and payload["desktop"]==layout
            assert not payload["dark"] and not payload["homeOnStart"]
            assert b"private-history" not in backup.read_bytes()
            migrate(782,"导出跨端配置",shared,"mybrowser.json")
            c.wait(shared.exists,"shared export written")
            assert read(shared)==local
            original=snapshot()
            write(backup,dict(payload,schema=99))
            migrate(781,"选择桌面备份",backup)
            c.notice("配置迁移失败","桌面备份")
            assert snapshot()==original
            payload["settings"].update(bookmarks=[one,two],home="https://example.org/imported",zoom=120,javascript=False)
            payload["desktop"].update(bookmarkBar=True,plain=True,sites=[dict(name="常用",url=two)],
                                      folders={one:"新分组",two:"阅读"},protectedSites=["https://example.org"],
                                      lazyBackground=True,reuseSiteProcesses=True,sleepMinutes=30)
            payload["dark"]=True
            write(backup,payload)
            h=preview()
            assert "可新增 1 个" in text(ui.GetDlgItem(h,791))
            capture(h,"import-preview")
            c.dismiss(h,2)
            assert snapshot()==original
            # Deny DELETE sharing on the second destination so the first must roll back.
            k=ctypes.WinDLL("kernel32",use_last_error=True)
            k.CreateFileW.restype=wt.HANDLE
            k.CreateFileW.argtypes=[wt.LPCWSTR,wt.DWORD,wt.DWORD,wt.LPVOID,wt.DWORD,wt.DWORD,wt.HANDLE]
            lock=k.CreateFileW(str(desktop),0x80000000,3,None,3,0,None)
            assert lock!=ctypes.c_void_p(-1).value
            try:
                c.dismiss(preview(),1)
                c.notice("配置迁移失败","已撤销")
                assert snapshot()==original
            finally:k.CloseHandle(wt.HANDLE(lock))
            c.dismiss(preview(),1)
            c.wait(lambda:read(desktop)["folders"].get(two)=="阅读","bookmark merge")
            assert read(config)==dict(local,bookmarks=[old,one,two])
            assert read(desktop)==dict(layout,folders={one:"本机",two:"阅读"})
            assert snapshot()[2:]==original[2:]
            h=preview()
            assert "可新增 0 个" in text(ui.GetDlgItem(h,791))
            c.click(h,792)
            c.wait(lambda:ui.SendMessageW(ui.GetDlgItem(h,792),0xf0,0,0)==1,"replace selected")
            c.dismiss(h,1)
            c.wait(lambda:theme.read_text()=="dark","full restore")
            assert read(config)==payload["settings"] and read(desktop)==payload["desktop"]
            assert read(activity)==record
            before=snapshot()
            migrate(783,"选择跨端配置",shared)
            c.dismiss(c.dialog("确认导入"),2)
            assert snapshot()==before
            bookmarks=tmp/"bookmarks.html"
            bookmarks.write_text(f"""<!DOCTYPE NETSCAPE-Bookmark-file-1>
<DL><p>
    <DT><H3 ADD_DATE="0">中文 &amp; 研究</H3>
    <DL><p>
        <DT><A HREF="{new}" ADD_DATE="1">资料库 &amp; 示例</A>
        <DT><A HREF="{one}">已收藏</A>
        <DT><A HREF="{new}">重复</A>
        <DT><A HREF="chrome://settings/">设置</A>
    </DL><p>
</DL><p>
""",encoding="utf-8")
            if len(sys.argv)==3:
                bookmarks=Path(sys.argv[2]).resolve()
                assert bookmarks.is_file()
            for accept in (False,True):
                migrate(786,"选择 Chrome 书签文件",bookmarks)
                h=c.dialog("确认导入")
                assert "可新增 1 个" in text(ui.GetDlgItem(h,791))
                assert "链接 2 个" in text(ui.GetDlgItem(h,794))
                assert not ui.IsWindowVisible(ui.GetDlgItem(h,792))
                if not accept:capture(h,"chrome-bookmarks")
                c.dismiss(h,1 if accept else 2)
                if not accept:assert snapshot()==before
            c.wait(lambda:read(desktop).get("titles",{}).get(new)=="资料库 & 示例","import Chrome HTML")
            assert read(config)==dict(payload["settings"],bookmarks=[one,two,new])
            assert read(desktop)["folders"]=={one:"新分组",two:"阅读",new:"中文 & 研究"}
            assert snapshot()[2:]==before[2:]
            print("Verified Chrome HTML preview, cancel, deduplication, folder and title",flush=True)
        assert ui.PostMessageW(main,0x10,0,0)
        assert app.wait(30)==0
        print("Verified desktop backup, shared export, invalid schema, cancel, rollback, merge and restore, restart",restart,flush=True)
    finally:
        if app.poll() is None:app.terminate();app.wait(10)

assert not any(p.exists() for p in (config,desktop,activity))
prior=theme.read_bytes() if theme.exists() else None
with tempfile.TemporaryDirectory() as temp:
    try:
        write(config,local)
        write(desktop,layout)
        write(activity,record)
        theme.write_text("light")
        for restart in (False,True):exercise(Path(temp),restart)
    finally:
        for p in (config,desktop,activity,theme):p.unlink(missing_ok=True)
        if prior is not None:theme.write_bytes(prior)
