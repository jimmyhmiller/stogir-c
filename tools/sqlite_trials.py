"""Common controls for function-level SQLite experiments on x86-64 Linux."""
import argparse
import json
import os
from pathlib import Path
import platform
import random
from statistics import median
import sys
import tempfile

from bench import STOGIR_CC
from compare_sqlite import MODES, add_interposition_options, verified
from hybrid import digest, run
from user_counters import perf_command, parse_counters


def parser(description, layouts=(1, 2, 4)):
    p = argparse.ArgumentParser(description=description)
    add_interposition_options(p)
    p.add_argument("--sqlite", type=Path, required=True, help="sqlite3.c beside sqlite3.h")
    p.add_argument("--speedtest", type=Path, required=True, help="matching test/speedtest1.c")
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--size", type=int, default=10)
    p.add_argument("--testset")
    p.add_argument("--repeat", type=int, default=9, help="measured rounds per layout")
    p.add_argument("--layouts", type=int, choices=layouts, default=4)
    p.add_argument("--seed", type=int, default=101, help="shuffle within each round")
    p.add_argument("--cpu", type=int, help="pin measurements to this CPU after building")
    p.add_argument("--perf", action="store_true", help="Linux user counters and task-clock")
    p.add_argument("--keep", type=Path, help="keep builds in a new directory")
    p.add_argument("--json", type=Path, help="raw samples, verification and summaries")
    return p


def experiment(p, compare):
    args = p.parse_args()
    if sys.platform != "linux" or platform.machine() != "x86_64":
        p.error("Requires Linux x86-64 and GNU binutils")
    if min(args.size, args.repeat) < 1:
        p.error("Size and repeat must be positive")
    args.offsets = list(range(0, 64, 64 // args.layouts))
    # Never inherit experimental settings from the shell in a control build.
    for key in ("DECLARATIVE_OFF", "DECLARATIVE_OFF_AT", "DECLARATIVE_OFF_FOR",
                "DECLARATIVE_SMALL", "DECLARATIVE_SMALL_IN", "DECLARATIVE_SMALL_OF", "DECLARATIVE_ONCE", "DECLARATIVE_CALLS"):
        os.environ.pop(key, None)
    os.environ["LC_ALL"] = "C"
    try:
        with tempfile.TemporaryDirectory() as tmp:
            work = (args.keep or Path(tmp)).resolve()
            if args.keep:
                work.mkdir(parents=True)
            args.sqlite = args.sqlite.resolve()
            args.speedtest = args.speedtest.resolve()
            common = {
                "sqlite_flags": args.sqlite_flags,
                "compilers": {m: [cc, run([cc, "--version"]).decode().splitlines()[0]]
                              for m, cc in zip(MODES, (args.cc, args.clang))},
                "sources": {str(s): digest(s) for s in
                            (args.sqlite, args.sqlite.with_suffix(".h"), args.speedtest)},
                "affinity": sorted(os.sched_getaffinity(0)), "offsets": args.offsets,
                "seed": args.seed, "repeat": args.repeat, "perf": args.perf,
                "arguments": sys.argv[1:],
            }
            driver = work / "speedtest1.o"
            run([args.clang, "-O2", "-I", args.sqlite.parent, "-c", args.speedtest, "-o", driver])
            results = compare(args, work, driver)
            if args.json:
                args.json.write_text(json.dumps({**common, **results}, indent=2) + "\n")
    except (ValueError, OSError) as error:
        p.exit(1, f"{error}\n")


def workload(args):
    test = ["--memdb", "--size", str(args.size), "--verify"]
    if args.testset:
        test.extend(("--testset", args.testset))
    return test


def measure(args, paths, reference, *, test=None):
    """Verify every execution. Use the original build as our checksum oracle."""
    if args.cpu is not None:
        if args.cpu not in os.sched_getaffinity(0):
            raise ValueError(f"CPU {args.cpu} is outside the available affinity mask")
        os.sched_setaffinity(0, {args.cpu})
    if test is None:
        test = workload(args)
    _, expected, _ = verified([paths[reference], *test], None)
    rng = random.Random(args.seed)
    samples = {key: [] for key in paths}
    print(f"Verified reference {expected}, testing {len(paths)} executables", flush=True)
    for i in range(args.repeat + 1):
        for key in rng.sample(list(paths), len(paths)):
            cmd = [paths[key], *test]
            if args.perf and i:
                _, _, report = verified(perf_command(cmd, task_clock=True), expected)
                samples[key].append(parse_counters(report, task_clock=True))
            else:
                times, _, _ = verified(cmd, expected)
                if i:
                    samples[key].append({"cpu_ms": 1000 * times["cpu_s"]})
        print(f"Verified round {i}/{args.repeat}" if i else "Verified warmup", flush=True)
    return {"verification": expected, "test": test, "samples": samples,
            "measurement_affinity": sorted(os.sched_getaffinity(0)),
            "executables": {key: [path.name, digest(path)] for key, path in paths.items()}}


def differences(first, second):
    """Subtract paired samples in each round before taking a median."""
    return {metric: median(a[metric] - b[metric] for a, b in zip(first, second, strict=True))
            for metric in first[0]}


def summarize(rows):
    return {metric: median(r[metric] for r in rows) for metric in rows[0]}


def display(row):
    text = f"{row['cpu_ms']:8.3f}"
    if "cycles" in row:
        text += f" {row['cycles']/1e6:9.3f} {row['instructions']/1e6:10.3f}"
    return text
