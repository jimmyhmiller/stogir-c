#!/usr/bin/env python3
"""Time C compilation using two configured, built Linux kernel trees.

Run from the compiler checkout, for example with
  taskset -c 3 python3 tools/compare_kernel.py out/linux out/clang --repeat 5
Use two Kbuild output directories for the same kernel source, architecture
and configuration target. Each compiler gets the flags and generated
headers chosen by its own Kbuild probes. No object, dependency file or
kernel postprocessing command in either tree is updated.
"""
import argparse
from contextlib import nullcontext
import hashlib
import json
import multiprocessing
import os
from pathlib import Path
import resource
import shlex
import shutil
import statistics
import subprocess
import tempfile
import time

from bench import STOGIR_CC


DEFAULT = (
    "init/main.o", "kernel/sched/core.o", "mm/slub.o", "fs/file.o",
    "block/blk-core.o", "drivers/tty/tty_io.o", "kernel/panic.o",
    "lib/hexdump.o", "lib/string.o", "net/core/dev.o", "fs/ext4/inode.o",
)


def kbuild_command(tree, name, compiler):
    target = Path(name)
    if target.suffix != ".o" or target.is_absolute() or ".." in target.parts:
        raise ValueError(f"expected a relative object path, got {name}")
    record = tree / target.parent / ("." + target.name + ".cmd")
    with record.open() as stream:
        line = stream.readline()
    key, _, value = line.partition(" := ")
    if key not in ("cmd_" + name, "savedcmd_" + name):
        raise ValueError(f"unrecognized Kbuild command in {record}")
    # Respect quoted definitions but exclude subsequent objtool, genksyms,
    # and other shell commands. Execute only the chosen compiler with argv.
    lex = shlex.shlex(value.replace(r"\#", "#").replace("$$", "$"),
                      posix=True, punctuation_chars=";&|")
    lex.whitespace_split = True
    lex.commenters = ""
    args = []
    for arg in lex:
        if arg in (";", "&", "&&", "||", "|"):
            break
        args.append(arg)
    if len(args) < 4 or "-c" not in args or args.count("-o") != 1:
        raise ValueError(f"{name} has no ordinary C compile command in {tree}")
    out = args.index("-o")
    if args[out + 1:out + 2] != [name]:
        raise ValueError(f"unexpected compilation output for {name} in {tree}")
    del args[out:out + 2]
    flags = []
    it = iter(args[1:])
    for arg in it:
        if arg in ("-MF", "-MT", "-MQ", "-MJ"):
            next(it, None)
        elif arg in ("-MD", "-MMD", "-MP", "-MG") or arg.startswith(
                ("-Wp,-MMD,", "-Wp,-MD,", "-MF", "-MT", "-MQ", "-MJ")):
            continue
        elif arg.startswith(("@", "-save-temps", "-fdump-", "-ftime-trace")):
            raise ValueError(f"unsupported Kbuild option {arg} for {name}")
        else:
            flags.append(arg)
    sources = [tree / arg for arg in flags if not arg.startswith("-") and arg.endswith(".c")]
    if len(sources) != 1 or not sources[0].is_file():
        raise ValueError(f"expected a single existing C source for {name} in {tree}")
    return [compiler, *flags], sources[0].resolve()


def sample_objects(trees, count):
    """Choose a stable subset of common target objects, independent of timings."""
    objects = []
    for cmd in trees[0].rglob(".*.o.cmd"):
        path = cmd.relative_to(trees[0])
        if path.name.endswith(".mod.o.cmd") or path.parts[0] in ("tools", "scripts", "usr"):
            continue
        if not (trees[1] / path).is_file():
            continue
        name = str(path.with_name(path.name[1:-4]))
        try:
            commands = [kbuild_command(t, name, "") for t in trees]
        except ValueError:
            continue
        if commands[0][1] == commands[1][1] and all("-nostdinc" in args for args, _ in commands):
            objects.append(name)
    if not objects or (count is not None and count > len(objects)):
        raise ValueError(f"found only {len(objects)} common kernel C objects")
    objects.sort(key=lambda n: hashlib.sha256(n.encode()).digest())
    return objects[:count]


def compile_once(tree, argv, output):
    output.unlink(missing_ok=True)
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    start = time.perf_counter_ns()
    subprocess.run([*argv, "-o", output], cwd=tree, check=True)
    elapsed = time.perf_counter_ns() - start
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu = after.ru_utime - before.ru_utime + after.ru_stime - before.ru_stime
    with output.open("rb") as stream:
        header = stream.read(20)
    if header[:4] != b"\x7fELF" or header[16:18] != b"\x01\x00":
        raise ValueError(f"{argv[0]} did not produce an ELF relocatable object")
    return dict(cpu_ms=cpu * 1000, wall_ms=elapsed / 1e6, size=output.stat().st_size,
                elf_class=header[4], machine=int.from_bytes(header[18:20], "little"))


