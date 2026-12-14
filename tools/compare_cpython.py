#!/usr/bin/env python3
"""Exchange groups of CPython 3.12 objects in both directions on x86-64 Linux."""
import argparse
from contextlib import ExitStack
import json
import os
from pathlib import Path
import platform
import random
import re
import shlex
import subprocess
import sys
import tempfile

from bench_cpython import PAYLOAD
from compare_hybrid import named_groups
from hybrid import digest, pad, run
from sqlite_trials import differences, display, summarize
from user_counters import parse_counters, perf_command


HOSTS = ("stogir", "clang")


def objects(root):
    """Read only relative object names from a default static-interpreter link."""
    links = []
    for line in (root / "make.log").read_text().splitlines():
        if " -o python " not in line:
            continue
        args = shlex.split(line)[1:]
        if args[:4] != ["-Xlinker", "-export-dynamic", "-o", "python"] or args[-2:] != ["-ldl", "-lm"]:
            raise ValueError(f"Unsupported CPython link in {root}/make.log")
        links.append(args[4:-2])
    if len(links) != 1 or not links[0] or len(set(links[0])) != len(links[0]):
        raise ValueError(f"Expected one link with unique objects in {root}/make.log")
    for name in links[0]:
        if not re.fullmatch(r"[\w/-]+\.o", name) or name.startswith(("/", "-")) or not (root / name).is_file():
            raise ValueError(f"Missing or invalid link input {name!r} in {root}")
    return links[0]


def matching_inputs(roots):
    inputs = [objects(p) for p in roots]
    if inputs[0] != inputs[1]:
        raise ValueError("CPython link inputs or their order differ")
    configs = [[line for line in (p / "pyconfig.h").read_text().splitlines()
                if not line.startswith("#define PY_SUPPORT_TIER ")] for p in roots]
    if configs[0] != configs[1]:
        raise ValueError("CPython configurations differ")
    return inputs[0]


def code_size(obj, *, merged=False):
    rows = run(["objdump", "-h", obj]).decode().splitlines()
    sections = [section.split() for section, flags in zip(rows, rows[1:])
                if "CODE" in flags.split(", ")]
    if not sections or any((s[1] != ".text" and not s[1].startswith(".text.")) or
                           s[-1] not in {"2**0", "2**1", "2**2", "2**3", "2**4"}
                           for s in sections):
        raise ValueError(f"Expected .text or .text.* with alignment at most 16 in {obj}")
    if merged:
        if len(sections) != 1 or sections[0][1] != ".text":
            raise ValueError(f"Expected a single merged .text in {obj}")
        return int(sections[0][2], 16)
    # Clang can split cold paths into .text.unlikely. Reserve space for
    # alignment between sections even if the two compilers split differently.
    return sum((int(s[2], 16) + 15) & ~15 for s in sections)


def reserve(work, index, pair):
    """Give either version of the object the same space in the final text."""
    size = max(map(code_size, pair))
    marker = f"__trial_start_{index}"
    script = work / f"slot{index}.ld"
    script.write_text("SECTIONS { .text : ALIGN(16) { HIDDEN(" + marker +
                      " = .); *(.text .text.*) FILL(0x90909090) . = " + str(size) + "; } }\n")
    result = []
    for n, source in enumerate(pair):
        obj = work / f"slot{index}-{n}.o"
        run(["ld", "-r", "-T", script, "-o", obj, source])
        if code_size(obj, merged=True) != size:
            raise ValueError(f"Wrong size after padding {source}")
        result.append(obj)
    return marker, size, result


