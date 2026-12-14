"""Compare batches of generated C functions to a trapping, unoptimized Clang oracle."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from bench import STOGIR_CC


def compare(work, seeds, clang, targets, program, verify):
    source, exe = work / "batch.c", work / "batch"
    source.write_text(program(seeds))

    def execute(compiler, runner):
        subprocess.run([*compiler, "-std=c11", source, "-o", exe], check=True, timeout=120)
        return subprocess.check_output([*runner, exe], timeout=90)

    reference = execute([clang, "-O0", "-fsanitize=undefined", "-fsanitize-trap=undefined",
                         "-Wno-tautological-compare"], [])
    for name, compiler, runner in targets:
        verify(seeds, name, reference, execute(compiler, runner))


def run(description, check, name, inputs, *, families=()):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    parser.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    parser.add_argument("--seed", type=int, default=0)
    parser.add_argument("--cases", type=int, default=256)
    parser.add_argument("--batch", type=int, default=256)
    if families:
        parser.add_argument("--family", choices=families, default=families[0])
    parser.add_argument("--i386", action="store_true", help="also run -m32 binaries")
    parser.add_argument("--arm64", type=Path, metavar="SYSROOT",
                        help="also run AArch64 Linux binaries using qemu-aarch64")
    args = parser.parse_args()
    if min(args.cases, args.batch) < 1:
        parser.error("--cases and --batch must be positive")
    targets = [("native", [args.cc, "-O2"], [])]
    if args.i386:
        targets.append(("i386", [args.cc, "-O2", "-m32"], []))
    if args.arm64:
        runtime = args.arm64 / "usr/aarch64-linux-gnu"
        targets.append(("arm64", [args.cc, "-O2", "--target=aarch64-linux-gnu",
                                  f"--sysroot={args.arm64}"],
                        ["qemu-aarch64", "-cpu", "max", "-L",
                         runtime if runtime.is_dir() else args.arm64]))
    end = args.seed + args.cases
    with tempfile.TemporaryDirectory() as tmp:
        for start in range(args.seed, end, args.batch):
            seeds = range(start, min(end, start + args.batch))
            print(f"Checking seeds {start} to {seeds[-1]}", flush=True)
            if families:
                check(Path(tmp), seeds, args.clang, targets, args.family)
            else:
                check(Path(tmp), seeds, args.clang, targets)
    print(f"Matched {args.cases} {name} × {inputs} inputs on "
          + ", ".join(target[0] for target in targets))
