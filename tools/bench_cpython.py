#!/usr/bin/env python3
"""Apples-to-apples CPython 3.12.8 runtime benchmark: stogir-cc -O2 vs Clang -O2 vs GCC -O2."""
import argparse
import os
import statistics
import subprocess
import sys
import tempfile
import time

PAYLOAD = r"""
import ast, collections, os, re, sys, time

def b_fib():
    def fib(n):
        return n if n < 2 else fib(n - 1) + fib(n - 2)
    return fib(30)

def b_dict():
    d = {}
    for i in range(250000):
        d[i] = i * 3 + 1
    s = 0
    for i in range(0, 250000, 2):
        s += d[i]
    for i in range(1, 250000, 2):
        del d[i]
    return s + len(d)

def b_sort():
    a = [(i * 2654435761) & 0xffffffff for i in range(300000)]
    a.sort()
    return a[0] ^ a[-1] ^ a[150000]

def b_bigint():
    x = 1
    for i in range(2, 4000):
        x *= i
    y = pow(3, 80000)
    return (x + y) % 1000000007

def b_str_re():
    s = "The quick brown fox jumps over 12345 lazy dogs in 2026! " * 400
    tot = 0
    pat = re.compile(r"[A-Za-z]+|\d+")
    for _ in range(25):
        toks = pat.findall(s)
        tot += len(toks) + len("-".join(toks[:200]))
    return tot

def b_parse_compile():
    lib = os.path.dirname(ast.__file__)
    paths = [os.path.join(lib, name + ".py") for name in ("argparse", "inspect", "difflib")]
    srcs = [open(p, "r").read() for p in paths]
    tot = 0
    for _ in range(3):
        for p, src in zip(paths, srcs):
            tree = ast.parse(src, p)
            code = compile(tree, p, "exec")
            tot += len(code.co_code)
    return tot

def b_spectral():
    n = 120
    u = [1.0] * n
    def A(i, j):
        return 1.0 / (((i + j) * (i + j + 1) >> 1) + i + 1)
    def Av(v):
        return [sum(A(i, j) * v[j] for j in range(n)) for i in range(n)]
    def Atv(v):
        return [sum(A(j, i) * v[j] for j in range(n)) for i in range(n)]
    for _ in range(4):
        u = Atv(Av(u))
    return round(sum(u), 6)

def b_obj_attr():
    class Vec:
        __slots__ = ("x", "y", "z")
        def __init__(self, x, y, z):
            self.x = x; self.y = y; self.z = z
        def step(self, o):
            self.x += o.x * 0.5
            self.y += o.y * 0.5
            self.z += o.z * 0.5
            return self.x + self.y + self.z
    class Box:
        def __init__(self, v):
            self.v = v
            self.acc = 0.0
        def run(self, other):
            self.acc += self.v.step(other)
    v = Vec(1.0, 2.0, 3.0)
    o = Vec(0.1, -0.2, 0.3)
    b = Box(v)
    for _ in range(200000):
        b.run(o)
    return round(b.acc, 3)

TESTS = [
    ("fib(30)",       b_fib),
    ("dict_250k",     b_dict),
    ("list_sort_300k",b_sort),
    ("bigint_arith",  b_bigint),
    ("str_regex",     b_str_re),
    ("ast_compile",   b_parse_compile),
    ("spectral_fp",   b_spectral),
    ("obj_attr_200k", b_obj_attr),
]

iters = int(sys.argv[1]) if len(sys.argv) > 1 else 5
selected = sys.argv[2] if len(sys.argv) > 2 else None
clock = time.process_time if "--cpu-time" in sys.argv[3:] else time.perf_counter
for name, fn in TESTS:
    if selected and fn.__name__[2:] != selected:
        continue
    # 1 warmup + `iters` measured runs
    chk = fn()
    times = []
    for _ in range(iters):
        t0 = clock()
        c = fn()
        times.append((clock() - t0) * 1000.0)
        assert c == chk
    times.sort()
    med = (times[(len(times) - 1) // 2] + times[len(times) // 2]) / 2
    print(f"{name}\t{med:.2f}\t{chk}")
"""

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stogir", help="CPython executable built with Stogir -O2")
    parser.add_argument("--clang", help="CPython executable built with Clang -O2")
    parser.add_argument("--gcc", help="optional GCC -O2 executable")
    parser.add_argument("--repeat", type=int, default=5)
    parser.add_argument("--rounds", type=int, default=1, help="alternate compiler order between rounds")
    args = parser.parse_args()
    if args.repeat < 1 or args.rounds < 1:
        parser.error("repeat and rounds must be positive")
    if any((args.stogir, args.clang, args.gcc)):
        if not args.stogir or not (args.clang or args.gcc):
            parser.error("supply --stogir and at least one of --clang or --gcc")
        avail = [(label, os.path.abspath(path)) for label, path in (
            ("stogir -O2", args.stogir), ("clang -O2", args.clang), ("gcc -O2", args.gcc)
        ) if path]
    else:
        candidates = [
            ("stogir -O0", "/tmp/cpython-build/python.exe"),
            ("stogir -O2", "/tmp/cpython-o2/python.exe"),
            ("clang -O2",  "/tmp/cpython-clang/python.exe"),
            ("gcc -O2",  "/tmp/cpython-gcc/python.exe"),
        ]
        avail = [(lbl, path) for lbl, path in candidates if os.path.exists(path)]
        if not any(label == "stogir -O2" for label, _ in avail):
            parser.error("supply --stogir and --clang")
    versions = set()
    for label, exe in avail:
        version = subprocess.check_output([exe, "-V"], text=True).strip()
        print(label, version, exe)
        versions.add(version)
    if len(versions) != 1:
        parser.error("CPython versions differ")
    env = dict(os.environ, PYTHONHASHSEED="1")
    with tempfile.NamedTemporaryFile("w", suffix=".py", delete=False) as tf:
        tf.write(PAYLOAD)
        script = tf.name
    try:
        samples = {label: {} for label, _ in avail}
        checks = {}
        for i in range(args.rounds):
            for label, exe in (avail if i % 2 == 0 else reversed(avail)):
                result = subprocess.check_output([exe, script, str(args.repeat)], env=env, text=True)
                for line in result.strip().splitlines():
                    name, ms, chk = line.split("\t")
                    samples[label].setdefault(name, []).append(float(ms))
                    if name in checks and checks[name] != chk:
                        raise RuntimeError(f"Checksum mismatch on {name} for {label}: {chk} != {checks[name]}")
                    checks[name] = chk
        for i in range(9):
            for label, exe in (avail if i % 2 == 0 else reversed(avail)):
                t0 = time.perf_counter()
                subprocess.run([exe, "-c", "import ast, collections, re"], check=True, env=env)
                samples[label].setdefault("startup", []).append((time.perf_counter() - t0) * 1000.0)
        bench_names = [*checks, "startup"]
        results = {label: {name: statistics.median(times) for name, times in measurements.items()}
                   for label, measurements in samples.items()}
        cols = [lbl for lbl, _ in avail]
        header = f"{'Workload':<16} | " + " | ".join(f"{c:>10}" for c in cols)
        if "clang -O2" in results:
            header += " | stogir/clang"
        if "gcc -O2" in results:
            header += " | stogir/gcc"
        print(header)
        print("-" * len(header))
        r_clang, r_gcc = [], []
        for b in bench_names:
            row = f"{b:<16} | " + " | ".join(f"{results[c][b]:>8.1f}ms" for c in cols)
            if "clang -O2" in results:
                rc = results["stogir -O2"][b] / results["clang -O2"][b]
                r_clang.append(rc)
                row += f" | {rc:>11.2f}x"
            if "gcc -O2" in results:
                rg = results["stogir -O2"][b] / results["gcc -O2"][b]
                r_gcc.append(rg)
                row += f" | {rg:>11.2f}x"
            print(row)
        print("-" * len(header))
        parts = []
        if r_clang:
            gm = 1.0
            for x in r_clang: gm *= x
            gm **= (1.0 / len(r_clang))
            parts.append(f"Geomean stogir-O2 / clang-O2 = {gm:.2f}x")
        if r_gcc:
            gm = 1.0
            for x in r_gcc: gm *= x
            gm **= (1.0 / len(r_gcc))
            parts.append(f"Geomean stogir-O2 / gcc-O2 = {gm:.2f}x")
        print("   |   ".join(parts))
    finally:
        os.unlink(script)

if __name__ == "__main__":
    main()
