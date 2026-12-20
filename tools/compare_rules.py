#!/usr/bin/env python3
"""Train Stogir and Clang on the same SQLite engine, then verify and time four builds."""
import argparse
from collections import Counter
import hashlib
from itertools import permutations
import json
import math
import os
from pathlib import Path
import platform
import random
import re
import shutil
from statistics import median
import sys
import time

from bench import STOGIR_CC
from compare_sqlite import run
from user_counters import parse_counters, perf_command

VARIANTS = ("stogir_on", "stogir_off", "clang", "clang_pgo")
TRAIN = ("main", 12)
TESTS = {"main": 100, "orm": 64, "cte": 70, "fp": 12, "rtree": 6}
FLAGS = ["-O2", "-DSQLITE_THREADSAFE=0", "-DSQLITE_OMIT_LOAD_EXTENSION", "-DSQLITE_ENABLE_RTREE"]
MAC = sys.platform == "darwin"


def clock_offset():
    # speedtest1 uses the wall clock. The runner's monotonic clock pauses
    # during system sleep on macOS and Linux. A jump invalidates the pair.
    return time.time() - time.monotonic()


def check_clock(initial):
    shift = clock_offset() - initial
    if abs(shift) > 0.1:
        raise SystemExit(f"Clock changed by {shift:+.3f}s during comparison "
                         "(system sleep or clock adjustment). Repeat the full run in a fresh directory.")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def tool(name):
    path = shutil.which(name)
    if not path:
        raise SystemExit(f"Cannot find {name}")
    return Path(path).absolute()


def one(pattern, text):
    found = re.findall(pattern, text, re.M)
    if len(found) != 1:
        raise SystemExit(f"Expected one match for {pattern!r}\n{text[-1000:]}")
    return found[0]


def execute(cmd, *, measure=False, **env):
    # Keep the complete child output including native counter accounting.
    wrapped = ["/usr/bin/time", "-l"] if MAC else ["/usr/bin/time", "-f", "maxrss_kib %M"]
    if measure and not MAC:
        cmd = perf_command(cmd)
    metrics, output, errors = run([*wrapped, *cmd], env={**os.environ, **env})
    if MAC:
        def count(key):
            return int(one(r"^\s*(\d+)\s+" + key + "$", errors))
        metrics["rss_bytes"] = count("maximum resident set size")
        if measure:
            metrics.update(cycles=count("cycles elapsed"), instructions=count("instructions retired"))
    else:
        metrics["rss_bytes"] = 1024 * int(one(r"^maxrss_kib (\d+)$", errors))
        if measure:
            metrics.update(parse_counters(errors))
    return dict(command=list(map(str, [*wrapped, *cmd])), env=env, metrics=metrics,
                output=output, accounting=errors)


def speedtest(exe, workload, expected=None, *, measure=False, **env):
    name, size = workload
    row = execute([exe, "--memdb", "--verify", "--testset", name, "--size", str(size)],
                  measure=measure, **env)
    check = one(r"^Verification Hash:\s+(\d+ [0-9a-fA-F]+)\s*$", row["output"])
    if expected is not None and check != expected:
        raise SystemExit(f"{exe} {workload}: verification {check}, expected {expected}")
    row["verification"] = check
    row["metrics"]["suite_s"] = float(one(r"\bTOTAL\.+\s+([0-9.]+)s$", row["output"]))
    if measure and any(row["metrics"][k] <= 0 for k in ("cycles", "instructions", "suite_s")):
        raise SystemExit(f"Missing counters or suite time for {exe} {workload}")
    return row


def text_size(exe):
    args = ["size", "-m" if MAC else "-A", exe]
    pattern = r"Section __text: (\d+)" if MAC else r"^\.text\s+(\d+)\s"
    return int(one(pattern, run(args)[1]))


