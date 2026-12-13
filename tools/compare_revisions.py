#!/usr/bin/env python3
"""Measure function swaps between two Stogir revisions with identical function addresses."""
from pathlib import Path
import re
import shutil

from ablate_sqlite import BLOCK, functions
from compare_hybrid import named_groups
from hybrid import digest, link, pad, run, symbols, unique_driver
import sqlite_trials as trials


# -S encodes instructions as bytes. A jump table outside .text uses local
# labels numbered by byte offset, which can change when any function grows.
LOCAL = re.compile(rb"\.Lstogir_b[0-9]+\b")
DEFINITION = re.compile(rb"^(\.Lstogir_b[0-9]+):", re.M)
SLOT = re.compile(rb"\x00(\w+)\x00|\x01(\w+)\x01")


class Assembly:
    def __init__(self, asm):
        if b"\x00" in asm or b"\x01" in asm:
            raise ValueError("Unexpected control character in assembly")
        self.blocks = functions(asm)
        self.targets = {name: [] for name in self.blocks}
        labels = {}
        for name, block in self.blocks.items():
            for i, label in enumerate(DEFINITION.findall(block)):
                if label in labels:
                    raise ValueError(f"Duplicate local label in {name}")
                labels[label] = (name, f".Lswap_{name}_{i}".encode())

        def replace(match):
            label = match.group()
            if label not in labels:
                raise ValueError(f"Missing jump target {label!r}")
            name, target = labels[label]
            self.targets[name].append(target)
            return b"\x01" + name.encode() + b"\x01"

        data = BLOCK.sub(lambda m: b"\x00" + m[1] + b"\x00", asm)
        self.template = LOCAL.sub(replace, data)
        for name, block in self.blocks.items():
            if any(labels.get(label, (None,))[0] != name for label in LOCAL.findall(block)):
                raise ValueError(f"Non-local branch in {name}")
            self.blocks[name] = LOCAL.sub(lambda m: labels[m[0]][1], block)


class Layout:
    """Give each body enough room for either version and keep all other data fixed."""
    def __init__(self, before, after, sizes):
        if before.template != after.template:
            raise ValueError("Function order, jump-table ownership or shared data changed")
        self.versions = (before, after)
        self.names = set(before.blocks)
        self.reserve = {n: (max(row[n] for row in sizes) + 15) & ~15 for n in self.names}
        self.changed = {n for n in self.names if before.blocks[n] != after.blocks[n]
                        or before.targets[n] != after.targets[n]}

    def render(self, selected):
        if selected - self.names:
            raise ValueError("Unknown function in revision swap")
        targets = {n: iter(self.versions[n in selected].targets[n]) for n in self.names}

        def fill(m):
            if m[2]:
                return next(targets[m[2].decode()])
            name = m[1].decode()
            body = self.versions[name in selected].blocks[name]
            return body + f".org {name}+{self.reserve[name]}, 0x90\n".encode()

        return SLOT.sub(fill, self.versions[0].template)


def linked_text(exe, names):
    """Capture the actual instructions including resolved call displacements."""
    header = run(["objdump", "-h", exe]).decode()
    start = int(next(line.split()[3] for line in header.splitlines()
                     if line.split()[1:2] == [".text"]), 16)
    raw = exe.with_suffix(".bin")
    run(["objcopy", "--only-section=.text", "-O", "binary", exe, raw])
    text = raw.read_bytes()
    raw.unlink()
    return start, text, symbols(exe, names=names)


def check_text(layout, reference, candidate, actual, selected):
    start, base, old = reference
    new_start, changed, new = candidate
    addr, body, table = actual
    if not (start == new_start == addr and len(base) == len(changed) == len(body)):
        raise ValueError("Text address or size changed")
    expected = bytearray(base)
    for name in layout.names:
        pos = old[name][1] - start
        end = pos + layout.reserve[name]
        if not (0 <= pos < end <= len(base)) or new[name][1] != old[name][1]:
            raise ValueError(f"Unexpected move or extent of {name}")
        if table[name] != (new if name in selected else old)[name]:
            raise ValueError(f"Wrong symbol for {name}")
        if name in selected:
            expected[pos:end] = changed[pos:end]
    if body != expected:
        raise ValueError("Linked code outside the chosen function slots changed")


