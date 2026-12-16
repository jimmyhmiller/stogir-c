#!/usr/bin/env python3
"""Compare portable FLAC 1.5.0 encoders using the same configuration and PCM."""
import argparse
import json
import os
from pathlib import Path
import platform
import random
import shlex
import shutil
from statistics import median
import subprocess
import tempfile

from bench import STOGIR_CC
from compare import timed
from compare_o3 import digest, execute, rotate

# Link order from the 1.5.0 CLI and its static libraries. Build all the C
# units, including the files guarded by FLAC__NO_ASM in the portable build.
GROUPS = {
    "flac": "analyze decode encode foreign_metadata main local_string_utils utils vorbiscomment",
    "share/utf8": "charset iconvert utf8",
    "share/grabbag": "alloc cuesheet file picture replaygain seektable snprintf",
    "share/getopt": "getopt getopt1",
    "share/replaygain_analysis": "replaygain_analysis",
    "share/replaygain_synthesis": "replaygain_synthesis",
    "libFLAC": """bitmath bitreader bitwriter cpu crc fixed fixed_intrin_sse2 fixed_intrin_ssse3
        fixed_intrin_sse42 fixed_intrin_avx2 float format lpc lpc_intrin_sse2 lpc_intrin_sse41
        lpc_intrin_avx2 lpc_intrin_fma lpc_intrin_neon md5 memory metadata_iterators metadata_object
        stream_decoder stream_encoder stream_encoder_intrin_sse2 stream_encoder_intrin_ssse3
        stream_encoder_intrin_avx2 stream_encoder_framing window""",
}
CONFIG = ["--disable-shared", "--disable-asm-optimizations", "--disable-cpplibs",
          "--disable-ogg", "--disable-examples", "--disable-doxygen-docs"]
RAW = ["--force-raw-format", "--endian=little", "--sign=signed"]
FORMAT = [*RAW, "--channels=2", "--bps=16", "--sample-rate=48000"]


def configure(args, build, result):
    build.mkdir()
    env = dict(os.environ, CC=args.clang, CFLAGS="-O3 -ffp-contract=off", CPPFLAGS="", LDFLAGS="")
    subprocess.run([args.flac / "configure", *CONFIG], env=env, cwd=build,
                   stdout=subprocess.DEVNULL, check=True)
    header = (build / "config.h").read_bytes()
    if b'#define PACKAGE_VERSION "1.5.0"' not in header or b"#define FLAC__NO_ASM 1" not in header:
        raise ValueError("Expected portable FLAC 1.5.0")
    result["config_sha256"] = digest(header)
    make = (build / "src/flac/Makefile").read_text().splitlines()
    iconv = next(line.split("=", 1)[1] for line in make if line.startswith("LIBICONV ="))
    units = []
    for folder, names in GROUPS.items():
        group = folder.split("/")[0]
        src = args.flac / "src" / group
        flags = ["-DHAVE_CONFIG_H", f"-I{build}/src/{group}", f"-I{src}", f"-I{build}",
                 f"-I{src}/include", f"-I{args.flac}/include", "-DFLAC__NO_DLL", "-DFLAC__USE_VISIBILITY_ATTR"]
        if group != "flac":
            flags.append("-DPIC")
        if folder == "share/replaygain_synthesis":
            flags.append(f"-I{src}/replaygain_synthesis/include")
        for name in names.split():
            source = args.flac / "src" / folder / (name + ".c")
            units.append((folder.replace("/", "-") + "-" + name + ".o", source, flags))
    result["sources"] = {name: digest(src.read_bytes()) for name, src, _ in units}
    return units, [*shlex.split(iconv), "-lm", "-lpthread"]


