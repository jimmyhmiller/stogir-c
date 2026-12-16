#!/usr/bin/env python3
"""Compare stogir-c -O2 and -O3 with Clang -O2 or -O3 on the same host.

Rotate compilers and executables independently. Discard one warmup, time
object production separately from linking, and compare every program's
output to Clang's. Small cases share a separately compiled Clang driver.
Unlike bench_small.py, this also works with Mach-O and does not fix the
address of each function. Use it for aggregate comparisons, then check
placement sensitivity separately when investigating small differences.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import random
import re
import resource
import shutil
from statistics import geometric_mean, median
import subprocess
import tempfile
import time

from bench import BENCHMARKS, STOGIR_CC
from bench_programs import Benchmark, programs
from bench_small import CASES, DRIVERS, ROOT
from compare import timed

MODES = ("clang", "o2", "o3")
# Keep targeted workloads separate from the historical all suite.
FOCUSED = {
    "reductions": ("word", "half", "double", "local", "update", "overlap", "skinny"),
    "sums": ("sum", "dot", "half", "overlap"),
    "products": ("signed_half", "unsigned_half", "bytes", "contrast",
                 "wide", "signed_wide", "extend", "total"),
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def rotate(repeat, rng):
    """A warmup in reference order, then a balanced rotation."""
    yield False, MODES
    for i in range(repeat):
        k = i % len(MODES)
        if k == 0:
            order = rng.sample(MODES, len(MODES))
        yield True, order[k:] + order[:k]


def execute(command, counters):
    if not counters:
        return timed(command)
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    start = time.perf_counter_ns()
    proc = subprocess.run(["/usr/bin/time", "-l", *command], capture_output=True, check=True)
    wall_ms = (time.perf_counter_ns() - start) / 1e6
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    record = {"wall_ms": wall_ms, "cpu_ms": 1000 * (
        after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime)}
    for label in ("cycles elapsed", "instructions retired"):
        m = re.search(rf"^\s*(\d+)\s+{label}\s*$", proc.stderr.decode(), re.MULTILINE)
        if not m or int(m[1]) <= 0:
            raise ValueError(f"Missing {label} for {command[0]} in {proc.stderr!r}")
        record[label.split()[0]] = int(m[1])
    return proc.stdout, record


def cases(args, work):
    suite = args.suite
    if suite == "programs":
        yield from programs(args.clang, args.sources.resolve(), work, args.case)
        return
    if suite in FOCUSED:
        for name in FOCUSED[suite]:
            flags = [] if name in ("word", "dot") else ["-D" + name.upper()]
            yield Benchmark(f"{suite}.{name}", [ROOT / f"{suite}.c"], flags, flags)
        return
    if suite in ("micro", "all"):
        for name, code in BENCHMARKS.items():
            src = work / f"{name}.c"
            src.write_text(code)
            yield Benchmark(name, [src], ["-std=c11"])
    if suite in ("small", "all"):
        for case, variants in CASES.items():
            source, driver = DRIVERS.get(case, (case, []))
            src = ROOT / f"{source}.c"
            for variant, flags in variants.items():
                yield Benchmark(f"{case}.{variant}", [src], flags, driver)


def measure(args, commands, work, case):
    name = case.name
    rng = random.Random(name)
    paths = {m: work / f"{name}-{m}" for m in MODES}
    objects = {m: [work / f"{name}-{m}-{i}.o" for i in range(len(case.sources))] for m in MODES}
    result = {
        "sources": {f.name: digest(f.read_bytes()) for f in case.sources},
        "inputs": {f.name: digest(f.read_bytes()) for f in case.inputs},
        "flags": case.flags, "driver_flags": case.driver, "args": list(map(str, case.args)),
        "compile": {m: [] for m in MODES}, "run": {m: [] for m in MODES},
        "object_sha256": {}, "executable_sha256": {}, "object_bytes": {},
    }
    for keep, order in rotate(args.builds, rng):
        for m in order:
            total = {"cpu_ms": 0, "wall_ms": 0}
            flags = case.flags
            if name == "coremark":
                flags = [*flags, f'-DFLAGS_STR="{commands[m][1]}"']
            for src, obj in zip(case.sources, objects[m]):
                _, sample = timed([*commands[m], *flags, "-c", src, "-o", obj])
                for key in total:
                    total[key] += sample[key]
            hashes = [digest(obj.read_bytes()) for obj in objects[m]]
            if result["object_sha256"].setdefault(m, hashes) != hashes:
                raise ValueError(f"{name} changed object bytes between {m} builds")
            if keep:
                result["compile"][m].append(total)
    common = []
    if case.driver is not None:
        path = work / f"{name}-driver.o"
        subprocess.run([args.clang, "-O2", "-DDRIVER", *case.driver, "-c", case.sources[0], "-o", path],
                       check=True)
        common.append(path)
        result["driver_sha256"] = digest(path.read_bytes())
    for m in MODES:
        subprocess.run([args.clang, *common, *objects[m], "-lm", "-o", paths[m]], check=True)
        result["executable_sha256"][m] = digest(paths[m].read_bytes())
        result["object_bytes"][m] = sum(obj.stat().st_size for obj in objects[m])
    expected = None
    for keep, order in rotate(args.repeat, rng):
        for m in order:
            raw, sample = execute([paths[m], *case.args], args.counters)
            output = case.checked_output(raw)
            if expected is None:
                case.check_reference(output)
                expected = output
            if not output or output != expected:
                raise ValueError(f"{name} {m} printed {output[:128]!r}, expected {expected[:128]!r}")
            if keep:
                result["run"][m].append(sample)
    result["output_sha256"] = digest(expected)
    return result


def ratios(record, clock, run_clock):
    def times(phase, key):
        return [median(s[key] for s in record[phase][m]) for m in MODES]
    clang, o2, o3 = times("compile", clock)
    ref, old, new = times("run", run_clock)
    return clang / o3, o3 / o2, new / ref, new / old


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--clang-opt", type=int, choices=(2, 3), default=3,
                   help="optimization level for the Clang reference (default 3)")
    p.add_argument("--suite", choices=("micro", "small", "all", "programs", *FOCUSED), default="micro")
    p.add_argument("--sources", type=Path, help="source directory for --suite programs")
    p.add_argument("--case", action="append", help="only this case (can be repeated)")
    p.add_argument("--builds", type=int, default=6)
    p.add_argument("--repeat", type=int, default=9)
    p.add_argument("--json", type=Path)
    p.add_argument("--wall", action="store_true", help="report wall time instead of child CPU time")
    p.add_argument("--counters", action="store_true",
                   help="report runtime in cycles via macOS time -l (adds wrapper time to CPU and wall)")
    args = p.parse_args()
    if args.suite == "programs" and not args.sources:
        p.error("--suite programs requires --sources (see benchmarks/programs/README.md)")
    if min(args.repeat, args.builds) < 1:
        p.error("repeat and builds must be positive")
    if args.counters and platform.system() != "Darwin":
        p.error("time -l counters require macOS")
    for cc in (args.cc, args.clang):
        if not shutil.which(cc):
            p.error(f"cannot find {cc}")
    clock = "wall_ms" if args.wall else "cpu_ms"
    run_clock = "cycles" if args.counters else clock
    reference = f"-O{args.clang_opt}"
    commands = {"o2": [args.cc, "-O2"], "o3": [args.cc, "-O3"], "clang": [args.clang, reference]}
    versions = {cc: subprocess.check_output([cc, "--version"], text=True).splitlines()[0]
                for cc in (args.cc, args.clang)}
    data = {"commands": commands, "versions": versions, "platform": platform.platform(),
            "suite": args.suite, "builds": args.builds, "repeat": args.repeat,
            "stogir_sha256": digest(Path(shutil.which(args.cc)).read_bytes()),
            "compile_clock": clock, "run_clock": run_clock, "programs": {}}
    print(*versions.values(), sep="\n")
    print(f"Stogir -O3 vs Clang {reference}. Stogir -O2 is the baseline for the O3/O2 columns.")
    builds = "build" if args.builds == 1 else "builds"
    runs = "run" if args.repeat == 1 else "runs"
    print(f"{args.builds} {builds} ({clock}), {args.repeat} {runs} ({run_clock}), ratios of medians")
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
    label = f"run O3/Clang{args.clang_opt}"
    print(f"{'case':24} {'compile speedup':>15} {'build O3/O2':>12} {label:>13} {'run O3/O2':>11}")
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        selected = list(cases(args, work))
        missing = set(args.case or ()) - {c.name for c in selected}
        if missing:
            p.error(f"unknown case for {args.suite} suite: {sorted(missing)}")
        for case in selected:
            name = case.name
            if args.case and name not in args.case:
                continue
            result = data["programs"][name] = measure(args, commands, work, case)
            row = ratios(result, clock, run_clock)
            rows.append(row)
            print(f"{name:24} {row[0]:14.2f}x {row[1]:11.3f}x {row[2]:12.3f}x {row[3]:10.3f}x", flush=True)
            if args.json:
                args.json.write_text(json.dumps(data, indent=2) + "\n")
    avg = [geometric_mean(col) for col in zip(*rows)]
    print(f"{'Geometric mean':24} {avg[0]:14.2f}x {avg[1]:11.3f}x {avg[2]:12.3f}x {avg[3]:10.3f}x")
    print(f"{sum(r[2] < 1 for r in rows)}/{len(rows)} faster than Clang {reference} at runtime, "
          f"{sum(r[0] >= 2 and r[2] < 1 for r in rows)} also compile at least twice as fast")


if __name__ == "__main__":
    main()