def placement(path, slots):
    """Record addresses outside the slots too, including local functions."""
    symbols = []
    markers = {}
    for line in run(["objdump", "-t", path]).decode().splitlines():
        fields = line.split()
        if ".text" not in fields[1:-2]:
            continue
        addr, name = fields[0], fields[-1]
        if name in slots:
            markers[name] = int(addr, 16)
        else:
            symbols.append((name, int(addr, 16)))
    if markers.keys() != slots.keys():
        raise ValueError(f"Missing text markers in {path}")
    intervals = [(start, start + slots[name]) for name, start in markers.items()]
    outside = [(name, addr) for name, addr in symbols
               if not any(start <= addr < end for start, end in intervals)]
    if not outside:
        raise ValueError(f"No control functions found in {path}")
    return markers, sorted(outside)


def build(args, roots, inputs, groups, work, cleanup):
    def link(objects):
        # CPython discovers the build directory from the executable.
        # Keep extension modules and the standard library constant.
        fd, path = tempfile.mkstemp(dir=roots[0], prefix="python-trial-")
        os.close(fd)
        exe = Path(path)
        cleanup.callback(exe.unlink, missing_ok=True)
        run([args.linker, "-Xlinker", "-export-dynamic", "-Wl,-Ttext=0x200000",
             "-o", exe, *objects, "-ldl", "-lm"])
        return exe

    return build_pairs(roots, inputs, groups, work, args.offsets, link)


def build_pairs(roots, inputs, groups, work, offsets, link):
    """Link both directions of each object swap and check surrounding addresses."""
    selected = sorted(set.union(*groups.values()))
    slots, padded, names = {}, {}, {}
    for i, obj in enumerate(selected):
        marker, size, versions = reserve(work, i, [p / obj for p in roots])
        padded[obj] = versions
        slots[marker] = size
        names[marker] = obj
    paths, addresses = {}, {}
    for host, label in enumerate(HOSTS):
        for offset in offsets:
            control = None
            for group, swap in {"base": set(), **groups}.items():
                objs = [padded[obj][host ^ (obj in swap)] if obj in padded else roots[host] / obj
                        for obj in inputs]
                exe = link([pad(work, offset), *objs])
                key = f"{label}/{group}/{offset}"
                markers, outside = placement(exe, slots)
                if control is None:
                    control = markers, outside
                if control != (markers, outside):
                    raise ValueError(f"Function addresses outside the swapped objects moved in {key}")
                anchor = {names[m]: a for m, a in markers.items()}
                if offset and any(a != addresses[f"{label}/base/0"][n] + offset
                                  for n, a in anchor.items()):
                    raise ValueError(f"Layout offset did not take effect in {key}")
                addresses[key] = anchor
                paths[key] = exe
    return paths, addresses


def sample(exe, script, test, iterations, env, perf):
    cmd = [exe, script, str(iterations), test, "--cpu-time"]
    p = subprocess.run(perf_command(cmd) if perf else cmd, env=env, capture_output=True,
                       text=True, timeout=180)
    if p.returncode or len(p.stdout.splitlines()) != 1:
        raise ValueError(f"{exe} exited {p.returncode}\n{p.stderr[-2000:]}")
    name, ms, check = p.stdout.strip().split("\t")
    metrics = {"cpu_ms": float(ms)}
    if perf:
        metrics.update(parse_counters(p.stderr))
    return (name, check), metrics


def effects(samples, groups, offsets):
    result = {}
    for group in groups:
        for host in HOSTS:
            rows = []
            for offset in offsets:
                base = samples[f"{host}/base/{offset}"]
                hybrid = samples[f"{host}/{group}/{offset}"]
                # Keep the sign consistent in both directions.
                rows.append(differences(base, hybrid) if host == "stogir" else differences(hybrid, base))
            mid = summarize(rows)
            result[f"{host}/{group}"] = {"median": mid, "by_layout": rows}
            print(f"{group:20} {host:7}", display(mid), " ms by layout",
                  " ".join(f"{row['cpu_ms']:+.2f}" for row in rows))
    return result


