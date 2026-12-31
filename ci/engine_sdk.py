"""Share the source SDK across isolated build, smoke test and release jobs."""
import hashlib
import json
import os
from pathlib import Path
import re
from zipfile import ZipFile, ZIP_DEFLATED

LOCK = json.loads(Path(__file__).with_name("engine.json").read_text())
# Keep normal application builds pinned to the previous, validated SDK while
# a new source profile is built. Never accept an archive from the other profile.
if os.environ.get("MB_ENGINE_PROFILE") == "production":
    LOCK["enable_backup_ref_ptr_instance_tracer"] = False
ARCHIVE = "cef-windows-x64.zip"
REQUIRED = ("LICENSE.txt", "cmake/FindCEF.cmake", "include/cef_app.h", "include/cef_version.h",
            "Release/libcef.dll", "Release/libcef.lib", "Release/bootstrap.exe",
            "Release/v8_context_snapshot.bin", "Resources/icudtl.dat", "Resources/resources.pak",
            "Resources/locales/en-US.pak", "Resources/locales/zh-CN.pak")
EXCLUDED = {"d3dcompiler_47.dll", "dxil.dll", "dxcompiler.dll"}


def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def check_profile(args):
    if LOCK.get("enable_backup_ref_ptr_instance_tracer") is not False:
        return
    switches = re.findall(r"^\s*enable_backup_ref_ptr_instance_tracer\s*=\s*(\w+)\s*$", args, re.M)
    if switches != ["false"] or re.search(
            r"^\s*(?:enable_backup_ref_ptr_support|use_raw_ptr_backup_ref_impl|use_allocator_shim|use_partition_alloc_as_malloc)\s*=\s*false", args, re.M):
        raise ValueError("Unexpected CEF pointer tracking configuration")


def validate_sdk(root):
    for name in REQUIRED:
        if not (root/name).is_file() or not (root/name).stat().st_size:
            raise ValueError(f"Missing SDK file: {name}")
    header = (root/"include/cef_version.h").read_text(encoding="utf-8")
    if LOCK["cef"] not in header:
        raise ValueError("Unexpected CEF commit in SDK")
    for field, version in zip(("MAJOR","MINOR","BUILD","PATCH"), LOCK["chromium_version"].split(".")):
        if not re.search(rf"^#define CHROME_VERSION_{field}\s+{version}\s*$", header, re.M):
            raise ValueError(f"Unexpected Chrome version: {field}")


def verify_metadata(meta):
    if meta["inputs"] != LOCK or meta["repository"] != os.environ["GITHUB_REPOSITORY"]:
        raise ValueError("SDK inputs or repository mismatch")
    if not re.fullmatch(r"[0-9]+-[0-9]+", meta["build"]) or not re.fullmatch(r"[0-9a-f]{40}", meta["commit"]):
        raise ValueError("Invalid build identity")
    if not re.fullmatch(r"[0-9a-f]{64}", meta["sha256"]):
        raise ValueError("Invalid SDK digest")


def export_sdk(sdk, out, args):
    validate_sdk(sdk)
    check_profile(args.read_text(encoding='utf-8'))
    out.mkdir()
    archive = out/ARCHIVE
    with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=3) as z:
        for path in sorted(sdk.rglob("*")):
            if path.is_file() and path.name.lower() not in EXCLUDED | {"args.gn", "engine.json"}:
                z.write(path, path.relative_to(sdk))
        z.write(args, "args.gn")
    meta = {"inputs": LOCK, "repository": os.environ["GITHUB_REPOSITORY"],
            "commit": os.environ["GITHUB_SHA"], "sha256": digest(archive),
            "build": os.environ["GITHUB_RUN_ID"] + "-" + os.environ["GITHUB_RUN_ATTEMPT"]}
    verify_metadata(meta)
    (out/"source-sdk.json").write_text(json.dumps(meta, indent=2)+"\n", encoding="utf-8")
    print("Source SDK SHA-256:", meta["sha256"])


def install_sdk(archive, meta, dest):
    verify_metadata(meta)
    if digest(archive) != meta["sha256"]:
        raise ValueError("Source SDK SHA-256 mismatch")
    dest.mkdir()
    with ZipFile(archive) as z:
        names = z.namelist()
        if len(names) != len(set(names)) or "args.gn" not in names:
            raise ValueError("Unexpected SDK archive layout")
        check_profile(z.read('args.gn').decode('utf-8'))
        z.extractall(dest)
    validate_sdk(dest)
