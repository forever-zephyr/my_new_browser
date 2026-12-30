"""Export an unsigned Android browser and verify it against the selected profile."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED

from engine_sdk import LOCK, digest

SETTINGS = json.loads(Path(__file__).with_name("android-engine.json").read_text())


def parameters(profile):
    return SETTINGS["common"] | SETTINGS["profiles"][profile]


def gn_text(profile):
    return "".join(f"{k} = {json.dumps(v)}\n" for k,v in sorted(parameters(profile).items()))


def verify_pin(meta, profile):
    if (meta["repository"] != os.environ["GITHUB_REPOSITORY"] or
            meta.get("locales", []) != SETTINGS["locales"][profile] or
            meta["profile"] != profile or meta["target"] != SETTINGS["target"] or
            meta["chromium"] != LOCK["chromium"] or meta["depot_tools"] != LOCK["depot_tools"] or
            meta["version"] != LOCK["chromium_version"] or meta["gn"] != parameters(profile)):
        raise ValueError("Mismatched Android engine inputs")
    for key, pattern in {"commit": "[a-f0-9]{40}", "build": "[0-9]+-[0-9]+",
                         "sha256": "[a-f0-9]{64}", "native_sha256": "[a-f0-9]{64}"}.items():
        if not re.fullmatch(pattern, meta[key]):
            raise ValueError("Invalid "+key)


def signature(name):
    return re.fullmatch(r"META-INF/[^/]+\.(?:MF|SF|RSA|DSA|EC)", name, re.I)


def native_hash(apk):
    with ZipFile(apk) as z:
        files = z.namelist()
        if len(files) != len(set(files)) or not {"AndroidManifest.xml", "classes.dex", "resources.arsc"} <= set(files):
            raise ValueError("Invalid APK layout")
        libs = [p for p in files if p.startswith("lib/") and p.endswith(".so")]
        if not libs or not all(p.startswith("lib/arm64-v8a/") for p in libs):
            raise ValueError("Unexpected APK ABI")
        lib, = [p for p in libs if p.endswith("/libchrome.so")]
        with z.open(lib) as f:
            header = f.read(20)
            if (header[:6] != b"\x7fELF\x02\x01" or header[18:20] != b"\xb7\x00"
                    or z.getinfo(lib).file_size < 10_000_000):
                raise ValueError("Expected an AArch64 Chromium library")
            sha = hashlib.sha256(header)
            for chunk in iter(lambda: f.read(1048576), b""):
                sha.update(chunk)
        if not any(p.endswith(".pak") for p in files):
            raise ValueError("Missing Chromium resources")
        print("Native engine", lib, z.getinfo(lib).file_size, sha.hexdigest())
        return sha.hexdigest()


def check_archive(archive, meta, dest=None):
    verify_pin(meta, meta["profile"])
    if digest(archive) != meta["sha256"]:
        raise ValueError("Android archive mismatch")
    with TemporaryDirectory() as tmp, ZipFile(archive) as z:
        if sorted(z.namelist()) != ["LICENSE", "args.gn", "unsigned.apk"]:
            raise ValueError("Unexpected Android archive content")
        if not z.read("LICENSE") or z.read("args.gn").decode() != gn_text(meta["profile"]):
            raise ValueError("Missing license or changed GN settings")
        apk = Path(z.extract("unsigned.apk", tmp))
        if meta.get("locales"):
            with ZipFile(apk) as browser:
                packs = [Path(p).name for p in browser.namelist()
                         if "/locales/" in p or "/stored-locales/" in p]
                locales = {p.split(".")[0].split("_")[0] for p in packs if p.endswith(".pak")}
                if locales != set(meta["locales"]):
                    raise ValueError(f"Incorrect locale assets: {sorted(locales)} {packs[:5]}")
                print("Verified locale assets", sorted(locales))
        if native_hash(apk) != meta["native_sha256"]:
            raise ValueError("Native engine mismatch")
        if dest:
            dest.mkdir()
            shutil.copyfile(apk, dest/apk.name)
            z.extract("LICENSE", dest)
            z.extract("args.gn", dest)


def export(src, out, profile):
    original = src/"out/Full/apks/ChromePublic.apk"
    if (src/"out/Full/args.gn").read_text() != gn_text(profile):
        raise ValueError("Different GN arguments")
    sha = native_hash(original)
    out.mkdir()
    path = out/f"android-{profile}.zip"
    with TemporaryDirectory() as tmp:
        # Rebuild the ZIP to discard the upstream development signing block.
        apk = Path(tmp)/"unsigned.apk"
        with ZipFile(original) as before, ZipFile(apk, "w") as after:
            for info in before.infolist():
                if not signature(info.filename):
                    with before.open(info) as data:
                        after.writestr(info.filename, data.read(), compress_type=info.compress_type)
        with ZipFile(path, "w", ZIP_DEFLATED, compresslevel=3) as z:
            z.write(apk, "unsigned.apk")
            z.write(src/"LICENSE", "LICENSE")
            z.write(src/"out/Full/args.gn", "args.gn")
    meta = dict(profile=profile, locales=SETTINGS["locales"][profile], target=SETTINGS["target"], gn=parameters(profile),
                chromium=LOCK["chromium"], version=LOCK["chromium_version"],
                depot_tools=LOCK["depot_tools"], repository=os.environ["GITHUB_REPOSITORY"],
                commit=os.environ["GITHUB_SHA"], sha256=digest(path), native_sha256=sha,
                build=os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    if os.getenv("RELINK") == "true":
        meta["object_source"] = json.loads(Path("ci/android-objects.json").read_text())
    check_archive(path, meta)
    (out/f"android-{profile}.json").write_text(json.dumps(meta, indent=2)+"\n")
    print("Exported", path, meta)


if __name__ == "__main__":
    profile = os.environ["PROFILE"]
    directory = Path("extracted")
    pin = f"android-{profile}.json"
    meta = json.loads((directory/pin).read_text())
    verify_pin(meta, profile)
    if os.environ.get("IMAGE_REF") or os.environ.get("RETEST") == "true":
        if meta != json.loads((Path("ci")/pin).read_text()):
            raise ValueError("Unexpected Docker image")
    elif (meta["build"].split("-")[0] != os.environ["GITHUB_RUN_ID"]
          or meta["commit"] != os.environ["GITHUB_SHA"]):
        raise ValueError("Different source run")
    check_archive(directory/f"android-{profile}.zip", meta, Path("unsigned"))
