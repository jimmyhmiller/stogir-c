#!/usr/bin/env python3
"""Compare optimized C compilation and execution, rejecting any output mismatch."""
import argparse
import os
from pathlib import Path
import statistics
import subprocess
import tempfile
import time

from bench import BENCHMARKS, STOGIR_CC


def timed(cmd):
    start = time.perf_counter_ns()
    output = subprocess.check_output(cmd)
    return output, (time.perf_counter_ns() - start) / 1e6


def measure(commands, repeats, check_output=False):
    samples = [[], []]
    reference = None
    for i in range(repeats + 1):
        for j in (i % 2, 1 - i % 2):
            output, elapsed = timed(commands[j])
            if check_output:
                if reference is None:
                    reference = output
                if output != reference:
                    raise SystemExit(f'{commands[j]} printed {output!r}, expected {reference!r}')
            if i:
                samples[j].append(elapsed)
    return [statistics.median(s) for s in samples]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default=os.getenv('STOGIR_CC', STOGIR_CC))
    parser.add_argument('--clang', default=os.getenv('CLANG', 'clang'))
    parser.add_argument('--opt', choices=['0', '1', '2', '3'], default='2')
    parser.add_argument('--repeat', type=int, default=7)
    parser.add_argument('--keep', type=Path)
    args = parser.parse_args()
    if args.repeat < 1:
        parser.error('--repeat must be positive')
    compilers = [args.cc, args.clang]
    for cc in compilers:
        print(subprocess.check_output([cc, '--version'], text=True).splitlines()[0])
    print(f'-O{args.opt}, medians in ms over {args.repeat} alternating runs after warmup')
    print('             compile (ours/clang)  speedup    run (ours/clang)  time ratio')
    speedups, ratios = [], []
    with tempfile.TemporaryDirectory() as tmp:
        root = (args.keep or Path(tmp)).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, src in BENCHMARKS.items():
            path = root / (name + '.c')
            path.write_text(src)
            exes = [root / (name + suffix) for suffix in ['-stogir', '-clang']]
            commands = [[cc, '-std=c11', '-O' + args.opt, '-c', path, '-o', exe.with_suffix('.o')]
                        for cc, exe in zip(compilers, exes)]
            a, b = measure(commands, args.repeat)
            for exe in exes:
                subprocess.check_call([args.clang, exe.with_suffix('.o'), '-lm', '-o', exe])
            c, d = measure([[exe] for exe in exes], args.repeat, True)
            print(f'{name:12} {a:8.2f} {b:8.2f}   {b/a:6.2f}x   {c:8.2f} {d:8.2f}   {c/d:6.3f}x', flush=True)
            speedups.append(b/a)
            ratios.append(c/d)
    print(f'Geometric mean compile speedup {statistics.geometric_mean(speedups):.2f}x'
          f' and runtime ratio {statistics.geometric_mean(ratios):.3f}x')


if __name__ == '__main__':
    main()
