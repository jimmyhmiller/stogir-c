#!/usr/bin/env python3
"""Swap groups of Lua 5.4 objects between two linux-readline builds."""
import argparse
import json
import os
from pathlib import Path
import platform
import random
import re
import sys
import tempfile

from bench_lua import PROGRAMS, measure
from compare_cpython import HOSTS, build_pairs, effects
from compare_hybrid import named_groups
from hybrid import digest, run


def objects(root):
    archive = root / "liblua.a"
    members = run(["ar", "t", archive]).decode().splitlines()
    inputs = ["lua.o", *members]
    if not members or len(set(inputs)) != len(inputs):
        raise ValueError(f"Expected unique library members in {archive}")
    for obj in members:
        if not re.fullmatch(r"\w+\.o", obj):
            raise ValueError(f"Invalid object name {obj!r} in {archive}")
        if run(["ar", "p", archive, obj]) != (root / obj).read_bytes():
            raise ValueError(f"{root / obj} differs from the archive member")
    return inputs


def matching_inputs(roots):
    first, second = map(objects, roots)
    if first != second:
        raise ValueError("Lua library members or their order differ")
    sources = [Path(obj).with_suffix(".c") for obj in first]
    for src in [*sources, "lua.h", "luaconf.h"]:
        if digest(roots[0] / src) != digest(roots[1] / src):
            raise ValueError(f"Different Lua sources for {src}")
    return first


def compare(args, roots, work):
    inputs = matching_inputs(roots)
    groups = named_groups(args.group, set(inputs), kind="object")
    offsets = list(range(0, 64, 64 // args.layouts))
    originals = {host: root / "lua" for host, root in zip(HOSTS, roots)}
    versions = {run([exe, "-E", "-v"]).decode().strip() for exe in originals.values()}
    if len(versions) != 1 or not next(iter(versions)).startswith("Lua 5.4."):
        raise ValueError(f"Expected a common Lua 5.4 version, got {sorted(versions)}")

    def link(parts):
        fd, path = tempfile.mkstemp(dir=work, prefix="lua-trial-")
        os.close(fd)
        exe = Path(path)
        run([args.linker, "-no-pie", "-Wl,-Ttext=0x600000", "-o", exe, *parts,
             "-lm", "-Wl,-E", "-ldl", "-lreadline"])
        return exe

    paths, addresses = build_pairs(roots, inputs, groups, work, offsets, link)
    if args.cpu is not None:
        if args.cpu not in os.sched_getaffinity(0):
            raise ValueError(f"CPU {args.cpu} unavailable")
        os.sched_setaffinity(0, {args.cpu})
    version = versions.pop()
    print(f"{version}, {len(paths)} linked interpreters plus two originals", flush=True)
    rng = random.Random(args.seed)
    results = {}
    # First warmup uses the original Clang executable as the checksum oracle.
    trials = {"clang": originals["clang"], "stogir": originals["stogir"], **paths}
    for case in dict.fromkeys(args.case):
        result = measure(trials, case, args.repeat, args.perf, rng)
        print(f"{case}, positive differences favor Clang on either host. CPU ms" +
              (", M cycles, M instructions" if args.perf else ""))
        result["effects"] = effects(result["samples"], groups, offsets)
        results[case] = result
    return {"version": version, "results": results, "addresses": addresses,
            "groups": {k: sorted(v) for k, v in groups.items()}, "offsets": offsets,
            "repeat": args.repeat, "seed": args.seed, "affinity": sorted(os.sched_getaffinity(0)),
            "executables": {k: digest(p) for k, p in originals.items()},
            "objects": {h: {obj: digest(p / obj) for obj in inputs} for h, p in zip(HOSTS, roots)}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for host in HOSTS:
        parser.add_argument("--" + host, type=Path, required=True, help="built Lua src directory")
    parser.add_argument("--linker", default=os.getenv("CLANG", "clang"))
    parser.add_argument("--group", action="append", required=True, metavar="LABEL=OBJ[,OBJ...]")
    parser.add_argument("--case", choices=PROGRAMS, action="append", required=True)
    parser.add_argument("--repeat", type=int, default=9)
    parser.add_argument("--layouts", type=int, choices=(1, 2, 4), default=4)
    parser.add_argument("--seed", type=int, default=145771)
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--perf", action="store_true")
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    if args.repeat < 1:
        parser.error("repeat must be positive")
    if sys.platform != "linux" or platform.machine() != "x86_64":
        parser.error("Requires x86-64 Linux and GNU binutils")
    os.environ["LC_ALL"] = "C"
    try:
        with tempfile.TemporaryDirectory() as tmp:
            result = compare(args, [args.stogir.resolve(), args.clang.resolve()], Path(tmp))
        if args.json:
            args.json.write_text(json.dumps(result, indent=2) + "\n")
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
