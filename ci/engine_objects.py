"""Exchange only verified compiler outputs between jobs of one pinned source build."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED

from engine_sdk import LOCK, digest

# GN emits a single output for each cc/cxx edge. Never remove other rules
# (including actions, resources, Rust, module generation or linking).
EDGE = re.compile(rb"^build ([a-zA-Z0-9_./+\\-]+\.obj): (?:cc|cxx) [^\n]*\n(?:[ \t]+[^\n]*\n)*", re.M)
OUTPUT = re.compile(rb' /Fo"?([^ "]+\.obj)"?(?: |$)')


LINUX_EDGE = re.compile(rb"^build ([a-zA-Z0-9_./+-]+\.o): (?:\w+_)?(?:cc|cxx) [^\n]*\n(?:[ \t]+[^\n]*\n)*", re.M)
LINUX_OUTPUT = re.compile(rb' -o "?([a-zA-Z0-9_./+-]+\.o)"?(?: |$)')


def command_hashes(graph, needed):
    """Hash expanded compiler invocations before restoring any remote objects."""
    found = {}
    with subprocess.Popen([graph.ninja, "-t", "commands", *graph.targets], cwd=graph.build,
                          stdout=subprocess.PIPE) as process:
        for line in process.stdout:
            if graph.marker not in line:
                continue
            match = graph.output_pattern.search(line)
            if not match:
                continue
            name = match[1].decode("utf-8").replace("\\", "/")
            if name in needed:
                found[name] = hashlib.sha256(line.strip()).hexdigest()
        if process.wait():
            raise ValueError("Ninja could not enumerate compiler commands")
    if found.keys() != needed:
        raise ValueError(f"Unmatched compiler commands: {len(needed-found.keys())}, "
                         f"examples: {sorted(needed-found.keys())[:4]}")
    return found


def identity(graph):
    src = graph.build.parents[1]
    return {"repository": os.environ["GITHUB_REPOSITORY"], "run": os.environ["GITHUB_RUN_ID"],
            "revision": os.environ["GITHUB_SHA"], "inputs": LOCK,
            "gn_args": digest(graph.build/"args.gn"),
            "clang": digest(src/"third_party/llvm-build/Release+Asserts/bin"/graph.compiler)}


def package(graph, part, hashes, folder):
    folder.mkdir(exist_ok=True)
    path = folder/f"{part}.zip"
    manifest = {"build": identity(graph), "part": part, "units": {}}
    with ZipFile(path, "w", ZIP_DEFLATED, compresslevel=2) as archive:
        for name in sorted(graph.parts[part]):
            file = graph.build/name
            if file.stat().st_size == 0:
                raise ValueError("Empty object: "+name)
            manifest["units"][name] = [hashes[name], digest(file)]
            archive.write(file, name)
        archive.writestr("objects.json", json.dumps(manifest, sort_keys=True))
    print(f"Exported {len(manifest['units'])} objects, {path.stat().st_size} bytes for {part}")


def restore(graph, part, hashes, folder):
    expected = graph.parts[part]
    with ZipFile(folder/f"{part}.zip") as archive:
        meta = json.loads(archive.read("objects.json"))
        expected_build = identity(graph)
        if getattr(graph, "object_source", None):
            expected_build.update(graph.object_source)
        if meta["build"] != expected_build or meta["part"] != part:
            changed = [k for k in expected_build if meta["build"].get(k) != expected_build[k]]
            raise ValueError(f"Unexpected partition or different build for {part}: {changed}")
        if meta["units"].keys() != expected or sorted(archive.namelist()) != sorted(expected | {"objects.json"}):
            raise ValueError("Incomplete or unexpected object inventory: "+part)
        for name in sorted(expected):
            command, checksum = meta["units"][name]
            if command != hashes[name]:
                raise ValueError(f"Compiler command changed: {name}")
            # Names must be members of the fresh local Ninja graph, not user-provided paths.
            content = archive.read(name)
            if not content or hashlib.sha256(content).hexdigest() != checksum:
                raise ValueError(f"Object checksum changed: {name}")
            path = graph.build/name
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(content)
    print("Restored",len(expected),"verified objects for",part)


def use_precompiled(build, cached, *, verify_only=False, edge=EDGE):
    """Make the restored object files ordinary inputs in the generated build graph.

    GN is re-run on every fresh VM. Only drop compiler edges already executed by
    this workflow, after matching the exact compiler, command, and object hash.
    Ninja will still diagnose a missing input, and links are always run locally.
    """
    pending = cached.copy()
    def replace(match):
        name = match[1].decode("ascii").replace("\\", "/")
        if name not in pending:
            return match[0]
        pending.remove(name)
        return b""
    for file in build.rglob("*.ninja"):
        data = file.read_bytes()
        updated = edge.sub(replace, data)
        if not verify_only and updated != data:
            file.write_bytes(updated)
    if pending:
        raise ValueError(f"Could not isolate {len(pending)} compiler edges: {sorted(pending)[:3]}")


def build_part(graph, part):
    folder = Path("objects")
    if part == "link":
        previous = sorted(graph.parts)
        wanted = set()
    else:
        previous = graph.previous[part]
        wanted = graph.parts[part]
        inputs = graph.inputs(graph.tasks[part]) & graph.units
        if not wanted <= inputs:
            raise ValueError("Incomplete Ninja partition")
        previous = [p for p in previous if not graph.parts[p].isdisjoint(inputs)]
    cached = set().union(*(graph.parts[p] for p in previous))
    if part == "link":
        if cached != graph.units:
            raise ValueError("Incomplete link inputs")
    elif inputs - cached - wanted:
        raise ValueError(f"Unscheduled dependencies: {sorted(inputs-cached-wanted)[:3]}")
    print("Building", part, "using", previous, "verified sets,", len(wanted), "new objects")
    hashes = command_hashes(graph, cached | wanted)
    for name in previous:
        restore(graph, name, hashes, folder)
    if cached:
        use_precompiled(graph.build, cached, edge=graph.edge)
    if part == "link":
        graph.compile(*graph.targets)
    else:
        graph.compile(graph.tasks[part])
        package(graph, part, hashes, folder)
