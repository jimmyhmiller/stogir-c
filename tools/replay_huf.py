#!/usr/bin/env python3
"""Compare Linux's Zstd Huffman encoder on a single preprocessed x86-64 input."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
from statistics import median
import subprocess
import tempfile

from bench import STOGIR_CC
from compare_kernel import kbuild_command
from hybrid import digest, pad
from user_counters import parse_counters, perf_command


OBJECT = "lib/zstd/compress/huf_compress.o"
FLAGS = ("-std=gnu11", "-O2", "-w", "-fno-strict-aliasing", "-fno-strict-overflow",
         "-fno-PIE", "-fno-stack-protector", "-mno-sse", "-mno-mmx", "-mno-sse2",
         "-mno-red-zone")


def includes(argv):
    """Keep Kbuild's preprocessor context. Leave out kernel instrumentation."""
    flags = []
    it = iter(argv[1:])
    for arg in it:
        if arg in ("-I", "-D", "-U", "-include", "-isystem", "-imacros"):
            value = next(it, None)
            if not value:
                raise ValueError(f"missing argument for {arg}")
            flags.extend((arg, value))
        elif arg == "-nostdinc" or arg.startswith(("-I", "-D", "-U")):
            flags.append(arg)
    if "-nostdinc" not in flags or "-D__KERNEL__" not in flags:
        raise ValueError("expected a GCC-compatible x86-64 Kbuild directory")
    return flags


def verify(exe):
    """Hash the complete byte stream without storing hundreds of MB per build."""
    digest = hashlib.sha256()
    size = 0
    with subprocess.Popen([exe], stdout=subprocess.PIPE) as p:
        for chunk in iter(lambda: p.stdout.read(1 << 20), b""):
            digest.update(chunk)
            size += len(chunk)
        if p.wait() or not size:
            raise ValueError(f"{exe} failed verification")
    return dict(bytes=size, sha256=digest.hexdigest())


