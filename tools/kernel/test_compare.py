"""Exercise Kbuild command selection, isolation and paired measurements."""
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import compare_kernel as ck
sys.path.pop(0)


class CompareTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.trees = [self.root / name for name in ("a", "b")]
        self.source = self.root / "source file.c"
        self.source.write_text("int x;\n")

    def record(self, name="init/main.o", extra="", source=None, targets=None):
        target = Path(name)
        for index, tree in enumerate(targets or self.trees):
            path = tree / target.parent / ("." + target.name + ".cmd")
            path.parent.mkdir(parents=True, exist_ok=True)
            tag = "savedcmd" if index else "cmd"
            path.write_text(
                f"{tag}_{name} := original -nostdinc -Wp,-MMD,foo.d "
                f"-MD -MF other.d -MT {name} -MQ {name} -MP -MJpart.json "
                f"""'-DNAME="with ; and $$ and \\#"' {extra} -c -o {name} """
                f"'{source or self.source}'; ./tools/objtool {name} && touch sentinel\n"
                "deps := dependency.h\n")

    def test_replay_only_compiler(self):
        self.record(extra="-O2")
        for tree in self.trees:
            cmd, source = ck.kbuild_command(tree, "init/main.o", "/new cc")
            self.assertEqual(source, self.source)
            self.assertEqual(cmd, ["/new cc", "-nostdinc", '-DNAME="with ; and $ and #"',
                                   "-O2", "-c", str(self.source)])

    def test_invalid_or_side_effecting(self):
        for name in ("../main.o", "main.c", "/main.o"):
            with self.assertRaises(ValueError):
                ck.kbuild_command(self.trees[0], name, "cc")
        for extra in ("-o unexpected", "@flags", "-save-temps=obj", "-fdump-tree-all",
                      "-ftime-trace", "-DFOO=1 ; echo"):
            self.record(extra=extra)
            with self.assertRaises(ValueError):
                ck.kbuild_command(self.trees[0], "init/main.o", "cc")

    def test_sample_filters_before_measuring(self):
        names = ["mm/slab.o", "init/main.o", "kernel/time.o"]
        for name in names + ["init/main.mod.o", "scripts/host.o", "tools/x.o", "usr/file.o"]:
            self.record(name)
        self.record("other.o", targets=[self.trees[0]])
        self.record("asm.o", source=self.root / "asm.S")
        self.record("generated.o")
        different = self.root / "different.c"
        different.write_text("long x;\n")
        self.record("generated.o", source=different, targets=[self.trees[1]])
        expected = sorted(names, key=lambda name: hashlib.sha256(name.encode()).digest())
        self.assertEqual(ck.sample_objects(self.trees, None), expected)
        self.assertEqual(ck.sample_objects(self.trees, 2), expected[:2])
        with self.assertRaises(ValueError):
            ck.sample_objects(self.trees, 4)
        with self.assertRaisesRegex(ValueError, "different C sources"):
            ck.measure((self.trees, ["A", "B"], "generated.o", 1, "cpu_ms", self.root, 0))

    def test_pair_order_median_and_target(self):
        self.record()
        calls = []
        samples = iter([90, 91, 5, 4, 2, 7])

        def measure(tree, cmd, output):
            calls.append(cmd[0])
            self.assertEqual(output.parent, self.root)
            return dict(cpu_ms=next(samples), machine=62, elf_class=2)

        job = self.trees, ["A", "B"], "init/main.o", 2, "cpu_ms", self.root, 0
        with patch.object(ck, "compile_once", measure):
            row = ck.measure(job)
        self.assertEqual(calls, list("ABBAAB"))
        self.assertEqual(row["median_ms"], [3, 6])
        self.assertEqual(row["speedup"], 2)
        pair = [dict(cpu_ms=1, machine=m, elf_class=2) for m in (62, 3)]
        with patch.object(ck, "compile_once", side_effect=pair):
            with self.assertRaisesRegex(ValueError, "target mismatch"):
                ck.measure(job)


if __name__ == "__main__":
    unittest.main()
