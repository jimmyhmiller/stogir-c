#!/usr/bin/env python3
"""Compare byte recurrences and countdowns, including their final positions."""
import random
from functools import partial

import check_batches


SIZES = (*range(18), 31, 32, 33, 63, 64, 65, 127, 128, 129, 251, 252, 253, 254, 255)
# Include both sides of the signed immediate limit for the fourth power.
FACTORS = (2, 3, 5, 6, 7, 9, 10, 14, 18, 31, 33, 53, 63, 127, 143, 201, 215, 216,
           257, 65537, 16777619, 0xfffffff1, 0x8000000000000005)


def name(seed):
    return f"f{seed}" if seed >= 0 else f"fn{-seed}"


def kernel(seed):
    rng = random.Random(seed)
    factor = rng.choice(FACTORS)
    op = rng.choice(("+", "+", "+", "+", "+", "^", "-"))
    sign = rng.choice(("signed", "unsigned"))
    qual = "volatile " if rng.randrange(12) == 0 else ""
    width = rng.choice((64, 64, 64, 64, 32, 16, 8))
    pointer = f"const {qual}{sign} char"

    def update():
        bias = rng.choice((0, 1, -48, 63, 32768, -32768, -32888, rng.randrange(-1024, 1024)))
        term = f"(*p++ + ({bias}))" if bias else "*p++"
        if rng.randrange(6) == 0:
            term = f"({term} ^ x)"
        product = f"x * {factor}ULL" if rng.randrange(2) else f"{factor}ULL * x"
        if op != "-" and rng.randrange(2):
            return f"x = {term} {op} {product};"
        return f"x = {product} {op} {term};"

    code = [f"static U {name(seed)}(const unsigned char *base, unsigned n, U x0) {{",
            f"    {pointer} *p = ({pointer} *)base, *end = p + n;",
            f"    uint{width}_t x = x0;"]
    # Also exercise explicit groups where the terms can depend on earlier values.
    if rng.randrange(3) == 0:
        code.append("    while (end - p >= 4) {")
        code.extend("        " + update() for _ in range(4))
        code.append("    }")
    code.extend(["    while (p < end) " + update(),
                 "    return x ^ ((U)((const volatile unsigned char *)p - base) << 53);",
                 "}"])
    return "\n".join(code)


def countdown(seed):
    rng = random.Random(seed)
    width = rng.choice((8, 16, 32, 32, 64, 64, 64))
    factor = rng.choice((1, 2, 3, 4, 5, 8, 9, 16, 17, 32, 33, 63, 0))
    op = rng.choice(("+", "+", "+", "+", "^", "-"))
    shift = str(rng.randrange(64))

    def update():
        index = rng.choice(("n", "i++", "n", "n", "i++"))
        value = rng.choice((f"p[{index}]", f"p[ids[{index}]]", f"p[ids[{index}]]",
                            f"q[{index}]", f"ids[{index}]", "n"))
        count = rng.choice((shift, shift, shift, "(n & 63)"))
        term = f"((U){value} << {count})"
        if rng.randrange(5) == 0:
            return f"x = (U)x * {factor} {op} {term};"
        return f"x {op}= {term};"

    # Include bodies where the count or control flow can change mid-group.
    guard = rng.choice(("", "if (!(n & 1)) continue;", "if (p[n] < 100u) continue;",
                        "if (p[n] == 17u) break;", "if (n == 12) n = 0;", "", "", "", "", ""))
    step = update()
    body = [f"    while (n--) {{ {guard} {step} }}"]
    if not guard and rng.randrange(3) == 0:
        # Also exercise explicit groups, with and without a common shift.
        group = ["        n--; " + (step if rng.randrange(4) else update()) for _ in range(4)]
        body = ["    while (n >= 4) {", *group, "    }", *body]
    ty = rng.choice(("uint64_t", "unsigned", "unsigned", "unsigned long",
                     "unsigned short", "unsigned char", "int"))
    return "\n".join([
        f"static U {name(seed)}(const unsigned char *p, unsigned len, U start) {{",
        f"    {ty} n = len;",
        "    unsigned i = 0;",
        f"    uint{width}_t x = start;",
        *body,
        "    return x ^ ((U)(unsigned)n << 24) ^ ((U)i << 46);",
        "}"])


def program(seeds, generate=kernel):
    declarations = setup = ""
    if generate is countdown:
        declarations = "static U q[256]; static unsigned ids[256];"
        setup = """
    for (unsigned i = 0; i < 256; ++i) {
        ids[i] = (i * 103) & 255;
        q[i] = (i + 7) * 0xe123456789abcdefULL;
    }"""
    return "\n".join([
        "#include <stdio.h>", "#include <stdint.h>", "typedef uint64_t U;",
        declarations,
        *(generate(s) for s in seeds),
        "typedef U (*Fn)(const unsigned char *, unsigned, U);",
        "static Fn cases[] = {" + ",".join(map(name, seeds)) + "};",
        "static unsigned sizes[] = {" + ",".join(map(str, SIZES)) + "};",
        """
int main(void) {
    unsigned char b[272];
""", setup, """
    for (unsigned j = 0; j < sizeof b; ++j)
        b[j] = (unsigned char)(j * 139 + (j >> 2) + 8);
    for (size_t k = 0; k < sizeof cases / sizeof *cases; ++k) {
        for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
            U seed = 0x84ce1913e0a164d9ULL * (i + 1);
            U v = cases[k](b + (i & 15), sizes[i], seed);
            if (fwrite(&v, sizeof v, 1, stdout) != 1) return 1;
        }
    }
    return 0;
}
"""])


def verify(seeds, target, expected, actual, generate=kernel):
    if expected == actual:
        return
    if len(expected) != len(actual):
        raise SystemExit(f"{target} returned {len(actual)} bytes, expected {len(expected)}")
    at = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
    index, trial = divmod(at // 8, len(SIZES))
    seed = seeds[index]
    raise SystemExit(f"{target} mismatch at seed {seed}, length {SIZES[trial]}\n{generate(seed)}")


def check(work, seeds, clang, targets, family="bytes"):
    generate = countdown if family == "countdowns" else kernel
    check_batches.compare(work, seeds, clang, targets, partial(program, generate=generate),
                          partial(verify, generate=generate))


if __name__ == "__main__":
    check_batches.run(__doc__, check, "loops", len(SIZES), families=("bytes", "countdowns"))
