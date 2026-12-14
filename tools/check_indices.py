"""Exercise loops storing expressions that depend on the induction variable."""
from itertools import product

import check_batches


CASES = tuple(product(("int", "unsigned", "long long", "unsigned long long", "mixed"),
                      ("for", "while", "do"), ("++i", "i += 1"),
                      ("(U)i", "(U)i ^ s[i]", "s[i] - (U)i", "(U)i * (s[i] + 2u)",
                       "(U)i * (U)i", "((U)i << 9) | (s[i] >> 5)",
                       "(U)((U)i <= s[i])", "((U)i - s[i]) * ((U)i & 1u)",
                       "((U)i ^ k) + s[i]", "s[i] * (U)((U)i > k)",
                       "(s[i] + (U)i) ^ d[i]", "((U)i & k) * (d[i] >> 9)",
                       "(U)(i < k)", "d[i] ^ (U)(s[i] == i)"),
                      ("=", "^=")))
SIZES = (0, 1, 7, 8, 9, 15, 16, 17, 31, 32, 33, 47, 48, 49, 63, 64, 65)
DIST = (-17, -1, 0, 1, 3, 7, 8, 15, 16, 17, 72)
WORDS = 192
SAMPLES = len(SIZES) * len(DIST)


def source(seed):
    ty, kind, step, rhs, op = CASES[seed % len(CASES)]
    index, bound = ("long long", "int") if ty == "mixed" else (ty, ty)
    start = "from" if ty.startswith("unsigned") else "from - 5"
    assignment = f"d[i] {op} ({rhs});"
    body = f"{{ {assignment} {step}; }}"
    if kind == "for":
        loop = f"for (; i < end; {step}) {assignment}"
    elif kind == "do":
        loop = f"do {body} while (i < end);"
    else:
        loop = f"while (i < end) {body}"
    return f"""
__attribute__((noinline)) static U f{seed}(U *d, const U *s, int from, int n, U k) {{
    {index} i = {start};
    {bound} end = i + n;
    {loop}
    return (U)i;
}}
"""


def program(seeds):
    funcs = ", ".join(f"f{i}" for i in seeds)
    return """#include <stdio.h>
typedef unsigned U;
""" + "".join(map(source, seeds)) + f"""
typedef U (*Fn)(U *,const U *,int,int,U);
static Fn table[] = {{ {funcs} }};
static const int dist[] = {{ {", ".join(map(str, DIST))} }};
static const int sizes[] = {{ {", ".join(map(str, SIZES))} }};
int main(void) {{
    U data[{WORDS}];
    for (int fn = 0; fn < {len(seeds)}; fn++) {{
        for (int i = 0; i < {len(DIST)}; ++i) {{
            for (int j = 0; j < {len(SIZES)}; ++j) {{
                U x = i * 1337u + j + 7u;
                for (int q = 0; q < {WORDS}; q++) {{
                    x = x * 1664525u + 1013904223u;
                    data[q] = x;
                }}
                U r = table[fn](data + 32 + dist[i], data + 32,
                                (i + j) % 9, sizes[j], j % 3 ? x : 3u);
                fwrite(&r, sizeof r, 1, stdout);
                fwrite(data, sizeof data, 1, stdout);
            }}
        }}
    }}
}}
"""


def verify(seeds, target, expected, actual):
    size = len(seeds) * SAMPLES * (WORDS + 1) * 4
    if len(expected) != size:
        raise ValueError(f"Clang output size {len(expected)}, expected {size}")
    if len(expected) != len(actual):
        raise ValueError(f"{target} output size {len(actual)}, expected {len(expected)}")
    if expected != actual:
        pos = next(i for i, pair in enumerate(zip(expected, actual)) if pair[0] != pair[1])
        sample, word = divmod(pos // 4, WORDS + 1)
        index, rest = divmod(sample, SAMPLES)
        i, j = divmod(rest, len(SIZES))
        seed = seeds[index]
        raise ValueError(f"{target} seed {seed}, distance {DIST[i]}, n={SIZES[j]}, "
                         f"word {word}\n{source(seed)}")


def check(work, seeds, clang, targets):
    check_batches.compare(work, seeds, clang, targets, program, verify)


if __name__ == "__main__":
    check_batches.run(__doc__, check, "loops", SAMPLES)