def build(args, meta, files):
    out, cc, clang = args.out, args.cc, args.clang
    flags = [*FLAGS, "-I", args.sqlite.parent]
    driver = out / "speedtest1.o"
    files["driver"] = driver
    meta["driver"] = execute([clang, *flags, "-c", args.speedtest, "-o", driver])
    builds = meta["builds"] = {}
    profiles = {}
    training_hash = None
    for name, compiler in (("stogir_on", cc), ("clang_pgo", clang)):
        stogir = name == "stogir_on"
        profile = out / ("main.stogirprof" if stogir else "main.profdata")
        raw = out / "main.profraw"
        obj, exe = out / (name + ".train.o"), out / (name + ".train")
        option = f"-fprofile-generate={profile}" if stogir else "-fprofile-generate"
        steps = builds[name] = {}
        steps["instrument"] = execute([compiler, *flags, option, "-c", args.sqlite, "-o", obj])
        steps["link_training"] = execute([compiler, option, driver, obj, "-lm", "-o", exe])
        extra = {} if stogir else {"LLVM_PROFILE_FILE": str(raw)}
        steps["train"] = speedtest(exe, TRAIN, training_hash, **extra)
        training_hash = steps["train"]["verification"]
        if not stogir:
            steps["merge"] = execute([args.profdata, "merge", "-o", profile, raw])
        files[name + "_profile"] = profiles[name] = profile
        steps["profile_bytes"] = profile.stat().st_size
    # Compile without diagnostics for timing. Recompile once with tracing
    # and require identical machine code before using the decision log.
    for name in VARIANTS:
        print(f"Building {name}", flush=True)
        steps = builds.setdefault(name, {})
        compiler = cc if name.startswith("stogir") else clang
        opts = [f"-fprofile-use={profiles[name]}"] if name in profiles else []
        if name == "clang_pgo":
            opts += ["-Werror=profile-instr-out-of-date", "-Werror=profile-instr-unprofiled"]
        obj, exe = out / (name + ".o"), out / name
        cmd = [compiler, *flags, *opts, "-c", args.sqlite]
        steps["compile"] = execute([*cmd, "-o", obj])
        steps["link"] = execute([clang, driver, obj, "-lm", "-o", exe])
        if re.search(r"__stogir_(?:unit|record|ref)_v1|__llvm_(?:profile|prf_)", run(["nm", exe])[1]):
            raise SystemExit(f"Instrumentation remains in {exe}")
        files[name + "_object"], files[name] = obj, exe
        steps["sizes"] = dict(text_bytes=text_size(exe), object_bytes=obj.stat().st_size,
                              file_bytes=exe.stat().st_size)
    trace = out / "explained.o"
    cmd = builds["stogir_on"]["compile"]["command"]
    first = cmd.index(str(cc))
    _, _, log = run([*cmd[first:-2], "-fexplain-rules", "-o", trace])
    if digest(trace) != digest(files["stogir_on_object"]):
        raise SystemExit("Explaining decisions changed the object")
    trace.unlink()
    (out / "decisions.log").write_text(log)
    meta["decisions"] = dict(Counter(re.findall(r"^\S+:\d+: rule (\S+) in ", log, re.M)))
    meta["outcomes"] = {k: log.count(k) for k in (", inlined", "indirect fallback",
                                                    "expanded with original fallback", "edge counts ")}
    meta["policy"] = run([cc, "-fprint-rules"])[1]
    (out / "standard-pgo.rules").write_text(meta["policy"])


def orders(rounds, rng):
    # Every four rounds place each variant in each position once. In 24
    # rounds all permutations occur, including each immediate predecessor.
    rows = []
    while len(rows) < rounds:
        heads = list(permutations(VARIANTS[1:]))
        rng.shuffle(heads)
        for tail in heads:
            seq = VARIANTS[:1] + tail
            block = [seq[i:] + seq[:i] for i in range(4)]
            rng.shuffle(block)
            rows.extend(block)
            if len(rows) == rounds:
                return rows


def summarize(samples):
    # Only compare Stogir with rules enabled against each requested reference.
    summary = {}
    for workload, rounds in samples.items():
        fields = rounds[0][VARIANTS[0]]["metrics"]
        by_variant = {name: {k: median(r[name]["metrics"][k] for r in rounds) for k in fields}
                      for name in VARIANTS}
        contrasts = {}
        for name in VARIANTS[1:]:
            result = {}
            for k in fields:
                pairs = [(r[VARIANTS[0]]["metrics"][k], r[name]["metrics"][k]) for r in rounds]
                result[k] = {"ratio": median(a / b for a, b in pairs) if all(b for a, b in pairs) else None,
                             "wins": sum(a < b for a, b in pairs)}
            contrasts[name] = result
        summary[workload] = {"medians": by_variant, "on_vs": contrasts}
    overall = {}
    for name in VARIANTS[1:]:
        overall[name] = {}
        for k in fields:
            ratios = [row["on_vs"][name][k]["ratio"] for row in summary.values()]
            if all(x is not None and x > 0 for x in ratios):
                overall[name][k] = math.exp(sum(map(math.log, ratios)) / len(ratios))
    return {"workloads": summary, "geomean_on_vs": overall}


