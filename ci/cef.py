"""Install the selected CEF SDK. Source selection never falls back to the CDN."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
from urllib.parse import quote

from engine_sdk import ARCHIVE, LOCK, digest, install_sdk, validate_sdk, verify_metadata


def fetch(url, path):
    subprocess.run(["curl.exe", "--fail", "--retry", "2", "--max-time", "240",
                    "-sSL", url, "-o", str(path)], check=True)


def upstream(dest):
    name = (f"cef_binary_{LOCK['cef_version']}+g{LOCK['cef'][:7]}+chromium-"
            f"{LOCK['chromium_version']}_windows64_minimal")
    archive = Path("cef.tar.xz")
    fetch("https://cef-builds.spotifycdn.com/" + quote(name) + ".tar.xz", archive)
    if digest(archive) != LOCK["upstream_sha256"]:
        raise ValueError("CEF SHA-256 mismatch")
    with tarfile.open(archive, "r|xz") as tar:
        tar.extractall("sdk", filter="data")
    shutil.move(Path("sdk")/name, dest)
    validate_sdk(dest)
    return {"origin": "upstream-prebuilt", "archive": name, "sha256": LOCK["upstream_sha256"]}


def acquire(dest):
    local = os.environ.get("ENGINE_INPUT")
    pin = Path("ci/source-sdk.json")
    if not local and not pin.exists():
        return upstream(dest)
    if local:
        pin = Path(local)/"source-sdk.json"
    meta = json.loads(pin.read_text(encoding="utf-8"))
    verify_metadata(meta)
    if local:
        # A failed browser job can be re-run with a successful SDK from the
        # previous attempt of this same workflow run and revision.
        run, attempt = meta["build"].split("-")
        if os.environ.get("ENGINE_MODE") == "recheck":
            if (meta["build"] != "52562253571-2"
                    or meta["commit"] != "aca4480ebe6fdd0fdbf64e1ed44154aaf5f93cae"
                    or meta["sha256"] != "e3e195a3becd797c22c78ce742641976648d8240857f99e4500b66f70a220a62"):
                raise ValueError("Unexpected SDK candidate")
        elif (run != os.environ["GITHUB_RUN_ID"] or meta["commit"] != os.environ["GITHUB_SHA"]
                or not 1 <= int(attempt) <= int(os.environ["GITHUB_RUN_ATTEMPT"])):
            raise ValueError("Unexpected SDK workflow run")
        archive = Path(local)/ARCHIVE
    else:
        archive = Path(ARCHIVE)
        fetch(f"https://github.com/{meta['repository']}/releases/download/cef-{meta['build']}/{ARCHIVE}", archive)
    install_sdk(archive, meta, dest)
    return {"origin": "source-build", **meta}


if __name__ == "__main__":
    provenance = acquire(Path("cef"))
    Path("cef/ENGINE.json").write_text(json.dumps(provenance, indent=2)+"\n", encoding="utf-8")
    print("CEF SDK ready:", provenance["origin"], provenance["sha256"])