def measure(job):
    # A process measures both members of a pair. RUSAGE_CHILDREN would
    # count other workers' compiles if we used a thread pool instead.
    trees, compilers, name, repeats, key, tmp, first = job
    commands, sources = zip(*(kbuild_command(t, name, cc) for t, cc in zip(trees, compilers)))
    if sources[0] != sources[1] and sources[0].read_bytes() != sources[1].read_bytes():
        raise ValueError(f"different C sources for {name}")
    out = Path(tmp) / f"kernel-{os.getpid()}.o"
    samples = [[], []]
    for k in range(repeats + 1):
        pair = [None, None]
        lead = (k + first) % 2
        for j in (lead, 1 - lead):
            pair[j] = compile_once(trees[j], commands[j], out)
            if k:
                samples[j].append(pair[j])
        if any(pair[0][field] != pair[1][field] for field in ("elf_class", "machine")):
            raise ValueError(f"target mismatch for {name}")
    medians = [statistics.median(r[key] for r in group) for group in samples]
    if min(medians) <= 0:
        raise ValueError(f"clock resolution too low to time {name}")
    return dict(name=name, commands=commands, samples=samples, median_ms=medians,
                warmup_first=first, speedup=medians[1] / medians[0])


def pin_worker(cpus, index):
    if cpus:
        with index.get_lock():
            cpu = cpus[index.value % len(cpus)]
            index.value += 1
        os.sched_setaffinity(0, {cpu})


def compare(args):
    trees = [args.stogir_build.resolve(), args.clang_build.resolve()]
    if trees[0] == trees[1]:
        raise ValueError("supply separate Stogir and Clang build trees")
    compilers = []
    report = dict(repeat=args.repeat, metric=args.metric, jobs=args.jobs, builds=[], objects=[])
    configs = []
    for tree, cc in zip(trees, [args.cc, args.clang]):
        path = shutil.which(cc)
        if path is None:
            raise ValueError(f"compiler not found, {cc}")
        compiler = os.path.abspath(path)
        compilers.append(compiler)
        version = subprocess.check_output([compiler, "--version"], text=True).splitlines()[0]
        config = (tree / ".config").read_bytes()
        configs.append(set(config.splitlines()))
        release = (tree / "include/config/kernel.release").read_text().strip()
        report["builds"].append(dict(path=str(tree), compiler=compiler, version=version,
                                     release=release, config_sha256=hashlib.sha256(config).hexdigest()))
        print(f"{version}  Linux {release}  {tree}")
    diff = len(configs[0] ^ configs[1])
    print(f"{diff} differing .config lines across the two builds")
    report["config_line_difference"] = diff
    cpus = sorted(os.sched_getaffinity(0)) if args.pin else []
    if cpus and len(cpus) < args.jobs:
        raise ValueError("need one available CPU per worker for --pin")
    report["worker_cpus"] = cpus[:args.jobs]
    objects = (sample_objects(trees, args.sample) if args.all or args.sample
               else (args.objects or DEFAULT))
    print(f"{len(objects)} objects, {args.jobs} worker(s)")
    key = args.metric + "_ms"
    print(f"Median {args.metric} milliseconds, {args.repeat} alternating pairs after warmup")
    print(f"{'object':40} {'Stogir':>10} {'Clang':>10} {'speedup':>9}")
    with tempfile.TemporaryDirectory() as tmp:
        jobs = ((trees, compilers, name, args.repeat, key, tmp, i % 2)
                for i, name in enumerate(objects))
        if args.jobs == 1 and not args.pin:
            context = nullcontext()
        else:
            context = multiprocessing.Pool(args.jobs, pin_worker,
                                           (cpus[:args.jobs], multiprocessing.Value("i", 0)))
        with context as pool:
            for row in (pool.imap(measure, jobs) if pool else map(measure, jobs)):
                a, b = row["median_ms"]
                print(f"{row['name']:40} {a:10.2f} {b:10.2f} {row['speedup']:8.2f}x", flush=True)
                if not args.json:
                    del row["commands"], row["samples"]
                report["objects"].append(row)
    rows = report["objects"]
    a, b = [sum(row["median_ms"][j] for row in rows) for j in range(2)]
    ratios = [row["speedup"] for row in rows]
    report.update(total_ms=[a, b], total_speedup=b/a, geometric_mean=statistics.geometric_mean(ratios))
    print(f"{'Sum of medians':40} {a:10.2f} {b:10.2f} {b/a:8.2f}x")
    print(f"Geometric mean {report['geometric_mean']:.2f}x, range {min(ratios):.2f}x to "
          f"{max(ratios):.2f}x, Stogir faster in {sum(v > 1 for v in ratios)}/{len(rows)}")
    if args.json:
        with args.json.open("w") as out:
            json.dump(report, out, indent=2)
            out.write("\n")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("stogir_build", type=Path)
    p.add_argument("clang_build", type=Path)
    p.add_argument("objects", nargs="*", help="relative paths such as init/main.o")
    group = p.add_mutually_exclusive_group()
    group.add_argument("--sample", type=int, help="stable sample of N common C objects")
    group.add_argument("--all", action="store_true",
                       help="all common -nostdinc C objects, excluding module metadata, usr, tools and scripts")
    p.add_argument("-j", "--jobs", type=int, default=1, help="independent pairs measured concurrently")
    p.add_argument("--pin", action="store_true",
                   help="use one CPU per worker, from the current taskset in ascending order")
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--metric", choices=("cpu", "wall"), default="cpu")
    p.add_argument("--repeat", type=int, default=5)
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if min(args.repeat, args.jobs) <= 0 or (args.sample is not None and args.sample <= 0):
        p.error("counts must be positive")
    if args.objects and (args.sample or args.all):
        p.error("choose either automatic selection or explicit objects")
    try:
        compare(args)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        p.exit(1, f"{p.prog} failed, {exc}\n")


if __name__ == "__main__":
    main()
