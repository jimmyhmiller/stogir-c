#!/usr/bin/env python3
"""Measure both directions of a function swap in SQLite, with fixed code placement."""
from bisect import bisect_left
import json
from pathlib import Path
import re

from compare_sqlite import DEFAULT_FLAGS, MODES, callgrind_counts, verified
from hybrid import Exchange, digest, link, run
import sqlite_trials as trials


def named_groups(specs, functions, *, kind="function"):
    result = {}
    for spec in specs:
        label, sep, values = spec.partition("=")
        names = {n.strip() for n in values.split(",")}
        if not sep or not re.fullmatch(r"[a-zA-Z0-9_-]+", label) or label in result or label == "base":
            unit = kind.upper()
            raise ValueError(f"Expected a unique group LABEL={unit}[,{unit}...]: {spec}")
        if names - functions:
            raise ValueError(f"Unknown {kind}s: {sorted(names - functions)}")
        result[label] = names
    return result


def groups(args, functions):
    result = named_groups(args.group, functions)
    if args.cover and not args.profile:
        raise ValueError("--cover requires a profile")
    if args.profile:
        profile = json.loads(args.profile.read_text())
        if not isinstance(profile, dict) or "callgrind" not in profile:
            raise ValueError("Use --callgrind when collecting the SQLite profile")
        try:
            sources = profile["sources"].values()
            commands = [profile["commands"][m][1][1:] for m in MODES]
            a, b = (profile["callgrind"][m]["exclusive"] for m in MODES)
        except (KeyError, TypeError, AttributeError, IndexError) as exc:
            raise ValueError("Incomplete SQLite profile") from exc
        if any(digest(p) not in sources for p in
               (args.sqlite, args.sqlite.with_suffix(".h"), args.speedtest)):
            raise ValueError("Regenerate the profile from the same SQLite sources and driver")
        if any(cmd != trials.workload(args) for cmd in commands):
            raise ValueError("Profile and experiment workloads differ. Check --size and --testset.")
        if profile.get("sqlite_flags", DEFAULT_FLAGS) != args.sqlite_flags:
            raise ValueError("Profile and experiment use different SQLite compiler flags")
        # A function inlined by one side may have zero exclusive instructions.
        hot = functions.intersection(a.keys() | b.keys())
        ranking = sorted(hot, key=lambda n: (-max(a.get(n, 0), b.get(n, 0)), n))
        if args.top < 0 or not ranking:
            raise ValueError("Select a nonnegative number of hot functions from a Callgrind profile")
        for name in ranking[:args.top]:
            if name in result:
                raise ValueError(f"Conflicting group name: {name}")
            result[name] = {name}
        # Account for different inlining decisions by covering the requested
        # share of executed instructions in *each* original binary.
        for pct in args.cover:
            label = f"cover{pct}"
            if not 1 <= pct <= 100 or label in result:
                raise ValueError("Coverage must be a unique percentage from 1 through 100")
            selected = set()
            for counts in (a, b):
                total = sum(counts.get(n, 0) for n in hot)
                if total <= 0:
                    raise ValueError("No executed SQLite functions in one profile")
                running = 0
                for name in sorted(hot, key=lambda n: (-counts.get(n, 0), n)):
                    if 100 * running >= pct * total:
                        break
                    selected.add(name)
                    running += counts.get(name, 0)
            result[label] = selected
    if args.all_functions:
        if "all" in result:
            raise ValueError("Group 'all' already specified")
        result["all"] = functions
    return result or {"interpreter": {"sqlite3VdbeExec"}}


def audit(exe, exchange, host, selected, test, reference):
    """Even a correctly resolved symbol could be bypassed by a local reference."""
    path = exe.with_suffix(".callgrind")
    verified(["valgrind", "--tool=callgrind", "--dump-instr=yes", "--compress-pos=no",
              "--compress-strings=no", f"--callgrind-out-file={path}", exe, *test], reference)
    counts = callgrind_counts(path, exe)[0]
    addresses = sorted(counts)
    entries = {}
    for name in exchange.interface.functions:
        chosen = 1-host if name in selected else host
        _, start, length = exchange.controls[1-chosen, 0][name]
        i = bisect_left(addresses, start)
        if i < len(addresses) and addresses[i] < start + length:
            raise ValueError(f"{exe}: execution inside discarded copy of {name} at {addresses[i]:x}")
        hits = counts[exchange.controls[chosen, 0][name][1]]
        if hits:
            entries[name] = hits
    if not entries:
        raise ValueError(f"{exe}: no function entries observed")
    return entries


