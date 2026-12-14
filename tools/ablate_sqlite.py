#!/usr/bin/env python3
"""Turn off selected backend passes inside one SQLite function and measure the effect."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
import re

from hybrid import digest, link, pad, run, symbols, unique_driver
import sqlite_trials as trials


# stogir-cc -S prints the actual encoded bytes, with relocations and local
# labels spelled as GAS directives. Keep each definition and its labels intact.
BLOCK = re.compile(rb'^\.section \.text,"ax",@progbits\n\.balign \d+\n'
                   rb'\.type (\w+), @function\n.*?^\.size \1, [^\n]+\n', re.M | re.S)


def masks(options):
    if not options:
        options = map(str, range(64))
    result = {}
    for spec in options:
        bits = sorted({int(b) for b in spec.split(",")})
        if min(bits) < 0 or max(bits) > 63:
            raise ValueError("Pass numbers must be between 0 and 63")
        # The backend parses DECLARATIVE_OFF as a signed 64-bit integer.
        mask = sum(1 << bit for bit in bits)
        result["+".join(map(str, bits))] = mask - (1 << 64) if 63 in bits else mask
    return result


def functions(asm):
    blocks = {m[1].decode(): m.group() for m in BLOCK.finditer(asm)}
    if not blocks or len(blocks) != asm.count(b", @function\n"):
        raise ValueError("Expected stogir-cc assembly with one .text block per function")
    return blocks


def anchored(asm, order, name, reserve, shift=0):
    blocks = functions(asm)
    if blocks.keys() != set(order):
        raise ValueError("The set of emitted functions changed")
    # Changing the number of compiler-generated symbols can also change the
    # order of *other* functions. Reuse the baseline order in every build.
    slots = iter(order)
    if shift:
        blocks[name] = blocks[name].replace(b"\n.type ", f"\n.fill {shift},1,0x90\n.type ".encode(), 1)
    blocks[name] += f".org {name}+{reserve - shift}, 0x90\n".encode()
    return BLOCK.sub(lambda _: blocks[next(slots)], asm)


def build(args, work, label, mask):
    asm = work / f"off-{label}.s"
    obj = asm.with_suffix(".o")
    env = dict(os.environ, DECLARATIVE_OFF=str(mask), DECLARATIVE_OFF_FOR=args.function)
    run([args.cc, "-O2", "-fPIC", "-S", args.sqlite, "-o", asm], env=env)
    run(["as", "--64", asm, "-o", obj])
    size = symbols(obj, names={args.function})[args.function][2]
    return {"mask": mask, "bytes": size, "sha256": digest(obj)}


def place(args, work, order, reserve, label, shift=0):
    asm = (work / f"off-{label}.s").read_bytes()
    obj = work / f"fixed-{label}-{shift}.o"
    run(["as", "--64", "-o", obj, "-"], stdin=anchored(asm, order, args.function, reserve, shift))
    _, start, length = symbols(obj, names={args.function})[args.function]
    if args.move_only:
        # A direct call's displacement changes with the destination. The
        # input assembly is identical and we check all addresses after link.
        return obj, start, None
    raw = obj.with_suffix(".bin")
    run(["objcopy", "-O", "binary", "--only-section=.text", obj, raw])
    text = raw.read_bytes()
    raw.unlink()
    if length > reserve or start + reserve > len(text):
        raise ValueError(f"Unexpected text bounds for {args.function}")
    other = hashlib.sha256(text[:start] + text[start + reserve:]).hexdigest()
    return obj, start, other


def compare(args, work, driver):
    if args.jobs < 1:
        raise ValueError("Jobs must be positive")
    if args.move_only and (args.off or args.layouts == 1):
        raise ValueError("--move-only needs multiple layouts and no pass masks")
    if not args.move_only and args.layouts > 4:
        raise ValueError("More than four layouts requires --move-only")
    variants = {"base": 0} if args.move_only else {"base": 0, **masks(args.off)}
    with ThreadPoolExecutor(args.jobs) as pool:
        rows = dict(zip(variants, pool.map(lambda k: build(args, work, k, variants[k]), variants)))
    unique = {}
    for label, row in rows.items():
        row["representative"] = unique.setdefault(row["sha256"], label)
    print(f"{len(unique)} distinct objects from {len(rows)} builds", flush=True)
    if len(unique) == 1 and not args.move_only:
        raise ValueError("No code changed. Check the function name, backend version and pass mask.")
    order = list(functions((work / "off-base.s").read_bytes()))
    driver = unique_driver(driver, set(order), work)
    extra = max(args.offsets) if args.move_only else 0
    reserve = (max(row["bytes"] for row in rows.values()) + extra + 63) & ~63
    placements = list(unique.values())
    paths = {}
    clang_obj = work / "clang.o"
    run([args.clang, "-O2", "-fPIC", "-c", args.sqlite, "-o", clang_obj])
    paths["clang"] = work / "clang"
    link(args.clang, driver, [clang_obj], paths["clang"])
    paths["original"] = work / "original"
    run([args.cc, "-O2", "-fPIC", "-c", args.sqlite, "-o", work / "original.o"])
    link(args.clang, driver, [work / "original.o"], paths["original"])
    addresses = {}
    for label in placements:
        obj, start, other = place(args, work, order, reserve, label)
        if label == "base":
            original = start, other
        elif (start, other) != original:
            raise ValueError(f"Pass {label} changed .text outside {args.function}")
        for n in args.offsets:
            exe = work / f"test-{label}-{n}"
            if args.move_only and n:
                obj, _, _ = place(args, work, order, reserve, label, n)
            # A different number of jump-table relocations can move the
            # entire text segment. Reserve room for the ELF headers and
            # dynamic relocations, then verify the linked addresses below.
            link(args.clang, driver, ["-Wl,-Ttext=0x20000", pad(work, 0 if args.move_only else n), obj], exe)
            syms = symbols(exe, names=set(order))
            locations = {name: s[1] for name, s in syms.items()}
            if label == "base":
                addresses[n] = locations
                if args.move_only:
                    expected = dict(addresses[0])
                    expected[args.function] += n
                    if locations != expected:
                        raise ValueError(f"Unexpected function movement in {exe}")
            elif locations != addresses[n]:
                raise ValueError(f"Function addresses changed in {exe}")
            paths[f"{label}/{n}"] = exe
    results = trials.measure(args, paths, "clang")
    samples = results["samples"]
    effects = {}
    for label in placements[1:]:
        values = [trials.differences(samples[f"base/{n}"], samples[f"{label}/{n}"])
                  for n in args.offsets]
        effects[label] = {"median": trials.summarize(values), "by_layout": values}
    print("CPU ms" + (", M cycles, M instructions" if args.perf else ""))
    for control in ("clang", "original"):
        print(f"{control:16}", trials.display(trials.summarize(samples[control])))
    if args.move_only:
        print("Offset  Address      CPU ms" + ("  M cycles    M instr    M branch misses" if args.perf else ""))
        for n in args.offsets:
            row = trials.summarize(samples[f"base/{n}"])
            misses = f"{row['branch-misses']/1e6:10.3f}" if args.perf else ""
            print(f"{n:6} {addresses[n][args.function]:#10x}", trials.display(row), misses)
    else:
        print("Positive delta means disabling the selected passes helped.")
    for label in sorted(effects, key=lambda k: -effects[k]["median"]["cpu_ms"]):
        row = effects[label]
        deltas = " ".join(f"{r['cpu_ms']:+.2f}" for r in row["by_layout"])
        print(f"off {label:12}", trials.display(row["median"]), "  ms by layout", deltas)
    results.update(function=args.function, reserve=reserve, variants=rows, effects=effects,
                   other_text_sha256=original[1], functions_checked=len(order),
                   addresses={n: table[args.function] for n, table in addresses.items()})
    return results


if __name__ == "__main__":
    p = trials.parser(__doc__, layouts=(1, 2, 4, 8, 16, 32, 64))
    p.add_argument("--function", default="sqlite3VdbeExec", help="exact CIR name")
    p.add_argument("--off", action="append", metavar="BIT[,BIT...]",
                   help="pass number(s) to disable together, repeat for other variants. "
                        "Defaults to trying every bit separately.")
    p.add_argument("-j", "--jobs", type=int, default=1, help="parallel variant compilations")
    p.add_argument("--move-only", action="store_true", help="shift just the named function within "
                   "one cache line, keeping its code and all other function addresses fixed")
    trials.experiment(p, compare)
