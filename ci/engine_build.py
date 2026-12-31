"""Windows x64 CEF source build, invoked only by the engine Actions workflow."""
import ast
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
from urllib.request import urlopen

from engine_sdk import LOCK, check_profile
CEF_URL = "https://github.com/chromiumembedded/cef.git"
CHROMIUM = "https://chromium.googlesource.com/chromium/"
OUT = Path("engine-output")


def run(*args, cwd=None):
    subprocess.run(args, cwd=cwd, check=True)


def output(*args, cwd=None):
    return subprocess.check_output(args, cwd=cwd, text=True).strip()


def require_head(path, key):
    actual = output("git", "rev-parse", "HEAD", cwd=path)
    if actual != LOCK[key]:
        raise ValueError(f"{key} HEAD differs from engine.json: {actual}")
    print(f"Verified {key}: {actual}")


def checkout(directory, key, url):
    # CEF's version generator uses the commit count and branch history.
    if key == "cef":
        run("git", "clone", "--quiet", "--no-checkout", url, directory)
    else:
        run("git", "init", "--quiet", directory)
        run("git", "remote", "add", "origin", url, cwd=directory)
        for attempt in range(3):
            try:
                run("git", "fetch", "--quiet", "--depth=1", "origin", LOCK[key], cwd=directory)
                break
            except subprocess.CalledProcessError:
                if attempt == 2:
                    raise
                delay = 10 * (attempt + 1)
                print(f"Fetch failed for {key}. Retrying the same revision in {delay}s")
                time.sleep(delay)
    run("git", "checkout", "--quiet", "--detach", LOCK[key], cwd=directory)
    require_head(directory, key)


def check_compatibility(config):
    if config["chromium_checkout"] != "refs/tags/" + LOCK["chromium_version"]:
        raise ValueError("Incompatible Chromium tag")
    if config["depot_tools_checkout"] != LOCK["depot_tools"]:
        raise ValueError("Incompatible depot_tools revision")


def check_tag():
    endpoint = CHROMIUM + "src/+/refs/tags/" + LOCK["chromium_version"] + "?format=JSON"
    for attempt in range(3):
        try:
            with urlopen(endpoint, timeout=45) as response:
                commit = json.loads(response.read().split(b"\n", 1)[1])["commit"]
            break
        except OSError:
            if attempt == 2:
                raise
            time.sleep(5)
    if commit != LOCK["chromium"]:
        raise ValueError("Chromium tag changed")
    print("Verified Chromium tag:", commit)


def automation(root):
    cef = root/"cef"
    os.environ.update(DEPOT_TOOLS_WIN_TOOLCHAIN="0", DEPOT_TOOLS_UPDATE="0",
                      GN_DEFINES=LOCK["gn"], GN_OUT_CONFIGS="Release_GN_x64")
    tool = cef/"tools/automate/automate-git.py"
    command = [sys.executable, str(tool), "--download-dir=" + str(root),
               "--branch=" + LOCK["chromium_version"].split(".")[2],
               "--checkout=" + LOCK["cef"], "--no-cef-update", "--no-depot-tools-update",
               "--no-chromium-history", "--x64-build", "--no-debug-build",
               "--minimal-distrib-only", "--no-distrib-docs", "--no-distrib-symbols",
               "--no-distrib-archive"]
    return command


def prepare(root):
    cef = root / "cef"
    depot = root / "depot_tools"
    checkout(cef, "cef", CEF_URL)
    check_compatibility(ast.literal_eval((cef/"CHROMIUM_BUILD_COMPATIBILITY.txt").read_text()))
    check_tag()
    checkout(depot, "depot_tools", CHROMIUM + "tools/depot_tools.git")
    command = automation(root)
    tool = command[1]
    usage = output(sys.executable, str(tool), "--help")
    for option in command[2:]:
        if option.split("=")[0] not in usage:
            raise ValueError(f"Unsupported CEF build flag: {option}")
    args = output(sys.executable, str(cef/"tools/gn_args.py"))
    if "out/Release_GN_x64:" not in args or "is_component_build=false" not in args:
        raise ValueError("CEF did not select the requested GN configuration")
    print("Validated CEF automation options and Release_GN_x64")
    # Generate the bundled Python and Git wrappers without updating the checkout.
    for script in ("cipd_bin_setup.bat", "bootstrap\\win_tools.bat"):
        run("cmd.exe", "/d", "/c", script, cwd=depot)
    run("cmd.exe", "/d", "/c", "python3.bat", "--version", cwd=depot)
    require_head(depot, "depot_tools")


