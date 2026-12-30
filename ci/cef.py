"""Install the selected CEF SDK. Source selection never falls back to the CDN."""
import json
import os
from pathlib import Path
import subprocess

from engine_sdk import ARCHIVE, install_sdk, verify_metadata


def fetch(url, path):
    subprocess.run(["curl.exe", "--fail", "--retry", "2", "--max-time", "240",
                    "-sSL", url, "-o", str(path)], check=True)


def acquire(dest):
    local = os.environ.get("ENGINE_INPUT")
    pin = Path("ci/source-sdk.json")
    if local:
        pin = Path(local)/"source-sdk.json"
    meta = json.loads(pin.read_text(encoding="utf-8"))
    verify_metadata(meta)
    if local:
        # A failed browser job can be re-run with a successful SDK from the
        # previous attempt of this same workflow run and revision.
        run, attempt = meta["build"].split("-")
        if (run != os.environ["GITHUB_RUN_ID"] or meta["commit"] != os.environ["GITHUB_SHA"]
                or not 1 <= int(attempt) <= int(os.environ["GITHUB_RUN_ATTEMPT"])):
            raise ValueError("Unexpected SDK workflow run")
        archive = Path(local)/ARCHIVE
    elif os.environ.get("MB_IMAGE_DIR"):
        folder = Path(os.environ["MB_IMAGE_DIR"])
        if (folder/pin.name).read_bytes() != pin.read_bytes():
            raise ValueError("Image metadata differs from the checked-in SDK pin")
        archive = folder/ARCHIVE
    else:
        archive = Path(ARCHIVE)
        fetch(f"https://github.com/{meta['repository']}/releases/download/cef-{meta['build']}/{ARCHIVE}", archive)
    install_sdk(archive, meta, dest)
    return {"origin": "source-build", **meta}


if __name__ == "__main__":
    provenance = acquire(Path("cef"))
    Path("cef/ENGINE.json").write_text(json.dumps(provenance, indent=2)+"\n", encoding="utf-8")
    print("CEF SDK ready:", provenance["origin"], provenance["sha256"])
