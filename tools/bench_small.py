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
import subprocess
import tempfile

from bench import STOGIR_CC
from compare import timed as compile_time
from compare_sqlite import run as timed
from hybrid import digest, pad, run, symbols
from user_counters import parse_counters, perf_command


ROOT = Path(__file__).resolve().parents[1] / "benchmarks" / "small"
DISPATCH = {"for": [], "while": ["-DWHILE"], "goto": ["-DTHREADED"]}
INDEX = {"word": [], "wide": ["-DWIDE"]}
ADD = {"plain": [], "restrict": ["-DINDEPENDENT"]}
PARSE = {"checked": [], "local": ["-DLOCAL"], "trusted": ["-DTRUSTED"]}
CASES = {
    "return": {"assigned": [], "initialized": ["-DINIT"], "direct": ["-DDIRECT"]},
    "lookup": {"joined": [], "split": ["-DSPLIT"]},
    "shift": {"loop": [], "last": ["-DLAST"]},
    "compare": {"logical": [], "bitwise": ["-DBITWISE"], "single": ["-DSINGLE"]},
    "decode": {"locals": [], "direct": ["-DDIRECT"]},
    "sum": {"index": [], "countdown": ["-DCOUNTDOWN"], "end": ["-DLIMIT"]},
    "columns": {"four": [], "skip": ["-DSKIP"], "one": ["-DONE"]},
    "heap": {"selected": [], "direct": ["-DDIRECT"]},
    "add": ADD,
    "add-short": ADD,
    "add-eight": ADD,
    "recurrence": {"serial": [], "pair": ["-DPAIR"]},
    "index": INDEX,
    "index-short": INDEX,
    "index-exact": INDEX,
    "index-tiny": INDEX,
    "parse": PARSE,
    "parse-short": PARSE,
    "parse-medium": PARSE,
    "parse-long": PARSE,
    "dispatch": DISPATCH,
    "mixed": DISPATCH,
}
DRIVERS = {
    "mixed": ("dispatch", ["-DMIXED"]),
    "add-short": ("add", ["-DSHORT"]),
    "add-eight": ("add", ["-DEIGHT"]),
    "index-short": ("index", ["-DSHORT"]),
    "index-exact": ("index", ["-DEXACT"]),
    "index-tiny": ("index", ["-DTINY"]),
    "parse-short": ("parse", ["-DSHORT"]),
    "parse-medium": ("parse", ["-DMEDIUM"]),
    "parse-long": ("parse", ["-DLONG"]),
}


def compile_objects(commands, builds):
    """Keep the first object as the reference for each shuffled rebuild."""
    hashes = {}
    samples = {key: [] for key in commands}
    rng = random.Random(8419)
    for i in range(builds + 1):
        for key in rng.sample(list(commands), len(commands)):
            cmd = commands[key]
            _, elapsed = compile_time(cmd)
            obj = cmd[-1]
            value = digest(obj)
            if value != hashes.setdefault(key, value):
                raise ValueError(f"Repeated builds of {obj} produced different objects")
            if i:
                samples[key].append(elapsed)
    return {"objects": hashes, "compile": samples}


def code_bytes(obj):
    # Clang can put the table in .rodata. Stogir can encode it inline
    # or use a relocatable table of pointers in .data.rel.ro.
    lines = run(["size", "-A", obj]).decode().splitlines()
    return sum(int(fields[1]) for fields in map(str.split, lines)
               if len(fields) == 3 and fields[0].startswith((".text", ".rodata", ".data.rel.ro")))


def byte_aligned(obj):
    """Allow arbitrary byte placement of this x86 function without reassembling it."""
    def text_bytes(path):
        return run(["objcopy", "-O", "binary", "--only-section=.text", path, "/dev/stdout"])

    copy = obj.with_suffix(".align1.o")
    run(["objcopy", "--set-section-alignment", ".text=1", obj, copy])
    original = text_bytes(obj)
    if not original or text_bytes(copy) != original:
        raise ValueError(f"Changing section alignment changed the code in {obj}")
    return copy


