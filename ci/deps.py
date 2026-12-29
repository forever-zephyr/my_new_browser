"""Download the reviewed single-header dependency at its immutable commit."""
from pathlib import Path
import hashlib
from urllib.request import urlopen
root = Path("vendor/nlohmann")
root.mkdir(parents=True,exist_ok=True)
base = "https://raw.githubusercontent.com/nlohmann/json/55f93686c01528224f448c19128836e7df245f72/"
expected={
    "single_include/nlohmann/json.hpp":"aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63",
    "LICENSE.MIT":"46a65cffd1ea955132d95a8dd921640714a8d6b537d2e4e482d31145ae95b603",
}
for path,checksum in expected.items():
    data=urlopen(base+path,timeout=60).read()
    if hashlib.sha256(data).hexdigest()!=checksum:
        raise ValueError("Unexpected dependency: "+path)
    print("Verified SHA256",path,checksum)
    (root / Path(path).name).write_bytes(data)
