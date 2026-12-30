"""Prepare the pinned public Android browser on an ephemeral Actions host."""
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time
from zipfile import ZipFile

from engine_build import CHROMIUM, LOCK, checkout, output, require_head, run
from engine_graph import Graph, layers, partition
from engine_objects import LINUX_EDGE, LINUX_OUTPUT, build_part
from android_payload import gn_text, export
from engine_sdk import digest

CONFIG = json.loads(Path(__file__).with_name("android-engine.json").read_text())
TARGET = CONFIG["target"]
ROOT = Path(os.environ["RUNNER_TEMP"])/"mb-android"
SRC = ROOT/"src"
OUT = SRC/"out/Full"
DEPOT = ROOT/"depot_tools"
NINJA = ROOT/"ninja"


def report(*args):
    message = " ".join(map(str, args))
    print(time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime()), message)
    with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as f:
        print(message, "\n", file=f)


def sync():
    ROOT.mkdir()
    report("Disk available before sync (GiB)", shutil.disk_usage(ROOT).free >> 30)
    checkout(DEPOT, "depot_tools", CHROMIUM+"tools/depot_tools.git")
    run(DEPOT/"ensure_bootstrap", cwd=DEPOT)
    checkout(SRC, "chromium", CHROMIUM+"src.git")
    solutions = [dict(name="src", url=CHROMIUM+"src.git", managed=False,
                      custom_vars=dict(checkout_configuration="small"))]
    (ROOT/".gclient").write_text(f"solutions = {solutions!r}\ntarget_os = ['android', 'linux']\n")
    run("gclient", "sync", "--no-history", "--nohooks", "--revision", "src@"+LOCK["chromium"], cwd=ROOT)
    run("gclient", "runhooks", cwd=ROOT)
    require_head(DEPOT, "depot_tools")
    require_head(SRC, "chromium")
    version = ".".join(x.split("=")[1] for x in (SRC/"chrome/VERSION").read_text().splitlines())
    if version != LOCK["chromium_version"]:
        raise ValueError(version)
    report("Synced", version, "free GiB", shutil.disk_usage(ROOT).free >> 30)
    archive = ROOT/"ninja.zip"
    run("curl", "-fsSL", "--retry", "3", "-o", archive,
        "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-linux.zip")
    if digest(archive) != CONFIG["ninja_sha256"]:
        raise ValueError("Ninja SHA-256 mismatch")
    with ZipFile(archive) as z:
        z.extract("ninja", ROOT)
    NINJA.chmod(0o755)


class AndroidGraph(Graph):
    targets = (TARGET,)
    compiler = "clang"
    marker = b" -o "
    output_pattern = LINUX_OUTPUT
    edge = LINUX_EDGE

    def __init__(self, levels, units):
        self.ninja = NINJA
        self.build = OUT
        self.layers = levels
        self.units = units
        self.file = OUT/"partition.ninja"
        self.file.write_text("include build.ninja\n")
        self.parts = {}


def select_locales(profile):
    """Select packaged UI strings, Android resources and actual PAK files together."""
    selected = CONFIG["locales"][profile]
    if not selected:
        return
    encoded = json.dumps(selected)
    for filename, expressions in {
        "BUILD.gn": ["ui_locales = platform_pak_locales", "foreach(_locale, platform_pak_locales)"],
        "chrome_public_apk_tmpl.gni": ["aapt_locale_allowlist = platform_pak_locales"]
    }.items():
        path = SRC/"chrome/android"/filename
        text = path.read_text()
        for expr in expressions:
            if text.count(expr) != 1:
                raise ValueError("Unexpected upstream locale rule: "+expr)
            text = text.replace(expr, expr.replace("platform_pak_locales", encoded))
        path.write_text(text)
    report("Selected UI locales", selected)


def generate(profile):
    select_locales(profile)
    OUT.mkdir(exist_ok=True, parents=True)
    (OUT/"args.gn").write_text(gn_text(profile))
    run(SRC/"buildtools/linux64/gn", "gen", "out/Full", "--fail-on-unused-args", cwd=SRC)
    report(profile, "GN config SHA-256", digest(OUT/"args.gn"))
    inputs = set(output(NINJA, "-t", "inputs", "-E", TARGET, cwd=OUT).splitlines())
    rules = Counter()
    units = set()
    for line in output(NINJA, "-t", "targets", "all", cwd=OUT).splitlines():
        name, _, rule = line.rpartition(": ")
        if name in inputs and re.fullmatch(r"[a-zA-Z0-9_./+-]+\.o", name):
            rules[rule] += 1
            if re.fullmatch(r"(?:\w+_)?c(?:c|xx)", rule):
                units.add(name)
    report(profile, "Object rules", dict(rules))
    if len(units) < 10000:
        raise ValueError("Missing native units")
    with subprocess.Popen([NINJA, "-t", "graph", TARGET], cwd=OUT, stdout=subprocess.PIPE) as graph:
        levels = layers(graph.stdout, units)
        if graph.wait():
            raise ValueError("Ninja graph query failed")
    report(profile, "Layer sizes", list(map(len, levels)))
    report("Native libraries", sorted(p for p in inputs if "libchrome.so" in p)[:10])
    return AndroidGraph(levels, units)


if __name__ == "__main__":
    os.environ.update(DEPOT_TOOLS_UPDATE="0", PATH=f"{ROOT}:{DEPOT}:"+os.environ["PATH"])
    part = os.environ["PART"]
    if part == "sync":
        sync()
        raise SystemExit(0)
    require_head(DEPOT, "depot_tools")
    require_head(SRC, "chromium")
    manifest = SRC/"chrome/android/java/AndroidManifest.xml"
    old = "{% block application_label %}@string/app_name{% endblock %}"
    if manifest.read_text().count(old) != 1:
        raise ValueError("Unexpected upstream application label")
    manifest.write_text(manifest.read_text().replace(old, "My Browser Full"))
    profile = os.environ["PROFILE"]
    if part == "graph":
        graphs = [generate(name) for name in CONFIG["profiles"]]
        graphs[-1].probe()
    else:
        graph = generate(profile)
        graph.parts, graph.previous = partition(graph.layers, CONFIG["schedule"])
        graph.tasks = {k:graph.group("unit"+k, v) for k,v in graph.parts.items()}
        report("Partitions", {k:len(v) for k,v in graph.parts.items()})
        if part == "link" and os.getenv("RELINK") == "true":
            pin = json.loads(Path("ci/android-objects.json").read_text())
            # Java check scheduling and the final APK manifest do not change native flags.
            original = (OUT/"args.gn").read_text().replace('android_static_analysis = "on"\n', '')
            original = original.replace('debuggable_apks = false\n', '')
            if (os.environ["GITHUB_REPOSITORY"] != pin["repository"] or
                    hashlib.sha256(original.encode()).hexdigest() != pin["gn_args"]):
                raise ValueError("Wrong repository or changed native configuration")
            graph.object_source = {"run":pin["run"], "revision":pin["revision"], "gn_args":pin["gn_args"]}
            report("Reusing checked native objects from", graph.object_source)
        build_part(graph, part)
        if part == "link":
            export(SRC, Path("engine-output"), profile)
