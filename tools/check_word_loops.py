#!/usr/bin/env python3
"""Check generated unsigned loops and targeted word simplifications."""
import random
from functools import partial
from itertools import product

import check_batches
from fuzz_perf import Kernel, generate


SIZES = (0, 1, 7, 8, 13, 15, 16, 17, 30, 31, 32, 33, 64, 79)
SEEDS = (0, 1, 2, 0x80000000, 0xffffffff, 0x935dab43)
WORDS = 201  # result, 100 words of x and 100 words of y
TESTS = ("==", "!=", "<", ">", "<=", ">=")
OUTER = TESTS + ("&", "^", "|", "*")
PAIRS = tuple(product(TESTS, TESTS, OUTER, (False, True),
                      ("y[i]", "seed", "0u", "1u", "4294967295u", "x[i]")))
BOUNDS = tuple(product(TESTS, TESTS, OUTER + ("&&", "||"),
                       (0, 7, 0x7fffffff, 0xfffffffd),
                       ((0, 1), (1, 0), (0, 2), (2, 0), (0, 3), (3, 0))))
GATED = tuple(product(TESTS, TESTS, (False, True), (False, True), (False, True),
                      ("y[i]", "seed", "0u", "1u", "x[i]", "(y[i] + 1u)")))
DEMAND = tuple(product(range(1, 32), ("+", "-", "*", "^", "&", "|"),
                       (0, 1, 2, 3, -1), (False, True), (False, True)))
SHIFT_TESTS = tuple(product(range(1, 32), TESTS, (False, True), (False, True),
                            (None, -2, -1, 0, 1, 2, 0xffffffff), (False, True)))
FIXED = tuple(product(("==", "!="), TESTS, ("&", "*", "|", "^"),
                      (False, True), (False, True), (False, True),
                      (0, 1, 0x7fffffff, 0x80000000, 0xffffffff),
                      ("seed", "(seed + 1u)", "x[i]", "y[i]")))
WRAP = tuple(product(("+", "-", "^"), TESTS, (True, False), (True, False),
                     ("x[i]", "(x[i] | 4u)", "(x[i] ^ y[i])", "seed"),
                     ("y[i]", "seed", "0u", "1u", "2u", "0x7fffffffu",
                      "0x80000000u", "4294967295u", "(x[i] + 1u)"),
                     ("x[i]", "seed", None)))
THRESHOLDS = tuple(product(range(32), TESTS, (False, True), (0, 1, 0xb3570593),
                           (0, 1), ("^", "|", "&", "+", "-", "bit")))
PREFIXES = tuple(product(range(1, 32), TESTS, (False, True), (False, True),
                         (0, 0x80000000, 0xb3570593, 0xffffffff), range(6)))
CARRY = tuple(product(("&", "|", "^"), TESTS, (False, True), (False, True),
                      ("x[i]", "(x[i] & 0x7fffffffu)", "(x[i] | 0x80000000u)"),
                      ("y[i]", "seed", "7u", "0x80000000u", "0xffffffffu",
                       "(y[i] & 0x7fffffffu)", "(y[i] | 0x80000000u)"),
                      (None, "seed", "(x[i] + 1u)")))
PARTITIONS = tuple(product(("&", "|", "^"), ("&", "|", "^"), ("==", "!=", "+", "-"),
                           (False, True), (False, True), ("x[i]", "seed"),
                           ("y[i]", "seed", "0u", "1u", "0x80000000u", "0xffffffffu"),
                           (None, "x[i]", "(y[i] + 1u)")))
SHIFT_PAIRS = tuple(product(range(1, 32), ("<<", ">>"), ("==", "!="),
                            (False, True), ("x[i]", "y[i]", "seed", "(x[i] ^ seed)"),
                            ("single", "same", "shorter", "longer", "zero")))
BIT_FOLDS = tuple(product(("&", "|", "^"), ("&", "|", "^"), (False, True),
                          ("x[i]", "(x[i] - y[i])", "(uint32_t)(x[i] < y[i])",
                           "((uint32_t)(x[i] == seed) ^ (uint32_t)(y[i] != x[i]))"),
                          ("seed", "(seed * 3u)", "0xa555555au", "y[i]"),
                          (0, 1, 5, 16, 30, 31), (0, 1, 7, 16, 30, 31)))
LOW_PRODUCTS = tuple(product((0, 1, 14, 15, 16, 17, 20, 23, 30, 31),
                             ("*", "+", "-", "^", "&", "|"), (0, 1, 16, 31),
                             (False, True), (False, True), (False, True),
                             ("seed", "x[i]", "620666361u", "(y[i] ^ seed)")))
STORE_OPS = ((None, False, None),) + tuple(product(("+", "-", "^", "&", "|", "*"),
                                                 (False, True),
                                                 ("x[i]", "(y[i] ^ seed)", "(x[i] - y[i])", "seed")))