def compare(args):
    initial = clock_offset()
    files = dict(sqlite=args.sqlite, header=args.sqlite.with_suffix(".h"), speedtest=args.speedtest,
                 clang_compiler=args.clang, compiler=args.cc, profdata=args.profdata)
    before = {k: digest(v) for k, v in files.items()}
    meta = dict(platform=platform.platform(), machine=platform.machine(), rounds=args.rounds,
                seed=args.seed, training=TRAIN, workloads=TESTS, command=sys.argv,
                tools={k: run([files[k], "--version"])[1].strip()
                       for k in ("compiler", "clang_compiler", "profdata")})
    if MAC:
        meta["cpu"] = run(["sysctl", "-n", "machdep.cpu.brand_string"])[1].strip()
    build(args, meta, files)
    check_clock(initial)
    meta["sha256"] = {**{k: digest(v) for k, v in files.items()}, **before}
    rng = random.Random(args.seed)
    schedule = {w: orders(args.rounds, rng) for w in TESTS}
    warmups, samples = {}, {w: [] for w in TESTS}
    for w, size in TESTS.items():
        check = None
        warmups[w] = {}
        for name in VARIANTS:
            row = speedtest(files[name], (w, size), check)
            check_clock(initial)
            check = row["verification"]
            warmups[w][name] = row
        print(f"{w} {size}: verified {check}", flush=True)
    for i in range(args.rounds):
        for w in rng.sample(list(TESTS), len(TESTS)):
            group = {}
            for pos, name in enumerate(schedule[w][i], 1):
                row = speedtest(files[name], (w, TESTS[w]), warmups[w][name]["verification"], measure=True)
                check_clock(initial)
                group[name] = dict(row, position=pos)
            samples[w].append(group)
        print(f"Round {i + 1}/{args.rounds} verified", flush=True)
    for key, path in files.items():
        if meta["sha256"][key] != digest(path):
            raise SystemExit(f"{key} changed during comparison: {path}")
    summary = summarize(samples)
    result = dict(meta=meta, warmups=warmups, samples=samples, summary=summary)
    (args.out / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    for name, ratios in summary["geomean_on_vs"].items():
        print(f"Stogir on vs {name}: " + ", ".join(f"{k} {100*(ratios[k]-1):+.2f}%"
                                                   for k in ("cycles", "wall_s", "instructions")))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sqlite", type=Path, required=True, help="sqlite3.c beside sqlite3.h")
    parser.add_argument("--speedtest", type=Path, required=True, help="matching test/speedtest1.c")
    parser.add_argument("--out", type=Path, required=True, help="new result directory")
    parser.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    parser.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    parser.add_argument("--profdata", help="llvm-profdata matching Clang")
    parser.add_argument("--rounds", type=int, default=24)
    parser.add_argument("--seed", type=int, default=271521)
    args = parser.parse_args()
    if args.rounds < 4 or args.rounds % 4:
        parser.error("--rounds must be a positive multiple of four")
    if not MAC and sys.platform != "linux":
        parser.error("requires macOS time -l or Linux perf and GNU time")
    for key in list(os.environ):
        if key.startswith("DECLARATIVE_") or key in ("STOGIR_PROFILE_FILE", "LLVM_PROFILE_FILE"):
            del os.environ[key]
    os.environ["LC_ALL"] = "C"
    args.cc, args.clang = tool(args.cc), tool(args.clang)
    if not args.profdata:
        args.profdata = run(["xcrun", "--find", "llvm-profdata"])[1].strip() if MAC else "llvm-profdata"
    args.profdata = tool(args.profdata)
    args.out, args.sqlite, args.speedtest = (p.resolve() for p in (args.out, args.sqlite, args.speedtest))
    try:
        args.out.mkdir(parents=True)
        compare(args)
    except OSError as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