def compare(args, work, commands):
    data = {"platform": platform.platform(), "commands": commands, "configure": CONFIG,
            "input": digest(args.pcm.read_bytes()), "compile": {}, "run": {}, "objects": {},
            "compilers": {m: digest(Path(cmd[0]).read_bytes()) for m, cmd in commands.items()},
            "versions": {m: subprocess.check_output([cmd[0], "--version"], text=True).splitlines()[0]
                         for m, cmd in commands.items()}}
    units, libs = configure(args, work / "config", data)
    rng = random.Random("FLAC 1.5.0")
    programs = {}
    for m in commands:
        (work / m).mkdir()
        data["compile"][m] = []
    for keep, order in rotate(args.builds, rng, tuple(commands)):
        for m in order:
            total = {"cpu_ms": 0, "wall_ms": 0}
            objects = {}
            for name, src, flags in units:
                obj = work / m / name
                _, t = timed([*commands[m], *flags, "-c", src, "-o", obj])
                for k in total:
                    total[k] += t[k]
                objects[name] = digest(obj.read_bytes())
            if data["objects"].setdefault(m, objects) != objects:
                raise ValueError(f"{m} produced different objects on rebuild")
            if keep:
                data["compile"][m].append(total)
    for m in commands:
        programs[m] = work / m / "flac"
        subprocess.run([args.clang, *(work / m / name for name, _, _ in units), *libs,
                        "-o", programs[m]], check=True)
    times = {m: median(x["cpu_ms"] for x in t) for m, t in data["compile"].items()}
    print(f"{len(units)} sources, compile CPU speedup {times['clang']/times['o3']:.2f}x", flush=True)
    metric = "cycles" if args.counters else "cpu_ms"
    for level in args.level:
        samples = {m: [] for m in commands}
        expected = None
        for keep, order in rotate(args.repeat, rng, tuple(commands)):
            for m in order:
                out = work / "encoded.flac"
                out.unlink(missing_ok=True)
                _, t = execute([programs[m], *FORMAT, f"-{level}", "-s", "-f", "-o", out, args.pcm],
                               args.counters)
                checksum = digest(out.read_bytes())
                if expected is None:
                    expected = checksum
                    decoded = work / "decoded.pcm"
                    subprocess.run([programs["clang"], "-d", *RAW, "-s", "-f", "-o", decoded, out],
                                   check=True)
                    if digest(decoded.read_bytes()) != data["input"]:
                        raise ValueError(f"FLAC -{level} did not round-trip")
                if expected != checksum:
                    raise ValueError(f"FLAC -{level} output differs for {m}")
                if keep:
                    samples[m].append(t)
        times = {m: median(x[metric] for x in records) for m, records in samples.items()}
        print(f"FLAC -{level}", *(f"o3/{m} {times['o3']/t:.4f}" for m, t in times.items() if m != "o3"),
              flush=True)
        data["run"][str(level)] = {"output": expected, "samples": samples}
        if args.json:
            args.json.write_text(json.dumps(data, indent=2) + "\n")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--flac", type=Path, required=True, help="unconfigured FLAC 1.5.0 source directory")
    p.add_argument("--pcm", type=Path, required=True, help="signed stereo 16-bit little-endian PCM, 48 kHz")
    p.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    p.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    p.add_argument("--previous-o3", help="compare against an older O3 build instead of Stogir O2")
    p.add_argument("--level", type=int, choices=range(9), action="append")
    p.add_argument("--builds", type=int, default=3)
    p.add_argument("--repeat", type=int, default=6)
    p.add_argument("--counters", action="store_true", help="use macOS cycle counts for runtime")
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    args.flac = args.flac.resolve()
    args.pcm = args.pcm.resolve()
    args.level = args.level or [0, 5, 8]
    if not args.pcm.is_file() or not args.pcm.stat().st_size or args.pcm.stat().st_size % 4:
        p.error("expected one or more complete stereo sample pairs")
    if min(args.repeat, args.builds) <= 0 or len(set(args.level)) != len(args.level):
        p.error("choose positive repeat counts and list each level once")
    if args.counters and platform.system() != "Darwin":
        p.error("--counters requires macOS")
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
    for name in ("cc", "clang", "previous_o3"):
        value = getattr(args, name)
        if value:
            path = shutil.which(value)
            if not path:
                p.error(f"cannot find {value}")
            setattr(args, name, os.path.abspath(path))
    commands = {"clang": [args.clang, "-O3"]}
    if args.previous_o3:
        commands["previous"] = [args.previous_o3, "-O3"]
    else:
        commands["o2"] = [args.cc, "-O2"]
    commands["o3"] = [args.cc, "-O3"]
    for cmd in commands.values():
        cmd.append("-ffp-contract=off")
    with tempfile.TemporaryDirectory() as tmp:
        compare(args, Path(tmp), commands)


if __name__ == "__main__":
    main()