def verify_sources(root):
    src = root/"chromium/src"
    require_head(src, "chromium")
    require_head(src/"cef", "cef")
    require_head(root/"depot_tools", "depot_tools")


def generate_projects(src, depot):
    # CEF 150 adds this debug-only tracer *after* merging GN_DEFINES. Change
    # just its forced value for the duration of the pinned CEF generation hook.
    generator = src/"cef/tools/gn_args.py"
    original = generator.read_bytes()
    override = LOCK.get("enable_backup_ref_ptr_instance_tracer") is False
    forced = b"add_args['enable_backup_ref_ptr_instance_tracer'] = True"
    if override and original.count(forced) != 1:
        raise ValueError("Review CEF's GN defaults before changing versions")
    try:
        if override:
            generator.write_bytes(original.replace(forced, forced[:-4]+b"False"))
        run(str(depot/"python3.bat"), "tools/gclient_hook.py", cwd=src/"cef")
    finally:
        if override:
            generator.write_bytes(original)
    args = (src/"out/Release_GN_x64/args.gn").read_text(encoding="utf-8")
    check_profile(args)
    if override:
        print("Verified Release_GN_x64: enable_backup_ref_ptr_instance_tracer=false")


def build_phase(root, phase):
    command = automation(root)
    src = root/"chromium/src"
    depot = root/"depot_tools"
    os.environ.update(GIT_CONFIG_COUNT="2", GIT_CONFIG_KEY_0="core.autocrlf",
                      GIT_CONFIG_VALUE_0="false", GIT_CONFIG_KEY_1="core.longpaths",
                      GIT_CONFIG_VALUE_1="true")
    if phase == "sync":
        run(*command, "--no-build", "--no-distrib")
        verify_sources(root)
        os.environ["PATH"] = str(depot) + os.pathsep + os.environ["PATH"]
        generate_projects(src, depot)
        return
    verify_sources(root)
    os.environ["PATH"] = str(root) + os.pathsep + str(depot) + os.pathsep + os.environ["PATH"]
    from engine_graph import Graph
    graph = Graph(root)
    if phase == "graph":
        graph.probe()
        return
    from engine_objects import build_part
    build_part(graph, phase)
    if phase != "link":
        return
    verify_sources(root)
    run(*command, "--no-chromium-update", "--no-build", "--force-distrib")
    verify_sources(root)
    sdk, = (src/"cef/binary_distrib").glob("cef_binary_*_windows64_minimal")
    from engine_sdk import export_sdk
    export_sdk(sdk, OUT, src/"out/Release_GN_x64/args.gn")


def main():
    root = Path(os.environ["ENGINE_WORK"])
    phase, = sys.argv[1:]
    if phase != "prepare":
        build_phase(root, phase)
        return
    if not root.is_absolute() or " " in str(root) or root.exists():
        raise ValueError("Need a new, absolute build directory without spaces")
    root.mkdir()
    prepare(root)
    free = shutil.disk_usage(root).free
    available = free >= 100_000_000_000
    requested = os.environ["ENGINE_MODE"] != "inspect"
    status = f"Source pins and CEF GN configuration verified. Free disk: {free/1e9:.1f} GB."
    if not requested or not available:
        status += " No Chromium compilation or SDK publication."
    print(status)
    with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as report:
        print(status, file=report)
    if not requested:
        return
    if not available:
        raise RuntimeError("Chromium requires at least 100 GB free. No prebuilt fallback.")



if __name__ == "__main__":
    main()
