"""Exercise the actual packaged files, including replacement of the running helper."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from zipfile import ZipFile

flavor=sys.argv[1]
name=f"mybrowser-windows-{flavor}-x64"
source=Path("portable")/name
manifest=json.loads((source/"BUILDINFO.json").read_bytes())
def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()
with tempfile.TemporaryDirectory() as temp:
    parent=Path(temp)
    if flavor=="static":
        remote=parent/"stable.zip"
        subprocess.run(["build/Release/update_test.exe","--online",remote],check=True,timeout=110)
        with ZipFile(remote) as z:
            assert z.testzip() is None
            assert json.loads(z.read(name+"/BUILDINFO.json"))["target"]=="static"
    patch=parent/"package.zip"
    changes=["mybrowser.exe","mb-update.exe","START-HERE.txt"]
    with ZipFile(patch,"w") as z:
        for key in changes:
            z.write(source/key,name+"/"+key)
        z.writestr(name+"/BUILDINFO.json",json.dumps(dict(manifest,version="v1.0.1")))
    for scenario in ["corrupt","locked","success"]:
        root=parent/"便携 Test"
        shutil.copytree(source,root)
        (root/"data").mkdir()
        (root/"data/test").write_bytes(b"keep")
        (root/"custom.txt").write_bytes(b"personal")
        (root/"old.txt").write_bytes(b"remove")
        (root/"mybrowser.exe").write_bytes(b"old host")
        (root/"START-HERE.txt").write_bytes(b"old guide")
        shutil.copyfile("build/Release/update_test.exe",root/"mb-update.exe")
        before=dict(manifest["sha256"])
        for key in changes+["old.txt"]:
            before[key]=digest(root/key)
        (root/"BUILDINFO.json").write_text(json.dumps(dict(manifest,version="v1.0.0",sha256=before)))
        subprocess.run([root/"mb-update.exe",root,patch,flavor,scenario],check=True,timeout=100)
        assert (root/"data/test").read_bytes()==b"keep" and (root/"custom.txt").read_bytes()==b"personal"
        expected=manifest["sha256"] if scenario=="success" else before
        assert (root/"old.txt").exists()==(scenario!="success")
        for key,value in expected.items():
            assert digest(root/key)==value,key
        shutil.rmtree(root)
