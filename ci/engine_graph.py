"""Schedule the CEF Windows GN graph by compiler dependency depth."""
import hashlib
from collections import defaultdict
from functools import lru_cache
import os
from pathlib import Path
import re
import subprocess
import sys
from zipfile import ZipFile

from engine_sdk import digest
from engine_objects import EDGE, OUTPUT

TARGETS = ("cefclient", "bootstrap", "bootstrapc")
NINJA_SHA = "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65"
NINJA_URL = "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip"
OBJECT = re.compile(r"[a-zA-Z0-9_./+-]+\.obj$")
# (matrix prefix, exclusive depth, number of independent jobs).
# See docs/analysis/engine.md for the measured distribution at this revision.
SCHEDULE = (("a", 1, 2), ("b", 4, 1), ("c", 5, 4), ("d", 6, 14), ("e", 9, 1))


def get_ninja(root):
    archive = root/"ninja-win.zip"
    subprocess.run(["curl.exe", "-fsSL", "--retry", "3", NINJA_URL, "-o", archive], check=True)
    if digest(archive) != NINJA_SHA:
        raise ValueError("Unexpected Ninja archive")
    with ZipFile(archive) as z:
        z.extract("ninja.exe", root)
    return root/"ninja.exe"


def hashed(name):
    return int(hashlib.sha256(name.encode()).hexdigest(), 16)


def layers(lines, units):
    """Classify units by the longest chain of C/C++ objects in their prerequisites."""
    parents = defaultdict(list)
    names = {}
    for line in lines:
        if not line.startswith(b'"'):
            continue
        fields = line.split(b'"', 4)
        if fields[2] == b' -> ':
            parents[fields[3]].append(fields[1])
        elif fields[2] == b' [label=' and fields[3].endswith((b".obj", b".o")):
            path = fields[3].decode("utf-8")
            if path in units:
                names[fields[1]] = path
    @lru_cache(None)
    def depth(node):
        return (1 if node in names else 0) + max((depth(p) for p in parents.get(node, ())), default=0)
    grouped = defaultdict(set)
    for node, path in names.items():
        grouped[depth(node)].add(path)
    if set(names.values()) != units:
        raise ValueError(f"Graph covers {len(names)} of {len(units)} edges, missing {sorted(units-set(names.values()))[:4]}")
    return [grouped[i] for i in sorted(grouped)]


def partition(levels, schedule):
    """Each stage consumes complete, consecutive depth levels.

    A stage spanning several levels runs in one job, so dependent units always
    execute under the same Ninja scheduler or in strictly earlier jobs.
    """
    parts = {}
    previous = {}
    start = 0
    for prefix, end, width in schedule:
        if not start < end <= len(levels) or (width > 1 and end != start + 1):
            raise ValueError("Invalid engine depth range")
        group = set().union(*levels[start:end])
        order = sorted(group, key=hashed)
        prerequisites = tuple(parts)
        for i in range(width):
            key = f"{prefix}{i}"
            parts[key] = set(order[i::width])
            previous[key] = prerequisites
        start = end
    units = set().union(*levels)
    if (set().union(*parts.values()) != units or sum(map(len, parts.values())) != len(units)
            or not all(parts.values())):
        raise ValueError("Expected a complete, disjoint partition of all compilation units")
    return parts, previous


class Graph:
    targets = TARGETS
    compiler = "clang-cl.exe"
    marker = b" /Fo"

    output_pattern = OUTPUT
    edge = EDGE

    def __init__(self, root):
        self.build = root/"chromium/src/out/Release_GN_x64"
        self.ninja = get_ninja(root)
        print("Ninja", self.output("--version"))
        self.file = self.build/"partition.ninja"
        self.file.write_text("include build.ninja\n", encoding="utf-8")
        inputs = self.inputs(*TARGETS)
        units = set()
        rules = {}
        for line in self.output("-t", "targets", "all").splitlines():
            name, _, rule = line.rpartition(": ")
            name = name.replace("\\", "/")
            if name in inputs and OBJECT.fullmatch(name):
                rules[rule] = rules.get(rule, 0)+1
                if rule in ("cc", "cxx") and name.startswith("obj/"):
                    units.add(name)
        print("Object rules", rules, "eligible", len(units))
        if len(units) < 10000:
            raise ValueError("Unrecognized GN rules or empty Chromium build")
        with subprocess.Popen([self.ninja, "-t", "graph", *TARGETS], cwd=self.build,
                              stdout=subprocess.PIPE) as process:
            self.layers = layers(process.stdout, units)
            if process.wait():
                raise ValueError("Ninja graph query failed")
        print("Layer sizes", [len(v) for v in self.layers])
        self.parts, self.previous = partition(self.layers, SCHEDULE)
        self.tasks = {k:self.group("unit"+k, v) for k,v in self.parts.items()}
        counts = {k:len(v) for k,v in self.parts.items()}
        print("Partition sizes", counts)
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as report:
            print("Ninja object partitions", counts, file=report)
        self.units = units

    def output(self, *args):
        return subprocess.check_output([self.ninja,*args], cwd=self.build, encoding="utf-8")

    def inputs(self, *targets):
        return set(self.output("-f",self.file,"-t","inputs","-E",*targets).replace("\\","/").splitlines())

    def group(self, name, items):
        alias = "mb_"+name
        with self.file.open("a", encoding="utf-8") as stream:
            print("build", alias+": phony", *sorted(items), file=stream)
        return alias

    def compile(self, *targets):
        subprocess.run([self.ninja,"-f",self.file,"-j","4",*targets],cwd=self.build,check=True)

    def probe(self):
        from engine_objects import command_hashes, use_precompiled
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tests"))
        from engine_objects_live import test_roundtrip
        hashes = command_hashes(self, self.units)
        use_precompiled(self.build, self.units, verify_only=True, edge=self.edge)
        print("Verified GN commands and definitions", len(hashes))
        test_roundtrip(self, hashes)