def build(work, case, compilers, offsets, builds=1, variant=None):
    source, driver_flags = DRIVERS.get(case, (case, []))
    src = ROOT / f"{source}.c"
    driver = work / f"{case}-driver.o"
    clang = compilers["clang"]
    run([clang, "-O2", "-DDRIVER", *driver_flags, "-c", src, "-o", driver])
    variants = {variant: CASES[case][variant]} if variant else CASES[case]
    commands = {f"{mode}-{name}": [cc, "-O2", *flags, "-c", src, "-o",
                                  work / f"{case}-{mode}-{name}.o"]
                for mode, flags in variants.items() for name, cc in compilers.items()}
    data = compile_objects(commands, builds)
    names = {"run", "main", "step"} if case == "return" else {"run", "main"}
    paths, placements, sizes, total = {}, {}, {}, {}
    for key, cmd in commands.items():
        obj = cmd[-1]
        sizes[key] = symbols(obj, names={"run"})["run"][2]
        total[key] = code_bytes(obj)
        if any(offset % 16 for offset in offsets):
            obj = byte_aligned(obj)
        for offset in offsets:
            label = f"{key}-{offset}"
            exe = work / f"{case}-{label}"
            run([clang, "-no-pie", driver, pad(work, offset), obj, "-o", exe])
            actual = {k: v[1] for k, v in symbols(exe, names=names).items()}
            if actual["run"] % 64 != offset or actual != placements.setdefault(offset, actual):
                raise ValueError(f"Different code placement for {exe}: {actual}")
            paths[label] = exe
    data.update(variants=list(variants), addresses=placements, run_bytes=sizes, code_table_bytes=total,
                executables={k: digest(v) for k, v in paths.items()},
                source_sha256=digest(src), driver_sha256=digest(driver))
    return paths, data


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

    sweep = len(offsets) > 4
    heading = "   ratio min/med/max  " if sweep else "   CPU / Clang by offset     "
    print(f"{case:10} {'variant':12} {'build':8} {'build ms':>9} {'bytes':>6} {'run ms':>8}"
          + heading + ("   M cycles   M instr." if perf else ""))
    for variant in data["variants"]:
        for name in compilers:
            label = f"{variant}-{name}"
            ratios = [med(label, i) / med(f"{variant}-clang", i) for i in offsets]
            if sweep:
                ratios = [min(ratios), median(ratios), max(ratios)]
            ms = median(med(label, i) for i in offsets)
            build_ms = median(row["cpu_ms"] for row in data["compile"][label])
            print(f"{'':10} {variant:12} {name:8} {build_ms:9.2f}"
                  f" {data['code_table_bytes'][label]:6} {ms:8.2f}",
                  *(f"{r:6.3f}" for r in ratios),
                  *(f"{median(med(label, i, k) for i in offsets) / 1e6:12.2f}"
                    for k in ("cycles", "instructions") if perf), flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=STOGIR_CC)
    p.add_argument("--clang", default="clang")
    p.add_argument("--before", help="also test an earlier Stogir executable")
    p.add_argument("--case", choices=CASES, action="append")
    p.add_argument("--variant", help="select one source variant of a single --case")
    p.add_argument("--all-offsets", action="store_true",
                   help="try all 64 byte placements and report min, median and max ratios")
    p.add_argument("--repeat", type=int, default=11)
    p.add_argument("--builds", type=int, default=7, help="timed compiles per variant and tool")
    p.add_argument("--cpu", type=int)
    p.add_argument("--perf", action="store_true", help="record user-mode hardware counters")
    p.add_argument("--keep", type=Path, help="create this directory for objects and executables")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if min(args.repeat, args.builds) < 1:
        p.error("repeat and builds must be positive")
    if args.variant is not None:
        if not args.case or len(args.case) != 1:
            p.error("--variant requires one --case")
        if args.variant not in CASES[args.case[0]]:
            p.error("choose a variant from " + ", ".join(CASES[args.case[0]]))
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
    offsets = list(range(64)) if args.all_offsets else [0, 16, 32, 48]
    result = {"compilers": compilers, "offsets": offsets, "cpu": args.cpu,
              "compiler_sha256": {k: digest(Path(v)) for k, v in compilers.items()},
              "repeat": args.repeat, "builds": args.builds, "perf": args.perf, "cases": {}}
    rng = random.Random(6129)
    try:
        with ExitStack() as stack:
            if args.keep:
                args.keep.mkdir(parents=True)
                work = args.keep
            else:
                work = Path(stack.enter_context(tempfile.TemporaryDirectory()))
            for case in dict.fromkeys(args.case or CASES):
                paths, data = build(work, case, compilers, offsets, args.builds, args.variant)
                data.update(measure(paths, args.repeat, args.perf, rng))
                report(data, case, compilers, offsets, args.perf)
                result["cases"][case] = data
            if args.json:
                args.json.write_text(json.dumps(result, indent=2) + "\n")
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        p.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
