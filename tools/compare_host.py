#!/usr/bin/env python3
"""Compare two builds of stogir-cc compiling the same C translation unit."""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import re
from statistics import median
import tempfile

from compare_sqlite import profile, run
from hybrid import digest
from sqlite_trials import differences, summarize
from user_counters import parse_counters, perf_command


MODES = ("native", "llvm")


def read_steps(text):
    """Preserve individual slots, including zeroes for skipped guards."""
    counts = re.findall(r"^native backend optimized: (\d+) functions,", text, re.M)
    rows = re.findall(r"^  optimized (\S+) (\d+)$", text, re.M)
    if len(counts) != 1 or not rows or rows[0][0] != "graph" or len(rows) < 2:
        raise ValueError("Expected one optimized timing report. Use a recent backend and -O2.")
    for i, (name, _) in enumerate(rows[1:]):
        if not name.startswith(f"{i}."):
            raise ValueError(f"Unexpected step {name}, expected index {i}")
    return {"functions": int(counts[0]), "ns": {name: int(value) for name, value in rows}}


def phases(row):
    costs = Counter()
    for slot, duration in row["ns"].items():
        costs[re.sub(r"^\d+\.", "", slot)] += duration / 1e6
    return costs


def module(name):
    # Inlining can move work between a helper and its caller.
    depth = 3 if name.startswith("native-backend.") else 2
    return ".".join(name.split(".")[:depth])


def compiler_profile(trace, exe, focus):
    # Native ELF local text symbols can lack sizes. Callgrind then records
    # their entry addresses instead of names. Use only exact matches.
    _, listing, _ = run(["nm", "-n", exe])
    names = {}
    for line in listing.splitlines():
        fields = line.split(maxsplit=2)
        if len(fields) == 3 and fields[1] in ("t", "T"):
            names[int(fields[0], 16)] = fields[2]
    result = profile(trace, exe, focus, symbols=names)
    totals = Counter()
    for name, hits in result["exclusive"].items():
        totals[module(name)] += hits
    result["modules"] = totals
    return result


def report(data):
    rows = data["samples"]
    for m in MODES:
        print(f"{m:6} median CPU {median(r['cpu_ms'] for r in rows[m]):.2f} ms", flush=True)
    if "steps" in data:
        a, b = ([phases(r) for r in data["steps"][m]] for m in MODES)
        delta = differences(a, b)
        x, y = summarize(a), summarize(b)
        print("Optimized step wall ms              native      LLVM   paired delta")
        for name in sorted(delta, key=lambda n: -abs(delta[n])):
            print(f"{name:32} {x[name]:9.3f} {y[name]:9.3f} {delta[name]:+10.3f}")
    if "callgrind" in data:
        a, b = (data["callgrind"][m]["modules"] for m in MODES)
        print("Exclusive instructions in the compiler executable, native minus LLVM")
        for k in sorted(a.keys() | b.keys(), key=lambda n: -abs(a[n] - b[n]))[:15]:
            print(f"{k:42} {a[k] - b[k]:+13d}")


def compare(args, work):
    env = dict(os.environ, LC_ALL="C")
    env.pop("DECLARATIVE_TIMES", None)
    compilers = {m: getattr(args, m).resolve() for m in MODES}
    data = {"versions": {m: run([exe, "--version"], env=env)[1].splitlines()[0]
                         for m, exe in compilers.items()},
            "binaries": {m: [str(exe), digest(exe)] for m, exe in compilers.items()},
            "command": args.command, "cwd": os.getcwd(),
            "affinity": sorted(os.sched_getaffinity(0)),
            "settings": {k: v for k, v in env.items() if k.startswith("DECLARATIVE_")},
            "samples": {m: [] for m in MODES}}
    expected = None

    def invoke(m, *, steps=False, counters=False, trace=False):
        nonlocal expected
        obj = work / (m + ".o")
        obj.unlink(missing_ok=True)
        cmd = [compilers[m], *args.command, "-o", obj]
        if counters:
            cmd = perf_command(cmd, task_clock=True)
        if trace:
            cmd = ["valgrind", "--tool=callgrind", "--dump-instr=yes", "--compress-pos=no",
                   "--compress-strings=no", f"--callgrind-out-file={work / (m + '.cg')}", *cmd]
        timing, _, stderr = run(cmd, env={**env, "DECLARATIVE_TIMES": "1"} if steps else env)
        if not obj.stat().st_size:
            raise ValueError(f"{m} emitted an empty object")
        actual = digest(obj)
        if expected is None:
            expected = data["object_sha256"] = actual
        if actual != expected:
            raise ValueError(f"{m} emitted {actual}, expected {expected}. Discarding trial.")
        if steps:
            return read_steps(stderr)
        if counters:
            return parse_counters(stderr, task_clock=True)
        return {"cpu_ms": 1000 * timing["cpu_s"], "wall_ms": 1000 * timing["wall_s"]}

    for i in range(-1, args.repeat):
        for m in MODES[::1 if i % 2 == 0 else -1]:
            sample = invoke(m, counters=args.perf and i >= 0)
            if i >= 0:
                data["samples"][m].append(sample)
    data["paired_delta"] = differences(*(data["samples"][m] for m in MODES))
    print(f"Verified object SHA-256 {expected}", flush=True)
    if args.steps:
        data["steps"] = {m: [] for m in MODES}
        signature = None
        for i in range(args.repeat):
            for m in MODES[::1 if i % 2 == 0 else -1]:
                row = invoke(m, steps=True)
                current = row["functions"], tuple(row["ns"])
                if signature and signature != current:
                    raise ValueError("Different function counts or backend pipelines")
                signature = current
                data["steps"][m].append(row)
    if args.callgrind or args.focus:
        data["callgrind"] = {}
        for m in MODES:
            invoke(m, trace=True)
            data["callgrind"][m] = compiler_profile(work / (m + ".cg"), compilers[m], args.focus)
    return data


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for mode in MODES:
        p.add_argument("--" + mode, required=True, type=Path, help=f"{mode}-built stogir-cc")
    p.add_argument("--repeat", type=int, default=7)
    p.add_argument("--perf", action="store_true", help="measure Linux user counters and task-clock")
    p.add_argument("--steps", action="store_true", help="time optimized steps in separate executions")
    p.add_argument("--callgrind", action="store_true", help="profile compiler machine code on x86-64")
    p.add_argument("--focus", action="append", default=[], help="keep weighted assembly for this function")
    p.add_argument("--keep", type=Path, help="new directory for objects and profiles")
    p.add_argument("--json", type=Path)
    p.add_argument("command", nargs=argparse.REMAINDER, help="after -- give one compile, e.g. -O2 -c x.c")
    args = p.parse_args()
    if args.command[:1] == ["--"]:
        args.command.pop(0)
    if args.repeat < 1 or "-c" not in args.command or any(c.startswith("-o") for c in args.command):
        p.error("Use a positive repeat count and one -c command without -o")
    try:
        with tempfile.TemporaryDirectory() as tmp:
            work = (args.keep or Path(tmp)).resolve()
            if args.keep:
                work.mkdir(parents=True)
            data = compare(args, work)
            if args.json:
                args.json.write_text(json.dumps(data, indent=2) + "\n")
            report(data)
    except (ValueError, OSError) as error:
        p.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
