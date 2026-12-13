#!/usr/bin/env python3
"""Run a reproducible subset of gcc.c-torture against a local GCC on Linux.

This driver compiles compile/*.c and runs the self-checking execute/*.c and
execute/ieee/*.c tests. It uses unconditional dg-options and additional-options.
It does not implement DejaGNU target selectors, expected diagnostics or scans
of generated assembly. It reports reference failures separately and never
counts them as passes. Only run with trusted test sources.
"""

import argparse
import concurrent.futures
import fnmatch
import json
import os
import re
import shlex
import shutil
import signal
import subprocess
import tempfile
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
OPTIONS = re.compile(r'dg-(?:additional-)?options\s+"([^"]+)"\s*}')
LIMITS = ["prlimit", "--core=0", "--as=1600000000", "--fsize=40000000", "--cpu=12", "--"]


def run(command, cwd, seconds):
    # A compiler driver can leave an assembler or linker behind on timeout.
    with (cwd / "output").open("w+b") as log:
        proc = subprocess.Popen(
            LIMITS + command, cwd=cwd, start_new_session=True, stdin=subprocess.DEVNULL,
            stdout=log, stderr=subprocess.STDOUT, env={**os.environ, "TMPDIR": str(cwd)},
        )
        try:
            status = proc.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            proc.wait()
            return "timeout", f"Exceeded {seconds}s wall time"
        if status:
            log.seek(0)
            return status, log.read(8192).decode("utf-8", errors="replace").strip()
    return 0, ""


def check(path, config):
    name = str(path.relative_to(config.suite))
    execute = name.startswith("execute/")
    flags = ["-std=gnu17", f"-O{config.opt}", "-w",
             "-Wno-implicit-function-declaration", "-Wno-int-conversion"]
    arm64 = config.arch == "arm64"
    if not arm64:
        flags.append(f"-m{config.bits}")
    if config.sysroot:
        flags.append(f"--sysroot={config.sysroot}")
    for option in OPTIONS.findall(path.read_text(errors="replace")):
        flags.extend(shlex.split(option))
    if not execute:
        flags.append("-c")
    flags.extend([str(path), "-o", "test"])
    if execute:
        flags.extend(["-lm", "-latomic"])

    for prefix, cc in (("reference-", config.reference), ("", config.cc)):
        # A successful candidate must have created its own executable.
        with tempfile.TemporaryDirectory() as work:
            directory = Path(work)
            stage = "compile"
            target = ["--target=aarch64-unknown-linux-gnu"] if arm64 and not prefix else []
            command = [cc, *target, *flags]
            status, diagnostic = run(command, directory, 65)
            if not status and not (directory / "test").is_file():
                status, diagnostic = "missing-output", "compiler produced no output"
            if not status and execute:
                stage = "run"
                runner = []
                if arm64:
                    root = config.sysroot or Path("/")
                    multiarch = root / "usr/aarch64-linux-gnu"
                    runner = ["qemu-aarch64", "-L", str(multiarch if multiarch.is_dir() else root)]
                status, diagnostic = run([*runner, "./test"], directory, 35)
            if status:
                return dict(test=name, status=prefix + stage, code=status,
                            command=command, diagnostic=diagnostic)
    return dict(test=name, status="pass")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("suite", type=Path, help="path to gcc/testsuite/gcc.c-torture")
    parser.add_argument("--cc", default=os.environ.get("STOGIR_CC", str(ROOT / "out/bin/stogir-cc")))
    parser.add_argument("--reference")
    parser.add_argument("--arch", choices=("x86", "arm64"), default="x86")
    parser.add_argument("--sysroot", type=Path)
    parser.add_argument("--bits", default=64, choices=(32, 64), type=int)
    parser.add_argument("-O", "--opt", default=2, choices=range(4), type=int)
    parser.add_argument("-j", "--jobs", default=min(8, os.cpu_count() or 1), type=int)
    parser.add_argument("--match", action="append", help="repeatable glob, e.g. 'execute/pr123*.c'")
    parser.add_argument("--json", type=Path, help="write results, commands and failure diagnostics")
    args = parser.parse_args()
    if args.arch == "arm64":
        if args.bits != 64:
            parser.error("--arch arm64 requires --bits 64")
        if not shutil.which("qemu-aarch64"):
            parser.error("qemu-aarch64 is required for arm64")
    if not args.reference:
        args.reference = "aarch64-linux-gnu-gcc" if args.arch == "arm64" else "gcc"
    if args.sysroot:
        args.sysroot = args.sysroot.resolve()
    if not shutil.which("prlimit"):
        parser.error("requires prlimit from util-linux")
    for key in ("cc", "reference"):
        found = shutil.which(getattr(args, key))
        if not found:
            parser.error(f"compiler not found: {getattr(args, key)}")
        setattr(args, key, str(Path(found).absolute()))
    args.suite = args.suite.resolve()
    cases = [p for group in ("execute", "execute/ieee", "compile")
             for p in sorted((args.suite / group).glob("*.c"))
             if not args.match or any(fnmatch.fnmatchcase(str(p.relative_to(args.suite)), g)
                                      for g in args.match)]
    if not cases or args.jobs < 1:
        parser.error("check the suite path, test selection and job count")

    counts = Counter()
    results = []
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for result in pool.map(lambda path: check(path, args), cases):
            results.append(result)
            status = result["status"]
            counts[status] += 1
            if status != "pass":
                detail = result["diagnostic"].replace(str(args.suite) + "/", "")
                print(status, result["test"], result["code"], detail[:160].replace("\n", " "), flush=True)
            if len(results) % 250 == 0:
                print(f"{len(results)}/{len(cases)}", dict(counts), flush=True)
    print(f"{len(cases)} cases", dict(counts))
    if args.json:
        report = dict(cc=args.cc, reference=args.reference, suite=str(args.suite),
                      arch=args.arch, bits=args.bits, opt=args.opt, counts=counts, results=results)
        args.json.write_text(json.dumps(report, indent=2) + "\n")
    if not counts["pass"] and not counts["compile"] and not counts["run"]:
        parser.error("no reference tests succeeded")
    return int(bool(counts["compile"] or counts["run"]))


if __name__ == "__main__":
    raise SystemExit(main())
