"""Construct real ZIPs with an engine change, an unchanged DLL and an obsolete file."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
from zipfile import ZipFile
sys.path.insert(0,"ci")
from windows_delta import make

name="mybrowser-windows-cef-x64"
def write(folder,v,files):
    folder.mkdir()
    z=folder/(name+".zip")
    with ZipFile(z,"w") as output:
        for key,data in files.items():
            output.writestr(name+"/"+key,data)
        output.writestr(name+"/BUILDINFO.json",json.dumps(dict(repository="forever-zephyr/my_new_browser",
            target="cef",version=v,sha256={k:hashlib.sha256(d).hexdigest() for k,d in files.items()})))
    return z

with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    base={"mybrowser.exe":b"host","libcef.dll":b"engine","old":b"obsolete"}
    old=write(root/"old","v1.0.0",base)
    new=write(root/"new","v1.1.0",{"mybrowser.exe":b"host","libcef.dll":b"engine2","locales/en.pak":b"en"})
    delta=make(old,new,root)
    with ZipFile(delta) as f:
        assert set(f.namelist())=={name+"/"+n for n in ("libcef.dll","locales/en.pak","BUILDINFO.json")}
    bad=write(root/"bad","v1.2.0",{"data/profile":b"bad"})
    for invalid in [old,bad]:
        try:
            make(old,invalid,root)
        except AssertionError:
            continue
        raise AssertionError("Accepted a non-upgrade or profile data")
