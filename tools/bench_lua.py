#!/usr/bin/env python3
"""Compare Lua 5.4 interpreters, verifying every warmup and timed result."""
import argparse
import json
import os
from pathlib import Path
import random
from statistics import geometric_mean, median

from compare_sqlite import run
from hybrid import digest
from user_counters import parse_counters, perf_command


# Keep each program independent so a trace of one contains no parsing or
# initialization of the others. Feed the same source to every interpreter.
PROGRAMS = {
    "number": """
local a = 1
for i = 1, 5500000 do a = ((a * 31337 ~ 1234) + i) & 0xffffffff end
print(a)
""",
    "float": """
local x, y = .123, .312
for i = 1, 3000000 do
    x, y = .93*x - .325*y, .82*y + .34*x + i/(i+3)
end
print(("%.9f %.9f"):format(x, y))
""",
    "fib": """
local function f(n)
    if n < 2 then return n end
    return f(n-1) + f(n-2)
end
print(f(32))
""",
    "array": """
local a = {}
for i = 1, 16384 do a[i] = i end
local s = 0
for i = 1, 4000000 do
    local j = (i*41 % 16384) + 1
    s = s + a[j]
    a[j] = (s ~ i) & 0xffff
end
print(s)
""",
    "tables": """
local a, t = {}, {}
for i = 1, 2048 do
    local key = ("obj/%d"):format(i)
    a[i], t[key] = key, i
end
local s = 0
for i = 1, 1200 do
    for j = 1, #a do
        local key = a[j]
        s = s + t[key]
        t[key] = s & 255
    end
end
print(s)
""",
    "sort": """
local s = 0
for j = 1, 48 do
    local a = {}
    for i = 1, 8192 do a[i] = ((i*139)^2 ~ j*55) & 0x3fffff end
    table.sort(a)
    s = s + a[111]
end
print(s)
""",
    "meta": """
local t = {}
t.__index = t
function t:f(x)
    self.n = (self.n * 33 + x) & 0xffffff
    return self.n
end
local a = setmetatable({n = 42}, t)
local s = 0
for i = 1, 1300000 do s = s + a:f(i) end
print(s)
""",
    "parse": """
local s = 0
for k = 1, 14000 do
    local source = "return function(n) local x=%d for i=1,n do x=x*3+i end return x end"
    local f = assert(load(source:format(k)))()
    s = s + f(8)
end
print(s)
""",
    "string": """
local s = 0
for i = 1, 170000 do
    local x = ("test-%d-z"):format(i)
    s = s + tonumber(x:match("test%-(%d+)"))
end
print(s)
""",
    "alloc": """
local s = 0
for i = 1, 1024 do
    local a = {}
    for j = 1, 512 do a[j] = {i, j, i+j} end
    for k, v in ipairs(a) do s = s + v[3] end
end
print(s)
""",
}


def measure(paths, name, repeat, perf, rng):
    samples = {key: [] for key in paths}
    expected = None
    for i in range(-1, repeat):
        order = list(paths)
        if i >= 0:
            rng.shuffle(order)
        for key in order:
            cmd = [paths[key], "-E", "-e", PROGRAMS[name]]
            timing, output, report = run(perf_command(cmd, task_clock=True) if perf else cmd)
            if expected is None:
                if not output.strip():
                    raise ValueError(f"{key} printed no result for {name}")
                expected = output
            if output != expected:
                raise ValueError(f"{key} {name} produced {output!r}, expected {expected!r}")
            if i >= 0:
                row = parse_counters(report, task_clock=True) if perf else {"cpu_ms": 1000 * timing["cpu_s"]}
                samples[key].append(row)
    return {"source": PROGRAMS[name], "output": expected, "samples": samples}


def report(results):
    for ref in results["executables"]:
        if ref == "stogir":
            continue
        print(f"Stogir / {ref}, ratios below 1 favor Stogir")
        metrics = ("cpu_ms", "cycles", "instructions") if results["perf"] else ("cpu_ms",)
        print(f"{'program':12} {'Stogir ms':>10} {ref + ' ms':>11}", *(f"{key:>13}" for key in metrics))
        ratios = []
        for case, data in results["workloads"].items():
            times = {mode: {key: median(row[key] for row in rows) for key in metrics}
                     for mode, rows in data["samples"].items()}
            ratios.append([times["stogir"][key] / times[ref][key] for key in metrics])
            print(f"{case:12} {times['stogir']['cpu_ms']:10.2f} {times[ref]['cpu_ms']:11.2f}",
                  *(f"{r:12.3f}x" for r in ratios[-1]))
        print(f"{'Geometric mean':35}", *(f"{geometric_mean(r):12.3f}x" for r in zip(*ratios)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for mode in ("clang", "stogir", "before"):
        parser.add_argument("--" + mode, type=Path, required=mode != "before", help=f"{mode} Lua executable")
    parser.add_argument("--repeat", type=int, default=15)
    parser.add_argument("--perf", action="store_true", help="record Linux user counters and task-clock")
    parser.add_argument("--cpu", type=int, help="pin the runs to a logical CPU on Linux")
    parser.add_argument("--case", choices=PROGRAMS, action="append")
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    if args.repeat < 1:
        parser.error("repeat must be positive")
    if args.cpu is not None:
        if not hasattr(os, "sched_getaffinity") or args.cpu not in os.sched_getaffinity(0):
            parser.error(f"CPU {args.cpu} is unavailable")
        os.sched_setaffinity(0, {args.cpu})
    paths = {"clang": args.clang.resolve(), "stogir": args.stogir.resolve()}
    if args.before:
        paths["before"] = args.before.resolve()
    for exe in paths.values():
        if not exe.is_file() or not os.access(exe, os.X_OK):
            parser.error(f"no executable at {exe}")
    os.environ["LC_ALL"] = "C"
    versions = {run([exe, "-E", "-v"])[1].strip() for exe in paths.values()}
    if len(versions) != 1 or not next(iter(versions)).startswith("Lua 5.4."):
        parser.error(f"expected a common Lua 5.4 version, got {sorted(versions)}")
    results = {"executables": {k: [str(v), digest(v)] for k, v in paths.items()},
               "version": versions.pop(), "perf": args.perf, "cpu": args.cpu, "workloads": {}}
    rng = random.Random(4266)
    try:
        for case in dict.fromkeys(args.case or PROGRAMS):
            results["workloads"][case] = measure(paths, case, args.repeat, args.perf, rng)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    report(results)
    if args.json:
        args.json.write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
