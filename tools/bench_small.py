#!/usr/bin/env python3
"""Compare tiny C functions on x86-64 Linux using a fixed driver per case."""
import argparse
from contextlib import ExitStack
import json
import os
from pathlib import Path
import random
import shutil
from statistics import median
import tempfile

from bench import STOGIR_CC
from compare_sqlite import run as timed
from hybrid import digest, pad, run, symbols
from user_counters import parse_counters, perf_command


ROOT = Path(__file__).resolve().parents[1] / "benchmarks" / "small"
CASES = {
    "return": {"assigned": [], "initialized": ["-DINIT"], "direct": ["-DDIRECT"]},
    "lookup": {"joined": [], "split": ["-DSPLIT"]},
    "dispatch": {"for": [], "while": ["-DWHILE"], "goto": ["-DTHREADED"]},
}


def build(work, case, compilers, offsets):
    src = ROOT / f"{case}.c"
    driver = work / f"{case}-driver.o"
    clang = compilers["clang"]
    run([clang, "-O2", "-DDRIVER", "-c", src, "-o", driver])
    paths, placements, sizes = {}, {}, {}
    for variant, flags in CASES[case].items():
        for name, cc in compilers.items():
            key = f"{variant}-{name}"
            obj = work / f"{case}-{key}.o"
            run([cc, "-O2", *flags, "-c", src, "-o", obj])
            sizes[key] = symbols(obj, names={"run"})["run"][2]
            for offset in offsets:
                label = f"{key}-{offset}"
                exe = work / f"{case}-{label}"
                run([clang, "-no-pie", driver, pad(work, offset), obj, "-o", exe])
                names = {"run", "main", "step"} if case == "return" else {"run", "main"}
                actual = {k: v[1] for k, v in symbols(exe, names=names).items()}
                if actual["run"] % 64 != offset or actual != placements.setdefault(offset, actual):
                    raise ValueError(f"Different code placement for {exe}: {actual}")
                paths[label] = exe
    return paths, {"addresses": placements, "run_bytes": sizes,
                   "executables": {k: digest(v) for k, v in paths.items()},
                   "source_sha256": digest(src), "driver_sha256": digest(driver)}


def measure(paths, repeat, perf, rng):
    samples = {key: [] for key in paths}
    expected = None
    for r in range(-1, repeat):
        order = list(paths)
        if r >= 0:
            rng.shuffle(order)
        for label in order:
            cmd = [paths[label]]
            time, result, report = timed(perf_command(cmd, task_clock=True) if perf else cmd)
            if expected is None:
                expected = result
            if not result.strip() or result != expected:
                raise ValueError(f"{label} produced {result!r}, expected {expected!r}")
            if r >= 0:
                row = parse_counters(report, task_clock=True) if perf else {"cpu_ms": 1000 * time["cpu_s"]}
                samples[label].append(row)
    return {"output": expected, "samples": samples}


def report(data, case, compilers, offsets, perf):
    def med(label, offset, key="cpu_ms"):
        return median(row[key] for row in data["samples"][f"{label}-{offset}"])

    print(f"{case:10} {'function':12} {'build':8} {'bytes':>5} {'CPU ms':>8}  CPU / Clang by offset"
          + ("     M cycles   M instructions" if perf else ""))
    for variant in CASES[case]:
        for name in compilers:
            label = f"{variant}-{name}"
            ratios = [med(label, i) / med(f"{variant}-clang", i) for i in offsets]
            ms = median(med(label, i) for i in offsets)
            print(f"{'':10} {variant:12} {name:8} {data['run_bytes'][label]:5} {ms:8.2f}",
                  *(f"{r:6.3f}" for r in ratios),
                  *(f"{median(med(label, i, k) for i in offsets) / 1e6:12.2f}"
                    for k in ("cycles", "instructions") if perf), flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=STOGIR_CC)
    p.add_argument("--clang", default="clang")
    p.add_argument("--before", help="also test an earlier Stogir executable")
    p.add_argument("--case", choices=CASES, action="append")
    p.add_argument("--repeat", type=int, default=11)
    p.add_argument("--cpu", type=int)
    p.add_argument("--perf", action="store_true", help="record user-mode hardware counters")
    p.add_argument("--keep", type=Path, help="create this directory for objects and executables")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if args.repeat < 1:
        p.error("repeat must be positive")
    if args.cpu is not None:
        if args.cpu not in os.sched_getaffinity(0):
            p.error(f"CPU {args.cpu} unavailable")
        os.sched_setaffinity(0, {args.cpu})
    compilers = {"clang": args.clang, "stogir": args.cc}
    if args.before:
        compilers["before"] = args.before
    for name, cmd in compilers.items():
        exe = shutil.which(cmd)
        if not exe:
            p.error(f"cannot find {cmd}")
        compilers[name] = exe
    offsets = [0, 16, 32, 48]
    result = {"compilers": compilers, "offsets": offsets, "cpu": args.cpu,
              "compiler_sha256": {k: digest(Path(v)) for k, v in compilers.items()},
              "repeat": args.repeat, "perf": args.perf, "cases": {}}
    rng = random.Random(6129)
    try:
        with ExitStack() as stack:
            if args.keep:
                args.keep.mkdir(parents=True)
                work = args.keep
            else:
                work = Path(stack.enter_context(tempfile.TemporaryDirectory()))
            for case in dict.fromkeys(args.case or CASES):
                paths, data = build(work, case, compilers, offsets)
                data.update(measure(paths, args.repeat, args.perf, rng))
                report(data, case, compilers, offsets, args.perf)
                result["cases"][case] = data
            if args.json:
                args.json.write_text(json.dumps(result, indent=2) + "\n")
    except (ValueError, OSError) as error:
        p.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