def compare(args, work, driver):
    sources, sizes, objects = [], [], []
    for label, compiler in (("before", args.cc), ("after", args.candidate)):
        asm = run([compiler, "-O2", "-fPIC", "-S", args.sqlite, "-o", "-"])
        source = Assembly(asm)
        obj = work / f"{label}.o"
        run(["as", "--64", "-o", obj], stdin=asm)
        sources.append(source)
        sizes.append({n: row[2] for n, row in symbols(obj, names=set(source.blocks)).items()})
        objects.append(obj)
    layout = Layout(*sources, sizes)
    groups = named_groups(args.group, layout.names)
    if not layout.changed:
        raise ValueError("No function bodies changed")
    print(f"{len(layout.changed)} of {len(layout.names)} functions changed", flush=True)
    for label, chosen in groups.items():
        if not chosen & layout.changed:
            raise ValueError(f"No changes in {label}")
    driver = unique_driver(driver, layout.names, work)
    paths = {"clang": work / "clang"}
    clang = work / "clang.o"
    run([args.clang, "-O2", "-fPIC", "-c", args.sqlite, "-o", clang])
    link(args.clang, driver, [clang], paths["clang"])
    variants = {"before": set(), "after": layout.changed}
    for label, group in groups.items():
        variants[f"add-{label}"] = layout.changed & group
        variants[f"drop-{label}"] = layout.changed - group
    controls, addresses = {}, {}
    for label, selection in variants.items():
        obj = work / f"fixed-{label}.o"
        run(["as", "--64", "-o", obj], stdin=layout.render(selection))
        for n in args.offsets:
            prefix = ["-Wl,-Ttext=0x20000", pad(work, n)]
            exe = work / f"fixed-{label}-{n}"
            link(args.clang, driver, [*prefix, obj], exe)
            text = linked_text(exe, layout.names)
            if label in ("before", "after"):
                # Also measure each ordinary unpadded function layout.
                free = work / f"free-{label}-{n}"
                link(args.clang, driver, [*prefix, objects[label == "after"]], free)
                paths[f"free-{label}/{n}"] = free
                controls.setdefault(n, []).append(text)
                if label == "before":
                    addresses[n] = {k: text[2][k][1] for k in sorted(layout.changed)}
            if label != "before":
                check_text(layout, *controls[n], text, selection)
            paths[f"{label}/{n}"] = exe
    result = trials.measure(args, paths, "clang")
    samples = result["samples"]
    effects = {}
    pairs = {"free": ("free-before", "free-after"), "fixed": ("before", "after")}
    for label in groups:
        pairs[f"add-{label}"] = ("before", f"add-{label}")
        pairs[f"drop-{label}"] = (f"drop-{label}", "after")
    print("Positive values favor the candidate. CPU ms" + (", M cycles, M instructions" if args.perf else ""))
    for label, (a, b) in pairs.items():
        rows = [trials.differences(samples[f"{a}/{n}"], samples[f"{b}/{n}"]) for n in args.offsets]
        effects[label] = {"median": trials.summarize(rows), "by_layout": rows}
        print(f"{label:24}", trials.display(effects[label]["median"]), " ms by layout",
              " ".join(f"{r['cpu_ms']:+.2f}" for r in rows))
    result.update(effects=effects, addresses=addresses, functions_checked=len(layout.names),
                  groups={k: sorted(v) for k, v in groups.items()},
                  compiler_sha256={cc: digest(Path(shutil.which(cc))) for cc in (args.cc, args.candidate)},
                  changed={k: [s[k] for s in sizes] for k in sorted(layout.changed)})
    return result


if __name__ == "__main__":
    parser = trials.parser(__doc__)
    parser.add_argument("--candidate", required=True, help="second stogir-cc executable")
    parser.add_argument("--group", action="append", default=[], metavar="LABEL=FUNC[,FUNC...]",
                        help="apply and remove these bodies together (repeatable)")
    trials.experiment(parser, compare)
