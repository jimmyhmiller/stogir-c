#!/usr/bin/env python3
"""Search for slow unsigned C loops, then minimize and recheck across code layouts."""
import argparse
from dataclasses import dataclass, replace
import json
import os
from pathlib import Path
import platform
import random
from statistics import median
import subprocess
import sys
import tempfile

from bench import STOGIR_CC
from compare_sqlite import run as timed
from hybrid import digest, pad, run, symbols
from user_counters import parse_counters, perf_command


DRIVER = Path(__file__).with_name("perf_driver.c")
SHIFTS = ("<<", ">>")
OPS = ("+", "-", "*", "^", "|", "&", "<", "==", *SHIFTS)


def expression(e):
    if isinstance(e, str):
        return e
    op, a, b = e
    code = f"({expression(a)} {op} {expression(b)})"
    # Comparisons produce int. Convert before any subsequent shifts.
    return f"((uint32_t){code})" if op in ("<", "==") else code


def smaller(e):
    """Remove one subtree. Counts on the right of shifts stay in [1, 31]."""
    if isinstance(e, str):
        return
    op, a, b = e
    yield a
    if op not in SHIFTS:
        yield b
    for x in smaller(a):
        yield op, x, b
    for y in smaller(b):
        yield op, a, y


def inputs(e):
    return {e} if isinstance(e, str) else inputs(e[1]) | inputs(e[2])


@dataclass(frozen=True)
class Kernel:
    kind: str
    expr: tuple

    def source(self, name="kernel"):
        dest = {"map": "x[i] =", "sum": "acc +=", "fold": "acc ="}[self.kind]
        return ("#include <stddef.h>\n#include <stdint.h>\n"
                f"uint32_t {name}(uint32_t *restrict x, const uint32_t *restrict y,\n"
                "                size_t n, uint32_t seed) {\n"
                "    uint32_t acc = seed;\n"
                "    for (size_t i = 0; i < n; ++i)\n"
                f"        {dest} {expression(self.expr)};\n"
                "    return acc;\n}\n")

    def reductions(self):
        for expr in dict.fromkeys(smaller(self.expr)):
            if isinstance(expr, str) or not (inputs(expr) & {"x[i]", "y[i]"}):
                continue
            if self.kind == "fold" and "acc" not in inputs(expr):
                continue
            yield replace(self, expr=expr)


def generate(seed):
    rng = random.Random(seed)
    kind = rng.choice(("map", "map", "sum", "fold"))
    leaves = ("x[i]", "y[i]", "seed", f"{rng.getrandbits(32)}u")

    def grow(a, depth):
        if depth == 0:
            return a
        op = rng.choice(OPS)
        lhs = grow(a, depth - 1)
        if op in SHIFTS:
            return op, lhs, f"{rng.randint(1, 31)}u"
        rhs = grow(rng.choice(leaves), rng.randrange(depth))
        return op, lhs, rhs

    expr = grow(rng.choice(leaves[:2]), rng.randint(1, 4))
    if kind == "fold":
        expr = rng.choice(("+", "*", "^")), "acc", expr
    return Kernel(kind, expr)


def minimize(kernel, accepts):
    while True:
        candidate = next((k for k in kernel.reductions() if accepts(k)), None)
        if candidate is None:
            return kernel
        kernel = candidate


def is_pruning(original, expr):
    """Check a saved expression against its original without enumerating all reductions."""
    if isinstance(original, str):
        return expr == original
    op, left, right = original
    return (is_pruning(left, expr)
            or (op not in SHIFTS and is_pruning(right, expr))
            or (isinstance(expr, (list, tuple)) and len(expr) == 3 and op == expr[0]
                and is_pruning(left, expr[1]) and is_pruning(right, expr[2])))


def corpus(path):
    for seed, expr in json.loads(path.read_text()).items():
        kernel = generate(int(seed))
        if not isinstance(expr, list) or not is_pruning(kernel.expr, expr):
            raise ValueError(f"Invalid reduction for seed {seed}")
        yield seed, replace(kernel, expr=expr).source().encode()


def invoke(exe, reps, expected=None, perf=False):
    cmd = [exe, str(reps)]
    p = subprocess.run(perf_command(cmd) if perf else cmd, text=True, capture_output=True,
                       timeout=30, check=True)
    value, elapsed = p.stdout.split()
    if expected is not None and value != expected:
        raise ValueError(f"{exe} gave {value}, expected {expected}")
    sample = {"cpu_ms": int(elapsed) / 1e6}
    if sample["cpu_ms"] <= 0:
        raise ValueError("Timer resolution too coarse, increase --reps")
    if perf:
        sample.update(parse_counters(p.stderr))
    return value, sample


