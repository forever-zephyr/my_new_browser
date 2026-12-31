"""Prove Compact differs only in its guide, manifest and selected CEF translations."""
from pathlib import Path
from zipfile import ZipFile
import hashlib
import json


def inspect(flavor):
    name=f"mybrowser-windows-{flavor}-x64"
    archive=Path("out")/(name+".zip")
    with ZipFile(archive) as z:
        manifest=json.loads(z.read(name+"/BUILDINFO.json"))
        assert manifest["target"]==flavor
        hashes=manifest["sha256"]
        assert len(z.namelist())==len(hashes)+1
        assert all(k.startswith(name+"/") for k in z.namelist())
        for key,value in hashes.items():
            with z.open(name+"/"+key) as stream:
                assert hashlib.file_digest(stream,"sha256").hexdigest()==value,key
        total=sum(info.file_size for info in z.infolist())
        locales={key for key in hashes if key.startswith("locales/") and key.endswith(".pak")}
        print("Windows",flavor,"locales",len(locales),"ZIP bytes",archive.stat().st_size,"unpacked bytes",total)
        return manifest,locales,archive.stat().st_size,total


full,all_locales,original,installed=inspect("cef")
small,kept,compressed,expanded=inspect("compact")
assert kept=={"locales/en-US.pak","locales/zh-CN.pak","locales/zh-TW.pak"} and kept<all_locales
assert all(full[k]==small[k] for k in ("repository","commit","version","run_id"))
omitted=all_locales-kept
assert set(full["sha256"])-omitted==set(small["sha256"])
for key,value in small["sha256"].items():
    if key!="START-HERE.txt":
        assert full["sha256"][key]==value,key
assert "Compact" in Path("portable/mybrowser-windows-compact-x64/START-HERE.txt").read_text(encoding="utf-8-sig")
assert original>compressed and installed>expanded
print("Verified identical runtime and resources except omitted translations, ZIP saved",
      original-compressed,"bytes, unpacked saved",installed-expanded,"bytes")
