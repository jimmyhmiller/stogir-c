#!/usr/bin/env python3
"""Compare two builds of the SQLite amalgamation with one speedtest1 driver."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import shlex
import statistics
import subprocess
import tempfile
import time

from bench import STOGIR_CC
from user_counters import parse_counters, perf_command


MODES = ("stogir", "clang")
CONTROLS = {
    "no_vec": ["-fno-vectorize", "-fno-slp-vectorize"],
    "no_unroll": ["-fno-unroll-loops"],
    "neither": ["-fno-vectorize", "-fno-slp-vectorize", "-fno-unroll-loops"],
    "no_inline": ["-fno-inline-functions"],
}


def run(argv, *, env=None):
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    start = time.monotonic()
    p = subprocess.run(argv, text=True, capture_output=True, env=env)
    elapsed = time.monotonic() - start
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    if p.returncode:
        raise SystemExit(f"{shlex.join(map(str, argv))} exited {p.returncode}\n"
                         + p.stdout + p.stderr)
    return {"wall_s": elapsed, "cpu_s": after.ru_utime + after.ru_stime
            - before.ru_utime - before.ru_stime}, p.stdout, p.stderr


def verified(argv, reference):
    sample, output, errors = run(argv)
    hashes = re.findall(r"^Verification Hash:\s+(\d+ [0-9a-fA-F]+)\s*$", output, re.M)
    if len(hashes) != 1 or (reference is not None and hashes[0] != reference):
        raise SystemExit(f"{shlex.join(map(str, argv))} gave {hashes!r}, expected "
                         f"{reference or 'one verification hash'}\n{output[-500:]}\n{errors}")
    return sample, hashes[0], errors


def counters(argv, reference):
    _, _, report = verified(perf_command(argv), reference)
    return parse_counters(report)


def instruction_class(op, operands):
    if op == "lea":
        return op
    if op.startswith("j") and op != "jmp":
        return "conditional jump"
    if "[" in operands:
        base = "rsp" if re.search(r"\[rsp\b", operands) else "other memory"
        if op.startswith("mov"):
            return base + (" store" if "[" in operands.split(",")[0] else " load")
        if op in ("test", "cmp"):
            return base + " compare"
        return base + " arithmetic/other"
    if op in ("movsx", "movzx", "movsxd"):
        return "register extension"
    if op in ("test", "cmp"):
        return "register compare"
    return op


def callgrind_counts(path, exe, symbols=None):
    """Read uncompressed Callgrind Ir counts, excluding shared objects and callees."""
    def resolve(value):
        name = value.strip().split("'")[0]
        if symbols and name.startswith("0x"):
            return symbols.get(int(name, 16), name)
        return name

    counts, functions, calls = Counter(), Counter(), Counter()
    owners = {}
    active = inclusive = False
    name = dest = None
    with path.open() as f:
        for line in f:
            if line.startswith("ob="):
                active = line[3:].strip() == str(exe)
                inclusive = False
            if not active:
                continue
            if line.startswith("fn="):
                name = resolve(line[3:])
            elif line.startswith("cfn="):
                dest = resolve(line[4:])
            elif line.startswith("calls="):
                calls[f"{name} -> {dest}"] += int(line.split()[0][6:])
                inclusive = True
            elif line.startswith("0x"):
                fields = line.split()
                # The row following calls= gives the cost inside the callee.
                # A jump target row has no Ir column.
                if not inclusive and len(fields) == 3:
                    address, _, hits = fields
                    addr = int(address, 16)
                    counts[addr] += int(hits)
                    owners[addr] = name
                    functions[name] += int(hits)
                inclusive = False
    if not counts:
        raise SystemExit(f"No instruction counts for {exe} in {path}")
    return counts, owners, functions, calls


def executed_asm(exe, counts):
    """Map executed PCs, resynchronizing after data embedded in .text."""
    def decode(*bounds):
        _, asm, _ = run(["objdump", "-d", "-z", "-M", "intel", "--no-show-raw-insn",
                         *bounds, exe])
        for line in asm.splitlines():
            match = re.match(r"^\s*([0-9a-f]+):\s+(?:rex\S*\s+)?(\S+)\s*(.*)", line)
            if not match:
                continue
            address, op, operands = match.groups()
            addr = int(address, 16)
            hits = counts.pop(addr, 0)
            if hits:
                yield addr, op, operands, hits

    yield from decode()
    # An inline jump table can send linear disassembly into the middle of
    # the instructions that follow it. Callgrind knows their true addresses.
    for pc in sorted(counts):
        if pc in counts:
            yield from decode(f"--start-address={pc}", f"--stop-address={pc + 256}")


def profile(path, exe, focus=(), *, symbols=None):
    counts, owners, functions, calls = callgrind_counts(path, exe, symbols)
    classes = Counter()
    by_function = {name: Counter() for name in functions}
    instructions = {name: [] for name in focus}
    for addr, op, operands, hits in executed_asm(exe, counts):
        kind = instruction_class(op, operands.split("#")[0])
        name = owners[addr]
        classes[kind] += hits
        by_function[name][kind] += hits
        if name in instructions:
            instructions[name].append([hits, hex(addr), op, operands])
    for rows in instructions.values():
        rows.sort(key=lambda row: int(row[1], 16))
    for addr, hits in counts.items():
        by_function[owners[addr]]["unmatched"] += hits
    classes["unmatched"] = sum(counts.values())
    return {"exclusive": functions, "call_edges": calls, "classes": classes,
            "function_classes": by_function, "weighted_asm": instructions,
            "instructions": sum(functions.values())}


def compare(args, work):
    ccs = dict(zip(MODES, (args.cc, args.clang)))
    versions = {m: run([cc, "--version"])[1].splitlines()[0] for m, cc in ccs.items()}
    if args.controls:
        ccs.update(dict.fromkeys(CONTROLS, args.clang))
    modes = tuple(ccs)
    driver = work / "speedtest1.o"
    run([args.clang, "-O2", "-I", args.sqlite.parent, "-c", args.speedtest, "-o", driver])
    obj = {m: work / f"{m}.o" for m in modes}
    compile_cmd = {m: [cc, "-O2", "-fPIC", *CONTROLS.get(m, ()), "-c", args.sqlite, "-o", obj[m]]
                   for m, cc in ccs.items()}
    test_cmd = {m: [work / m, "--memdb", "--size", str(args.size), "--verify"]
                for m in modes}
    if args.testset:
        for cmd in test_cmd.values():
            cmd.extend(("--testset", args.testset))
    results = {"versions": versions,
               "sources": {str(p): hashlib.sha256(p.read_bytes()).hexdigest()
                           for p in (args.sqlite, args.speedtest, args.sqlite.with_name("sqlite3.h"))},
               "commands": {m: [list(map(str, cmd[m])) for cmd in (compile_cmd, test_cmd)]
                            for m in modes},
               "compile": {m: [] for m in modes}, "run": {m: [] for m in modes}}
    for i in range(args.builds):
        for m in modes[::(-1)**i]:
            sample = run(compile_cmd[m])[0]
            sample["object_bytes"] = obj[m].stat().st_size
            results["compile"][m].append(sample)
            print(f"build {i + 1} {m} {sample}", flush=True)
    for m in modes:
        run([args.clang, driver, obj[m], "-lm", "-ldl", "-pthread", "-o", work / m])
    reference = None
    for i in range(args.repeat + 1):
        for m in modes[::(-1 if i % 2 == 0 else 1)]:
            sample, reference, _ = verified(test_cmd[m], reference)
            if i:
                results["run"][m].append(sample)
    results["verification"] = reference
    print(f"Verified {reference}", flush=True)
    if args.perf:
        # Keep the perf process and its setup time out of the timing samples.
        results["perf"] = {m: [] for m in modes}
        for i in range(args.repeat):
            for m in modes[::(-1)**i]:
                results["perf"][m].append(counters(test_cmd[m], reference))
    if args.callgrind:
        # Detailed attribution compares the original two builds only.
        results["callgrind"] = {}
        for m in MODES:
            path = work / f"{m}.callgrind"
            verified(["valgrind", "--tool=callgrind", "--dump-instr=yes",
                      "--compress-pos=no", "--compress-strings=no",
                      f"--callgrind-out-file={path}", *test_cmd[m]], reference)
            results["callgrind"][m] = profile(path, work / m, args.focus)
    return results


def report(results):
    extra = [m for m in CONTROLS if m in results["run"]]
    print("median                         stogir            clang    stogir/clang",
          *(f"{m:16}" for m in extra))
    for phase in ("compile", "run", "perf"):
        if phase not in results:
            continue
        samples = results[phase]
        for key in samples["clang"][0]:
            a, b = (statistics.median(s[key] for s in samples[m]) for m in MODES)
            ratio = f"{a/b:.3f}" if b else "-"
            controls = [statistics.median(s[key] for s in samples[m]) for m in extra]
            print(f"{phase + ' ' + key:22} {a:16.6f} {b:16.6f} {ratio:>10}",
                  *(f"{v:16.6f}" for v in controls))
    if "callgrind" in results:
        x, y = (results["callgrind"][m] for m in MODES)
        for field in ("exclusive", "classes", "call_edges"):
            print(f"Top {field} differences in the executables by absolute count")
            a, b = x[field], y[field]
            for name in sorted(a.keys() | b.keys(), key=lambda k: (-abs(a[k] - b[k]), k))[:12]:
                print(f"{a[name] - b[name]:+12d} {a[name]:12d} {b[name]:12d} {name}")
        for name in x["weighted_asm"]:
            a, b = (d["function_classes"].get(name, Counter()) for d in (x, y))
            print(f"{name} exclusive instruction differences (Stogir minus Clang)")
            for kind in sorted(a.keys() | b.keys(), key=lambda k: (-abs(a[k] - b[k]), k))[:10]:
                print(f"{a[kind]-b[kind]:+12d} {a[kind]:12d} {b[kind]:12d} {kind}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sqlite", type=Path, required=True, help="sqlite3.c beside sqlite3.h")
    parser.add_argument("--speedtest", type=Path, required=True, help="matching test/speedtest1.c")
    parser.add_argument("--cc", default=os.getenv("STOGIR_CC", STOGIR_CC))
    parser.add_argument("--clang", default=os.getenv("CLANG", "clang"))
    parser.add_argument("--size", type=int, default=10)
    parser.add_argument("--testset")
    parser.add_argument("--builds", type=int, default=1)
    parser.add_argument("--repeat", type=int, default=11)
    parser.add_argument("--perf", action="store_true", help="count Linux user-mode events")
    parser.add_argument("--controls", action="store_true",
                        help="also disable Clang vectorization, unrolling, both, or inlining")
    parser.add_argument("--callgrind", action="store_true", help="analyze x86-64 instructions")
    parser.add_argument("--focus", action="append", default=[], metavar="FUNCTION",
                        help="save annotated assembly and print exclusive counts (repeatable)")
    parser.add_argument("--keep", type=Path, help="keep outputs in a new directory")
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    if args.focus:
        args.callgrind = True
    if min(args.repeat, args.builds, args.size) < 1:
        parser.error("--size, --builds and --repeat must be positive")
    with tempfile.TemporaryDirectory() as tmp:
        work = (args.keep or Path(tmp)).resolve()
        if args.keep:
            work.mkdir(parents=True)
        results = compare(args, work)
        if args.json:
            args.json.write_text(json.dumps(results, indent=2) + "\n")
        report(results)


if __name__ == "__main__":
    main()
