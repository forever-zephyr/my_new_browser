"""Actions-only Docker Hub transport for locked, non-executable engine images."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

from engine_sdk import ARCHIVE, LOCK, digest, install_sdk, verify_metadata

PLATFORMS = {
    "windows-x64": ("source-sdk.json", ARCHIVE),
    "android-arm64-full": ("android-full.json", "android-full.zip"),
    "android-arm64-compact": ("android-compact.json", "android-compact.zip"),
}
REPO = re.compile(r"[a-z0-9][a-z0-9_-]*/[a-z0-9]+(?:[._-][a-z0-9]+)*")
IDENTIFIER = re.compile(r"sha256:[0-9a-f]{64}")


def log(*args):
    print(time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime()), *args, flush=True)


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def checked_reference(ref):
    repo, sep, sha = ref.partition("@")
    if not sep or not REPO.fullmatch(repo) or not IDENTIFIER.fullmatch(sha):
        raise ValueError("Expected namespace/repository@sha256:<digest>")
    return "docker.io/" + ref


def metadata(platform):
    filename, archive = PLATFORMS[platform]
    pin = Path("ci")/filename
    meta = json.loads(pin.read_text())
    if platform == "windows-x64":
        verify_metadata(meta)
        tag = "cef-"+meta["build"]
    else:
        from android_payload import verify_pin
        verify_pin(meta, platform.removeprefix("android-arm64-"))
        tag = "android-"+meta["build"]
    return pin, archive, meta, tag


def verify(path, platform):
    pin, archive, meta, _ = metadata(platform)
    if {p.name for p in path.iterdir()} != {pin.name, archive}:
        raise ValueError("Unexpected image inventory")
    for p in path.iterdir():
        if p.is_symlink() or not p.is_file():
            raise ValueError("Expected regular files")
    if (path/pin.name).read_bytes() != pin.read_bytes() or digest(path/archive) != meta["sha256"]:
        raise ValueError("Engine metadata or digest mismatch")
    with tempfile.TemporaryDirectory() as tmp:
        if platform == "windows-x64":
            install_sdk(path/archive, meta, Path(tmp)/"cef")
        else:
            from android_payload import check_archive
            check_archive(path/archive, meta)
    log("Verified", platform, meta["sha256"], (path/archive).stat().st_size, "bytes")


def extract(image, dest, platform):
    # Never start a process from the container. Copy only the two declared files.
    container = command("docker", "create", image, "/unused")
    try:
        dest.mkdir()
        for filename in PLATFORMS[platform]:
            command("docker", "cp", f"{container}:/engine/{filename}", str(dest/filename))
        verify(dest, platform)
    finally:
        command("docker", "rm", "-v", container)


def pull(platform, ref, dest):
    image = checked_reference(ref)
    log("Pulling", image)
    subprocess.run(["docker", "pull", image], check=True)
    extract(image, dest, platform)


def prepare(platform, repo):
    if not REPO.fullmatch(repo):
        raise ValueError("Expected a Docker Hub namespace/repository")
    pin, archive, meta, release = metadata(platform)
    directory = Path("payload")
    if platform.startswith("android-") and Path("linked").is_dir():
        Path("linked").rename(directory)
    else:
        directory.mkdir()
        shutil.copyfile(pin, directory/pin.name)
        url = f"https://github.com/{meta['repository']}/releases/download/{release}/{archive}"
        subprocess.run(["curl", "-fsSL", "--retry", "3", "--max-time", "300", "-o", directory/archive, url], check=True)
    verify(directory, platform)
    tag = f"{repo}:{platform}-{LOCK['chromium_version']}-{meta['build']}"
    subprocess.run(["docker", "build", "--network=none", "-t", tag,
                    "--label", "org.opencontainers.image.source=https://github.com/"+meta["repository"],
                    "--label", "org.opencontainers.image.revision="+meta["commit"],
                    "--label", "org.opencontainers.image.version="+LOCK["chromium_version"],
                    "--label", "org.mybrowser.sha256="+meta["sha256"],
                    "-f", "ci/engine.Dockerfile", str(directory)], check=True)
    extract(tag, Path("roundtrip"), platform)
    with open(os.environ["GITHUB_OUTPUT"], "a") as f:
        print("tag="+tag, file=f)
    log("Image validated", tag)


def publish(platform, repo, tag):
    _, _, meta, _ = metadata(platform)
    if not REPO.fullmatch(repo) or tag != f"{repo}:{platform}-{LOCK['chromium_version']}-{meta['build']}":
        raise ValueError("Mismatched Docker Hub destination")
    result = command("docker", "push", tag)
    print(result)
    match = re.search(r"digest: (sha256:[0-9a-f]{64})", result)
    if not match:
        raise ValueError("Missing manifest digest")
    ref = repo+"@"+match[1]
    checked_reference(ref)
    with open(os.environ["GITHUB_OUTPUT"], "a") as f:
        print("ref="+ref, file=f)
    log("Published", ref)


if __name__ == "__main__":
    platform = os.environ["PLATFORM"]
    action = os.environ["IMAGE_ACTION"]
    if action == "prepare":
        prepare(platform, os.environ["DOCKER_REPO"])
    elif action == "publish":
        publish(platform, os.environ["DOCKER_REPO"], os.environ["IMAGE_TAG"])
    elif action == "pull":
        pull(platform, os.environ["IMAGE_REF"], Path("extracted"))
    else:
        raise ValueError("Unknown operation")
