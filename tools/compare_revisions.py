#!/usr/bin/env python3
"""Measure function swaps between two Stogir revisions with identical function addresses."""
from pathlib import Path
import shutil

from compare_hybrid import named_groups
from hybrid import digest, link, pad, run, symbols, unique_driver
import sqlite_trials as trials
from stogir_asm import Assembly, SLOT, linked_text, match_symbols, shared_data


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


def symbol_kinds(obj):
    """Include undefined references and distinguish local from exported text."""
    rows = run(["nm", "--format=posix", obj]).decode().splitlines()
    return {fields[0]: fields[1] for fields in map(str.split, rows) if fields}


def revision_layout(assembly, objects):
    """Keep a private helper's slot in both controls when all its calls disappear."""
    sources = [Assembly(asm) for asm in assembly]
    before, after = sources
    sizes = [{n: row[2] for n, row in symbols(obj, names=set(source.blocks)).items()}
             for obj, source in zip(objects, sources)]
    unused = [sorted(other.blocks.keys() - source.blocks.keys())
              for source, other in ((before, after), (after, before))]
    if before.template != after.template:
        after = Assembly(match_symbols(*assembly))
        sources[1] = after
        # Lowering can discover functions and static objects in a different
        # order. Keep the original slots for both controls. A jump table
        # still has to belong to the same function and have the same size.
        if shared_data(before.template) != shared_data(after.template):
            raise ValueError("Jump-table ownership or shared data changed")
        # A symbol absent from one set of bodies might still be a reference
        # to a different definition. Reject that case and all public helpers.
        kinds = [symbol_kinds(obj) for obj in objects]
        for i, missing in enumerate(unused):
            owner = sources[1 - i]
            for name in missing:
                if name in kinds[i] or kinds[1 - i].get(name) != "t" or owner.targets[name]:
                    raise ValueError(f"Cannot retain {name} as an unused private helper")
                sources[i].blocks[name] = owner.blocks[name]
                sources[i].targets[name] = []
                sizes[i][name] = sizes[1 - i][name]
        # Both controls use the original data layout. New private helpers
        # go at the end, where they cannot move existing function slots.
        before.template += b"".join(b"\0" + n.encode() + b"\0" for n in unused[0])
        after.template = before.template
    return Layout(before, after, sizes), sizes, unused


def compare(args, work, driver):
    assembly, objects = [], []
    for label, compiler in (("before", args.cc), ("after", args.candidate)):
        asm = run([compiler, *args.sqlite_flags, "-S", args.sqlite, "-o", "-"])
        obj = work / f"{label}.o"
        run(["as", "--64", "-o", obj], stdin=asm)
        assembly.append(asm)
        objects.append(obj)
    layout, sizes, unused = revision_layout(assembly, objects)
    for label, names in zip(("before", "after"), unused):
        if names:
            print(f"Unused helpers kept in fixed {label} layout", *names, flush=True)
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
    run([args.clang, *args.sqlite_flags, "-c", args.sqlite, "-o", clang])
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
                  unused_helpers=dict(zip(("before", "after"), unused)),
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
