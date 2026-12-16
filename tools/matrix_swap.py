#!/usr/bin/env python3
"""Isolate a change in core_matrix.c, at four verified linker placements."""
import argparse
import json
from pathlib import Path
import platform
import random
import shutil
from statistics import geometric_mean, median
import subprocess
import tempfile

from bench_programs import programs
from compare_o3 import digest, execute

MATRIX = {"core_init_matrix", "matrix_mul_matrix", "matrix_mul_matrix_bitextract"}
BACKGROUND = {"main", "core_bench_list", "core_bench_state"}


def positions(exe):
    wanted = MATRIX | BACKGROUND
    names = {}
    for row in subprocess.check_output(["nm", "-n", exe], text=True).splitlines():
        fields = row.split()
        if len(fields) == 3 and fields[1] in ("T", "t"):
            key = fields[2].lstrip("_")
            if key in wanted:
                names[key] = int(fields[0], 16)
    if names.keys() != wanted:
        raise ValueError(f"Expected CoreMark matrix functions in {exe}, got {names}")
    return names


def check_placements(sites, pairs):
    # Functions can move inside core_matrix.o when a loop grows. Match the
    # object's initial function and verify the sweep for each hot function.
    for previous, current in pairs:
        for name in BACKGROUND | {"core_init_matrix"}:
            if sites[previous][name] != sites[current][name]:
                raise ValueError(f"{name} moved between {previous} and {current}")
    for keys in zip(*pairs):
        for name in MATRIX:
            offsets = [sites[k][name] % 64 for k in keys]
            if offsets != [(offsets[0] + i * 16) % 64 for i in range(4)]:
                raise ValueError(f"{name} did not move by 16 bytes per link: {offsets}")


def collect(args, work):
    mac = platform.system() == "Darwin"
    bench, = programs(args.clang, args.sources.resolve(), work, ["coremark"])
    flags = [*bench.flags, '-DFLAGS_STR="-O3"']
    compilers = {"clang": args.clang, "previous": args.previous_o3, "current": args.cc}
    data = {
        "host": platform.platform(),
        "commands": compilers,
        "compiler_sha256": {
            m: digest(Path(shutil.which(c)).read_bytes()) for m, c in compilers.items() if m != "clang"
        },
        "repeat": args.repeat,
        "run_clock": "cycles" if mac else "cpu_ms",
        "sources": {src.name: digest(src.read_bytes()) for src in bench.sources},
        "args": bench.args,
        "flags": flags,
        "object_sha256": {},
        "positions": {},
        "run": {},
    }
    objects = {}
    for label, cc in compilers.items():
        group = objects[label] = {}
        for src in bench.sources:
            obj = work / f"{label}-{src.stem}.o"
            subprocess.run([cc, "-O3", *flags, "-c", src, "-o", obj], check=True)
            group[src.name] = obj
        data["object_sha256"][label] = {k: digest(o.read_bytes()) for k, o in group.items()}
    reference = work / "clang"
    subprocess.run([args.clang, *objects["clang"].values(), "-lm", "-o", reference], check=True)
    matrix = "core_matrix.c"
    hashes = data["object_sha256"]
    changed = [k for k, h in hashes["previous"].items() if h != hashes["current"][k]]
    print("Changed objects", changed, flush=True)
    if matrix not in changed:
        raise ValueError("Both compilers emitted identical matrix code")
    # Keep nonmatrix objects fixed. Link the matrix last so its size cannot
    # displace any other CoreMark object. If the other objects differ, repeat
    # the experiment with both versions of the rest of the program.
    backgrounds = ("previous", "current") if len(changed) > 1 else ("previous",)
    pairs = []
    for base in backgrounds:
        others = [o for k, o in objects[base].items() if k != matrix]
        for offset in (0, 16, 32, 48):
            pad = work / f"pad-{offset}.o"
            text = f".text\n.p2align 6\n.space {64 + offset}\n"
            if not mac:
                text += '.section .note.GNU-stack,"",@progbits\n'
            subprocess.run([args.clang, "-x", "assembler", "-c", "-", "-o", pad],
                           input=text.encode(), check=True)
            pair = []
            for variant in ("previous", "current"):
                key = f"{base}-{offset}-{variant}"
                exe = work / key
                subprocess.run([args.clang, *others, pad, objects[variant][matrix], "-lm", "-o", exe],
                               check=True)
                data["positions"][key] = positions(exe)
                data["run"][key] = []
                pair.append(key)
            pairs.append(pair)
        check_placements(data["positions"], pairs[-4:])
        starts = [data["positions"][prev]["core_init_matrix"] % 64 for prev, _ in pairs[-4:]]
        print("Placement", base, starts, flush=True)
    if args.check_layout:
        return data
    expected = bench.checked_output(subprocess.check_output([reference, *bench.args]))
    data["output_sha256"] = digest(expected)
    rng = random.Random(799)
    order = {pair[0]: rng.randrange(2) for pair in pairs}
    for i in range(-1, args.repeat):
        rng.shuffle(pairs)
        for pair in pairs:
            for key in (pair if (i + order[pair[0]]) % 2 == 0 else pair[::-1]):
                raw, result = execute([work / key, *bench.args], mac)
                if bench.checked_output(raw) != expected:
                    raise ValueError(f"CRC changed in {key}")
                if i >= 0:
                    data["run"][key].append(result)
        print("Warmup" if i < 0 else f"Completed {i+1}/{args.repeat}", flush=True)
        args.json.write_text(json.dumps(data, indent=2) + "\n")
    clock = data["run_clock"]
    ratios = []
    for prev, new in sorted(pairs):
        a, b = (median(t[clock] for t in data["run"][k]) for k in (prev, new))
        print(prev.removesuffix("-previous"), round(b/a, 4))
        ratios.append(b/a)
    print("Geometric mean", round(geometric_mean(ratios), 4))
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", required=True)
    parser.add_argument("--previous-o3", required=True)
    parser.add_argument("--clang", default="clang")
    parser.add_argument("--sources", required=True, type=Path)
    parser.add_argument("--repeat", type=int, default=4)
    parser.add_argument("--json", required=True, type=Path)
    parser.add_argument("--check-layout", action="store_true",
                        help="check the linked addresses and exit without timing")
    args = parser.parse_args()
    if args.repeat < 2 or args.repeat % 2:
        parser.error("--repeat must be positive and even to balance run order")
    for cmd in (args.cc, args.previous_o3, args.clang, "nm"):
        if not shutil.which(cmd):
            parser.error(f"cannot find {cmd}")
    args.json.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        data = collect(args, Path(td))
        args.json.write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    main()
