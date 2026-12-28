#!/usr/bin/env python3
"""Sample the Linux compiler pair recorded by compare_ftlc.py.

Use only a trusted local results file. Its commands are executed again. The
symbol file is used by perf report only. It must match the loaded image of
the original compiler, which is always the one executed by perf record.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import platform
import re
from statistics import median
import struct
import subprocess
import tempfile


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load_image(data):
    """Match all loadable bytes and their mapping, including the first page."""
    if len(data) < 64 or data[:7] != b"\x7fELF\x02\x01\x01":
        raise ValueError("expected a little-endian ELF64 file")
    table, = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    if size != 56 or table < 64 or table + size * count > len(data):
        raise ValueError("invalid ELF program headers")
    # The stripped executable has neither section headers nor a string
    # table. Mask only the section-table metadata in the ELF header.
    data = bytearray(data)
    data[40:48] = bytes(8)
    data[58:64] = bytes(6)
    image = [bytes(data[:64]), bytes(data[table:table + size * count])]
    for i in range(count):
        kind, _, off, _, _, length, memory, _ = struct.unpack_from("<II6Q", data, table + i * size)
        if kind == 1:  # PT_LOAD
            if length > memory or off + length > len(data):
                raise ValueError("invalid ELF load segment")
            image.append(bytes(data[off:off + length]))
    if len(image) == 2:
        raise ValueError("missing ELF load segments")
    return image


def symbol_root(executable, symbols, root):
    if load_image(executable.read_bytes()) != load_image(symbols.read_bytes()):
        raise ValueError(f"{symbols} does not match {executable}")
    target = root / executable.resolve().relative_to("/")
    target.parent.mkdir(parents=True)
    target.symlink_to(symbols.resolve())
    return root


PHASES = ("optimization", "scheduling", "allocation", "selection and emission", "shared backend")


def phase(side, symbol):
    if side == "FTLC":
        name = re.sub(r"\(anonymous\d*\)::", "", symbol)
        if name.startswith("Ftl::IR::"):
            return "optimization"
        if "Ftl::Backend::" in name:
            if re.search(r"Ftl::Backend::(LinearScan|FuncAlloc|LiveRange)\b", name):
                return "allocation"
            return "selection and emission"
        if name.startswith("Ftl::X64::"):
            return "selection and emission"
        return "outside or unresolved"
    if side != "Stogir":
        raise ValueError(side)
    # A target type in a generic specialization does not make its caller
    # an emitter. Use the defining module only.
    name = symbol.split("__", 1)[0]
    if not name.startswith("native-backend."):
        return "outside or unresolved"
    part = name[len("native-backend."):]
    if part.startswith("backend."):
        unit = part.split(".")[1]
        if unit == "schedule":
            return "scheduling"
        if unit in {"alloc", "pressure"}:
            return "allocation"
        if unit in {"select", "emit", "mach", "layout", "passed", "objects", "frames", "locate"}:
            return "selection and emission"
        if unit not in {"cfg", "plans"}:
            return "optimization"
    if part.startswith(("targets.x64.x64.", "targets.x64.peephole.", "x64.target.")):
        return "selection and emission"
    if part.startswith(("inline.", "optimizer.")):
        return "optimization"
    return "shared backend"


def read_report(text, side, executable):
    lost = re.search(r"^# Total Lost Samples:\s*(\d+)", text, re.M)
    if not lost or int(lost[1]):
        raise ValueError(f"missing or incomplete perf samples for {side}")
    cycles = Counter()
    samples = Counter()
    rows = []
    for line in text.splitlines():
        if line.startswith("#") or not line.strip():
            continue
        fields = line.split(None, 5)
        if len(fields) != 6 or not fields[0].isdigit() or not fields[1].isdigit():
            raise ValueError(f"unexpected perf record {line!r}")
        count, period = map(int, fields[:2])
        comm, dso, _, name = fields[2:]
        name = name.strip('" ')
        group = phase(side, name) if dso == executable else "other binaries"
        rows.append([count, period, comm, dso, name, group])
        cycles[group] += period
        samples[group] += count
    backend = sum(cycles[k] for k in PHASES)
    if not backend:
        raise ValueError(f"no attributed backend samples for {side}, check symbols")
    return dict(cycles=cycles, samples=samples, backend_cycles=backend, rows=rows)


def collect(args, data, item, side, work, scratch, symbols):
    command = data["commands"][side]
    cmd = [*command, "-w", *item["src"], "-lm", "-o", str(scratch / side)]
    env = dict(os.environ, **data["environment"])
    env["DEBUGINFOD_URLS"] = ""
    perf = scratch / "cycles.data"
    perf.unlink(missing_ok=True)
    subprocess.run(["taskset", "-c", str(data["cpu"]), "perf", "record", "-q",
                    "-F", str(args.frequency), "-e", "cycles:u", "-o", perf, "--", *cmd],
                   env=env, cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                   timeout=max(data["timeout"], 60), check=True)
    report = ["perf", "report", "-i", perf, "--stdio", "--no-children",
              "--sort", "comm,dso,sym", "-g", "none", "-F", "sample,period,comm,dso,sym"]
    if side == "FTLC":
        report.extend(["--symfs", symbols])
    text = subprocess.check_output(report, env=env, cwd=work, text=True, errors="replace")
    return read_report(text, side, Path(command[0]).resolve().name)


def validate(data, items):
    if data["machine"] != platform.machine() or not data["platform"].startswith("Linux-"):
        raise ValueError("use this machine's Linux comparison results")
    if data["command_suffix"] != ["-w", "{flags}", "{sources}", "-lm", "-o", "{executable}"]:
        raise ValueError("unexpected compile flags")
    for side in ("Stogir", "FTLC"):
        if digest(data["commands"][side][0]) != data["binaries"][side]:
            raise ValueError(f"{side} executable changed, rerun the comparison")
    for item in items:
        sources = {Path(s).name: digest(s) for s in item["src"] if not s.startswith("-")}
        if item.get("failure") or not item.get("same") or not sources or sources != item["source_hashes"]:
            raise ValueError(f"expected a valid paired result and unchanged sources for {item['name']}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--results", type=Path, required=True)
    p.add_argument("--symbols", type=Path, required=True, help="FTLC ELF image with symbols")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--runs", type=int, default=5)
    p.add_argument("--frequency", type=int, default=9000)
    p.add_argument("names", nargs="*", help="exact benchmark names, all by default")
    args = p.parse_args()
    if platform.system() != "Linux" or args.runs < 1 or args.frequency < 1:
        p.error("requires Linux perf and positive counts")
    args.results = args.results.resolve()
    data = json.loads(args.results.read_text())
    items = [i for i in data["results"] if not args.names or i["name"] in args.names]
    if not items or set(args.names) - {i["name"] for i in items}:
        p.error("unknown or empty benchmark selection")
    validate(data, items)
    args.out.mkdir(parents=True, exist_ok=True)
    profile = dict(results_sha256=digest(args.results), symbols_sha256=digest(args.symbols),
                   binaries=data["binaries"], commands=data["commands"], cpu=data["cpu"],
                   event="cycles:u", frequency=args.frequency, runs=args.runs, phases=PHASES,
                   fields=["samples", "period", "command", "dso", "symbol", "phase"], results=[])
    with tempfile.TemporaryDirectory(dir=args.out.resolve()) as directory:
        scratch = Path(directory)
        symbols = symbol_root(Path(data["commands"]["FTLC"][0]), args.symbols, scratch / "symbols")
        for item in items:
            work = args.results.parent / item["name"].replace("/", "-")
            scores = {"Stogir": [], "FTLC": []}
            for i in range(args.runs):
                for side in (list(scores) if i % 2 == 0 else reversed(scores)):
                    scores[side].append(collect(args, data, item, side, work, scratch, symbols))
            mid = {k: median(r["backend_cycles"] for r in v) for k, v in scores.items()}
            print(f"{item['name']:22} {mid['Stogir'] / 1e6:7.1f}M Stogir  "
                  f"{mid['FTLC'] / 1e6:7.1f}M FTLC  {mid['Stogir'] / mid['FTLC']:.3f}x")
            profile["results"].append(dict(name=item["name"], median=mid, scores=scores))
    validate(data, items)
    target = args.out / "profile.json"
    temp = target.with_suffix(".tmp")
    temp.write_text(json.dumps(profile) + "\n")
    temp.replace(target)


if __name__ == "__main__":
    main()
