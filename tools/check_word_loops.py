#!/usr/bin/env python3
"""Differentially check batches of the unsigned loops from fuzz_perf."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from bench import STOGIR_CC
from fuzz_perf import generate


SIZES = (0, 1, 7, 8, 13, 15, 16, 17, 30, 31, 32, 33, 64, 79)
SEEDS = (0, 1, 2, 0x80000000, 0xffffffff, 0x935dab43)
WORDS = 201  # result, 100 words of x and 100 words of y


def program(seeds):
    kernels = [generate(seed).source(f"fn{i}") for i, seed in enumerate(seeds)]
    names = ", ".join(f"fn{i}" for i in range(len(seeds)))
    sizes = ", ".join(map(str, SIZES))
    values = ", ".join(f"{v}u" for v in SEEDS)
    return "\n".join(kernels) + f"""
#include <stdio.h>
typedef uint32_t (*Fn)(uint32_t *, const uint32_t *, size_t, uint32_t);
static Fn funcs[] = {{ {names} }};
static const unsigned sizes[] = {{ {sizes} }};
static const uint32_t values[] = {{ {values} }};
""" + """
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
int main(void) {
    uint32_t x[100], y[100];
    for (size_t k = 0; k < COUNT(funcs); ++k) {
        for (size_t t = 0; t < COUNT(values); ++t) {
            for (size_t j = 0; j < COUNT(sizes); ++j) {
                uint32_t a = values[t], seed = values[(t + j) % COUNT(values)];
                for (unsigned i = 0; i < 100; ++i) {
                    a = a * 1664525u + 1013904223u;
                    x[i] = t == 0 ? i : t == 1 ? seed : t == 2 ? (a | 1u) :
                           t == 3 ? (1u << (i % 32)) : a;
                    y[i] = t < 3 ? x[i] : t == 3 ? 0 : t == 4 ? ~x[i] : a * 0x129ffffdu;
                }
                unsigned offset = t % 3;
                uint32_t r = funcs[k](x + offset, y + offset, sizes[j], seed);
                if (fwrite(&r, sizeof r, 1, stdout) != 1 ||
                    fwrite(x, sizeof x, 1, stdout) != 1 ||
                    fwrite(y, sizeof y, 1, stdout) != 1) return 1;
            }
        }
    }
    return fflush(stdout) != 0;
}
"""


def verify(seeds, target, expected, actual):
    length = len(seeds) * len(SEEDS) * len(SIZES) * WORDS * 4
    if len(expected) != length or len(actual) != length:
        raise ValueError(f"{target} expected {length} bytes, got {len(expected)} from Clang "
                         f"and {len(actual)} from Stogir")
    if expected != actual:
        pos = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
        sample, word = divmod(pos // 4, WORDS)
        row, size = divmod(sample, len(SIZES))
        index, pattern = divmod(row, len(SEEDS))
        field = "return" if not word else f"x[{word-1}]" if word <= 100 else f"y[{word-101}]"
        part = slice(pos - pos % 4, pos - pos % 4 + 4)
        raise ValueError(f"{target} seed {seeds[index]}, pattern {pattern}, n={SIZES[size]}, "
                         f"{field} differs, Clang bytes {expected[part].hex()}, "
                         f"Stogir bytes {actual[part].hex()}\n{generate(seeds[index]).source()}")


def check(work, seeds, clang, targets):
    source, exe = work / "batch.c", work / "batch"
    source.write_text(program(seeds))

    def execute(compiler, runner):
        subprocess.run([*compiler, "-std=c11", source, "-o", exe], check=True, timeout=120)
        return subprocess.check_output([*runner, exe], timeout=90)

    reference = execute([clang, "-O0", "-fsanitize=undefined", "-fsanitize-trap=undefined",
                         "-Wno-tautological-compare"], [])
    for name, compiler, runner in targets:
        verify(seeds, name, reference, execute(compiler, runner))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    parser.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    parser.add_argument("--seed", type=int, default=0)
    parser.add_argument("--cases", type=int, default=256)
    parser.add_argument("--batch", type=int, default=256)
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
            check(Path(tmp), seeds, args.clang, targets)
    print(f"Matched {args.cases} loops × {len(SEEDS) * len(SIZES)} inputs on "
          + ", ".join(target[0] for target in targets))


if __name__ == "__main__":
    main()
