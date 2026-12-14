#!/usr/bin/env python3
"""Compare overlapping integer field accesses across control flow on little-endian targets."""
import random
import struct

import check_batches


VALUES = (0, 1, 0x80ff0081, 0x8000000000000000, 0x1122334455667788, 0xffffffffffffffff)
COUNTS = (0, 1, 2, 3, 6, 13)


def function(seed, name):
    rng = random.Random(seed)
    size = rng.choice((2, 4, 8))
    ty = f"uint{8 * size}_t"
    index = rng.randrange(size)

    def update():
        width = rng.choice([n for n in (1, 2, 4) if n < size])
        off = rng.randint(0, size - width)
        shift = rng.randrange(64)
        if width == 1:
            op = rng.choice(("=", "^=", "+="))
            return f"p[{off}] {op} (unsigned char)(s >> {shift});"
        # A copy through bytes can be unaligned. Avoid casting an
        # unaligned address or violating the effective type of the object.
        tmp = f"uint{8 * width}_t"
        return f"""{{
            {tmp} part;
            __builtin_memcpy(&part, p + {off}, {width});
            part ^= ({tmp})(s >> {shift});
            __builtin_memcpy(p + {off}, &part, {width});
        }}"""

    prefix = update()
    loop = rng.choice((
        f"if (s & 1) {update()} else {update()}",
        f"switch (s & 3) {{ case 2: {update()} case 1: {update()} case 0: {update()} }}",
        f"{update()} if ((s & 3) == 2) continue; {update()}",
        f"if (s & 2) v = ({ty})s; {update()}",
    ))
    return f"""
static uint64_t {name}(uint64_t s, unsigned count) {{
    {ty} v = ({ty})s;
    unsigned char *p = (unsigned char *)&v;
    p[{index}] = (unsigned char)(s >> 16);
    {prefix}
    for (unsigned i = 0; i < count; ++i) {{
        s = s * 1664525ULL + 1013904223ULL + i;
        {loop}
        s ^= (uint64_t)v;
    }}
    p[{index}]++;
    return (uint64_t)v ^ (s << 7);
}}
"""


def program(seeds):
    names = [f"fn{i}" for i in range(len(seeds))]
    bodies = [function(seed, name) for seed, name in zip(seeds, names)]
    values = ", ".join(f"{v}ULL" for v in VALUES)
    counts = ", ".join(map(str, COUNTS))
    return "#include <stdint.h>\n#include <stdio.h>\n" + "".join(bodies) + f"""
static uint64_t (*const fns[])(uint64_t, unsigned) = {{ {", ".join(names)} }};
static const uint64_t values[] = {{ {values} }};
static const unsigned counts[] = {{ {counts} }};
int main(void) {{
    for (unsigned k = 0; k < {len(names)}; ++k) {{
        for (unsigned i = 0; i < {len(VALUES)}; ++i)
            for (unsigned j = 0; j < {len(COUNTS)}; ++j) {{
                uint64_t v = fns[k](values[i], counts[j]);
                if (fwrite(&v, sizeof v, 1, stdout) != 1) return 1;
            }}
    }}
    return 0;
}}
"""


def verify(seeds, name, reference, actual):
    expected = len(seeds) * len(VALUES) * len(COUNTS) * 8
    if len(reference) != expected or len(actual) != expected:
        raise ValueError(f"{name} expected {expected} bytes, got {len(reference)} and {len(actual)}")
    if reference == actual:
        return
    for i, (want, got) in enumerate(zip(struct.iter_unpack("<Q", reference), struct.iter_unpack("<Q", actual))):
        if want != got:
            case, j = divmod(i, len(COUNTS))
            k, v = divmod(case, len(VALUES))
            raise ValueError(f"{name} seed {seeds[k]}, input {VALUES[v]:#x}, count {COUNTS[j]}, "
                             f"expected {want[0]:#x}, got {got[0]:#x}\n{function(seeds[k], 'example')}")


def check(work, seeds, clang, targets):
    check_batches.compare(work, seeds, clang, targets, program, verify)


if __name__ == "__main__":
    check_batches.run(__doc__, check, "functions", len(VALUES) * len(COUNTS))
