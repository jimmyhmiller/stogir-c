#!/usr/bin/env python3
"""Isolate vectorization and unrolling on small C loops with a common driver."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import tempfile

from bench import STOGIR_CC
from user_counters import parse_counters, perf_command


SRC = Path(__file__).resolve().with_name("loop_probe.c")
LOOPS = ("sum_words", "count_small", "mix_words", "mix_floats", "mix_floats_int",
         "hash_words")
NO_VEC = ["-fno-vectorize", "-fno-slp-vectorize"]
NO_UNROLL = ["-fno-unroll-loops"]


def measure(args, work):
    # Clang's -O2 enables vectorization. The controls must follow it.
    common = ["-std=c11", "-O2"]
    flags = {
        "stogir": [args.cc, *common],
        "clang": [args.clang, *common],
        "no_vec": [args.clang, *common, *NO_VEC],
        "no_unroll": [args.clang, *common, *NO_UNROLL],
        "neither": [args.clang, *common, *NO_VEC, *NO_UNROLL],
    }
    if args.baseline:
        flags["before"] = [args.baseline, *common]
    driver = work / "driver.o"
    subprocess.run([args.clang, "-O2", "-DDRIVER", "-c", SRC, "-o", driver], check=True)
    for name, cmd in flags.items():
        obj = work / (name + ".o")
        subprocess.run([*cmd, "-c", SRC, "-o", obj], check=True)
        subprocess.run([args.clang, driver, obj, "-o", work / name], check=True)
    # Compile an independent reference without optimization. Every timed
    # executable uses the same optimization level and the same driver.
    subprocess.run([args.clang, "-O0", SRC, driver, "-o", work / "ref"], check=True)
    results = {}
    names = list(flags)
    print("CPU ms, median after warmup", flush=True)
    print(f"{'function':14}", *(f"{name:>10}" for name in names), "  Stogir/Clang")
    for loop in LOOPS:
        expected = subprocess.check_output([work / "ref", loop], text=True).split()[0]
        if loop == "mix_floats_int" and expected != results["mix_floats"]["checksum"]:
            raise SystemExit("The two floating-point reference loops disagree")
        samples = {name: [] for name in names}
        counters = {name: [] for name in names}
        for i in range(args.repeat + 1):
            for name in names[::(-1)**i]:
                cmd = [work / name, loop]
                # The driver reports CPU time for the loop only. The counters
                # include the whole process, including startup and hashing.
                proc = subprocess.run(perf_command(cmd) if args.perf else cmd,
                                      text=True, capture_output=True)
                if proc.returncode:
                    raise SystemExit(f"{loop} {name} exited {proc.returncode}\n{proc.stderr}")
                value, ms = proc.stdout.split()
                if value != expected:
                    raise SystemExit(f"{loop} {name} produced {value}, expected {expected}")
                if i:
                    samples[name].append(float(ms))
                    if args.perf:
                        counters[name].append(parse_counters(proc.stderr))
        times = [statistics.median(samples[name]) for name in names]
        print(f"{loop:14}", *(f"{v:10.3f}" for v in times),
              f"  {times[0]/times[1]:.3f}", flush=True)
        results[loop] = {"checksum": expected, "cpu_ms": samples}
        if args.perf:
            results[loop]["perf"] = counters
            for key in ("cycles", "instructions"):
                counts = [statistics.median(s[key] for s in counters[m]) / 1e6 for m in names]
                print(f"{key + ' M':>14}", *(f"{v:10.1f}" for v in counts))
    return {"compilers": flags, "source_sha256": hashlib.sha256(SRC.read_bytes()).hexdigest(),
            "results": results}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--baseline", help="optional earlier compiler to run in the same rotation")
    p.add_argument("--perf", action="store_true", help="count Linux user-mode events")
    p.add_argument("--repeat", type=int, default=9)
    p.add_argument("--keep", type=Path, help="new directory for the objects and executables")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if args.repeat < 1:
        p.error("--repeat must be positive")
    if args.keep:
        args.keep.mkdir(parents=True)
        data = measure(args, args.keep.resolve())
    else:
        with tempfile.TemporaryDirectory() as td:
            data = measure(args, Path(td))
    if args.json:
        args.json.write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    main()