def compare(args, roots, work, cleanup):
    inputs = matching_inputs(roots)
    groups = named_groups(args.group, set(inputs), kind="object")
    script = work / "workload.py"
    script.write_text(PAYLOAD)
    env = {k: v for k, v in os.environ.items() if not k.startswith("PYTHON")}
    env.update(PYTHONHASHSEED="1", PYTHONNOUSERSITE="1")
    versions = [run([p / "python", "-V"], env=env).decode().strip() for p in roots]
    if versions[0] != versions[1]:
        raise ValueError(f"Different CPython versions {versions}")
    paths, addresses = build(args, roots, inputs, groups, work, cleanup)
    if args.cpu is not None:
        os.sched_setaffinity(0, {args.cpu})
    print(f"{versions[0]}, {len(paths)} linked interpreters", flush=True)
    results = {}
    rng = random.Random(args.seed)
    for test in args.test:
        def run_one(path, timed):
            return sample(path, script, test, args.iterations if timed else 1, env, timed and args.perf)

        expected = run_one(roots[1] / "python", False)[0]
        samples = {key: [] for key in paths}
        if run_one(roots[0] / "python", False)[0] != expected:
            raise ValueError(f"Original interpreters disagree on {test}")
        for i in range(args.repeat + 1):
            for n in rng.sample(args.offsets, len(args.offsets)):
                keys = [k for k in paths if k.endswith(f"/{n}")]
                for key in rng.sample(keys, len(keys)):
                    check, row = run_one(paths[key], i > 0)
                    if check != expected:
                        raise ValueError(f"{key} got {check}, expected {expected}")
                    if i:
                        samples[key].append(row)
            print(f"{test} verified round {i}/{args.repeat}", flush=True)
        print("Positive favors Clang. CPU ms per iteration" +
              (", M cycles and M instructions per process" if args.perf else ""))
        results[test] = {"verified": expected, "samples": samples,
                         "effects": effects(samples, groups, args.offsets)}
    return {"version": versions[0], "addresses": addresses, "results": results,
            "groups": {k: sorted(v) for k, v in groups.items()}, "offsets": args.offsets,
            "arguments": sys.argv[1:], "seed": args.seed, "iterations": args.iterations,
            "affinity": sorted(os.sched_getaffinity(0)), "payload_sha256": digest(script),
            "objects": {h: {obj: digest(p / obj) for obj in inputs} for h, p in zip(HOSTS, roots)}}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--stogir", type=Path, required=True, help="Stogir build directory with make.log")
    p.add_argument("--clang", type=Path, required=True, help="Clang build directory with make.log")
    p.add_argument("--linker", default=os.getenv("CLANG", "clang"), help="common Clang link driver")
    p.add_argument("--group", action="append", required=True, metavar="LABEL=OBJECT[,OBJECT...]")
    p.add_argument("--test", action="append", required=True,
                   choices=re.findall(r"^def b_(\w+)\(", PAYLOAD, re.M))
    p.add_argument("--repeat", type=int, default=9, help="paired rounds at each placement")
    p.add_argument("--iterations", type=int, default=3, help="timed iterations in each process")
    p.add_argument("--layouts", type=int, choices=(1, 2, 4), default=4)
    p.add_argument("--seed", type=int, default=784)
    p.add_argument("--cpu", type=int)
    p.add_argument("--perf", action="store_true")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if sys.platform != "linux" or platform.machine() != "x86_64":
        p.error("Requires x86-64 Linux and GNU binutils")
    if min(args.iterations, args.repeat) < 1:
        p.error("Iterations and repeat must be positive")
    if len(set(args.test)) != len(args.test):
        p.error("Use each test name once")
    args.offsets = list(range(0, 64, 64 // args.layouts))
    os.environ["LC_ALL"] = "C"
    try:
        with tempfile.TemporaryDirectory() as tmp, ExitStack() as cleanup:
            result = compare(args, [args.stogir.resolve(), args.clang.resolve()], Path(tmp), cleanup)
        if args.json:
            args.json.write_text(json.dumps(result, indent=2) + "\n")
    except (ValueError, OSError, subprocess.TimeoutExpired) as error:
        p.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
