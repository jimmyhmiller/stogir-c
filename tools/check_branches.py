#!/usr/bin/env python3
"""Compare generated short-circuit expressions and equality branches on integer types."""
import random

import check_batches


INPUTS = 1024


def generate(seed, index):
    rng = random.Random(seed)
    width = rng.choice((8, 16, 32, 64))
    ty = rng.choice(("", "u")) + f"int{width}_t"
    count = rng.choice((2, 3, 4, 5, 6, 7, 8, 9, 14, 21, 32, 45))
    low = rng.choice((0, 1, 18, 66, 128, 193, 222, 256, 335, 3970, 4010, -10, -32, -128, -699))
    # Include dense ranges, holes, sets straddling a word boundary, and
    # values which become equal only after conversion to a smaller type.
    span = rng.choice((count, count, count, count + 1, count + 3, max(count, 32), 63, 64, 65, 130, 257))
    values = rng.sample(range(low, low + span), count)
    if rng.getrandbits(1):
        values.sort()
    if rng.randrange(7) == 0:
        values.append(rng.choice(values))
    # Some tests may share all loads. Others must still perform a write
    # or read through a volatile pointer, or return a distinct result.
    special = rng.choice(("x", "x", "x", "x", "(++seen, x)", "*p", "(x ^ 5u)",
                          "(++seen, x ^= 1, x)", "(++seen, *p = 1, x)"))
    at = rng.randrange(len(values))
    pairs = [(special if i == at else "x", f"(({ty})({k}))") for i, k in enumerate(values)]
    either = " || ".join(f"{x} == {k}" for x, k in pairs)
    neither = " && ".join(f"{x} != {k}" for x, k in pairs)
    kind = rng.randrange(6)
    if kind == 0:
        body = f"y = {either};"
    elif kind == 1:
        body = f"y = {neither};"
    elif kind == 2:
        body = f"if ({either}) y = 58; else y = 16;"
    elif kind == 3:
        body = f"if ({neither}) y = x + 81u; else y = x ^ 17u;"
    else:
        lines = []
        for i, (x, k) in enumerate(pairs):
            result = i if kind == 4 else 25
            lines.append(f"if ({x} == {k}) {{ y = {result}; goto done; }}")
        body = "\n".join(lines) + "\ny = 58;\ndone:;"
    return f"""static __attribute__((noinline)) unsigned fn_{index}(uint64_t input) {{
    {ty} x = ({ty})input;
    volatile {ty} *p = &x;
    unsigned seen = 0, y;
    {body}
    return y + 71u * seen;
}}""", low


def program(seeds):
    functions, starts = zip(*(generate(seed, i) for i, seed in enumerate(seeds)))
    names = ", ".join(f"fn_{i}" for i in range(len(seeds)))
    return "#include <stdint.h>\n#include <stdio.h>\n" + "\n".join(functions) + f"""
static unsigned (*const fn[])(uint64_t) = {{ {names} }};
static const int starts[] = {{ {", ".join(map(str, starts))} }};
#define INPUTS {INPUTS}
""" + """
int main(void) {
    for (unsigned i = 0; i < sizeof(fn) / sizeof(*fn); ++i) {
        unsigned out[INPUTS];
        for (int j = 0; j < INPUTS; ++j) {
            uint64_t a = (uint64_t)(starts[i] - 150 + j % 512);
            if (j >= 512) a += UINT64_C(1) << ((j % 4) * 16);
            out[j] = fn[i](a);
        }
        if (fwrite(out, sizeof(*out), INPUTS, stdout) != INPUTS) return 1;
    }
    return fflush(stdout) != 0;
}
"""


def verify(seeds, target, expected, actual):
    length = len(seeds) * INPUTS * 4
    if len(expected) != length or len(actual) != length:
        raise ValueError(f"{target} expected {length} bytes, got {len(expected)} from Clang "
                         f"and {len(actual)} from Stogir")
    if expected != actual:
        offset = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
        index, case = divmod(offset // 4, INPUTS)
        seed = seeds[index]
        source, low = generate(seed, index)
        value = low - 150 + case % 512
        if case >= 512:
            value += 1 << (case % 4 * 16)
        part = slice(offset // 4 * 4, offset // 4 * 4 + 4)
        raise ValueError(f"{target} seed {seed}, input {value % 2**64:#x}, "
                         f"Clang bytes {expected[part].hex()}, Stogir bytes {actual[part].hex()}\n{source}")


def check(work, seeds, clang, targets):
    check_batches.compare(work, seeds, clang, targets, program, verify)


if __name__ == "__main__":
    check_batches.run(__doc__, check, "functions", INPUTS)