def key(label, host, offset):
    return f"{label}/{MODES[host]}/{offset}"


def summarize(results, offsets, targets):
    samples = results["samples"]
    print("Controls, CPU ms" + (", M cycles, M instructions" if "cycles" in samples["original/clang"][0] else ""))
    for host, mode in enumerate(MODES):
        for stage in ("original", "preprocessed", "exposed", "base"):
            rows = ([trials.summarize(samples[key(stage, host, n)]) for n in offsets]
                    if stage == "base" else samples[f"{stage}/{mode}"])
            print(f"{mode:7} {stage:15}", trials.display(trials.summarize(rows)))
    print("Positive delta favors Clang. Each row holds the named host fixed.")
    report = {}
    for label in targets:
        report[label] = {}
        for host, mode in enumerate(MODES):
            rows = []
            for n in offsets:
                base, swap = (samples[key(v, host, n)] for v in ("base", label))
                rows.append(trials.differences(base, swap) if host == 0
                            else trials.differences(swap, base))
            estimate = trials.summarize(rows)
            report[label][mode] = {"median": estimate, "by_layout": rows}
            layouts = " ".join(f"{r['cpu_ms']:+.2f}" for r in rows)
            print(f"{mode:7} {label:25}", trials.display(estimate), "  ms by layout", layouts)
    return report


def compare(args, work, driver):
    source = work / "preprocessed.c"
    run([args.clang, *args.sqlite_flags, "-E", args.sqlite, "-o", source])
    exchange = Exchange(work, args.cc, args.clang, driver, source, flags=args.sqlite_flags)
    interface = exchange.interface
    targets = groups(args, interface.functions)
    paths = {}
    print(f"{len(interface.functions)} functions and {len(interface.data)} objects, "
          f"{len(interface.noinline)} functions own static storage", flush=True)
    for host, (mode, cc) in enumerate(zip(MODES, (args.cc, args.clang))):
        for stage, src in (("original", args.sqlite), ("preprocessed", source), ("exposed", None)):
            exe = work / f"{stage}-{mode}"
            obj = exchange.objects[host]
            if src:
                obj = exe.with_suffix(".o")
                run([cc, *args.sqlite_flags, "-c", src, "-o", obj])
            link(args.clang, driver, [obj], exe)
            paths[f"{stage}/{mode}"] = exe
    selections = {"base": set(), **targets}
    for i, (label, selected) in enumerate(selections.items()):
        print(f"Routing {label} ({len(selected)} functions)", flush=True)
        for host in (0, 1):
            built = exchange.pairs(host, selected, args.offsets, f"pair{i}")
            paths.update({key(label, host, n): path for n, path in built.items()})
    results = trials.measure(args, paths, "original/clang")
    if args.profile:
        results["profile_sha256"] = digest(args.profile)
    results["groups"] = {label: sorted(names) for label, names in targets.items()}
    results["noinline"] = sorted(interface.noinline)
    results["alignments"] = exchange.alignments
    results["controls"] = {key("base", h, n): table for (h, n), table in exchange.controls.items()}
    results["effects"] = summarize(results, args.offsets, targets)
    if args.audit:
        entries = results["entries"] = {}
        for label, selected in selections.items():
            for host in (0, 1):
                name = key(label, host, 0)
                entries[name] = audit(paths[name], exchange, host, selected, results["test"],
                                      results["verification"])
                count = sum(entries[name].get(fn, 0) for fn in selected)
                print(f"Checked both copies of every function in {name}, "
                      f"{count} selected entries", flush=True)
    return results


if __name__ == "__main__":
    p = trials.parser(__doc__)
    p.add_argument("--group", action="append", default=[], metavar="LABEL=FUNC[,FUNC...]",
                   help="swap this set of functions together (repeatable)")
    p.add_argument("--profile", type=Path, help="select hot functions from compare_sqlite.py --callgrind JSON")
    p.add_argument("--top", type=int, default=5, help="number of functions to take from --profile")
    p.add_argument("--cover", type=int, action="append", default=[], metavar="PERCENT",
                   help="group hot functions covering this percentage of exclusive SQLite "
                        "instructions in each profile (repeatable)")
    p.add_argument("--all-functions", action="store_true", help="swap every function, keep host data")
    p.add_argument("--audit", action="store_true", help="verify executed addresses with Callgrind at layout zero")
    trials.experiment(p, compare)
