#!/usr/bin/env python3
"""Compare optimized C compilation and execution, rejecting any output mismatch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import statistics
import subprocess
import tempfile
import time

from bench import BENCHMARKS, STOGIR_CC

MODES = ('stogir', 'clang')


def timed(cmd):
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    start = time.perf_counter_ns()
    output = subprocess.check_output(cmd)
    wall_ms = (time.perf_counter_ns() - start) / 1e6
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu_ms = 1000 * (after.ru_utime - before.ru_utime + after.ru_stime - before.ru_stime)
    return output, {'wall_ms': wall_ms, 'cpu_ms': cpu_ms}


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
    return dict(zip(MODES, samples))


def medians(samples, clock):
    return [statistics.median(row[clock] for row in samples[name]) for name in MODES]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default=os.getenv('STOGIR_CC', STOGIR_CC))
    parser.add_argument('--clang', default=os.getenv('CLANG', 'clang'))
    parser.add_argument('--opt', choices=['0', '1', '2', '3'], default='2')
    parser.add_argument('--repeat', type=int, default=7)
    parser.add_argument('--keep', type=Path)
    parser.add_argument('--cpu-time', action='store_true', help='report child CPU time including the assembler')
    parser.add_argument('--json', type=Path, help='save every timed CPU and wall sample and executable hashes')
    args = parser.parse_args()
    if args.repeat < 1:
        parser.error('--repeat must be positive')
    compilers = [args.cc, args.clang]
    versions = [subprocess.check_output([cc, '--version'], text=True).splitlines()[0] for cc in compilers]
    for version in versions:
        print(version)
    clock = 'cpu_ms' if args.cpu_time else 'wall_ms'
    results = {'versions': dict(zip(MODES, versions)), 'opt': args.opt,
               'compilers': dict(zip(MODES, compilers)), 'clock': clock,
               'affinity': sorted(os.sched_getaffinity(0)) if hasattr(os, 'sched_getaffinity') else None,
               'programs': {}}
    kind = 'CPU' if args.cpu_time else 'wall'
    print(f'-O{args.opt}, median {kind} time in ms over {args.repeat} alternating runs after warmup')
    print('             compile (ours/clang)  speedup    run (ours/clang)  time ratio')
    speedups, ratios = [], []
    with tempfile.TemporaryDirectory() as tmp:
        root = (args.keep or Path(tmp)).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, src in BENCHMARKS.items():
            path = root / (name + '.c')
            path.write_text(src)
            exes = [root / f'{name}-{mode}' for mode in MODES]
            commands = [[cc, '-std=c11', '-O' + args.opt, '-c', path, '-o', exe.with_suffix('.o')]
                        for cc, exe in zip(compilers, exes)]
            compile_samples = measure(commands, args.repeat)
            a, b = medians(compile_samples, clock)
            for exe in exes:
                subprocess.check_call([args.clang, exe.with_suffix('.o'), '-lm', '-o', exe])
            run_samples = measure([[exe] for exe in exes], args.repeat, True)
            c, d = medians(run_samples, clock)
            results['programs'][name] = {
                'source': src, 'compile': compile_samples, 'run': run_samples,
                'sha256': {key: hashlib.sha256(exe.read_bytes()).hexdigest()
                           for key, exe in zip(MODES, exes)},
            }
            print(f'{name:12} {a:8.2f} {b:8.2f}   {b/a:6.2f}x   {c:8.2f} {d:8.2f}   {c/d:6.3f}x', flush=True)
            speedups.append(b/a)
            ratios.append(c/d)
    print(f'Geometric mean compile speedup {statistics.geometric_mean(speedups):.2f}x'
          f' and runtime ratio {statistics.geometric_mean(ratios):.3f}x')
    if args.json:
        args.json.write_text(json.dumps(results, indent=2) + '\n')


if __name__ == '__main__':
    main()