def probe(args, source, directory, driver, *, confirm=False, controls=False):
    flags = {"stogir": [args.cc, "-O2"], "clang": [args.clang, "-O2"]}
    if controls:
        flags["no_vec"] = [args.clang, "-O2", "-fno-vectorize", "-fno-slp-vectorize"]
        flags["no_unroll"] = [args.clang, "-O2", "-fno-unroll-loops"]
        if args.baseline:
            flags["before"] = [args.baseline, "-O2"]
    reference = directory / "reference"
    run([args.clang, "-std=c11", "-O0", "-fsanitize=undefined", "-fsanitize-trap=undefined",
         source, driver, "-o", reference])
    expected, _ = invoke(reference, args.reps)
    timings, objects = {}, {}
    for name, cmd in flags.items():
        obj = objects[name] = directory / f"{name}.o"
        timings[name] = timed([*cmd, "-std=c11", "-c", source, "-o", obj])[0]
        timings[name]["object_bytes"] = obj.stat().st_size
    samples, ratios, addresses = {}, [], {}
    rng = random.Random(args.seed)
    for offset in ([0, 16, 32, 48] if confirm else [0]):
        paths = {}
        for name, obj in objects.items():
            exe = paths[name] = directory / f"{name}-{offset}"
            run([args.clang, driver, pad(directory, offset), obj, "-o", exe])
            addr = symbols(exe, names={"kernel"})["kernel"][1]
            if offset and addr != addresses[0][name] + offset:
                raise ValueError(f"Failed to shift kernel by {offset} bytes in {exe}")
            addresses.setdefault(offset, {})[name] = addr
            invoke(exe, args.reps, expected)
        values = samples[offset] = {name: [] for name in flags}
        for _ in range(args.confirm if confirm else args.repeat):
            for name in rng.sample(list(flags), len(flags)):
                _, sample = invoke(paths[name], args.reps, expected, controls and args.perf)
                values[name].append(sample)
        ratios.append(median(s["cpu_ms"] for s in values["stogir"]) /
                      median(s["cpu_ms"] for s in values["clang"]))
    return {"checksum": expected, "samples": samples, "compile": timings, "addresses": addresses,
            "ratios": ratios, "median": median(ratios)}


def qualifies(result, args):
    # Reject essentially empty loops (e.g. x ^ x folded to zero) that only
    # measure the common outer call. Check the slowest-to-confirm layout.
    return (min(result["ratios"]) >= args.ratio
            and all(median(t["cpu_ms"] for t in row["clang"]) >= args.reps * 0.0001
                    for row in result["samples"].values()))


def saved_cases(path):
    if path.is_file():
        yield from corpus(path)
        return
    previous = json.loads((path / "results.json").read_text())
    for seed, record in previous["reductions"].items():
        if not record.get("confirmed"):
            continue
        source = path / f"seed-{int(seed)}" / "reduced.c"
        if digest(source) != record["source_sha256"]:
            raise ValueError(f"Modified reproducer for seed {seed}")
        yield seed, source.read_bytes()


def replay(args, out, driver):
    results = {}
    for seed, code in saved_cases(args.replay):
        case = out / f"seed-{int(seed)}"
        case.mkdir()
        source = case / "reduced.c"
        source.write_bytes(code)
        trial = results[seed] = probe(args, source, case, driver, confirm=True, controls=True)
        trial["source_sha256"] = digest(source)
        trial["slow"] = qualifies(trial, args)
        ratios = " ".join(f"{r:.2f}" for r in trial["ratios"])
        print(f"seed {seed:>6}   median {trial['median']:.3f}x   by layout {ratios}", flush=True)
    if not results:
        raise ValueError("No confirmed reduced cases in --replay input")
    return results


