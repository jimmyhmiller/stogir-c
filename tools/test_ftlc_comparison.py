"""Regression cases for compare_ftlc.py. No compiler or perf access required."""
import bz2
from pathlib import Path
import struct
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import compare_ftlc as runner
import profile_ftlc as profile
from bench_programs import Benchmark


class PairedPrograms(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.work = Path(root.name)
        self.source = self.work / "program.c"
        self.source.write_bytes(b"int main(void) { return 0; }\n")
        self.bench = Benchmark("Misc/program", [self.source], ["-std=gnu17"])
        self.args = SimpleNamespace(out=self.work, build=3, runs=2, timeout=5,
                                    controls=False, cpu=1)
        self.commands = {name: [name, "-O2" if name == "Stogir" else "-O3"]
                         for name in runner.COMPILERS}
        self.calls = []

    def run_pair(self, hook=None):
        def fake(cmd, cwd, env, limit, cpu):
            if "-o" in cmd:
                compiler = cmd[0]
                phase = "compile"
                self.assertEqual(cmd[2:], ["-w", "-std=gnu17", str(self.source),
                                          "-lm", "-o", str(cwd / compiler)])
                (cwd / compiler).write_bytes(compiler.encode())
                self.assertEqual(limit, 180)
            else:
                compiler = Path(cmd[0]).name
                phase = "run"
                self.assertEqual(limit, 5)
            self.assertEqual(cpu, 1)
            self.calls.append((phase, compiler))
            trial = dict(rc=0, cycles=len(self.calls), instructions=40, wall_ns=100)
            if hook:
                replacement = hook(phase, compiler, trial, cwd)
                if replacement:
                    return replacement
            return trial, b"result\n", b"diagnostic"

        with patch.object(runner, "measured", side_effect=fake):
            return runner.compare(self.bench, self.args, self.commands, {})

    def test_samples_order_and_hashes(self):
        result = self.run_pair()
        self.assertTrue(result["same"])
        self.assertNotIn("failure", result)
        self.assertEqual(result["bytes"], {"FTLC": 4, "Stogir": 6})
        self.assertEqual(result["source_hashes"]["program.c"], runner.sha(self.source.read_bytes()))
        self.assertEqual([n for _, n in self.calls[:8]], ["FTLC", "Stogir", "Stogir", "FTLC"] * 2)
        self.assertEqual([s["cycles"] for s in result["compile"]["Stogir"]], [3, 6, 7])
        self.assertEqual([s["cycles"] for s in result["run"]["FTLC"]], [12, 13])
        for trials in result["run"].values():
            for row in trials:
                self.assertEqual(row["stdout_sha256"], runner.sha(b"result\n"))
                self.assertEqual(row["checked_sha256"], runner.sha(b"result\n"))
                self.assertEqual(row["stderr_sha256"], runner.sha(b"diagnostic"))

    def test_check_both_streams_including_warmup(self):
        for trial_index in (9, 12, 14):
            for out, err in ((b"wrong", b"diagnostic"), (b"result\n", b"wrong")):
                with self.subTest(trial=trial_index, out=out, err=err):
                    self.calls.clear()
                    result = self.run_pair(lambda p, c, t, w:
                                           (t, out, err) if t["cycles"] == trial_index else None)
                    self.assertIn("failure", result)
                    self.assertFalse(result["same"])

    def test_build_failure_missing_executable_and_timeout(self):
        for mode in ("build", "missing", "timeout"):
            def failure(phase, compiler, trial, cwd):
                if compiler == "FTLC" and trial["cycles"] == 4:
                    if mode == "missing":
                        (cwd / compiler).unlink()
                    elif mode == "timeout":
                        return {"timeout": 180}, b"", b""
                    else:
                        trial["rc"] = 1
                    return trial, b"", b"compile failure"

            self.calls.clear()
            result = self.run_pair(failure)
            self.assertIn("failure", result)
            self.assertEqual(len(result["compile"]["FTLC"]), 1)
            self.assertFalse(any(result["run"].values()))
            if mode != "timeout":
                self.assertEqual(result["diagnostics"]["FTLC"], "compile failure")

    def test_identical_nonzero_exits_are_failures(self):
        def nonzero(phase, compiler, trial, cwd):
            if phase == "run":
                trial["rc"] = 17

        result = self.run_pair(nonzero)
        self.assertEqual(result["failure"], ["FTLC exited with 17", "Stogir exited with 17"])

    def test_control_variants(self):
        bench = Benchmark("Shootout/hash", [self.source], ["-std=gnu17"])
        for linux, modes in ((True, ["small-pages", "large-pages"]), (False, ["shared-allocator"])):
            with patch.object(runner, "LINUX", linux):
                controls = list(runner.controls(bench, self.args))
                self.assertEqual([name for name, _ in controls], modes)
                for _, case in controls:
                    self.assertIn("-DBENCH_COPY_KEYS=1", case.flags)
                    self.assertIn("-I" + str(self.source.parent), case.flags)
                    self.assertIn("#define strdup bench_duplicate", case.sources[0].read_text())
                    self.assertEqual(any("BENCH_LARGE_PAGES" in f for f in case.flags), linux)
                misr = Benchmark("McGill/misr", [self.source], [])
                self.assertEqual([name for name, _ in runner.controls(misr, self.args)], ["shared-generator"])

    def test_controls_must_agree_with_original(self):
        original = self.run_pair()
        control = self.run_pair()
        runner.check_control(original, control)
        self.assertNotIn("failure", control)
        for row in control["run"].values():
            row[-1]["checked_sha256"] = runner.sha(b"alternate answer")
        runner.check_control(original, control)
        self.assertIn("failure", control)
        self.assertEqual(control["original"], original["name"])

    def test_legacy_input_uses_shared_copy(self):
        original = b"static inited = 0;\nvoid check(void) { inited = 1; }\n"
        self.source.write_bytes(original)
        case = runner.suite_case("Misc/ReedSolomon", self.source, self.work)
        self.assertEqual(self.source.read_bytes(), original)
        self.assertEqual(case.sources[0].read_bytes(), original.replace(b"static ", b"static int "))
        self.assertIn("-std=gnu17", case.flags)
        with self.assertRaisesRegex(SystemExit, "Unknown workloads"):
            list(runner.cases(SimpleNamespace(suite=self.work, sources=None, names=["nonexistent"])))

    def test_program_specific_outputs(self):
        sqlite = Benchmark("sqlite", [], [])
        result = b"Verification Hash: 123 abcd"
        self.assertEqual(runner.checked(sqlite, b"seconds = 7\n" + result + b"\n"), result)
        with self.assertRaises(ValueError):
            runner.checked(sqlite, b"seconds = 1\n")
        bzip = Benchmark("bzip2.compress", [], [], inputs=(self.source,))
        encoded = bz2.compress(self.source.read_bytes())
        self.assertEqual(runner.checked(bzip, encoded), encoded)
        with self.assertRaises(ValueError):
            runner.checked(bzip, bz2.compress(b"wrong"))
        flops = Benchmark("Misc/flops", [], [])
        raw = b"Iterations = 42\n" + b"".join(b"%d -0.03 -0.0 1\n" % i for i in range(1, 9))
        reference = runner.checked(flops, raw)
        self.assertEqual(reference, runner.checked(flops, raw.replace(b" -0.0 1", b" 0.0 2")))
        self.assertNotEqual(reference, runner.checked(flops, raw.replace(b"-0.03", b"-0.04", 1)))
        self.assertNotEqual(reference, runner.checked(flops, raw.replace(b"42", b"43")))
        with self.assertRaises(ValueError):
            runner.checked(flops, raw.rsplit(b"8 ", 1)[0])

    def test_lpbench_checks_every_value_in_an_untimed_copy(self):
        body = b"    dgesl(a,ipvt,b);\n"
        self.source.write_bytes(body)
        raw = struct.pack("=2000d", *([1.] * 1999), 1.000001)
        with patch.object(subprocess, "run"), patch.object(subprocess, "check_output") as read:
            read.return_value = raw
            report = runner.check_solution(self.bench, self.work, self.commands, {}, 7)
            self.assertEqual(self.source.read_bytes(), body)
            self.assertIn("fwrite", (self.work / "solution.c").read_text())
            self.assertAlmostEqual(report["Stogir"]["max_abs_error"], 1.e-6)
            self.assertEqual(report["FTLC"]["count"], 2000)
            self.assertEqual(report["FTLC"]["sha256"], runner.sha(raw))
            for invalid in (raw[:-1], raw[:-8] + struct.pack("=d", float("nan"))):
                read.return_value = invalid
                with self.assertRaises(ValueError):
                    runner.check_solution(self.bench, self.work, self.commands, {}, 7)


class Profile(unittest.TestCase):
    def test_loaded_image(self):
        # A valid symbol sidecar may add a section table. Every loaded
        # instruction, data byte, address, size and flag still has to match.
        image = bytearray(4108)
        image[:7] = bytes([127, 69, 76, 70, 2, 1, 1])
        struct.pack_into("<Q", image, 32, 64)
        struct.pack_into("<HH", image, 54, 56, 2)
        struct.pack_into("<II6Q", image, 64, 1, 5, 0, 4096, 4096, 1024, 1024, 4096)
        struct.pack_into("<II6Q", image, 120, 1, 6, 4096, 8192, 8192, 12, 24, 4096)
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d) / "compiler"
            sidecar = Path(d) / "symbols"
            exe.write_bytes(image)
            image.extend(bytes(320))
            struct.pack_into("<Q", image, 40, 4112)
            struct.pack_into("<HHH", image, 58, 64, 5, 4)
            sidecar.write_bytes(image)
            tree = profile.symbol_root(exe, sidecar, Path(d) / "view")
            self.assertEqual((tree / exe.resolve().relative_to("/")).resolve(), sidecar.resolve())
            for at in (24, 64 + 4, 120 + 16, 120 + 40, 205, 1023, 4096, 4107):
                modified = image.copy()
                modified[at] ^= 1
                sidecar.write_bytes(modified)
                with self.assertRaises(ValueError):
                    profile.symbol_root(exe, sidecar, tree)
            for incomplete in (image[:5], image[:70], image[:4107]):
                with self.assertRaises(ValueError):
                    profile.load_image(incomplete)

    def test_phase_by_defining_module(self):
        phase = profile.phase
        self.assertEqual(phase("Stogir", "native-backend.backend.alloc.pass.run"), "allocation")
        self.assertEqual(phase("Stogir", "native-backend.backend.schedule.pass.run"), "scheduling")
        self.assertEqual(phase("Stogir", "native-backend.targets.x64.x64.write"), "selection and emission")
        self.assertEqual(phase("Stogir", "native-backend.backend.forward.pass.run__native-backend.targets.x64.x64.lower"),
                         "optimization")
        self.assertEqual(phase("Stogir", "c.parse.size__native-backend.backend.alloc"), "outside or unresolved")
        self.assertEqual(phase("Stogir", "native-backend.rt.graph.run"), "shared backend")
        self.assertEqual(phase("FTLC", "Ftl::Backend::(anonymous25)::LinearScan::allocate"), "allocation")
        self.assertEqual(phase("FTLC", "Ftl::Backend::FuncAlloc<Ftl::Backend::FuncGen>"), "allocation")
        self.assertEqual(phase("FTLC", "Ftl::IR::simplify"), "optimization")
        self.assertEqual(phase("FTLC", "Ftl::Backend::FuncGen::write"), "selection and emission")
        self.assertEqual(phase("FTLC", "Ftl::(anonymous6)::Parser::bin"), "outside or unresolved")

    def test_sample_accounting(self):
        text = """# Total Lost Samples: 0
        3 1200 ftlc ftlc [.] Ftl::IR::dead_code<bool:0>
        2  713 ftlc ftlc [.] Ftl::Backend::(anonymous2)::LinearScan::allocate
        1  880 ftlc ftlc [.] global trim
        7 2400 tool helper [.] Ftl::IR::simplify
        """
        r = profile.read_report(text, "FTLC", "ftlc")
        self.assertEqual(r["backend_cycles"], 1913)
        self.assertEqual(sum(r["samples"].values()), 13)
        self.assertEqual(r["cycles"]["other binaries"], 2400)
        self.assertEqual(r["cycles"]["outside or unresolved"], 880)
        self.assertEqual(len(r["rows"]), 4)
        for bad in (text.replace("Samples: 0", "Samples: 2"), "", text + "bad record"):
            with self.assertRaises(ValueError):
                profile.read_report(bad, "FTLC", "ftlc")
        with self.assertRaises(ValueError):
            profile.read_report(text, "FTLC", "wrong")


if __name__ == "__main__":
    unittest.main()
