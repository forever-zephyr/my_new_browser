"""Exercise a real Chromium compile and verified reuse on the graph runner."""
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase

from engine_objects import package, restore, use_precompiled
from engine_sdk import digest


def test_roundtrip(graph, hashes):
    check = TestCase()
    name = next(n for n in sorted(graph.units) if n.startswith("obj/third_party/zlib/"))
    graph.compile(name)
    graph.parts["test"] = {name}
    original = digest(graph.build/name)
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        package(graph, "test", hashes, folder)
        (graph.build/name).unlink()
        with check.assertRaisesRegex(ValueError, "command changed"):
            restore(graph, "test", {name: "changed"}, folder)
        check.assertFalse((graph.build/name).exists())
        graph.parts["test"] = set()
        with check.assertRaisesRegex(ValueError, "inventory"):
            restore(graph, "test", hashes, folder)
        graph.parts["test"] = {name}
        restore(graph, "test", hashes, folder)
        check.assertEqual(digest(graph.build/name), original)
        use_precompiled(graph.build, {name}, edge=graph.edge)
        graph.group("restored", {name})
        check.assertFalse(graph.output("-f", graph.file, "-t", "commands", "mb_restored").strip())
        graph.compile("mb_restored")
    del graph.parts["test"]
    print("Verified live object compilation, flag and inventory rejection, transport and reuse")