STORE_GATES = tuple(product(STORE_OPS,
                            ("(seed & 1u)", "(seed >> 31)", "(uint32_t)(seed > 1u)",
                             "((seed ^ 5u) & 1u)", "(seed & 3u)", "(seed >> 30)",
                             "(x[i] & 1u)", "(y[i] >> 31)"),
                            (False, True), (False, True), (1, 14, 30)))


def prefix(seed):
    shift, test, swap, flip, c, position = PREFIXES[seed % len(PREFIXES)]
    width = 1 << shift
    lo = c & -width
    hi = lo + width
    n = (lo - 1, lo, lo + 1, lo + width // 2, hi - 1, hi)[position] & 0xffffffff
    x = f"(x[i] + {lo}u)"
    v = f"({c}u ^ {x})" if flip else f"({x} ^ {c}u)"
    a, b = (f"{n}u", x) if swap else (x, f"{n}u")
    return Kernel("map", f"(uint32_t)(({v} >> {shift}) < (uint32_t)({a} {test} {b}))")


def masked_product(seed):
    rng = random.Random(seed)
    x, y = ("x[i]", "y[i]") if rng.randrange(2) else ("y[i]", "x[i]")
    k = rng.choice((0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff, rng.getrandbits(32)))
    if seed % 4 == 0:
        # The equality may pin x. Include order tests where wrapping
        # prevents moving an offset to the other side.
        op = rng.choice(("+", "-", "^"))
        a, b = (x, f"{k}u") if rng.randrange(2) else (f"{k}u", x)
        n = rng.choice((0, 1, k, k + 1, -k, ~k)) & 0xffffffff
        left = f"(uint32_t)(({a} {op} {b}) {rng.choice(('==', '!=', '<', '=='))} {n}u)"
        other = rng.choice((y, "seed", f"(uint32_t)({y} < seed)"))
        right = f"(uint32_t)({other} {rng.choice(TESTS)} {x})"
        combine = rng.choice(("*", "&", "|", "^", "<"))
    elif seed % 4 == 1:
        # One or both factors can be predicates masked by a wider word.
        a = f"(uint32_t)({x} {rng.choice(TESTS)} {y})"
        b = f"(uint32_t)({y} {rng.choice(TESTS)} {x})"
        left = f"({a} & ({x} ^ {k}u))"
        right = rng.choice((b, f"({b} & {y})", f"({y} & 3u)", f"({y} & 1u)"))
        combine = "*"
    else:
        # Put constants, runtime invariants and varying values on either
        # side of a product. Near misses must still consume both streams.
        scale = rng.choice(("seed", "(seed + 1u)", y, f"{k}u"))
        left = f"({x} * {scale})"
        if seed % 4 == 2:
            left = f"({left} - {rng.choice((scale, y, x))})"
            right = rng.choice((scale, x, "seed"))
        else:
            right = rng.choice((f"({y} * {k}u)", f"({k}u * {y})", f"({y} * seed)"))
        combine = "*"
    if rng.randrange(2):
        left, right = right, left
    return Kernel(rng.choice(("map", "sum")), f"({left} {combine} {right})")


def threshold(seed):
    shift, test, swap, base, extra, op = THRESHOLDS[seed % len(THRESHOLDS)]
    # Place the unsigned boundary at a multiple of 2^shift. Vary the
    # low bits alone and then include the first bit that can matter.
    limit = (base << shift) & 0xffffffff
    upper = test in (">", "<=") if not swap else test in ("<", ">=")
    n = (limit - int(upper)) & 0xffffffff
    mask = (1 << (shift + extra)) - 1
    # Center a stream on the boundary. Arithmetic can carry into a
    # significant bit even when the second operand cannot reach it.
    x = f"(x[i] + {limit}u)"
    y = f"((y[i] ^ seed) & {mask}u)"
    if op == "bit":
        bit = "(uint32_t)(seed == 0u)"
        value = f"({x} ^ (y[i] & ({bit} << {shift if extra else 0})))"
    elif op == "&":
        value = f"({x} & ({y} | {0xffffffff ^ mask}u))"
    else:
        value = f"({x} {op} {y})"
    a, b = (f"{n}u", value) if swap else (value, f"{n}u")
    return Kernel("map", f"(uint32_t)({a} {test} {b})")


def selector(seed):
    rng = random.Random(seed)
    x = rng.choice(("x[i]", "y[i]", "(x[i] + seed)"))
    y = rng.choice(("y[i]", "seed", "0x80000002u", "(seed + 1u)"))
    test = f"(uint32_t)({x} {rng.choice(TESTS)} {y})"
    if seed & 1:
        # Include two-bit values to detect accidental boolean conversion.
        bit = rng.choice((f"({x} & 1u)", f"({x} & 2u)", f"({x} & 3u)",
                          f"({x} >> 31)", f"({x} >> 30)", f"({x} & {test})",
                          f"({test} ^ 1u)", f"({test} + 1u)"))
        left, right = bit, rng.choice((y, x, "1845068322u", f"({x} ^ {y})"))
        op = "*"
    else:
        # Equality pins a value on one side of a conjunction. Disjunction
        # can still observe high bits of an arbitrary word on either path.
        n = rng.choice(("0u", "1u", "3u", "0x80000000u", "4294967295u"))
        left = f"(uint32_t)({x} {rng.choice(('==', '!='))} {n})"
        combine = rng.choice(("&", "|", "^", "+", "*", "-"))
        right = rng.choice((f"({x} {combine} {y})", f"({y} {combine} {x})", test))
        op = rng.choice(("&", "&", "&", "|", "*"))
    if rng.randrange(2):
        left, right = right, left
    return Kernel("map", f"({left} {op} {right})")


def kernel(seed, family):
    if family == "store-gates":
        (op, order, rest), gate, flip, swap, shift = STORE_GATES[seed % len(STORE_GATES)]
        x, y = ("x[i]", "y[i]") if flip else ("y[i]", "x[i]")
        part = f"(({x} & seed) * ({y} >> {shift}))"
        value = f"({gate} * {part})" if swap else f"({part} * {gate})"
        if op:
            a, b = (rest, value) if order else (value, rest)
            value = f"({a} {op} {b})"
        return Kernel("map", value)
    if family == "low-products":
        shift, op, right, shared, swap, store, factor = LOW_PRODUCTS[seed % len(LOW_PRODUCTS)]
        x = "(x[i] * y[i])"
        a, b = f"({x} >> {right})", f"(x[i] * {factor})"
        if swap:
            a, b = b, a
        value = f"(({a} {op} {b}) << {shift})"
        if shared:
            value = f"({value} ^ {x})"
        return Kernel("map" if store else "sum", value)
    if family == "bit-folds":
        combine, op, swap, term, mask, left, right = BIT_FOLDS[seed % len(BIT_FOLDS)]
        term = f"({term} << {left})"
        a, b = (mask, term) if swap else (term, mask)
        return Kernel("fold", (combine, "acc", f"(({a} {op} {b}) >> {right})"))
    if family == "partitions":
        f, g, op, swap, flip, x, y, other = PARTITIONS[seed % len(PARTITIONS)]
        a, b = (y, x) if swap else (x, y)
        c, d = (y, other or x) if flip else (other or x, y)
        return Kernel("map", f"(uint32_t)(({a} {f} {b}) {op} ({c} {g} {d}))")
    if family == "shift-pairs":
        k, op, cmp, swap, other, which = SHIFT_PAIRS[seed % len(SHIFT_PAIRS)]
        value = f"(x[i] {op} {k})"
        if which != "single":
            count = {"same": k, "shorter": k - 1, "longer": min(31, k + 1), "zero": 0}[which]
            reverse = ">>" if op == "<<" else "<<"
            value = f"({value} {reverse} {count})"
        a, b = (other, value) if swap else (value, other)
        return Kernel("map", f"(uint32_t)({a} {cmp} {b})")
    if family == "carry":
        op, test, swap, flip, x, y, other = CARRY[seed % len(CARRY)]
        a, b = (y, x) if flip else (x, y)
        pivot = f"({other or a} {op} {b})"
        value = f"({x} + {y})"
        left, right = (pivot, value) if swap else (value, pivot)
        return Kernel("map", f"(uint32_t)({left} {test} {right})")
    if family == "prefixes":
        return prefix(seed)
    if family == "masks":
        return masked_product(seed)
    if family == "thresholds":
        return threshold(seed)
    if family == "wrap":
        op, test, flip, swap, x, y, other = WRAP[seed % len(WRAP)]
        a, b = (y, x) if flip else (x, y)
        value = f"({a} {op} {b})"
        pivot = other or x
        a, b = (pivot, value) if swap else (value, pivot)
        return Kernel("map", f"(uint32_t)({a} {test} {b})")
    if family == "selectors":
        return selector(seed)
    if family == "fixed":
        eq, cmp, op, flip, swap, reverse, n, rhs = FIXED[seed % len(FIXED)]
        a, b = (f"{n}u", "x[i]") if flip else ("x[i]", f"{n}u")
        guard = f"(uint32_t)({a} {eq} {b})"
        a, b = (rhs, "x[i]") if swap else ("x[i]", rhs)
        test = f"(uint32_t)({a} {cmp} {b})"
        x, y = (test, guard) if reverse else (guard, test)
        return Kernel("map", f"({x} {op} {y})")
    if family == "shift-runs":
        rng = random.Random(seed)
        x = rng.choice(("x[i]", "y[i]", "(x[i] + seed)", "(x[i] | y[i])",
                        "(x[i] ^ 0x739abffdu)", "(uint32_t)(x[i] < y[i])"))
        for _ in range(rng.randint(2, 8)):
            op = rng.choice(("<<", ">>"))
            k = rng.choice((0, 1, 2, 3, 4, 7, 8, 15, 16, 30, 31, rng.randrange(32)))
            x = f"((uint32_t){x} {op} {k}u)"
        if seed & 1:
            x = f"({x} & {rng.getrandbits(32)}u)"
        return Kernel("map", x)
    if family == "shift-tests":
        k, op, swap, reverse, delta, same = SHIFT_TESTS[seed % len(SHIFT_TESTS)]
        if delta is None:
            n = 0
        elif delta == 0xffffffff:
            n = delta
        else:
            n = (1 << k) + delta
        x = "x[i]" if same else "y[i]"
        a, b = (f"{n}u", x) if swap else (x, f"{n}u")
        test = f"(uint32_t)({a} {op} {b})"
        other = f"(x[i] >> {k}u)"
        expr = f"({test} > {other})" if reverse else f"({other} < {test})"
        return Kernel("map", f"(uint32_t){expr}")
    if family == "gated":
        a, b, swap, flip, reverse, rhs = GATED[seed % len(GATED)]
        # Include a different operand on one side to catch invalid folds.
        guard = "y[i]" if rhs == "(y[i] + 1u)" else rhs
        x, y = (guard, "x[i]") if swap else ("x[i]", guard)
        test = f"(uint32_t)({x} {a} {y})"
        value = f"({test} * x[i])" if flip else f"(x[i] * {test})"
        left, right = (rhs, value) if reverse else (value, rhs)
        return Kernel("map", f"(uint32_t)({left} {b} {right})")
    if family == "demand":
        k, op, delta, swap, mask = DEMAND[seed % len(DEMAND)]
        c = ((1 << (32 - k)) + delta) & 0xffffffff
        a, b = (f"{c}u", "y[i]") if swap else ("y[i]", f"{c}u")
        expr = f"(x[i] + ({a} {op} {b}))"
        if mask:
            return Kernel("map", f"({expr} & {0xb5a593cf >> k}u)")
        return Kernel("map", f"({expr} << {k}u)")
    if family == "comparisons":
        a, b, op, reverse, rhs = PAIRS[seed % len(PAIRS)]
        left, right = (rhs, "x[i]") if reverse else ("x[i]", rhs)
        return Kernel("map", f"((uint32_t)(x[i] {a} {rhs}) {op} (uint32_t)({left} {b} {right}))")
    if family == "bounds":
        a, b, op, base, (i, j) = BOUNDS[seed % len(BOUNDS)]
        lo, hi = (base + i) & 0xffffffff, (base + j) & 0xffffffff
        cast = "(uint32_t)" if op in TESTS else ""
        return Kernel("map", f"({cast}(x[i] {a} {lo}u) {op} {cast}(x[i] {b} {hi}u))")
    return generate(seed, family)


def program(seeds, family="expressions"):
    kernels = [kernel(seed, family).source(f"fn{i}") for i, seed in enumerate(seeds)]
    names = ", ".join(f"fn{i}" for i in range(len(seeds)))
    sizes = ", ".join(map(str, SIZES))
    values = ", ".join(f"{v}u" for v in SEEDS)
    pattern = ("((i & 1 ? 0x80000000u : 0u) + i / 2 - 5u)"
               if family in ("bounds", "thresholds", "prefixes") else "(a | 1u)")
    return "\n".join(kernels) + f"""
#include <stdio.h>
typedef uint32_t (*Fn)(uint32_t *, const uint32_t *, size_t, uint32_t);
static Fn funcs[] = {{ {names} }};
static const unsigned sizes[] = {{ {sizes} }};
static const uint32_t values[] = {{ {values} }};
#define PATTERN(i, a) {pattern}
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
                    x[i] = t == 0 ? i : t == 1 ? seed : t == 2 ? PATTERN(i, a) :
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
                         f"Stogir bytes {actual[part].hex()}\n{kernel(seeds[index], family).source()}")


def check(work, seeds, clang, targets, family="expressions"):
    check_batches.compare(work, seeds, clang, targets, partial(program, family=family),
                          partial(verify, family=family))


def main():
    check_batches.run(__doc__, check, "loops", len(SEEDS) * len(SIZES),
                      families=("expressions", "pressure", "sums", "comparisons", "bounds",
                                "demand", "fixed", "gated", "shift-tests", "shift-runs",
                                "selectors", "wrap", "thresholds", "prefixes", "masks", "carry",
                                "partitions", "shift-pairs", "bit-folds", "low-products", "store-gates"))


if __name__ == "__main__":
    main()
