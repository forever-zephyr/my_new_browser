"""Download the reviewed single-header dependency at its immutable commit."""
from pathlib import Path
from urllib.request import urlopen
root = Path("vendor/nlohmann")
root.mkdir(parents=True,exist_ok=True)
base = "https://raw.githubusercontent.com/nlohmann/json/55f93686c01528224f448c19128836e7df245f72/"
for path in ("single_include/nlohmann/json.hpp","LICENSE.MIT"):
    (root / Path(path).name).write_bytes(urlopen(base+path,timeout=60).read())
