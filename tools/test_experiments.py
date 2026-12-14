"""Regression tests for the performance diagnostics. No SQLite download is required."""
from contextlib import ExitStack
import json
import os
from pathlib import Path
import platform
import random
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from ablate_sqlite import anchored, common_helpers, inline_limits, masks
from bench import STOGIR_CC
import bench_lua
import bench_small
import check_branches
import check_byte_updates
import check_fields
import check_indices
from check_word_loops import SEEDS, SIZES, WORDS, check, verify
import compare
import compare_cpython as cpython
import compare_lua
from compare_host import phases, read_steps
from compare_hybrid import audit, groups
from compare_revisions import Layout, check_text, revision_layout
from compare_sqlite import profile
from fuzz_perf import DRIVER, Kernel, generate, is_pruning, layout_ratios, minimize, probe, qualifies, saved_cases
from hybrid import Exchange, data_alignments, declarations, digest, expose, run, symbols
import replay_atof as atof
import replay_huf as huf
from sqlite_trials import differences
from stogir_asm import Assembly, functions, linked_text, match_symbols, shared_data
from user_counters import parse_counters


CC = os.getenv("STOGIR_CC", STOGIR_CC)
CLANG = os.getenv("CLANG", "clang")


class Analysis(unittest.TestCase):
    def test_huffman_preprocessing(self):
        flags = ["-nostdinc", "-Iinclude", "-include", "generated config.h", "-D__KERNEL__"]
        argv = ["cc", "-pg", "-fsanitize=kernel-address", *flags, "-c", "huf.c", "-o", "huf.o"]
        self.assertEqual(huf.includes(argv), flags)
        with self.assertRaisesRegex(ValueError, "Kbuild"):
            huf.includes(["cc", "-c", "huf.c"])
        with self.assertRaisesRegex(ValueError, "-include"):
            huf.includes(["cc", *flags, "-include"])

    def test_huffman_groups(self):
        for variants in (1, 2):
            lines = [f"{b} 8 {s} {f} 12345 6789" for b in range(8, 13)
                     for s in (1, 4) for f in range(variants)]
            self.assertEqual(len(huf.groups("\n".join(lines))), variants * 10)
            for invalid in (lines[:-1], lines[::-1], [*lines[1:], lines[-1]],
                            [*lines[:-1], lines[-1].replace("6789", "0")]):
                with self.assertRaises(ValueError):
                    huf.groups("\n".join(invalid))

    def test_parser_boundaries(self):
        with self.assertRaisesRegex(ValueError, "SQLite 3.47.2"):
            atof.capture_source("int main(void) {}")
        with self.assertRaisesRegex(ValueError, "sqlite3CtypeMap"):
            list(atof.pieces(""))
        with self.assertRaisesRegex(ValueError, "call 2"):
            atof.check_answers("mixed", bytes(24), bytes(23) + b"\x80")
        with self.assertRaisesRegex(ValueError, "expected 24"):
            atof.check_answers("mixed", bytes(24), bytes(12))

    def test_compiler_timings(self):
        commands = [["a"], ["b"]]
        rows = [(b"ok", {"wall_ms": i + 5, "cpu_ms": i}) for i in (101, 100, 2, 1, 3, 4)]
        with patch.object(compare, "timed", side_effect=rows):
            samples = compare.measure(commands, 2, check_output=True)
        self.assertEqual(compare.medians(samples, "cpu_ms"), [2, 3])
        self.assertEqual(compare.medians(samples, "wall_ms"), [7, 8])
        with patch.object(compare, "timed", side_effect=rows[:-1] + [(b"bad", {})]):
            with self.assertRaisesRegex(SystemExit, "printed"):
                compare.measure(commands, 2, check_output=True)

    def test_lua_every_output(self):
        paths = {"clang": "a", "stogir": "b"}
        ok = ({"cpu_s": 0.125}, "42\n", "")
        with patch.object(bench_lua, "run", return_value=ok) as run_lua:
            result = bench_lua.measure(paths, "number", 2, False, random.Random(0))
            self.assertEqual(run_lua.call_count, 6)
            self.assertEqual(result["samples"]["stogir"], [{"cpu_ms": 125}] * 2)
        for output in ("", "41\n"):
            with patch.object(bench_lua, "run", side_effect=[ok] * 5 + [({}, output, "")]):
                with self.assertRaisesRegex(ValueError, "number produced"):
                    bench_lua.measure(paths, "number", 2, False, random.Random(0))

    def test_lua_archive(self):
        def archive(cmd):
            return b"lvm.o\nlapi.o\n" if cmd[1] == "t" else cmd[-1].encode()

        with tempfile.TemporaryDirectory() as tmp:
            roots = [Path(tmp) / name for name in ("a", "b")]
            for root in roots:
                root.mkdir()
                for name in ("lua.c", "lua.h", "luaconf.h", "lvm.c", "lapi.c", "lvm.o", "lapi.o"):
                    (root / name).write_bytes(name.encode())
            with patch.object(compare_lua, "run", side_effect=archive):
                self.assertEqual(compare_lua.matching_inputs(roots), ["lua.o", "lvm.o", "lapi.o"])
                (roots[1] / "lvm.c").write_text("different")
                with self.assertRaisesRegex(ValueError, "sources"):
                    compare_lua.matching_inputs(roots)
                (roots[1] / "lapi.o").write_text("stale")
                with self.assertRaisesRegex(ValueError, "archive member"):
                    compare_lua.objects(roots[1])
            for members in (b"", b"../lvm.o", b"lua.o", b"lvm.o\nlvm.o", b"-v.o"):
                with patch.object(compare_lua, "run", return_value=members):
                    with self.assertRaises(ValueError):
                        compare_lua.objects(roots[0])

    def test_field_mismatch(self):
        seeds = range(814, 816)
        expected = bytes(len(seeds) * len(check_fields.VALUES) * len(check_fields.COUNTS) * 8)
        actual = bytearray(expected)
        actual[-8] = 5
        with self.assertRaisesRegex(ValueError, r"native seed 815, input 0xffffffffffffffff, "
                                               r"count 13, expected 0x0, got 0x5"):
            check_fields.verify(seeds, "native", expected, actual)
        with self.assertRaisesRegex(ValueError, "expected .* bytes"):
            check_fields.verify(seeds, "native", expected, actual[:-1])

    def test_branch_mismatch(self):
        seeds = range(99, 101)
        expected = bytes(len(seeds) * check_branches.INPUTS * 4)
        actual = bytearray(expected)
        actual[-1] = 1
        _, low = check_branches.generate(100, 1)
        value = low - 150 + 511 + (1 << 48)
        with self.assertRaisesRegex(ValueError, f"seed 100, input {value:#x}"):
            check_branches.verify(seeds, "native", expected, actual)
        with self.assertRaisesRegex(ValueError, "expected .* bytes"):
            check_branches.verify(seeds, "native", expected, actual[1:])

    def test_loop_mismatch(self):
        seeds = range(321, 323)
        expected = bytes(len(seeds) * len(SEEDS) * len(SIZES) * WORDS * 4)
        actual = bytearray(expected)
        actual[-1] = 1
        with self.assertRaisesRegex(ValueError, r"seed 322, pattern 5, n=79, y\[99\]"):
            verify(seeds, "native", expected, actual)
        with self.assertRaisesRegex(ValueError, "expected .* bytes"):
            verify(seeds, "native", expected, actual[:-1])

    def test_revision_tables(self):
        def body(name, n):
            return (f'.section .text,"ax",@progbits\n.balign 16\n.type {name}, @function\n'
                    f'{name}:\n.Lstogir_b{n}:\n.byte 90\n.Lstogir_b{n+1}:\n'
                    f'.byte 195\n.size {name}, . - {name}\n').encode()

        first = Assembly(body("a", 0) + body("b", 2) + b".quad .Lstogir_b0\n.quad .Lstogir_b3\n")
        second = body("a", 100) + body("b", 104) + b".quad .Lstogir_b101\n.quad .Lstogir_b104\n"
        sizes = [{"a": 2, "b": 2}] * 2
        layout = Layout(first, Assembly(second), sizes)
        self.assertEqual(layout.changed, {"a", "b"})
        self.assertTrue(layout.render({"a"}).endswith(b".quad .Lswap_a_1\n.quad .Lswap_b_1\n"))
        with self.assertRaisesRegex(ValueError, "shared data"):
            Layout(first, Assembly(second + b".quad 1\n"), sizes)
        with self.assertRaisesRegex(ValueError, "ownership"):
            Layout(first, Assembly(second.replace(b".quad .Lstogir_b101", b".quad .Lstogir_b104")), sizes)
        with self.assertRaisesRegex(ValueError, "Missing jump target"):
            Assembly(second + b".quad .Lstogir_b999\n")
        with self.assertRaisesRegex(ValueError, "also changed b"):
            common_helpers({"base": second, "trial": second.replace(
                b".quad .Lstogir_b104", b".quad .Lstogir_b105")}, "a")
        with self.assertRaisesRegex(ValueError, "shared data"):
            common_helpers({"base": second, "trial": second + b".quad 0\n"}, "a")

    def test_generated_symbols(self):
        def literal(k, value):
            return (f'.section .rodata,"a",@progbits\n.balign 16\n.type L.str.{k}, @object\n'
                    f'L.str.{k}:\n.byte {value},0\n.size L.str.{k}, . - L.str.{k}\n').encode()

        base = literal(1, 65) + literal(2, 66) + b".type L__stogir_8, @object\n"
        trial = literal(1, 66) + literal(2, 65) + b".type L__stogir_7, @object\n"
        trial += b".quad L__stogir_7,L.str.1,L.str.2,L.str.10,prefixL.str.2\n"
        result = match_symbols(base, trial)
        self.assertTrue(result.endswith(b".quad L__stogir_8,L.str.2,L.str.1,L.str.10,prefixL.str.2\n"))
        with self.assertRaisesRegex(ValueError, "literals changed"):
            match_symbols(base, trial.replace(b"66,0", b"67,0"))
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            match_symbols(base, trial.replace(b"66,0", b"65,0"))

    def test_local_statics(self):
        data = (b'.section .data,"aw",@progbits\n.balign 8\n.type __stogir_static_x, @object\n'
                b'__stogir_static_x:\n.quad L.str.5\n.size __stogir_static_x, . - __stogir_static_x\n')
        other = data.replace(b"_x", b"_y")
        self.assertEqual(shared_data(data + other), shared_data(other + data))
        self.assertNotEqual(shared_data(data), shared_data(data.replace(b".5", b".6")))
        self.assertNotEqual(shared_data(data), shared_data(data + other))

    def test_inline_limits(self):
        self.assertEqual(inline_limits(["*=0", "f=128"]), {"*=0": ("", 0), "f=128": ("f", 128)})
        for option in ("", "=0", "../test=1", "f=-1", "f=4097", "f=1.5"):
            with self.assertRaises(ValueError):
                inline_limits([option])

    def test_host_phases(self):
        report = ("native backend optimized: 3 functions, summed wall nanoseconds\n"
                  "  optimized graph 250000\n  optimized 0.simplify.run 750000\n"
                  "  optimized 1.simplify.run 1250000\n  optimized 2.alloc.run 0\n")
        row = read_steps(report)
        self.assertEqual(row["functions"], 3)
        self.assertEqual(phases(row), {"graph": 0.25, "simplify.run": 2, "alloc.run": 0})
        with self.assertRaisesRegex(ValueError, "index"):
            read_steps(report.replace("1.simplify", "4.simplify"))
        with self.assertRaisesRegex(ValueError, "one optimized"):
            read_steps(report * 2)

    def test_generate_and_reduce(self):
        self.assertEqual(generate(47), generate(47))
        expr = ("+", ("<<", "x[i]", "13u"), ("*", "y[i]", "2u"))
        kernel = Kernel("fold", ("^", "acc", expr))
        reduced = minimize(kernel, lambda k: "<<" in k.source())
        self.assertEqual(reduced.expr, ("^", "acc", ("<<", "x[i]", "13u")))
        self.assertNotIn("y[i]", reduced.source())
        trial = {"ratios": [2, 2, 2, 1.4], "samples": {0: {"clang": [{"cpu_ms": 2}]}}}
        args = SimpleNamespace(ratio=1.5, reps=1000)
        self.assertFalse(qualifies(trial, args))
        trial["ratios"][-1] = 1.5
        self.assertTrue(qualifies(trial, args))
        trial["samples"][0]["clang"][0]["cpu_ms"] = 0.01
        self.assertFalse(qualifies(trial, args))

    def test_layout_ratios(self):
        rows = {0: {"before": [{"cpu_ms": 2}, {"cpu_ms": 4}], "clang": [{"cpu_ms": 1}]},
                16: {"before": [{"cpu_ms": 4}], "clang": [{"cpu_ms": 8}]}}
        self.assertEqual(layout_ratios(rows, "before", "clang"), [3, 0.5])

    @unittest.skipUnless(shutil.which("z3"), "requires Z3")
    def test_word_facts(self):
        facts = DRIVER.with_name("word_facts.smt2")
        result = run(["z3", facts])
        self.assertEqual(result.splitlines(), [b"unsat"] * 35)

    def test_pressure_reductions(self):
        original = generate(64002, "pressure")
        self.assertEqual(original, generate(64002, "pressure"))
        reduced = minimize(original, lambda k: k.cold and len(k.lanes) >= 3)
        self.assertEqual(len(reduced.lanes), 3)
        self.assertIn("return finish(v)", reduced.source())
        self.assertNotIn("finish", next(reduced.reductions()).source())
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "cases.json"
            path.write_text(json.dumps({64002: reduced.record()}))
            self.assertEqual(dict(saved_cases(path)), {"64002": reduced.source().encode()})
            self.assertEqual(dict(saved_cases(path, originals=True)), {"64002": original.source().encode()})
            invalid = json.loads(path.read_text())
            invalid["64002"]["pressure"][0][2] = 32
            path.write_text(json.dumps(invalid))
            with self.assertRaisesRegex(ValueError, "Invalid pressure reduction"):
                list(saved_cases(path))

    def test_sum_reductions(self):
        original = generate(98002, "sums")
        self.assertEqual(original.width, 64)
        self.assertTrue(original.shared)
        reduced = minimize(original, lambda k: "27983u" in k.source())
        self.assertEqual(reduced.expr, ("+", ("*", "acc", "27983u"), "y[i]"))
        self.assertFalse(reduced.shared)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "cases.json"
            path.write_text(json.dumps({98002: reduced.record()}))
            self.assertEqual(dict(saved_cases(path, originals=True)), {"98002": original.source().encode()})
            self.assertEqual(dict(saved_cases(path)), {"98002": reduced.source().encode()})
            for bad in (["+", "acc", "x[i]"], [">>", "acc", "6u"],
                        ["+", ["*", "acc", "27983u"], "untrusted"]):
                path.write_text(json.dumps({98002: {"sums": bad, "shared": False}}))
                with self.assertRaisesRegex(ValueError, "Invalid sum reduction"):
                    list(saved_cases(path))

    def test_replay(self):
        for filename, count in (("word_cases.json", 24), ("mask_cases.json", 32),
                                ("loop_cases.json", 12)):
            words = DRIVER.with_name(filename)
            reduced_words = dict(saved_cases(words))
            self.assertEqual(len(reduced_words), count)
            self.assertEqual(reduced_words.keys(), dict(saved_cases(words, originals=True)).keys())
        corpus = DRIVER.with_name("perf_cases.json")
        cases = dict(saved_cases(corpus))
        originals = dict(saved_cases(corpus, originals=True))
        self.assertEqual(originals["47"], generate(47).source().encode())
        self.assertNotEqual(originals["98041"], cases["98041"])
        self.assertIn(b"acc += (y[i] << 13u);", cases["47"])
        self.assertFalse(is_pruning(generate(47).expr, ["<<", "y[i]", "33u"]))
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            (path / "seed-47").mkdir()
            source = path / "seed-47" / "reduced.c"
            source.write_bytes(cases["47"])
            original = source.with_name("original.c")
            original.write_bytes(originals["47"])
            record = {"47": {"confirmed": True, "source_sha256": digest(source),
                             "attempts": [{"source": original.read_text()}]}}
            (path / "results.json").write_text(json.dumps({"reductions": record}))
            self.assertEqual(dict(saved_cases(path)), {"47": cases["47"]})
            self.assertEqual(dict(saved_cases(path, originals=True)), {"47": originals["47"]})
            original.write_text("changed")
            with self.assertRaisesRegex(ValueError, "Modified"):
                list(saved_cases(path, originals=True))
            source.write_text("changed")
            with self.assertRaisesRegex(ValueError, "Modified"):
                list(saved_cases(path))

    def test_coverage(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = SimpleNamespace(profile=root / "profile.json", sqlite=root / "sql.c",
                                   speedtest=root / "driver.c", group=[], top=0,
                                   cover=[50, 100], all_functions=True, size=10, testset=None,
                                   sqlite_flags=["-O2", "-fPIC"])
            sources = (args.sqlite, args.sqlite.with_suffix(".h"), args.speedtest)
            for path in sources:
                path.write_text(path.name)
            profile = {"sources": {p.name: digest(p) for p in sources},
                       "commands": {k: [[], [k, "--memdb", "--size", "10", "--verify"]]
                                    for k in ("stogir", "clang")},
                       "callgrind": {"stogir": {"exclusive": {"a": 7, "b": 2, "driver": 200}},
                                     "clang": {"exclusive": {"b": 1, "c": 3}}}}
            args.profile.write_text(json.dumps(profile))
            functions = {"a", "b", "c", "cold"}
            self.assertEqual(groups(args, functions), {"cover50": {"a", "c"},
                             "cover100": {"a", "b", "c"}, "all": functions})
            args.sqlite_flags.append("-fno-semantic-interposition")
            with self.assertRaisesRegex(ValueError, "compiler flags"):
                groups(args, functions)
            profile["sqlite_flags"] = args.sqlite_flags
            args.profile.write_text(json.dumps(profile))
            self.assertEqual(groups(args, functions)["cover50"], {"a", "c"})
            args.size = 20
            with self.assertRaisesRegex(ValueError, "workload"):
                groups(args, functions)
            args.speedtest.write_text("changed")
            with self.assertRaisesRegex(ValueError, "driver"):
                groups(args, functions)

    def test_data_alignments(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "objects.s"
            path.write_text(".p2align 4, 0 # 16\n.globl a\na:\n.zero 16\nb:\n.byte 0\n"
                            ".balign 32\n.type c, @object\nc:\n.byte 1\n")
            self.assertEqual(data_alignments(path, {"a", "b", "c"}), {"a": 16, "b": 1, "c": 32})
            with self.assertRaisesRegex(ValueError, "Missing data"):
                data_alignments(path, {"missing"})

    def test_paired_rounds(self):
        a = [{"cycles": v} for v in (9, 10, 100)]
        b = [{"cycles": v} for v in (11, 8, 97)]
        self.assertEqual(differences(a, b), {"cycles": 2})
        with self.assertRaises(ValueError):
            differences(a, b[:2])

    def test_masks(self):
        self.assertEqual(masks(["15", "3,1,1"]), {"15": 32768, "1+3": 10})
        self.assertEqual(len(masks(None)), 64)
        self.assertEqual(masks(None)["63"], -(1 << 63))
        self.assertEqual(masks(["63,1"]), {"1+63": -(1 << 63) + 2})
        for value in ("-1", "64", ""):
            with self.assertRaises(ValueError):
                masks([value])

    def test_perf(self):
        events = "cycles", "instructions", "branches", "branch-misses"
        data = "".join(f"100,,{e}:u,10,100.00,,\n" for e in events)
        with self.assertRaises(SystemExit):
            parse_counters(data, task_clock=True)
        self.assertEqual(parse_counters(data + "9.15,msec,task-clock,10,100.00,,\n",
                                        task_clock=True)["cpu_ms"], 9.15)


@unittest.skipUnless(sys.platform == "linux" and platform.machine() == "x86_64",
                     "Requires ELF x86-64")
class Compiled(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)
        self.src = self.work / "unit.c"

    def test_small_cases(self):
        compilers = {"clang": CLANG, "stogir": CC}
        for case, expected in (("return", "2886310405"), ("lookup", "771750000"),
                               ("shift", "3535830113"),
                               ("compare", "156"), ("decode", "107879610155261516"),
                               ("sum", "108302075773679216"),
                               ("columns", "58135838720"),
                               ("heap", "3338665984"),
                               ("add", "3519676416"),
                               ("add-short", "782237696"),
                               ("add-eight", "994050048"),
                               ("recurrence", "16907786410674536975"),
                               ("index", "3074555904"),
                               ("index-short", "1323302912"),
                               ("index-exact", "3388997632"),
                               ("index-tiny", "2860515328"),
                               ("parse", "11623626340159285832"),
                               ("parse-short", "3976500000"),
                               ("parse-medium", "14436463565571023422"),
                               ("parse-long", "12457280263871797852"),
                               ("dispatch", "3370797866"), ("mixed", "3661506623")):
            with self.subTest(case=case):
                paths, data = bench_small.build(self.work, case, compilers, [16])
                self.assertEqual(data["addresses"][16]["run"] % 64, 16)
                self.assertEqual(len(paths), 2 * len(bench_small.CASES[case]))
                for key, size in data["run_bytes"].items():
                    self.assertGreater(size, 0)
                    self.assertGreaterEqual(data["code_table_bytes"][key], size)
                    self.assertEqual(len(data["compile"][key]), 1)
                results = bench_small.measure(paths, 1, False, random.Random(42))
                self.assertEqual(results["output"].strip(), expected)
                self.assertTrue(all(len(rows) == 1 for rows in results["samples"].values()))

    def test_byte_placement(self):
        offsets = [0, 1, 31, 63]
        compilers = {"clang": CLANG, "stogir": CC}
        paths, data = bench_small.build(self.work, "decode", compilers, offsets, variant="locals")
        self.assertEqual(data["variants"], ["locals"])
        self.assertEqual(len(paths), 2 * len(offsets))
        self.assertEqual(len({v["main"] for v in data["addresses"].values()}), 1)
        for offset, addresses in data["addresses"].items():
            self.assertEqual(addresses["run"] % 64, offset)
        result = bench_small.measure(paths, 1, False, random.Random(42))
        self.assertEqual(result["output"].strip(), "107879610155261516")

    def test_parser_capture_and_replay(self):
        src = atof.SIGNATURE + """
            *pResult = -0.0;
            if (!length) return -1;
            *pResult = (unsigned char)z[length-1] + enc;
            return length;
}
"""
        header = "#define SQLITE_PRIVATE\n typedef unsigned char u8;\n"
        self.src.write_text(header + atof.capture_source("SQLITE_PRIVATE " + src) + r"""
int main(void) {
    double d;
    sqlite3AtoF("", &d, 0, 1);
    sqlite3AtoF("1\0B", &d, 3, 2);
}
""")
        inputs, answers = self.work / "inputs", self.work / "answers"
        exe = self.work / "test"
        run([CLANG, "-DCAPTURE", f'-DINPUTS="{inputs}"', f'-DANSWERS="{answers}"',
             self.src, atof.DRIVER, "-o", exe])
        run([exe])
        data = inputs.read_bytes()
        self.assertEqual(data, struct.pack("=II", 1, (3 << 8) + 2) + b"1\0B")
        expected = struct.pack("=idid", -1, -0.0, 3, 68.0)
        self.assertEqual(answers.read_bytes(), expected)
        self.src.write_text(header + src)
        run([CLANG, self.src, atof.DRIVER, "-o", exe])
        atof.check_answers("replay", expected, run([exe, inputs, "dump"]))
        self.assertIn(b"Verification Hash: 4 ", run([exe, inputs, "2"]))
        for size in (2, 7, 10):
            inputs.write_bytes(data[:size])
            with self.assertRaisesRegex(ValueError, "exited 3"):
                run([exe, inputs, "dump"])

    def test_inline_controls(self):
        self.src.write_text("""
            static unsigned step(unsigned x) {return x*13u+7;}
            static __attribute__((always_inline)) unsigned must(unsigned x) {return x-1;}
            static __attribute__((noinline)) unsigned fixed(unsigned x) {return x+1;}
            unsigned first(unsigned x) {return step(must(x));}
            unsigned second(unsigned x) {return step(fixed(x));}
        """)
        cmd = [CC, "-O2", "-fPIC", "-S", self.src, "-o", "-"]
        env = {k: v for k, v in os.environ.items() if not k.startswith("STOGIR_INLINE_")}
        base = run(cmd, env=env)
        trace = dict(env, STOGIR_INLINE_TRACE="1", STOGIR_INLINE_CALLER="first",
                     STOGIR_INLINE_FOR="step")
        p = subprocess.run(cmd, env=trace, capture_output=True, check=True)
        self.assertEqual(p.stdout, base)
        self.assertEqual(p.stderr.splitlines(), [b"stogir-inline first 1 step 2 3 80 80 inline"])
        trial = run(cmd, env=dict(trace, STOGIR_INLINE_LIMIT="0"))
        self.assertNotIn("step", functions(base))
        self.assertIn("step", functions(trial))
        variants, unused = common_helpers({"base": base, "trial": trial}, "first")
        self.assertEqual(unused, {"base": ["step"], "trial": []})
        self.assertEqual(functions(variants["base"])["second"], functions(variants["trial"])["second"])
        for limit in ("0", "4096"):
            blocks = functions(run(cmd, env=dict(env, STOGIR_INLINE_LIMIT=limit)))
            self.assertNotIn("must", blocks)
            self.assertIn("fixed", blocks)
        for invalid in ("-1", "4097", "a"):
            with self.assertRaisesRegex(ValueError, "STOGIR_INLINE_LIMIT"):
                run(cmd, env=dict(env, STOGIR_INLINE_LIMIT=invalid))

    def test_frequent_decision_tree(self):
        # The normal budget is 32. Extra room for short alternatives
        # must not also admit calls, loops, global stores or long paths.
        inputs = {
            "lookup": ("", 5),
            "calls": ("x = query(x);", 5),
            "loop": ("while (x > 120) x -= 121;", 5),
            "writes": ("counter++;", 5),
            "long_paths": ("", 10),
        }
        source = ["extern unsigned counter, query(unsigned);"]
        for name, (setup, steps) in inputs.items():
            expr = "x"
            for i in range(steps):
                expr = f"(({expr} * {3 + 2*i}u) ^ {37 + i}u)"
            source.append(f"""static unsigned {name}(unsigned x) {{
                {setup}
                if (x < 32) return {expr} ^ 17u;
                if (x < 100) return {expr} ^ 19u;
                return {expr} ^ 23u;
            }}""")
            sites = f"x = {name}(x); " * 5
            source.append(f"unsigned use_{name}(unsigned x) {{ {sites} return x; }}")
        self.src.write_text("\n".join(source))
        cmd = [CC, "-O2", "-S", self.src, "-o", "-"]
        env = {k: v for k, v in os.environ.items() if not k.startswith("STOGIR_INLINE_")}
        self.assertEqual(functions(run(cmd, env=env)).keys() & inputs.keys(), inputs.keys() - {"lookup"})
        env.update(STOGIR_INLINE_LIMIT="32", STOGIR_INLINE_FOR="lookup")
        self.assertIn("lookup", functions(run(cmd, env=env)))

    def test_large_single_use(self):
        probe = Path(__file__).with_name("probe_inlining.py")
        output = run([sys.executable, probe, "--cc", CC, "--clang", CLANG,
                      "--large", "512", "--repeat", "2"]).decode()
        _, default, disabled, reference = output.splitlines()
        self.assertIn(" default removed ", default)
        self.assertIn(" -fno-inline-functions-called-once retained ", disabled)
        for line in (default, disabled, reference):
            self.assertTrue(line.startswith("512 "))
            self.assertGreaterEqual(float(line.split()[-1]), 0)

    def test_inline_frame(self):
        self.src.write_text("""
            extern void touch(unsigned *);
            static unsigned helper(unsigned x) {
                touch(&x); touch(&x); touch(&x); touch(&x); touch(&x);
                touch(&x); touch(&x); touch(&x); touch(&x); touch(&x);
                return x;
            }
            unsigned hot(unsigned x) { return helper(x); }
            unsigned cold(unsigned x) { return helper(x); }
        """)
        cmd = [CC, "-O2", "-fPIC", "-fstack-protector-strong", "-S", self.src, "-o", "-"]
        env = {k: v for k, v in os.environ.items() if not k.startswith("STOGIR_INLINE_")}
        base = functions(run(cmd, env=env))
        self.assertIn(b"__stack_chk_fail", base["helper"])
        self.assertNotIn(b"__stack_chk_fail", base["hot"])
        env.update(STOGIR_INLINE_CALLER="hot", STOGIR_INLINE_FOR="helper", STOGIR_INLINE_LIMIT="128")
        trial = functions(run(cmd, env=env))
        self.assertIn(b"__stack_chk_fail", trial["hot"])
        self.assertIn(b"touch", trial["hot"])
        self.assertEqual(trial["cold"], base["cold"])

    def test_inline_comparison(self):
        self.src.with_suffix(".h").touch()
        self.src.write_text("""
            static unsigned local(unsigned v) { return v*13 + 1; }
            unsigned hot(unsigned x) { return local(x) + 3; }
            unsigned cold(unsigned x) { return x*5; }
        """)
        driver = self.work / "driver.c"
        driver.write_text("""
            #include <stdio.h>
            unsigned hot(unsigned), cold(unsigned);
            int main(void) { printf("Verification Hash: 2 %x\\n", hot(1)+cold(2)); }
        """)
        out = self.work / "trial.json"
        run([sys.executable, Path(__file__).with_name("ablate_sqlite.py"),
             "--cc", CC, "--clang", CLANG, "--sqlite", self.src, "--speedtest", driver,
             "--function", "hot", "--inline", "local=0", "--layouts", "2",
             "--repeat", "1", "--json", out],
            env=dict(os.environ, STOGIR_INLINE_LIMIT="0"))
        report = json.loads(out.read_text())
        self.assertEqual(report["verification"], "2 1b")
        self.assertEqual(report["variants"]["base"]["extra_definitions"], ["local"])
        self.assertEqual(report["functions_checked"], 3)
        self.assertEqual(len(report["linked_other_text_sha256"]), 2)

    def test_interpreter_swap(self):
        roots = [self.work / name for name in cpython.HOSTS]
        link = "cc -Xlinker -export-dynamic -o python main.o choice.o tail.o -ldl -lm\n"
        for i, root in enumerate(roots):
            root.mkdir()
            (root / "make.log").write_text(link)
            (root / "pyconfig.h").write_text(f"#define PY_SUPPORT_TIER {i+1}\n")
            sources = {
                "main.o": """
                    #include <stdio.h>
                    int choice(void);
                    int tail(void);
                    int main(void) { printf("%d %d", choice(), tail()); }
                """,
                "choice.o": f"int choice(void) {{ return {10+i}; }}",
                "tail.o": f"int tail(void) {{ return {20+i}; }}",
            }
            if i:
                sources["choice.o"] = """
                    static volatile int value = 11;
                    __attribute__((noinline, section(".text.unlikely.")))
                    int extra(void) { return value; }
                    int choice(void) { return extra(); }
                """
            for name, src in sources.items():
                self.src.write_text(src)
                run([CLANG if i else CC, "-O2", "-c", self.src, "-o", root / name])
        args = SimpleNamespace(offsets=[0, 16], linker=CLANG)
        inputs = cpython.matching_inputs(roots)
        with ExitStack() as cleanup:
            paths, addresses = cpython.build(args, roots, inputs, {"swap": {"choice.o"}},
                                             self.work, cleanup)
            self.assertEqual(len(paths), 8)
            for i, host in enumerate(cpython.HOSTS):
                for offset in args.offsets:
                    key = f"{host}/swap/{offset}"
                    self.assertEqual(run([paths[key]]), f"{11-i} {20+i}".encode())
                    self.assertEqual(run([paths[f"{host}/base/{offset}"]]), f"{10+i} {20+i}".encode())
                    self.assertEqual(addresses[key]["choice.o"],
                                     addresses[f"{host}/base/0"]["choice.o"] + offset)
        self.assertTrue(all(not path.exists() for path in paths.values()))
        (roots[0] / "pyconfig.h").write_text("#define Py_DEBUG 1\n")
        with self.assertRaisesRegex(ValueError, "configurations differ"):
            cpython.matching_inputs(roots)
        for other in (link.replace("main.o", "-Wl,flag"), link + link, link.replace("tail.o", "main.o")):
            (roots[0] / "make.log").write_text(other)
            with self.assertRaises(ValueError):
                cpython.objects(roots[0])

    def test_interpreter_slot_rejects_unplaced_code(self):
        obj = self.work / "bad.o"
        for attrs in ('section(".special")', 'section(".text.extra"), aligned(64)'):
            self.src.write_text(f"__attribute__(({attrs})) int extra(void) {{ return 1; }}")
            run([CLANG, "-O2", "-c", self.src, "-o", obj])
            with self.assertRaisesRegex(ValueError, "alignment at most 16"):
                cpython.code_size(obj)

    def test_filter(self):
        # Keep identical switch functions in different sections. Verify their
        # actual machine bytes, including the no-match and multi-name cases.
        switch = """
        __attribute__((noinline,section(".text.NAME"))) int NAME(int x, int a, int b) {
            switch (x) {
            case 0: return a; case 1: return b; case 2: return a+1; case 3: return b+4;
            case 4: return a+b; case 5: return a-b; case 6: return a&b; case 7: return a^b;
            default: return 17;
            }
        }\n"""
        names = ["hot", "cold"]
        self.src.write_text("".join(switch.replace("NAME", n) for n in names))
        obj, raw = self.work / "gates.o", self.work / "raw"

        def compile_for(mask, selected):
            env = dict(os.environ, DECLARATIVE_OFF=str(mask), DECLARATIVE_OFF_FOR=selected)
            env.pop("DECLARATIVE_OFF_AT", None)
            run([CC, "-O2", "-c", self.src, "-o", obj], env=env)
            result = []
            for name in names:
                run(["objcopy", "-O", "binary", f"--only-section=.text.{name}", obj, raw])
                result.append(raw.read_bytes())
                self.assertTrue(result[-1])
            return result

        off = 1 << 15
        base, both = compile_for(0, ""), compile_for(off, "")
        self.assertTrue(all(a != b for a, b in zip(base, both)))
        self.assertEqual(compile_for(off, "hot"), [both[0], base[1]])
        self.assertEqual(compile_for(off, "cold"), [base[0], both[1]])
        self.assertEqual(compile_for(off, "hot, cold"), both)
        self.assertEqual(compile_for(off, "hotter"), base)

        # Check that the signed mask for the top bit reaches only the
        # requested function and leaves the independent switch intact.
        ladder = """
        __attribute__((noinline,section(".text.hot"))) int hot(int x, int a, int b) {
            if (x == 1 || x == 4 || x == 9 || x == 20 || x == 42) return a;
            return b;
        }"""
        self.src.write_text(ladder + switch.replace("NAME", "cold"))
        base = compile_for(0, "")
        modified = compile_for(masks(None)["63"], "hot")
        self.assertNotEqual(base[0], modified[0])
        self.assertEqual(base[1], modified[1])

    def test_exchange(self):
        self.src.write_text("""
            static int shared;
            static int step(int x) { static int visits; shared += x; return ++visits; }
            static int (*const indirect)(int) = step;
            int entry(int x) {
                shared = x;
                int a = step(3);
                int b = indirect(5);
                return 100*shared + 10*a + b;
            }
        """)
        driver = self.work / "main.c"
        driver.write_text("""
            extern int puts(const char *), entry(int);
            __attribute__((noinline)) static int step(int x) { return entry(x); }
            int main(int argc, char **argv) {
                if (step(argc) != 912 || step(argc) != 934) return 1;
                puts("Verification Hash: 2 abcdef");
                return 0;
            }
        """)
        obj = self.work / "driver.o"
        run([CLANG, "-O2", "-c", driver, "-o", obj])
        x = Exchange(self.work, CC, CLANG, obj, self.src)
        self.assertEqual(x.interface.noinline, {"step"})
        self.assertEqual(x.interface.private, {"step"})
        for label, selected in enumerate((set(), {"step"}, {"entry"})):
            for host in (0, 1):
                paths = x.pairs(host, selected, [0, 32], str(label))
                for path in paths.values():
                    self.assertEqual(run([path]), b"Verification Hash: 2 abcdef\n")
                if shutil.which("valgrind") and selected == {"step"}:
                    entries = audit(paths[0], x, host, selected, [], "2 abcdef")
                    self.assertEqual(entries["step"], 4)
        with self.assertRaisesRegex(ValueError, "Unknown"):
            x.pairs(0, {"absent"}, [0], "bad")

    def test_reject_unsupported_state(self):
        self.src.write_text("static inline int f(void){ static int n; return ++n; }\n")
        with self.assertRaisesRegex(ValueError, "static storage"):
            expose(self.src.read_bytes(), declarations(CLANG, self.src))

    def test_layout(self):
        self.src.write_text("int first(int x) {return x;} int last(int x) {return x+1;}\n")
        asm = run([CC, "-O2", "-fPIC", "-S", self.src, "-o", "-"])
        order = list(functions(asm))
        obj = self.work / "padded.o"
        run(["as", "--64", "-o", obj], stdin=anchored(asm, order[::-1], order[1], 128))
        table = symbols(obj, names=set(order))
        self.assertEqual(table[order[0]][1] - table[order[1]][1], 128)
        run(["as", "--64", "-o", obj], stdin=anchored(asm, order[::-1], order[1], 128, 17))
        moved = symbols(obj, names=set(order))
        self.assertEqual(moved[order[1]][1] - table[order[1]][1], 17)
        self.assertEqual(moved[order[0]], table[order[0]])
        with self.assertRaisesRegex(ValueError, "set of emitted"):
            anchored(asm, order[1:], order[1], 128)

    def test_missing_private_helper(self):
        driver = self.work / "driver.o"
        run([CLANG, "-xc", "-c", "-", "-o", driver],
            stdin=b"int f(int); int main(void) { return f(3) != 8; }")
        assembly, objects = [], []
        for k, definition in enumerate(("static int inc(int n) { return n+5; }",
                                        "", "int inc(int n);")):
            body = "return inc(x);" if definition else "return x+5;"
            self.src.write_text(definition + " int f(int x) { " + body + " }\n")
            asm = run([CC, "-O2", "-fPIC", "-fno-inline", "-S", self.src, "-o", "-"])
            obj = self.work / f"version{k}.o"
            run(["as", "--64", "-o", obj], stdin=asm)
            assembly.append(asm)
            objects.append(obj)
        for order in ((0, 1), (1, 0)):
            layout, _, unused = revision_layout([assembly[i] for i in order], [objects[i] for i in order])
            self.assertEqual(unused, [["inc"] if i else [] for i in order])
            self.assertEqual(layout.changed, {"f"})
            rows = []
            for selection in (set(), {"f"}):
                obj, exe = self.work / "fixed.o", self.work / "fixed"
                run(["as", "--64", "-o", obj], stdin=layout.render(selection))
                run([CLANG, driver, obj, "-o", exe])
                run([exe])
                rows.append(linked_text(exe, layout.names))
            check_text(layout, rows[0], rows[1], rows[1], {"f"})
        with self.assertRaisesRegex(ValueError, "unused private helper"):
            revision_layout(assembly[::2], objects[::2])

    def test_reordered_definitions(self):
        self.src.write_text("int f(int x){return x+1;} int g(int x){return x-1;}\n")
        asm = run([CC, "-O2", "-fPIC", "-S", self.src, "-o", "-"])
        first, second = functions(asm).values()
        data = (b'.section .data,"aw",@progbits\n.balign 8\n.type value, @object\n'
                b'value:\n.quad f\n.size value, . - value\n')
        other = data.replace(b"value", b"other").replace(b".quad f", b".quad g")
        base = asm + data + other
        moved = asm.replace(first, b"").replace(second, second + first) + other + data
        objects = [self.work / f"reordered{i}.o" for i in range(2)]
        for obj, src in zip(objects, (base, moved)):
            run(["as", "--64", "-o", obj], stdin=src)
        layout, _, _ = revision_layout([base, moved], objects)
        self.assertEqual(layout.changed, set())
        self.assertEqual(layout.render(set()), layout.render({"f", "g"}))
        for trial in (moved.replace(b".quad f", b".quad g"),
                      moved.replace(b".balign 8\n.type value", b".balign 4\n.type value")):
            with self.assertRaisesRegex(ValueError, "shared data"):
                revision_layout([base, trial], objects)

    def test_linked_revisions(self):
        driver = self.work / "driver.o"
        run([CLANG, "-xc", "-c", "-", "-o", driver], stdin=b"""
            #include <stdio.h>
            int f(int); int g(int);
            int main(void) { printf("%d %d", f(10), g(10)); }
        """)
        versions = []
        for n in (1, 2):
            self.src.write_text(f"int f(int x){{return x+{n};}} int g(int x){{return x-{n};}}\n")
            versions.append(Assembly(run([CC, "-O2", "-fPIC", "-S", self.src, "-o", "-"])))
        layout = Layout(*versions, [{"f": 64, "g": 64}] * 2)
        self.assertEqual(layout.changed, {"f", "g"})
        rows = []
        for selection, expected in ((set(), b"11 9"), ({"f", "g"}, b"12 8"), ({"g"}, b"11 8")):
            obj, exe = self.work / "choice.o", self.work / "choice"
            run(["as", "--64", "-o", obj], stdin=layout.render(selection))
            run([CLANG, driver, obj, "-o", exe])
            self.assertEqual(run([exe]), expected)
            rows.append(linked_text(exe, layout.names))
        check_text(layout, *rows, {"g"})
        with self.assertRaises(ValueError):
            check_text(layout, *rows, {"f"})

    def test_loop_batch(self):
        check(self.work, [4833, 4952, 5305, 5736, 5776], CLANG, [("native", [CC, "-O2"], [])])
        check(self.work, [64016, 64043, 64048], CLANG, [("native", [CC, "-O2"], [])], "pressure")
        check(self.work, [98000, 98001, 98002, 98023], CLANG, [("native", [CC, "-O2"], [])], "sums")

    def test_word_simplifications(self):
        for family in ("demand", "fixed", "gated", "shift-tests", "shift-runs",
                       "selectors", "wrap", "thresholds", "prefixes", "masks", "carry",
                       "partitions", "shift-pairs", "bit-folds", "low-products", "store-gates"):
            with self.subTest(family=family):
                check(self.work, [0, 1, 37, 543, 1701, 8849, 10415], CLANG,
                      [("native", [CC, "-O2"], [])], family)

    def test_indexed_stores(self):
        check_indices.check(self.work, [0, 36, 115, 216, 374, 535, 751, 839], CLANG,
                            [("native", [CC, "-O2"], [])])

    def test_byte_updates(self):
        for family in ("bytes", "countdowns"):
            with self.subTest(family=family):
                check_byte_updates.check(self.work, range(32), CLANG,
                                         [("native", [CC, "-O2"], [])], family)

    def test_branch_batch(self):
        check_branches.check(self.work, range(-2, 15), CLANG, [("native", [CC, "-O2"], [])])

    def test_field_batch(self):
        check_fields.check(self.work, range(32), CLANG, [("native", [CC, "-O2"], [])])

    def test_probe(self):
        driver = self.work / "driver.o"
        run([CLANG, "-O2", "-std=c11", "-c", DRIVER, "-o", driver])
        self.src.write_text(generate(47).source())
        args = SimpleNamespace(clang=CLANG, cc=CC, baseline=None, against_off=None, against_flag=None,
                               reps=8, seed=2, perf=False,
                               repeat=1, confirm=1)
        result = probe(args, self.src, self.work, driver, confirm=True, controls=True)
        self.assertEqual(len(result["ratios"]), 4)
        self.assertEqual(set(result["compile"]), {"stogir", "clang", "no_vec", "no_unroll"})
        self.assertEqual(len(result["checksum"]), 16)
        args.against_off = 1 << 14
        self.src.write_text(generate(64002, "pressure").source())
        result = probe(args, self.src, self.work, driver)
        self.assertEqual(result["against"], "off")
        self.assertEqual(set(result["samples"][0]), {"stogir", "clang", "off"})
        times = result["samples"][0]
        self.assertEqual(result["median"], times["stogir"][0]["cpu_ms"] / times["off"][0]["cpu_ms"])
        args.against_off = None
        args.against_flag = "unroll-loops"
        self.src.write_text(generate(98041, "sums").source())
        result = probe(args, self.src, self.work, driver)
        self.assertEqual(result["against"], "unroll-loops")
        self.assertEqual(set(result["samples"][0]), {"stogir", "clang", "unroll-loops"})

    def test_instruction_resync(self):
        obj = self.work / "jump.o"
        # A jump over a data byte. A linear disassembly sees mov eax,imm32
        # and swallows the actual xor instruction.
        run(["as", "--64", "-o", obj], stdin=b".text\n.byte 0xeb,1,0xb8,0x31,0xc0,0xc3,0x90\n")
        path = self.work / "callgrind"
        path.write_text(f"ob={obj}\nfn=0x0000\n0x0 0 2\ncfn=0x0050\ncalls=2 0\n0x0 0 100\n"
                        "0x3 0 2\n0x5 0 2\nob=/other\nfn=external\n0x0 0 9\n")
        result = profile(path, obj, ["f"], symbols={0: "f", 80: "g"})
        self.assertEqual(result["instructions"], 6)
        self.assertEqual(result["call_edges"]["f -> g"], 2)
        self.assertEqual(result["function_classes"]["f"]["xor"], 2)
        self.assertEqual(result["classes"]["unmatched"], 0)
        self.assertEqual([row[2] for row in result["weighted_asm"]["f"]], ["jmp", "xor", "ret"])

    def test_tail_jump_to_unsized_function(self):
        obj = self.work / "tail.o"
        run(["as", "--64", "-o", obj], stdin=b"""
          .text
          .type first, @function
          first: jmp second
          .size first, .-first
          .type alias, @function
          .set alias,first
          .size alias,0
          .type second, @function
          second: mov 8(%rbp),%rax
                  call *%rax
                  ret
        """)
        path = self.work / "tail.cg"
        # The trace stays under first after a tail jump to second.
        # The external call uses a shared object's offset within our text range.
        path.write_text(f"ob={obj}\nfn=first\n0x0 0 8\n0x2 0 8\n0x6 0 8\n"
                        "cob=/other\ncfn=outside\ncalls=5 0x2 0\n0x6 0 700\n"
                        "cfn=0x0000\ncalls=3 0x0 0\n0x6 0 300\n0x8 0 8\n")
        result = profile(path, obj, ["second"])
        self.assertEqual(result["exclusive"], {"first": 8, "second": 24})
        self.assertEqual(result["call_edges"], {"second -> outside": 5, "second -> first": 3})
        self.assertEqual(result["function_classes"]["second"]["rbp load"], 8)
        self.assertEqual([row[2] for row in result["weighted_asm"]["second"]], ["mov", "call", "ret"])


if __name__ == "__main__":
    unittest.main()
