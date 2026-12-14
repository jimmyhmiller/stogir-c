#!/usr/bin/env python3
"""Differentially check batches of the unsigned loops from fuzz_perf."""
from functools import partial

import check_batches
from fuzz_perf import generate


SIZES = (0, 1, 7, 8, 13, 15, 16, 17, 30, 31, 32, 33, 64, 79)
SEEDS = (0, 1, 2, 0x80000000, 0xffffffff, 0x935dab43)
WORDS = 201  # result, 100 words of x and 100 words of y


def program(seeds, family="expressions"):
    kernels = [generate(seed, family).source(f"fn{i}") for i, seed in enumerate(seeds)]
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


def verify(seeds, target, expected, actual, family="expressions"):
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
                         f"Stogir bytes {actual[part].hex()}\n{generate(seeds[index], family).source()}")


def check(work, seeds, clang, targets, family="expressions"):
    check_batches.compare(work, seeds, clang, targets, partial(program, family=family),
                          partial(verify, family=family))


def main():
    check_batches.run(__doc__, check, "loops", len(SEEDS) * len(SIZES),
                      families=("expressions", "pressure", "sums"))


if __name__ == "__main__":
    main()
