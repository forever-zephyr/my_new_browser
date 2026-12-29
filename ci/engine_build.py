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

LOCK = json.loads(Path(__file__).with_name("engine.json").read_text())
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
        run("git", "fetch", "--quiet", "--depth=1", "origin", LOCK[key], cwd=directory)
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


def prepare(root):
    cef = root / "cef"
    depot = root / "depot_tools"
    checkout(cef, "cef", CEF_URL)
    check_compatibility(ast.literal_eval((cef/"CHROMIUM_BUILD_COMPATIBILITY.txt").read_text()))
    check_tag()
    checkout(depot, "depot_tools", CHROMIUM + "tools/depot_tools.git")
    os.environ.update(DEPOT_TOOLS_WIN_TOOLCHAIN="0", DEPOT_TOOLS_UPDATE="0",
                      GN_DEFINES=LOCK["gn"], GN_OUT_CONFIGS="Release_GN_x64")
    tool = cef/"tools/automate/automate-git.py"
    command = [sys.executable, str(tool), "--download-dir=" + str(root),
               "--branch=" + LOCK["chromium_version"].split(".")[2],
               "--checkout=" + LOCK["cef"], "--no-cef-update", "--no-depot-tools-update",
               "--no-chromium-history", "--x64-build", "--no-debug-build",
               "--minimal-distrib-only", "--no-distrib-docs", "--no-distrib-symbols",
               "--no-distrib-archive"]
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
    return command


def compile_sdk(root, command):
    # Split checkout and compilation so an unexpected Chromium SHA stops the build.
    run(*command, "--no-build", "--no-distrib")
    src = root/"chromium/src"
    require_head(src, "chromium")
    require_head(src/"cef", "cef")
    require_head(root/"depot_tools", "depot_tools")
    run(*command, "--no-chromium-update", "--force-build")
    require_head(src, "chromium")
    require_head(src/"cef", "cef")
    require_head(root/"depot_tools", "depot_tools")
    sdk, = (src/"cef/binary_distrib").glob("cef_binary_*_windows64_minimal")
    from engine_sdk import export_sdk
    export_sdk(sdk, OUT, src/"out/Release_GN_x64/args.gn")


def main():
    root = Path(os.environ["ENGINE_WORK"])
    if not root.is_absolute() or " " in str(root) or root.exists():
        raise ValueError("Need a new, absolute build directory without spaces")
    root.mkdir()
    command = prepare(root)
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
    compile_sdk(root, command)


if __name__ == "__main__":
    main()
