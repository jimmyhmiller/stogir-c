#!/usr/bin/env python3
"""Compare compile time for the same table initialized in two orders on Linux."""
import argparse
from pathlib import Path
import random
import shutil
from statistics import median
import subprocess
import tempfile

from bench import STOGIR_CC
from compare_kernel import compile_once


def table(columns, by_column):
    cells = [(r, c) for r in range(4) for c in range(columns)]
    if by_column:
        cells.sort(key=lambda rc: rc[1])
    entries = (f"[{r}][{c}] = {{{(r + 7*c) % 255},{(c + 13*r) % 251}}},\n"
               for r, c in cells)
    return f"const unsigned char data[4][{columns}][2] = {{\n" + "".join(entries) + "};\n"


def measure(directory, compilers, columns, by_column, repeat):
    src = directory / "table.c"
    src.write_text(table(columns, by_column))
    obj = directory / "table.o"
    raw = directory / "table.bin"
    expected = bytes(value for r in range(4) for c in range(columns)
                     for value in ((r + 7*c) % 255, (c + 13*r) % 251))
    times = {label: [] for label in compilers}
    rng = random.Random(1302)
    for trial in range(repeat + 1):
        for label in rng.sample(list(compilers), len(compilers)):
            result = compile_once(directory, [compilers[label], "-O2", "-c", src], obj)
            if trial:
                times[label].append(result["cpu_ms"])
            else:
                subprocess.run(["objcopy", "-O", "binary", "-j", ".rodata", obj, raw], check=True)
                if raw.read_bytes() != expected:
                    raise ValueError(f"{label} emitted incorrect table contents")
    return [median(values) for values in times.values()]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=STOGIR_CC)
    p.add_argument("--before")
    p.add_argument("--clang", default="clang")
    p.add_argument("--repeat", type=int, default=11)
    p.add_argument("--columns", type=int, nargs="+", default=[64, 256, 1024, 2048])
    args = p.parse_args()
    if min(args.repeat, *args.columns) < 1:
        p.error("repeat and columns must be positive")
    compilers = {}
    for label, cmd in (("before", args.before), ("stogir", args.cc), ("clang", args.clang)):
        if cmd:
            exe = shutil.which(str(cmd))
            if not exe:
                p.error(f"cannot find {cmd}")
            compilers[label] = Path(exe).absolute()
    print("columns  order  ", "".join(f"{label:>12}" for label in compilers), " (median CPU ms)")
    with tempfile.TemporaryDirectory() as td:
        for columns in args.columns:
            for order in ("row", "column"):
                values = measure(Path(td), compilers, columns, order == "column", args.repeat)
                print(f"{columns:7}  {order:7}", "".join(f"{v:12.2f}" for v in values))


if __name__ == "__main__":
    main()