def groups(output):
    rows = [list(map(int, line.split())) for line in output.splitlines()]
    if len(rows) not in (10, 20) or any(len(r) != 6 for r in rows):
        raise ValueError("incomplete Huffman results")
    expected = [(bits, streams, flag) for bits in range(8, 13)
                for streams in (1, 4) for flag in range(len(rows) // 10)]
    if [(r[0], r[2], r[3]) for r in rows] != expected:
        raise ValueError("missing or reordered compression groups")
    if any(not 1 <= depth <= bits or size <= 0 or ns <= 0
           for bits, depth, _, _, size, ns in rows):
        raise ValueError("invalid compression result or timing")
    return rows


def replay(args, work):
    tree = args.tree.resolve()
    argv, src = kbuild_command(tree, OBJECT, args.gcc)
    source = work / "huf.i"
    pre = [args.gcc, *includes(argv), *FLAGS, "-E", "-P", src, "-o", source]
    subprocess.run(pre, cwd=tree, check=True)
    driver = work / "driver.o"
    subprocess.run([args.clang, "-O2", "-fno-pie", "-c", Path(__file__).with_name("huf_driver.c"),
                    "-o", driver], check=True)
    lib = Path(subprocess.check_output([args.clang, "-print-file-name=libzstd.a"], text=True).strip())
    if not lib.is_file():
        raise ValueError("install the static Zstd library (libzstd.a) for auxiliary functions")
    compilers = dict(clang=args.clang, gcc=args.gcc, stogir=args.cc)
    if args.candidate:
        compilers["candidate"] = args.candidate
    offsets = range(0, 64, 64 // args.layouts)
    result = dict(tree=str(tree), source_sha256=digest(source), driver_sha256=digest(driver),
                  preprocess=list(map(str, pre)), compilers=compilers, flags=FLAGS,
                  seed=args.seed, passes=args.passes, cpu=args.cpu, samples={}, builds={})
    for name, cc in compilers.items():
        obj = work / (name + ".o")
        subprocess.run([cc, *FLAGS, "-c", source, "-o", obj], check=True)
        # The library also has its own encoder. Only use it for dependencies.
        names = subprocess.check_output(["nm", "-g", "--defined-only", obj], text=True).split()
        for symbol in ("HUF_buildCTable_wksp", "HUF_compress1X_usingCTable", "HUF_compress4X_usingCTable"):
            if symbol not in names:
                raise ValueError(f"{name} object did not define {symbol}")
        places = set()
        for offset in offsets:
            label = f"{name}-{offset}"
            exe = work / label
            subprocess.run([args.clang, "-no-pie", driver, pad(work, offset), obj, lib,
                            "-o", exe], check=True)
            symbols = subprocess.check_output(["nm", "--defined-only", exe], text=True)
            encoder = {r[2]: int(r[0], 16) for r in map(str.split, symbols.splitlines())
                       if len(r) == 3 and r[2].startswith("HUF_compress1X_usingCTable")}
            places.add(encoder["HUF_compress1X_usingCTable"] % 64)
            result["builds"][label] = dict(sha256=digest(exe), addresses=encoder)
            check = verify(exe)
            if check != result.setdefault("verification", check):
                raise ValueError(f"{label} compressed data differs from Clang")
            result["samples"][label] = []
        if len(places) != args.layouts:
            raise ValueError(f"{name} has {len(places)} distinct placements, expected {args.layouts}")
    print("Verified", check["bytes"], "bytes per build, SHA-256", check["sha256"], flush=True)

    rng = random.Random(args.seed)
    for i in range(args.repeat + 1):
        labels = list(result["samples"])
        for name in rng.sample(labels, len(labels)):
            cmd = [work / name, str(args.passes)]
            if args.perf:
                cmd = perf_command(cmd, task_clock=True)
            p = subprocess.run(cmd, check=True, capture_output=True, text=True)
            rows = groups(p.stdout)
            answers = [r[:5] for r in rows]
            if answers != result.setdefault("groups", answers):
                raise ValueError(f"{name} returned different timed sizes")
            data = parse_counters(p.stderr, task_clock=True) if args.perf else {}
            times = [r[-1] for r in rows]
            data.update(group_ns=times, loop_ms=sum(times) / 1e6)
            if i:
                result["samples"][name].append(data)
    print("build          loop ms  /Clang", "   Mcycles     Minstr" if args.perf else "")
    for name, runs in result["samples"].items():
        base = result["samples"]["clang-" + name.rsplit("-", 1)[1]]
        ratio = median(s["loop_ms"] / b["loop_ms"] for s, b in zip(runs, base, strict=True))
        ms = median(s["loop_ms"] for s in runs)
        counters = "".join(f"{median(s[k] for s in runs)/1e6:11.2f}"
                           for k in ("cycles", "instructions")) if args.perf else ""
        print(f"{name:12} {ms:9.2f} {ratio:7.3f}{counters}")
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tree", type=Path, help="GCC-compatible x86-64 Linux build with " + OBJECT)
    p.add_argument("--cc", default=STOGIR_CC)
    p.add_argument("--candidate", help="second Stogir compiler to compare")
    p.add_argument("--gcc", default="gcc")
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--cpu", type=int)
    p.add_argument("--seed", type=int, default=17221)
    p.add_argument("--passes", type=int, default=36, help="compressions per group")
    p.add_argument("--repeat", type=int, default=17, help="measured shuffled rounds")
    p.add_argument("--layouts", type=int, choices=(1, 2, 4), default=4,
                   help="object positions within a 64-byte cache line")
    p.add_argument("--perf", action="store_true", help="collect whole-process user counters")
    p.add_argument("--json", type=Path)
    p.add_argument("--keep", type=Path, help="keep input, objects and binaries in a new directory")
    args = p.parse_args()
    if not 1 <= args.passes <= 2147483647 or args.repeat < 1:
        p.error("expected positive repeat and passes fitting a signed int")
    if args.cpu is not None:
        os.sched_setaffinity(0, {args.cpu})
    if args.keep:
        args.keep.mkdir(parents=True)
    with tempfile.TemporaryDirectory() as tmp:
        result = replay(args, (args.keep or Path(tmp)).resolve())
    if args.json:
        args.json.write_text(json.dumps(result, indent=2) + "\n")


if __name__ == "__main__":
    main()
