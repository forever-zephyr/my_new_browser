"""Exchange only verified .obj files between jobs of one pinned source build."""
import hashlib
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import re
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED

from engine_graph import TARGETS
from engine_sdk import LOCK, digest

# GN emits a single output for each cc/cxx edge. Never remove other rules
# (including actions, resources, Rust, module generation or linking).
EDGE = re.compile(rb"^build ([a-zA-Z0-9_./+\\-]+\.obj): (?:cc|cxx) [^\n]*\n(?:[ \t]+[^\n]*\n)*", re.M)
OUTPUT = re.compile(rb' /Fo"?([^ "]+\.obj)"?(?: |$)')


def command_hashes(graph, needed):
    """Hash expanded compiler invocations before restoring any remote objects."""
    found = {}
    with subprocess.Popen([graph.ninja, "-t", "commands", *TARGETS], cwd=graph.build,
                          stdout=subprocess.PIPE) as process:
        for line in process.stdout:
            if b" /Fo" not in line:
                continue
            match = OUTPUT.search(line)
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
            "clang": digest(src/"third_party/llvm-build/Release+Asserts/bin/clang-cl.exe")}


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
        if meta["build"] != identity(graph) or meta["part"] != part:
            raise ValueError(f"Different source, compiler, run, or partition for {part}")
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


def use_precompiled(build, cached, *, verify_only=False):
    """Make the restored .obj files ordinary inputs in the generated build graph.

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
        updated = EDGE.sub(replace, data)
        if not verify_only and updated != data:
            file.write_bytes(updated)
    if pending:
        raise ValueError(f"Could not isolate {len(pending)} compiler edges: {sorted(pending)[:3]}")


def test_roundtrip(graph, hashes):
    # Compile one real upstream unit, validate its receipt and exercise re-import.
    name = next(n for n in sorted(graph.units) if n.startswith("obj/third_party/zlib/"))
    graph.compile(name)
    graph.parts["test"] = {name}
    original = digest(graph.build/name)
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        package(graph, "test", hashes, folder)
        try:
            restore(graph, "test", {name: "changed"}, folder)
        except ValueError as exc:
            if "command changed" not in str(exc):
                raise
        else:
            raise AssertionError("Expected a mismatched compiler command to fail")
        (graph.build/name).unlink()
        restore(graph, "test", hashes, folder)
        if digest(graph.build/name) != original:
            raise AssertionError("Object changed during transport")
        use_precompiled(graph.build, {name})
        graph.group("restored", {name})
        graph.compile("mb_restored")
    del graph.parts["test"]
    print("Verified live object checkout, compilation, mismatched flags, transport and reuse")


def build_part(graph, part):
    folder = Path("objects")
    previous = [] if part == "common" else ["common"]
    if part == "link":
        previous = list(graph.parts)
    cached = set().union(*(graph.parts[p] for p in previous))
    wanted = graph.parts.get(part, set())
    if part == "common":
        hashes = command_hashes(graph, graph.units)
        use_precompiled(graph.build, graph.units, verify_only=True)
        test_roundtrip(graph, hashes)
    else:
        hashes = command_hashes(graph, cached | wanted)
    for name in previous:
        restore(graph, name, hashes, folder)
    if cached:
        use_precompiled(graph.build, cached)
    if part == "link":
        if cached != graph.units:
            raise ValueError("Not all partitions were restored")
        graph.compile(*TARGETS)
    else:
        graph.compile(graph.tasks[part])
        package(graph, part, hashes, folder)
