#!/usr/bin/env python3
"""Measure the first retained private helper for equivalent C expression shapes."""
import argparse
import os
from pathlib import Path
import tempfile

from bench import STOGIR_CC
from hybrid import run


CALLS = (1, 2, 5, 12)
STEPS = (*range(2, 32, 2), 36, 42, 48, 64, 96)
MODES = ("sequence", "expression", "inline_sequence", "inline_expression")


def generate():
    bodies, driver, checks, groups = [], [], [], {}
    for calls in CALLS:
        for mode in MODES:
            helpers = groups[calls, mode] = {}
            for steps in STEPS:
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    parser.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    args = parser.parse_args()
    bodies, checks, groups = generate()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        src, driver = work / "probe.c", work / "driver.c"
        src.write_text(bodies + "\n")
        driver.write_text(checks + "\n")
        print("First tested number of multiply/XOR pairs with a retained definition")
        print("A dash means all sampled helpers disappeared.")
        print("compiler  calls", *MODES)
        for cc in (args.cc, args.clang):
            obj, exe = work / "probe.o", work / "probe"
            run([cc, "-O2", "-fno-pie", "-fno-pic", "-c", src, "-o", obj])
            run([args.clang, "-no-pie", driver, obj, "-o", exe])
            run([exe])
            names = {s.split()[-1] for s in run(["nm", "--defined-only", obj]).decode().splitlines() if s.strip()}
            for calls in CALLS:
                row = []
                for mode in MODES:
                    retained = [n for n, name in groups[calls, mode].items() if name in names]
                    row.append(retained[0] if retained else "-")
                print(Path(cc).name, calls, *row)


if __name__ == "__main__":
    main()
