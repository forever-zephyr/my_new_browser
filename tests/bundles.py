"""Validate the archives received by the release job, including raw binary identity."""
import hashlib
import json
import os
from pathlib import Path
import sys
import tarfile
import zipfile

sys.path.insert(0, "ci")
from bundle import DOCUMENTS, NAMES, OUT

def digest(stream):
    with stream:
        return hashlib.file_digest(stream, "sha256").digest()

def check(target, prefix, files, open_file):
    assert len(files) == len(set(files)), "Duplicate archive entries"
    assert all(f.startswith(prefix + "/") and ".." not in Path(f).parts for f in files)
    paths = {f[len(prefix)+1:] for f in files}
    assert not any(n.startswith("data/") or n.endswith((".jks", ".keystore")) for n in paths)
    assert {*DOCUMENTS, "START-HERE.txt", "licenses/json-MIT.txt"} <= paths
    assert os.environ["GITHUB_REF_NAME"] in open_file(prefix+"/START-HERE.txt").read().decode("utf-8-sig")
    manifest = json.loads(open_file(prefix+"/BUILDINFO.json").read())
    assert manifest["target"] == target
    for key,env in (("commit","SHA"),("run_id","RUN_ID"),("repository","REPOSITORY"),("version","REF_NAME")):
        assert manifest[key] == os.environ["GITHUB_"+env]
    assert set(manifest["sha256"]) == paths-{"BUILDINFO.json"}
    for name,checksum in manifest["sha256"].items():
        assert digest(open_file(prefix+"/"+name)).hex() == checksum, name
    if target in ("static","cef","compact"):
        assert "mb-update.exe" in paths
    originals = {}
    if target == "linux":
        originals = {"mybrowser": "mybrowser-linux-musl-static-x64", "mybrowser-glibc": "mybrowser-linux-x64"}
    elif target == "static":
        originals = {"mybrowser.exe": "mybrowser-windows-static-x64.exe"}
    elif target == "android":
        apk, = OUT.glob("my_new_browser*.apk")
        originals = {apk.name: apk.name}
    elif target in ("cef","compact"):
        pin = json.loads(Path("ci/source-sdk.json").read_bytes())
        assert json.loads(open_file(prefix+"/ENGINE.json").read()) == {"origin":"source-build", **pin}
        assert {"examples/reading/manifest.json","examples/reading/reading.css"} <= paths
        example = json.loads(open_file(prefix+"/examples/reading/manifest.json").read())
        assert example["manifest_version"] == 3
        assert example["action"]["default_popup"] == "popup.html"
        assert {"examples/reading/popup.html","examples/reading/popup.js"} <= paths
        assert example["content_scripts"] == [{"matches":["https://example.org/*"],"css":["reading.css"]}]
        assert {"ENGINE.json","mybrowser.exe","mybrowser.dll","libcef.dll","icudtl.dat","resources.pak",
                "v8_context_snapshot.bin","locales/en-US.pak","locales/zh-CN.pak"} <= paths
        if target == "compact":
            assert {n for n in paths if n.startswith("locales/") and n.endswith(".pak")} == {
                "locales/en-US.pak", "locales/zh-CN.pak", "locales/zh-TW.pak"}
    for entry, raw in originals.items():
        assert digest(open_file(prefix+"/"+entry)) == digest((OUT/raw).open("rb")), entry
    print(target, len(paths), "files, version and contents verified")

for target, name in NAMES.items():
    if target == "linux":
        with tarfile.open(OUT/(name+".tar.gz")) as tf:
            for entry in ("mybrowser", "mybrowser-glibc"):
                assert tf.getmember(name+"/"+entry).mode & 0o111 == 0o111
            check(target,name,[f.name for f in tf if f.isfile()],tf.extractfile)
    else:
        with zipfile.ZipFile(OUT/(name+".zip")) as zf:
            assert zf.testzip() is None
            check(target,name,zf.namelist(),zf.open)
