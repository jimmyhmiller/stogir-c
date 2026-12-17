#!/usr/bin/env python3
"""Change backend passes or C inlining inside one SQLite function and measure the effect."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
import re

from hybrid import digest, link, pad, run, symbols, unique_driver
import sqlite_trials as trials
from stogir_asm import Assembly, BLOCK, SLOT, functions, linked_text, match_symbols, shared_data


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


def inline_limits(options):
    result = {}
    for spec in options:
        match = re.fullmatch(r"(\*|[A-Za-z_]\w*)=([0-9]+)", spec, re.ASCII)
        if not match or int(match[2]) > 4096:
            raise ValueError("Expected --inline CALLEE=LIMIT or '*=LIMIT' with a limit from 0 to 4096")
        target = "" if match[1] == "*" else match[1]
        limit = int(match[2])
        result[f"{target or '*'}={limit}"] = (target, limit)
    return result


def common_helpers(inputs, name):
    """Keep the union of out-of-line helpers, including unused ones, in every executable."""
    sources = {key: Assembly(match_symbols(inputs["base"], asm)) for key, asm in inputs.items()}
    blocks = {}
    targets = {}
    for source in sources.values():
        if name not in source.blocks:
            raise ValueError(f"Missing caller {name}")
        for n, body in source.blocks.items():
            if n != name and n in blocks and (blocks[n] != body or targets[n] != source.targets[n]):
                raise ValueError(f"Inlining in {name} also changed {n}")
            blocks[n] = body
            targets[n] = source.targets[n]

    # Keep data and jump tables in their baseline positions. We already
    # matched the pooled literals by content, independent of encounter order.
    base = sources["base"]
    shared = shared_data(base.template)
    extra = sorted(blocks.keys() - base.blocks.keys())
    result = {}
    for key, source in sources.items():
        if shared_data(source.template) != shared:
            raise ValueError(f"Inlining in {name} changed shared data or jump-table ownership")
        labels = {n: iter(row) for n, row in source.targets.items()}

        def fill(m):
            if m[2]:
                return next(labels[m[2].decode()])
            n = m[1].decode()
            return source.blocks[name] if n == name else blocks[n]

        result[key] = SLOT.sub(fill, base.template) + b"".join(blocks[n] for n in extra)
    return result, {key: sorted(blocks.keys() - s.blocks.keys()) for key, s in sources.items()}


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


def build(args, work, label, setting):
    asm = work / f"off-{label}.s"
    obj = asm.with_suffix(".o")
    env = os.environ.copy()
    if isinstance(setting, tuple):
        callee, limit = setting
        env.update(DECLARATIVE_SMALL_OF=callee, DECLARATIVE_SMALL_IN=args.function,
                   DECLARATIVE_SMALL=str(limit))
        options = {"callee": callee, "limit": limit}
    else:
        env.update(DECLARATIVE_OFF=str(setting), DECLARATIVE_OFF_FOR=args.function)
        options = {"mask": setting}
    run([args.cc, *args.sqlite_flags, "-S", args.sqlite, "-o", asm], env=env)
    run(["as", "--64", asm, "-o", obj])
    size = symbols(obj, names={args.function})[args.function][2]
    return {**options, "bytes": size, "sha256": digest(obj)}


def place(args, work, order, reserve, label, shift=0, asm=None):
    if asm is None:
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
    if args.move_only and (args.off or args.inline or args.layouts == 1):
        raise ValueError("--move-only needs multiple layouts and no pass or inlining changes")
    if not args.move_only and args.layouts > 4:
        raise ValueError("More than four layouts requires --move-only")
    variants = {"base": 0}
    if args.inline:
        variants.update(inline_limits(args.inline))
    elif not args.move_only:
        variants.update(masks(args.off))
    with ThreadPoolExecutor(args.jobs) as pool:
        rows = dict(zip(variants, pool.map(lambda k: build(args, work, k, variants[k]), variants)))
    unique = {}
    for label, row in rows.items():
        row["representative"] = unique.setdefault(row["sha256"], label)
    print(f"{len(unique)} distinct objects from {len(rows)} builds", flush=True)
    if len(unique) == 1 and not args.move_only:
        raise ValueError("No code changed. Check the function name, compiler version and settings.")
    placements = list(unique.values())
    common = {}
    if args.inline:
        inputs = {k: (work / f"off-{k}.s").read_bytes() for k in placements}
        common, unused = common_helpers(inputs, args.function)
        for label, names in unused.items():
            rows[label]["extra_definitions"] = names
    order = list(functions(common["base"] if common else (work / "off-base.s").read_bytes()))
    driver = unique_driver(driver, set(order), work)
    extra = max(args.offsets) if args.move_only else 0
    reserve = (max(row["bytes"] for row in rows.values()) + extra + 63) & ~63
    paths = {}
    clang_obj = work / "clang.o"
    run([args.clang, *args.sqlite_flags, "-c", args.sqlite, "-o", clang_obj])
    paths["clang"] = work / "clang"
    link(args.clang, driver, [clang_obj], paths["clang"])
    paths["original"] = work / "original"
    run([args.cc, *args.sqlite_flags, "-c", args.sqlite, "-o", work / "original.o"])
    link(args.clang, driver, [work / "original.o"], paths["original"])
    addresses = {}
    linked = {}
    for label in placements:
        obj, start, other = place(args, work, order, reserve, label, asm=common.get(label))
        if label == "base":
            original = start, other
        elif (start, other) != original:
            raise ValueError(f"Setting {label} changed .text outside {args.function}")
        for n in args.offsets:
            exe = work / f"test-{label}-{n}"
            if args.move_only and n:
                obj, _, _ = place(args, work, order, reserve, label, n)
            # A different number of jump-table relocations can move the
            # entire text segment. Reserve room for the ELF headers and
            # dynamic relocations, then verify the linked addresses below.
            link(args.clang, driver, ["-Wl,-Ttext=0x20000", pad(work, 0 if args.move_only else n), obj], exe)
            if args.inline:
                addr, text, syms = linked_text(exe, set(order))
                pos = syms[args.function][1] - addr
                if not 0 <= pos <= len(text) - reserve:
                    raise ValueError(f"Caller slot outside .text in {exe}")
                unchanged = hashlib.sha256(text[:pos] + text[pos + reserve:]).hexdigest()
                if linked.setdefault(n, unchanged) != unchanged:
                    raise ValueError(f"Linked instructions outside {args.function} changed in {exe}")
            else:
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
    elif args.inline:
        print("Positive delta means the inlining change helped.")
        results["linked_other_text_sha256"] = linked
    else:
        print("Positive delta means disabling the selected passes helped.")
    for label in sorted(effects, key=lambda k: -effects[k]["median"]["cpu_ms"]):
        row = effects[label]
        deltas = " ".join(f"{r['cpu_ms']:+.2f}" for r in row["by_layout"])
        print(f"{'inline' if args.inline else 'off'} {label:12}",
              trials.display(row["median"]), "  ms by layout", deltas)
    results.update(function=args.function, reserve=reserve, variants=rows, effects=effects,
                   other_text_sha256=original[1], functions_checked=len(order),
                   addresses={n: table[args.function] for n, table in addresses.items()})
    return results


if __name__ == "__main__":
    p = trials.parser(__doc__, layouts=(1, 2, 4, 8, 16, 32, 64))
    p.add_argument("--function", default="sqlite3VdbeExec", help="exact CIR name")
    setting = p.add_mutually_exclusive_group()
    setting.add_argument("--off", action="append", metavar="BIT[,BIT...]",
                         help="pass number(s) to disable together, repeat for other variants. "
                              "Defaults to trying every bit separately.")
    setting.add_argument("--inline", action="append", metavar="CALLEE=LIMIT",
                         help="change the C inlining limit only in --function. Use '*=0' to "
                              "disable discretionary inlining there. Repeat for other variants.")
    p.add_argument("-j", "--jobs", type=int, default=1, help="parallel variant compilations")
    p.add_argument("--move-only", action="store_true", help="shift just the named function within "
                   "one cache line, keeping its code and all other function addresses fixed")
    trials.experiment(p, compare)
