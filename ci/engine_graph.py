"""Partition the CEF Windows GN graph into shared tool objects and compiler units."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
from zipfile import ZipFile

from engine_sdk import digest

TARGETS = ("cefclient", "bootstrap", "bootstrapc")
NINJA_SHA = "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65"
NINJA_URL = "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip"
OBJECT = re.compile(r"[a-zA-Z0-9_./+-]+\.obj$")
PARTS = 12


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


class Graph:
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
        # Reachability from opposite halves identifies shared generator dependencies.
        # Other prerequisites remain in each task's unmodified Ninja dependency closure.
        halves = [set(), set()]
        for name in units:
            halves[hashed(name)%2].add(name)
        shared = set()
        for i, half in enumerate(halves):
            target = self.group("side"+str(i), half)
            shared.update(self.inputs(target) & halves[1-i])
        self.parts = {"common": shared, **{str(i): set() for i in range(PARTS)}}
        for name in units-shared:
            self.parts[str(hashed(name)%PARTS)].add(name)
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
        for name, task in self.tasks.items():
            inputs = self.inputs(task)
            deps = (inputs & self.units)-self.parts[name]-self.parts["common"]
            print("Partition",name,"inputs",len(inputs),"additional objects",len(deps))
        # Verify a real leaf of the checked-out Chromium graph, including its headers.
        candidates = sorted(name for name in self.units if name.startswith("obj/third_party/zlib/"))
        print("Example targets", candidates[:5])
        if candidates:
            self.compile(candidates[0])
        for path in sorted(self.build.glob("obj/third_party/zlib/*.ninja"))[:2]:
            print(path.name, [s[:250] for s in path.read_text().splitlines() if s.startswith("build ")][:3])
