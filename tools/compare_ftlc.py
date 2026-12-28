#!/usr/bin/env python3
"""Pair Stogir -O2 with FTLC -O3 on full programs and LLVM SingleSource.

Builds include the driver, front end and link. Use a different output directory
for each machine. Programs run there with no stdin. Keep every paired sample in
results.json, including failures and rows ineligible for speed comparisons.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import shutil
import signal
from statistics import median
import struct
import subprocess
import sys
import tempfile
import time

from bench_programs import Benchmark, DRIVERS, programs
from user_counters import EVENTS, parse_counters

GROUPS = ("Shootout", "Stanford", "Misc", "McGill", "CoyoteBench", "BenchmarkGame",
          "Dhrystone", "Linpack")
APPS = ("lua", "quickjs", "sqlite", "bzip2.compress", "bzip2.decompress", "zlib")
COMPILERS = ("Stogir", "FTLC")
LINUX = sys.platform == "linux"
ALLOCATIONS = {"Shootout/ary3", "CoyoteBench/lpbench", "Stanford/Treesort",
               "McGill/chomp", "Shootout/heapsort", "Shootout/hash"}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def executable(path):
    found = shutil.which(path)
    if not found:
        raise SystemExit(f"Cannot find {path}")
    return str(Path(found).absolute())


# FTLC defaults to C23 and rejects implicit int even in its earlier modes.
# In the six legacy inputs, spell out only the missing result or object type.
# Never edit the original files. Both drivers receive the very same source.
LEGACY = {
    "Misc/ReedSolomon": rb"static (inited =)",
    "Misc/perlin": rb"static (init\()",
    "Misc/fbench": rb"static (trace_line\()",
    "Misc/flops": rb"(dtime\(p\))",
    "Dhrystone/dry": rb"((?:Proc[0-8]|main)\()",
    "Dhrystone/fldry": rb"(Proc[0-8]\()",
}


def suite_case(name, path, work):
    flags = ["-std=gnu17"]
    if name in LEGACY:
        source = path.read_bytes()

        def spell_type(match):
            head = match.group(0)[:-len(match.group(1))]
            return head + b"int " + match.group(1)

        program, count = re.subn(b"^" + LEGACY[name], spell_type, source, flags=re.M)
        if count:
            path = work / ("explicit-int-" + path.name)
            path.write_bytes(program)
    # These programs print the rounded results of multiply-add chains.
    if path.stem in ("FloatMM", "himenobmtxpa", "linpack-pc"):
        flags.append("-ffp-contract=off")
    if name == "Misc/aarch64-init-cpu-features" and not LINUX:
        flags.append("-DHAS_DARWIN_FMV")
    return Benchmark(name, [path], flags)


def cases(args):
    selected = set(args.names)
    matched = set()
    if args.sources:
        names = [n for n in APPS if not selected or n in selected]
        if names:
            for b in programs(args.clang, args.sources, args.out, names):
                matched.add(b.name)
                if b.name == "quickjs" and not LINUX:
                    # FTLC's Darwin headers omit sig_t. Give both compilers
                    # the SDK's function pointer typedef for this unit only.
                    unit = args.out / "darwin-quickjs-libc.c"
                    unit.write_text('#include <signal.h>\ntypedef void (*sig_t)(int);\n'
                                    '#include "quickjs-libc.c"\n')
                    b.sources = [unit if f.name == "quickjs-libc.c" else f for f in b.sources]
                yield b
    if args.suite:
        for group in GROUPS:
            for path in sorted((args.suite / group).glob("*.c")):
                name = f"{group}/{path.stem}"
                if selected and selected.isdisjoint((path.stem, name)):
                    continue
                matched.update((path.stem, name))
                yield suite_case(name, path, args.out)
    if selected - matched:
        raise SystemExit(f"Unknown workloads: {sorted(selected - matched)}")
    if not matched:
        raise SystemExit("No workloads found. Check --sources and --suite.")


def measured(command, work, env, limit, cpu):
    """Separate program output from counters. Terminate children on a timeout."""
    counters = work / "counters"
    counters.unlink(missing_ok=True)
    if LINUX:
        events = ",".join(e + ":u" for e in EVENTS) + ",duration_time"
        wrapper = ["taskset", "-c", str(cpu), "perf", "stat", "--no-big-num",
                   "-x,", "-e", events, "-o", str(counters), "--"]
    else:
        wrapper = ["/usr/bin/time", "-l", "-o", str(counters)]
    with tempfile.TemporaryFile() as out:
        start = time.perf_counter_ns()
        with subprocess.Popen([*wrapper, *command], cwd=work, env=env,
                              stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.PIPE,
                              start_new_session=True) as process:
            try:
                _, stderr = process.communicate(timeout=limit)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()
                return {"timeout": limit}, b"", b""
        wall = time.perf_counter_ns() - start
        out.seek(0)
        stdout = out.read()
    report = counters.read_text()
    if LINUX:
        counts = parse_counters(report)
        wall = int(re.search(r"^(\d+),,duration_time,", report, re.M)[1])
    else:
        counts = {}
        for key, label in (("cycles", "cycles elapsed"), ("instructions", "instructions retired")):
            counts[key] = int(re.search(r"^\s*(\d+)\s+" + label, report, re.M)[1])
    return {"rc": process.returncode, "wall_ns": wall, **counts}, stdout, stderr


def checked(bench, raw):
    if bench.name == "Misc/flops":
        # The source multiplies measured clock readings by 1e-30, which
        # still prints a time-dependent sign for zeros. Check the full
        # error column and the iteration count. Keep raw hashes too.
        rows = re.findall(rb"^\s*([1-8])\s+(-?\d+\.\d+)\s+\S+\s+\S+\s*$", raw, re.M)
        iterations = re.findall(rb"Iterations\s*=\s*(\d+)", raw)
        if [int(i) for i, _ in rows] != list(range(1, 9)) or len(iterations) != 1:
            raise ValueError("missing FLOPS rows or iteration count")
        return b" ".join([*iterations, *(val for _, val in rows)])
    bench.check_reference(raw)
    return bench.checked_output(raw)


def check_solution(bench, work, commands, env, timeout):
    """lpbench prints a fixed time. Check x = (1,...,1) separately.

    matgen forms the right-hand side by summing the columns. Add a binary
    dump after dgesl in a *different* build, never in the timed source.
    """
    source = bench.sources[0].read_bytes()
    solve = b"dgesl(a,ipvt,b);"
    if source.count(solve) != 1:
        raise ValueError("expected a single solve in lpbench")
    check = work / "solution.c"
    check.write_bytes(source.replace(solve, solve + b"""
        if (fwrite(b,sizeof(*b),N,stdout) != N) return 2;
        return 0;"""))
    report = {}
    for key, driver in commands.items():
        exe = work / (key + ".solution")
        subprocess.run([*driver, "-w", *bench.flags, check, "-lm", "-o", exe], cwd=work,
                       env=env, timeout=180, check=True, capture_output=True)
        raw = subprocess.check_output([exe], cwd=work, env=env, timeout=timeout)
        if len(raw) != 2000 * 8:
            raise ValueError(f"{key} solution length was {len(raw)} bytes")
        values = struct.unpack("=2000d", raw)
        if not all(map(math.isfinite, values)):
            raise ValueError(f"{key} produced a non-finite solution")
        report[key] = dict(count=len(values), sha256=sha(raw),
                           max_abs_error=max(abs(v - 1) for v in values))
    return report


def page_sample(exe, args, env):
    """Sample actual anonymous huge pages in a separate untimed execution."""
    deadline = time.monotonic() + args.timeout
    highest = None
    observations = 0
    image = exe.resolve()
    with subprocess.Popen(["taskset", "-c", str(args.cpu), exe], cwd=exe.parent, env=env,
                          stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL) as child:
        proc = Path(f"/proc/{child.pid}")
        started = False
        while child.poll() is None:
            if time.monotonic() >= deadline:
                child.kill()
                return {"error": "page sampling timed out"}
            try:
                if not started:
                    started = (proc / "exe").readlink() == image
                    if not started:
                        continue
                match = re.search(r"^AnonHugePages:\s+(\d+) kB", (proc / "smaps_rollup").read_text(), re.M)
                if match:
                    highest = max(highest or 0, int(match[1]))
                    observations += 1
            except (FileNotFoundError, ProcessLookupError):
                # A concurrent exec by taskset can replace the memory map.
                # Poll the process itself before deciding it has exited.
                pass
            except OSError as exc:
                child.kill()
                return {"error": str(exc)}
            try:
                child.wait(timeout=.01)
            except subprocess.TimeoutExpired:
                pass
        if child.wait() != 0 or highest is None:
            return {"error": "could not sample AnonHugePages"}
    return {"max_anon_huge_kib": highest, "samples": observations}


def controls(bench, args):
    if bench.name in ALLOCATIONS:
        variants = [("small-pages", ["-DBENCH_LARGE_PAGES=0"]),
                    ("large-pages", ["-DBENCH_LARGE_PAGES=1"])]
        if not LINUX:
            variants = [("shared-allocator", [])]
        if bench.name == "Shootout/hash":
            # The original quotes simple_hash.h relative to the source.
            # Its duplicated keys must use the same heap as free.
            flags = ["-DBENCH_COPY_KEYS=1", "-I" + str(bench.sources[0].parent)]
            variants = [(mode, opts + flags) for mode, opts in variants]
        header = "pages.h"
    elif bench.name == "McGill/misr":
        variants = [("shared-generator", [])]
        header = "random48.h"
    else:
        return
    prelude = (DRIVERS / "controls" / header).read_bytes()
    for mode, flags in variants:
        source = args.out / f"{bench.sources[0].stem}-{mode}.c"
        source.write_bytes(prelude + b"\n" + bench.sources[0].read_bytes())
        yield mode, Benchmark(f"{bench.name}/{mode}", [source], [*bench.flags, *flags])


def check_control(reference, result):
    result["original"] = reference["name"]
    if "failure" in result:
        return
    keys = ("rc", "checked_sha256", "stderr_sha256")
    expected = reference["run"][COMPILERS[0]][0]
    if any(trial[k] != expected[k] for trials in result["run"].values() for trial in trials for k in keys):
        result["failure"] = ["controlled output differs from the original benchmark"]


def order(i):
    return COMPILERS if i % 2 == 0 else reversed(COMPILERS)


def compare(bench, args, commands, env):
    work = args.out / bench.name.replace("/", "-")
    work.mkdir(exist_ok=True)
    operands = [str(v) for v in (*bench.flags, *bench.sources)]
    run_args = list(map(str, bench.args))
    result = dict(name=bench.name, src=operands, args=run_args, bytes={},
                  source_hashes={f.name: sha(f.read_bytes()) for f in bench.sources},
                  input_hashes={f.name: sha(f.read_bytes()) for f in bench.inputs},
                  compile={c: [] for c in COMPILERS}, run={c: [] for c in COMPILERS})
    if bench.name == "Misc/aarch64-init-cpu-features" and LINUX:
        result["skip"] = "AArch64-only compiler runtime check on x86-64"
        return result
    failures = []
    answers = set()
    for phase, rounds in (("compile", args.build), ("run", args.runs)):
        for i in range(-1, rounds):
            for compiler in order(i):
                path = work / compiler
                if phase == "compile":
                    path.unlink(missing_ok=True)
                    cmd = [*commands[compiler], "-w", *operands, "-lm", "-o", str(path)]
                else:
                    cmd = [str(path), *run_args]
                trial, out, err = measured(cmd, work, env, 180 if phase == "compile" else args.timeout, args.cpu)
                if i == -1 or trial.get("rc") != 0:
                    (work / f"{compiler}.{phase}.stdout").write_bytes(out)
                    (work / f"{compiler}.{phase}.stderr").write_bytes(err)
                if i >= 0:
                    result[phase][compiler].append(trial)
                if "timeout" in trial:
                    failures.append(f"{compiler} {phase} timed out after {trial['timeout']}s")
                elif phase == "compile":
                    if trial["rc"] or not path.is_file():
                        failures.append(f"{compiler} build failed ({trial['rc']})")
                        result.setdefault("diagnostics", {})[compiler] = err[:2048].decode(errors="replace")
                    else:
                        result["bytes"][compiler] = path.stat().st_size
                else:
                    trial["stdout_sha256"] = sha(out)
                    trial["stderr_sha256"] = sha(err)
                    try:
                        digest = sha(checked(bench, out))
                    except (ValueError, OSError, EOFError) as exc:
                        failures.append(f"{compiler} validation failed: {exc}")
                        continue
                    trial["checked_sha256"] = digest
                    answers.add((trial["rc"], digest, sha(err)))
                    if trial["rc"]:
                        failures.append(f"{compiler} exited with {trial['rc']}")
                        result.setdefault("diagnostics", {})[compiler] = err[:2048].decode(errors="replace")
            if failures:
                result["failure"] = failures
                return result
    result["executables"] = {c: sha((work / c).read_bytes()) for c in commands}
    result["same"] = len(answers) == 1
    if not result["same"]:
        result["failure"] = ["checked output, stderr or exit status differs"]
    original = "/".join(bench.name.split("/")[:2])
    if LINUX and args.controls and original in ALLOCATIONS and result["same"]:
        result["pages"] = {key: page_sample(work / key, args, env) for key in commands}
    if original == "CoyoteBench/lpbench" and result["same"]:
        try:
            result["solution"] = check_solution(bench, work, commands, env, args.timeout)
            if any(row["max_abs_error"] > 1e-7 for row in result["solution"].values()):
                result["failure"] = ["lpbench solution differs from 1 by more than 1e-7"]
        except (ValueError, OSError, subprocess.SubprocessError) as exc:
            result["failure"] = [f"lpbench solution check: {exc}"]
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*", help="exact names or single-file stems")
    parser.add_argument("--sources", type=Path, help="root used by benchmarks/programs/fetch.py")
    parser.add_argument("--suite", type=Path, help="LLVM test-suite SingleSource/Benchmarks")
    parser.add_argument("--cc", default="stogir-cc")
    parser.add_argument("--ftlc", default="ftlc")
    parser.add_argument("--clang", default="clang", help="for the shared QuickJS generator")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--controls", action="store_true",
                        help="also run the shared allocator and random generator controls")
    parser.add_argument("--cpu", type=int, default=0, help="Linux CPU number")
    parser.add_argument("--timeout", type=int, default=35, help="per execution in seconds")
    parser.add_argument("--runs", type=int, default=7)
    parser.add_argument("--build", type=int, default=3)
    args = parser.parse_args()
    if (sys.platform, platform.machine()) not in (("linux", "x86_64"), ("darwin", "arm64")):
        parser.error("Expected Linux x86-64 or macOS arm64")
    if args.controls and not args.suite:
        parser.error("--controls requires --suite")
    if args.runs < 1 or args.build < 1 or args.timeout < 1:
        parser.error("Expected positive --runs, --build and --timeout")
    for key in ("suite", "sources", "out"):
        if getattr(args, key):
            setattr(args, key, getattr(args, key).resolve())
    args.out.mkdir(exist_ok=True, parents=True)
    target = ["-march=haswell"] if LINUX else []
    commands = {"Stogir": [executable(args.cc), "-O2", *target],
                "FTLC": [executable(args.ftlc), "-O3", "-j", "1", *target]}
    env = dict(os.environ, FTLC_NOCACHE="1", DECLARATIVE_THREADS="1", LC_ALL="C")
    data = dict(platform=platform.platform(), machine=platform.machine(),
                cpu=args.cpu if LINUX else None, commands=commands,
                versions={k: subprocess.check_output([v[0], "--version"], text=True, env=env,
                          stderr=subprocess.STDOUT).splitlines()[0] for k, v in commands.items()},
                binaries={k: sha(Path(v[0]).read_bytes()) for k, v in commands.items()},
                builds=args.build, runs=args.runs, warmups=1, timeout=args.timeout,
                command_suffix=["-w", "{flags}", "{sources}", "-lm", "-o", "{executable}"],
                environment={k: env[k] for k in ("FTLC_NOCACHE", "DECLARATIVE_THREADS", "LC_ALL")},
                results=[], controls=[])

    def record(result, group):
        data[group].append(result)
        temp = args.out / "results.json.tmp"
        temp.write_text(json.dumps(data, indent=2) + "\n")
        temp.replace(args.out / "results.json")
        if "skip" in result:
            print(result["name"], result["skip"], flush=True)
            return
        if "failure" in result:
            print(result["name"], *result["failure"], flush=True)
            return
        scores = []
        for phase in ("run", "compile"):
            for metric in ("cycles", "instructions", "wall_ns"):
                ours, theirs = [median(t[metric] for t in result[phase][c]) for c in COMPILERS]
                scores.append(f"{ours/theirs:.3f}")
        print(f"{result['name']:30}", *scores, flush=True)

    for bench in cases(args):
        direct = compare(bench, args, commands, env)
        if bench.name in LEGACY:
            direct["original_sha256"] = sha((args.suite / (bench.name + ".c")).read_bytes())
        record(direct, "results")
        if args.controls and direct.get("same") and "failure" not in direct:
            for mode, case in controls(bench, args):
                result = compare(case, args, commands, env)
                result["mode"] = mode
                check_control(direct, result)
                record(result, "controls")
    if any(sha(Path(cmd[0]).read_bytes()) != data["binaries"][k] for k, cmd in commands.items()):
        raise SystemExit("Compiler changed during measurement, discard this run")
    return int(any("failure" in r for r in data["results"] + data["controls"]))


if __name__ == "__main__":
    raise SystemExit(main())
