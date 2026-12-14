#!/usr/bin/env python3
"""Compare byte assembly, including unaligned reads and stores through aliases."""
import random

import check_batches


INPUTS = 32


def name(seed):
    return f"f{seed}" if seed >= 0 else f"fn{-seed}"


def kernel(seed):
    rng = random.Random(seed)
    count = rng.choice((2, 4, 8))
    kind = rng.randrange(10)
    indices = list(range(count))
    positions = list(range(count))
    if rng.randrange(2):
        positions.reverse()
    if kind == 1:
        indices[-1] = indices[0]
    elif kind == 2:
        indices[-1] += 1
    elif kind == 3:
        positions[-1] = positions[0]
    order = rng.sample(range(count), count)
    pivot = rng.randrange(1, count)
    declarations = []
    terms = []
    shift = rng.randrange(8 * (8 - count) + 1) if kind == 4 else 0
    for j, i in enumerate(order):
        if j == pivot and kind == 5:
            declarations.append("    *q = 215;")
        base = "q" if j == pivot and kind == 6 else "p"
        if j == pivot and kind == 7:
            base = "((volatile unsigned char *)p)"
        value = f"{base}[{indices[i]}]"
        if kind != 8:
            declarations.append(f"    uint64_t a{i} = {value};")
            value = f"a{i}"
        if j == pivot and kind == 9:
            value = f"({value} & 0xf3)"
        terms.append(f"((uint64_t){value} << {8 * positions[i] + shift})")
    # Vary the OR tree independently of the order in which the bytes were read.
    while len(terms) > 1:
        j = rng.randrange(len(terms) - 1)
        terms[j:j+2] = [f"({terms[j]} | {terms[j+1]})"]
    return "\n".join([
        f"static uint64_t {name(seed)}(unsigned char *p, unsigned char *q) {{",
        *declarations, f"    return {terms[0]};", "}",
    ])


def program(seeds):
    names = ", ".join(name(s) for s in seeds)
    return "\n".join([
        "#include <stdint.h>", "#include <stdio.h>",
        *(kernel(s) for s in seeds),
        "typedef uint64_t (*Fn)(unsigned char *, unsigned char *);",
        f"static Fn cases[] = {{ {names} }};",
        f"#define INPUTS {INPUTS}",
        """
int main(void) {
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        for (unsigned t = 0; t < INPUTS; ++t) {
            unsigned char data[40];
            for (unsigned j = 0; j < sizeof data; ++j)
                data[j] = (unsigned char)(j * 79 + t * 29 + 0x8d);
            unsigned char *p = data + (t & 15);
            uint64_t v = cases[i](p, p + (t & 8 ? 12 : t & 7));
            if (fwrite(&v, sizeof v, 1, stdout) != 1 ||
                fwrite(data, sizeof data, 1, stdout) != 1) return 1;
        }
    }
    return 0;
}
"""])


def verify(seeds, target, expected, actual):
    if expected == actual:
        return
    if len(expected) != len(actual):
        raise SystemExit(f"{target} returned {len(actual)} bytes, expected {len(expected)}")
    at = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
    index, trial = divmod(at // 48, INPUTS)
    seed = seeds[index]
    raise SystemExit(f"{target} mismatch at seed {seed}, input {trial}\n{kernel(seed)}")


def check(work, seeds, clang, targets):
    check_batches.compare(work, seeds, clang, targets, program, verify)


if __name__ == "__main__":
    check_batches.run(__doc__, check, "decoders", INPUTS)
