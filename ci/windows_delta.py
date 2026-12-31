"""Create and verify file-level patches between two published portable ZIPs."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
import json
import re
import sys

def index(z, prefix):
    names=z.namelist()
    assert len(names)==len(set(n.casefold() for n in names))
    doc=json.loads(z.read(prefix+"BUILDINFO.json"))
    assert doc["repository"]=="forever-zephyr/my_new_browser"
    assert prefix=="mybrowser-windows-"+doc["target"]+"-x64/"
    assert re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+",doc["version"])
    assert set(names)=={prefix+name for name in doc["sha256"]}|{prefix+"BUILDINFO.json"}
    for name,digest in doc["sha256"].items():
        assert all(part and part not in {".",".."} for part in name.split("/"))
        assert not name.lower().startswith("data/") and not set(":\\").intersection(name)
        with z.open(prefix+name) as f:
            assert hashlib.file_digest(f,"sha256").hexdigest()==digest
    return doc

def make(old,new,output):
    prefix=new.stem+"/"
    with ZipFile(old) as previous,ZipFile(new) as current:
        a,b=index(previous,prefix),index(current,prefix)
        assert tuple(map(int,a["version"][1:].split(".")))<tuple(map(int,b["version"][1:].split(".")))
        changes=[prefix+n for n,h in b["sha256"].items() if a["sha256"].get(n)!=h]
        patch=output/(new.stem+"-from-"+a["version"]+".zip")
        with ZipFile(patch,"w",ZIP_DEFLATED,compresslevel=3) as delta:
            for key in changes+[prefix+"BUILDINFO.json"]:
                with current.open(key) as source,delta.open(key,"w") as dest:
                    import shutil
                    shutil.copyfileobj(source,dest)
        with ZipFile(patch) as delta:
            assert set(delta.namelist())==set(changes+[prefix+"BUILDINFO.json"])
            assert delta.read(prefix+"BUILDINFO.json")==current.read(prefix+"BUILDINFO.json")
            for name,digest in b["sha256"].items():
                key=prefix+name
                with (delta if key in changes else previous).open(key) as f:
                    assert hashlib.file_digest(f,"sha256").hexdigest()==digest
        print(patch.name,len(changes),"changed files,",patch.stat().st_size,"bytes instead of",new.stat().st_size)
        return patch

if __name__=="__main__":
    for flavor in ("static","cef","compact"):
        name=f"mybrowser-windows-{flavor}-x64.zip"
        previous=Path(sys.argv[1])/name
        if flavor=="compact" and not previous.exists():
            print("No previous Compact archive, publishing its full ZIP only")
            continue
        make(previous,Path("out")/name,Path("out"))
