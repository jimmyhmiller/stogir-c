#!/usr/bin/env python3
"""Compare complete GNU gzip builds on source files and seeded text."""
import argparse
import gzip
import json
import os
from pathlib import Path
import platform
import random
import shutil
from statistics import median
import subprocess
import tempfile

from bench import STOGIR_CC
from bench_programs import corpus
from compare import timed
from compare_o3 import digest, execute, rotate


PROGRAM = "bits deflate gzip inflate trees unlzh unlzw unpack unzip util zip".split()
CASES = [f"{name}.{level}" for name in ("sqlite", "quickjs", "text") for level in ("1", "6", "9", "decode")]
CONFIG = dict(CFLAGS="-O3 -ffp-contract=off", CPPFLAGS="", LDFLAGS="", gl_cv_crc_pclmul="no",
              ac_cv_header_stdckdint_h="no", ac_cv_header_stdcountof_h="no")


def configure(src, build, clang):
    """Prepare one set of generated C files and portability headers for every build."""
    build.mkdir()
    env = dict(os.environ, CC=clang, **CONFIG)
    for cmd in ([src / "configure"], ["make", "-j4"]):
        result = subprocess.run(cmd, cwd=build, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            raise RuntimeError(f"{cmd} failed\n{result.stdout[-3000:].decode(errors='replace')}")
    # Preserve the configured member order and archive boundaries. The
    # preparatory objects and archives never enter the measured links.
    members = subprocess.check_output(["ar", "t", build / "lib/libgzip.a"], text=True).splitlines()
    library = [n for n in members if n.endswith(".o")]
    if "libgzip_a-crc.o" not in library or any("pclmul" in n for n in library):
        raise ValueError("Expected the portable CRC library")
    common = ["-std=gnu23", "-DHAVE_CONFIG_H", "-ffp-contract=off"]
    main = [*common, f"-I{build}", f"-I{src}", f"-I{build}/lib", f"-I{src}/lib"]
    lib = [*common, f"-I{build}/lib", f"-I{src}/lib"]
    units = [(name, src / (name + ".c"), main) for name in PROGRAM]
    units.append(("version", build / "version.c", main))
    for obj in library:
        name = obj[:-2]
        units.append((name, src / "lib" / (name.removeprefix("libgzip_a-") + ".c"), lib))
    if len(set(name for name, _, _ in units)) != len(units):
        raise ValueError("Duplicate object name")
    return units, library


def compile_all(args, work, commands, rng, data):
    units, library = configure(args.sources / "gzip", work / "configured", args.clang)
    data["config_sha256"] = digest((work / "configured/lib/config.h").read_bytes())
    data["sources"] = {name: digest(src.read_bytes()) for name, src, _ in units}
    data["flags"] = {name: flags for name, _, flags in units}
    data["compile"] = {mode: [] for mode in commands}
    data["objects"] = {}
    data["executables"] = {}
    dirs = {m: work / m for m in commands}
    for out in dirs.values():
        out.mkdir()
    for keep, order in rotate(args.builds, rng, tuple(commands)):
        for mode in order:
            total = {"cpu_ms": 0, "wall_ms": 0}
            hashes = {}
            for name, src, flags in units:
                obj = dirs[mode] / (name + ".o")
                _, t = timed([*commands[mode], *flags, "-c", src, "-o", obj])
                for key in total:
                    total[key] += t[key]
                hashes[name] = digest(obj.read_bytes())
            if data["objects"].setdefault(mode, hashes) != hashes:
                raise ValueError(f"{mode} changed object bytes on rebuild")
            if keep:
                data["compile"][mode].append(total)

    paths = {}
    for mode, out in dirs.items():
        for name, members in (("libver.a", ["version.o"]), ("libgzip.a", library)):
            subprocess.run(["ar", "rcs", name, *members], cwd=out, check=True)
        subprocess.run([args.clang, *(n + ".o" for n in PROGRAM), "libver.a", "libgzip.a", "-o", "gzip"],
                       cwd=out, check=True)
        paths[mode] = out / "gzip"
        data["executables"][mode] = digest(paths[mode].read_bytes())
    return paths


def measure(args, work, paths, rng, data):
    inputs = {"sqlite": args.sources / "sqlite/sqlite3.c", "quickjs": args.sources / "quickjs/quickjs.c"}
    if any(case.startswith("text.") for case in args.case):
        inputs["text"], _ = corpus(work)
    data["run"] = {}
    clock = "cycles" if args.counters else "cpu_ms"
    for case in args.case:
        name, level = case.split(".")
        plain = inputs[name]
        source = plain.read_bytes()
        if level == "decode":
            compressed = work / (name + ".gz")
            compressed.write_bytes(subprocess.check_output([paths["clang"], "-n", "-9", "-c", plain]))
            flags = ["-d", "-c", compressed]
        else:
            flags = ["-n", "-" + level, "-c", plain]
        samples = {m: [] for m in paths}
        expected = None
        for keep, order in rotate(args.repeat, rng, tuple(paths)):
            for mode in order:
                output, t = execute([paths[mode], *flags], args.counters)
                if expected is None:
                    expected = output
                    if (output if level == "decode" else gzip.decompress(output)) != source:
                        raise ValueError(f"Reference round trip failed for {case}")
                if output != expected:
                    raise ValueError(f"{mode} produced different bytes for {case}")
                if keep:
                    samples[mode].append(t)
        data["run"][case] = {"input": digest(flags[-1].read_bytes()), "output": digest(expected),
                             "samples": samples}
        times = {m: median(s[clock] for s in v) for m, v in samples.items()}
        print(case, *(f"o3/{m} {times['o3']/t:.4f}" for m, t in times.items() if m != "o3"), flush=True)
        if args.json:
            args.json.write_text(json.dumps(data, indent=2) + "\n")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--previous-o3", help="replace Stogir O2 with an earlier O3 compiler")
    p.add_argument("--sources", required=True, type=Path, help="directory from fetch.py --with-gzip")
    p.add_argument("--case", choices=CASES, action="append")
    p.add_argument("--builds", type=int, default=3)
    p.add_argument("--repeat", type=int, default=6)
    p.add_argument("--counters", action="store_true", help="use macOS time -l for runtime cycles")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    args.sources = args.sources.resolve()
    args.case = args.case or CASES
    if min(args.builds, args.repeat) < 1 or len(set(args.case)) != len(args.case):
        p.error("choose positive repeat counts and list each case at most once")
    if args.counters and platform.system() != "Darwin":
        p.error("--counters requires macOS")
    if not (args.sources / "gzip/configure").is_file():
        p.error("prepare the sources with fetch.py --with-gzip")
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
    for name in ("cc", "clang", "previous_o3"):
        v = getattr(args, name)
        if v:
            path = shutil.which(v)
            if not path:
                p.error(f"cannot find {v}")
            setattr(args, name, os.path.abspath(path))
    commands = {"clang": [args.clang, "-O3"]}
    if args.previous_o3:
        commands["previous"] = [args.previous_o3, "-O3"]
    else:
        commands["o2"] = [args.cc, "-O2"]
    commands["o3"] = [args.cc, "-O3"]
    data = {"platform": platform.platform(), "commands": commands, "configure": CONFIG,
            "compilers": {m: digest(Path(c[0]).read_bytes()) for m, c in commands.items()},
            "versions": {m: subprocess.check_output([c[0], "--version"], text=True).splitlines()[0]
                         for m, c in commands.items()}}
    rng = random.Random("GNU gzip 1.15")
    with tempfile.TemporaryDirectory() as d:
        work = Path(d)
        paths = compile_all(args, work, commands, rng, data)
        times = {m: median(s["cpu_ms"] for s in v) for m, v in data["compile"].items()}
        print(f"{len(data['sources'])} sources, compile CPU speedup {times['clang']/times['o3']:.2f}x",
              flush=True)
        measure(args, work, paths, rng, data)


if __name__ == "__main__":
    main()
