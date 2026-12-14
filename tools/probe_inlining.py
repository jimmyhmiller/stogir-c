#!/usr/bin/env python3
"""Measure the first retained private helper for equivalent C expression shapes."""
import argparse
import os
from pathlib import Path
import resource
from statistics import median
import tempfile

from bench import STOGIR_CC
from hybrid import run


CALLS = (1, 2, 5, 12)
STEPS = (*range(2, 32, 2), 36, 42, 48, 64, 96)
MODES = ("sequence", "expression", "inline_sequence", "inline_expression")


def generate(calls_list=CALLS, modes=MODES, sizes=STEPS):
    bodies, driver, checks, groups = [], [], [], {}
    for calls in calls_list:
        for mode in modes:
            helpers = groups[calls, mode] = {}
            for steps in sizes:
                name = f"fn_{calls}_{mode}_{steps}"
                helpers[steps] = name
                spec = "static inline" if mode.startswith("inline_") else "static"
                body, expr = [], "x"
                for i in range(steps):
                    expr = f"(({expr} * {3 + 2*i}u) ^ {100 + 11*i}u)"
                    if mode.endswith("sequence"):
                        body.append(f"x = {expr};")
                        expr = "x"
                bodies.append(f"{spec} unsigned {name}(unsigned x) {{ {' '.join(body)} return {expr}; }}")
                sites = f"x = {name}(x); " * calls
                bodies.append(f"unsigned call_{name}(unsigned x) {{ {sites}return x; }}")
                driver.append(f"unsigned call_{name}(unsigned);")
                x = 0x81234567
                for _ in range(calls):
                    for i in range(steps):
                        x = (x * (3 + 2*i) ^ (100 + 11*i)) & 0xffffffff
                checks.append(f"if (call_{name}(0x81234567u) != {x}u) return 1;")
    driver.extend(["int main(void) {", *checks, "return 0;", "}"])
    return "\n".join(bodies), "\n".join(driver), groups


def child_time():
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def measure(work, cc, clang, flags=(), repeat=1):
    obj, exe = work / "probe.o", work / "probe"
    times = []
    for _ in range(repeat):
        before = child_time()
        run([cc, "-O2", "-fno-pie", "-fno-pic", *flags, "-c", work / "probe.c", "-o", obj])
        times.append(1000 * (child_time() - before))
    run([clang, "-no-pie", work / "driver.c", obj, "-o", exe])
    run([exe])
    names = {s.split()[-1] for s in run(["nm", "--defined-only", obj]).decode().splitlines() if s.strip()}
    return names, median(times)


def large(work, args):
    print("steps  compiler  flags  helper  median compile CPU ms")
    for steps in args.large:
        bodies, checks, groups = generate((1,), ("sequence",), (steps,))
        name = groups[1, "sequence"][steps]
        (work / "probe.c").write_text(bodies + "\n")
        (work / "driver.c").write_text(checks + "\n")
        off = ("-fno-inline-functions-called-once",)
        for cc, flags in ((args.cc, ()), (args.cc, off), (args.clang, ())):
            names, ms = measure(work, cc, args.clang, flags, args.repeat)
            state = "retained" if name in names else "removed"
            print(steps, Path(cc).name, flags[0] if flags else "default", state, f"{ms:.2f}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    parser.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    parser.add_argument("--large", nargs="+", type=int, metavar="STEPS",
                        help="time individual single-use helpers at the requested sizes")
    parser.add_argument("--repeat", type=int, default=1, help="compiles per measurement with --large")
    args = parser.parse_args()
    if args.repeat < 1 or (args.large and min(args.large) < 1):
        parser.error("repeat and step counts must be positive")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        if args.large:
            return large(work, args)
        bodies, checks, groups = generate()
        src, driver = work / "probe.c", work / "driver.c"
        src.write_text(bodies + "\n")
        driver.write_text(checks + "\n")
        print("First tested number of multiply/XOR pairs with a retained definition")
        print("A dash means all sampled helpers disappeared.")
        print("compiler  calls", *MODES)
        for cc in (args.cc, args.clang):
            names, _ = measure(work, cc, args.clang)
            for calls in CALLS:
                row = []
                for mode in MODES:
                    retained = [n for n, name in groups[calls, mode].items() if name in names]
                    row.append(retained[0] if retained else "-")
                print(Path(cc).name, calls, *row)


if __name__ == "__main__":
    main()
