"""Live upgrade rehearsal on an isolated Windows runner using published packages."""
import ctypes
from ctypes import wintypes as wt
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
from zipfile import ZipFile
from windows_extension_ui import Controls, kind, text, visible
from windows_search import ui

previous,latest=[json.loads(Path(k+".json").read_text(encoding="utf-8-sig")) for k in ("previous","latest")]

def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()

def checksum(release,name):
    row,=[a for a in release["assets"] if a["name"]==name]
    assert row["digest"].startswith("sha256:")
    return row["digest"][7:]

def verify_inventory():
    # Check the published inventory against the release API, then hash the
    # downloaded Windows ZIPs. Other assets are compared by metadata only.
    sums=Path("latest/SHA256SUMS")
    assert digest(sums)==checksum(latest,sums.name)
    listed={}
    for line in sums.read_text(encoding="utf-8").splitlines():
        value,name=line.split("  ",1)
        assert name not in listed and name!=sums.name
        assert value==checksum(latest,name),name
        listed[name]=value
    assert set(listed)=={a["name"] for a in latest["assets"]}-{sums.name}
    print("Verified release manifest against GitHub digests",latest["tagName"],len(listed),"entries")
    for name,value in listed.items():
        if name.startswith("mybrowser-windows-") and name.endswith("-x64.zip"):
            assert digest(Path("latest")/name)==value,name
            print("Verified downloaded archive",name,value)


def browser(folder,version,run=None):
    app=subprocess.Popen([folder/"mybrowser.exe"],cwd=folder)
    try:
        c=Controls(app,None)
        h=c.wait(lambda:next((h for h in visible(app.pid) if kind(h)=="mynewbrowser"
            and version[1:] in text(h) and ui.IsWindowVisible(ui.GetDlgItem(h,124))),None),"visible home "+version)
        if run:
            run(app)
        assert ui.PostMessageW(h,0x10,0,0)
        assert app.wait(40)==0
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)

def rehearse(parent,name):
    before=previous["tagName"]
    after=latest["tagName"]
    original=Path("previous")/(name+".zip")
    target=Path("latest")/(name+".zip")
    patch_digest=checksum(latest,name+"-from-"+before+".zip")
    assert digest(original)==checksum(previous,original.name)
    assert digest(target)==checksum(latest,target.name)
    print(name,before,after,"both ZIP digests verified")
    with ZipFile(original) as z:
        z.extractall(parent)
    folder=parent/name
    helper=folder/"mb-update.exe"
    index=folder/"BUILDINFO.json"
    if not helper.exists():
        # v0.3.1 predates automatic updates. Supply the current helper built
        # with its version string only inside this disposable test installation.
        assert before=="v0.3.1"
        shutil.copyfile("build/Release/mb-update.exe",helper)
        data=json.loads(index.read_bytes())
        data["sha256"][helper.name]=digest(helper)
        index.write_text(json.dumps(data))
        print(name,"using migration helper for v0.3.1")
    profile=folder/"data"
    profile.mkdir()
    (profile/"automatic-updates.txt").write_text("enabled")
    (profile/"private-test.txt").write_bytes(b"preserve")
    # Use the previous five-field settings and desktop schema. Never copy
    # a real profile to the runner or navigate to the synthetic bookmark.
    saved="https://example.org/upgrade"
    settings=dict(schema=1,home="https://example.org/",bookmarks=[saved],zoom=120,javascript=False)
    layout=dict(schema=1,sites=[],folders={saved:"升级前"},showSites=True,plain=True,bookmarkBar=True)
    (profile/"settings.json").write_text(json.dumps(settings))
    (profile/"desktop.json").write_text(json.dumps(layout))
    (folder/"custom.txt").write_bytes(b"outside manifest")
    worker=None
    def start(app):
        nonlocal worker
        if before=="v0.3.1":
            worker=subprocess.Popen([helper,"auto",str(app.pid)],cwd=folder)
        for _ in range(900):
            if worker:
                assert worker.poll() is None,worker.returncode
            staged=list(folder.glob(".mb-staging-*/"+name+"/BUILDINFO.json"))
            if staged:
                archive=staged[0].parents[1]/"package.zip"
                assert digest(archive)==patch_digest
                assert json.loads(index.read_bytes())["version"]==before
                print("Verified staged delta",name,archive.stat().st_size,"bytes",patch_digest)
                return
            time.sleep(.1)
        raise AssertionError("No staged update")
    try:
        browser(folder,before,start)
        for _ in range(450):
            if worker and worker.poll() is not None:
                raise AssertionError(("premature updater exit",worker.returncode))
            windows=visible(worker.pid) if worker else [ui.FindWindowW(None,"My Browser · 更新")]
            dialog=next((h for h in windows if h and kind(h)=="#32770" and text(h)=="My Browser · 更新"),None)
            if dialog:
                pid=wt.DWORD()
                ui.GetWindowThreadProcessId(dialog,ctypes.byref(pid))
                labels=[text(h) for h in visible(pid.value,dialog) if kind(h)=="static"]
                assert any("更新已完成" in label for label in labels),ascii(labels)
                ui.PostMessageW(dialog,0x10,0,0)
                break
            time.sleep(.1)
        else:
            raise AssertionError("No completion notice")
        if worker:
            assert worker.wait(15)==0
        with ZipFile(target) as z:
            assert index.read_bytes()==z.read(name+"/BUILDINFO.json")
        for key,value in json.loads(index.read_bytes())["sha256"].items():
            assert digest(folder/key)==value,key
        assert (profile/"private-test.txt").read_bytes()==b"preserve"
        assert (folder/"custom.txt").read_bytes()==b"outside manifest"
        (profile/"automatic-updates.txt").write_text("disabled")
        def check_profile(app):
            main=next(h for h in visible(app.pid) if kind(h)=="mynewbrowser")
            button=ui.GetDlgItem(main,620)
            assert ui.IsWindowVisible(button) and "升级前" in text(button)
            assert json.loads((profile/"settings.json").read_bytes())==settings
            assert json.loads((profile/"desktop.json").read_bytes())==layout
            print("Verified original bookmark folder, settings and visible bar",name)
        browser(folder,after,check_profile)
        print(name,after,"matches full release, user files preserved, relaunch passed")
    finally:
        if worker and worker.poll() is None:
            worker.terminate()
            worker.wait(10)

verify_inventory()
with tempfile.TemporaryDirectory() as d:
    modes=["static","cef"]
    if any(a["name"]=="mybrowser-windows-compact-x64.zip" for a in previous["assets"]):
        modes.append("compact")
    for mode in modes:
        rehearse(Path(d),"mybrowser-windows-"+mode+"-x64")