def search(args):
    out = args.out.resolve()
    out.mkdir(parents=True)
    driver = out / "driver.o"
    run([args.clang, "-O2", "-std=c11", "-c", DRIVER, "-o", driver])
    versions = {tool: run([tool, "--version"]).decode().splitlines()[0]
                for tool in (args.cc, args.clang, args.baseline) if tool}
    data = {"versions": versions, "driver_sha256": digest(DRIVER), "args": sys.argv[1:],
            "affinity": sorted(os.sched_getaffinity(0)), "screen": {}, "reductions": {}}

    def save():
        (out / "results.json").write_text(json.dumps(data, indent=2) + "\n")

    if args.replay:
        data["replay"] = replay(args, out, driver)
        save()
        slow = [s for s, row in data["replay"].items() if row["slow"]]
        if args.fail_slow and slow:
            raise ValueError(f"Slow in every layout at {args.ratio}x: {', '.join(slow)}")
        return

    def measure(kernel, confirm=False):
        # Keep the exact last input even on a build failure or wrong answer.
        path = out / "current.c"
        path.write_text(kernel.source())
        with tempfile.TemporaryDirectory(dir=out) as tmp:
            return probe(args, path, Path(tmp), driver, confirm=confirm)

    for seed in range(args.seed, args.seed + args.cases):
        kernel = generate(seed)
        result = measure(kernel)
        result["source"] = kernel.source()
        data["screen"][seed] = result
        print(f"seed {seed:6} {kernel.kind:4} {result['median']:6.2f}x  {expression(kernel.expr)}",
              flush=True)
    save()
    confirmed = 0
    seen = set()
    cases = {}
    for seed, result in sorted(data["screen"].items(), key=lambda kv: -kv[1]["median"]):
        if confirmed == args.reduce:
            break
        if not qualifies(result, args):
            continue
        kernel = generate(seed)
        history = data["reductions"][seed] = {"attempts": []}

        def accepts(candidate):
            trial = measure(candidate, confirm=True)
            trial["source"] = candidate.source()
            history["attempts"].append(trial)
            return qualifies(trial, args)

        if not accepts(kernel):
            continue
        reduced = minimize(kernel, accepts)
        if reduced in seen:
            continue
        case = out / f"seed-{seed}"
        case.mkdir()
        (case / "original.c").write_text(kernel.source())
        minimal = case / "reduced.c"
        minimal.write_text(reduced.source())
        # Fresh measurements with independent optimization controls guard
        # against keeping a lucky sample from the reduction loop.
        checked = probe(args, minimal, case, driver, confirm=True, controls=True)
        history.update(recheck=checked, confirmed=qualifies(checked, args), source_sha256=digest(minimal))
        if history["confirmed"]:
            cases[seed] = reduced.expr
            (out / "cases.json").write_text(json.dumps(cases, indent=2) + "\n")
            seen.add(reduced)
            confirmed += 1
            layouts = " ".join(f"{r:.2f}" for r in checked["ratios"])
            print(f"confirmed {seed}  {layouts}x  {reduced.kind} {expression(reduced.expr)}", flush=True)
        save()
    save()
    (out / "current.c").unlink()
    print(f"{confirmed} distinct slowdowns reproduced in every layout. Results in {out}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--baseline", help="earlier compiler to include in final comparisons")
    p.add_argument("--seed", type=int, default=0)
    p.add_argument("--cases", type=int, default=64)
    p.add_argument("--reps", type=int, default=1500, help="kernel invocations per process")
    p.add_argument("--repeat", type=int, default=3, help="screening rounds per case")
    p.add_argument("--reduce", type=int, default=3, help="maximum confirmed reductions")
    p.add_argument("--confirm", type=int, default=7, help="rounds per layout during reduction")
    p.add_argument("--ratio", type=float, default=1.5, help="minimum Stogir / Clang CPU time")
    p.add_argument("--perf", action="store_true", help="whole-process user counters for finalists")
    p.add_argument("--replay", type=Path, help="rerun a cases.json file or a prior output directory")
    p.add_argument("--fail-slow", action="store_true", help="fail when a replay meets the slowdown threshold")
    p.add_argument("--out", type=Path, required=True, help="new directory for results and reproductions")
    args = p.parse_args()
    if sys.platform != "linux" or platform.machine() != "x86_64":
        p.error("Requires Linux x86-64 and GNU binutils")
    if min(args.cases, args.reps, args.repeat, args.confirm) <= 0 or args.reduce < 0 or args.ratio <= 1:
        p.error("Counts must be positive, --reduce nonnegative, --ratio greater than one")
    if args.fail_slow and not args.replay:
        p.error("--fail-slow requires --replay")
    os.environ["LC_ALL"] = "C"
    try:
        search(args)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        p.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
