"""User-mode Linux perf counters for the C benchmark drivers."""

import re


EVENTS = ("cycles", "instructions", "branches", "branch-misses")


def perf_command(argv, *, task_clock=False):
    events = ",".join(e + ":u" for e in EVENTS)
    if task_clock:
        events += ",task-clock"
    return ["perf", "stat", "--no-big-num", "-x,", "-e", events, "--", *argv]


def parse_counters(report, *, task_clock=False):
    result = {}
    for event in EVENTS:
        m = re.search(rf"^([0-9]+),[^,]*,{event}:u,", report, re.M)
        if not m:
            raise SystemExit(f"Missing perf counter {event}\n{report}")
        result[event] = int(m[1])
    if task_clock:
        m = re.search(r"^([0-9.]+),msec,task-clock,", report, re.M)
        if not m:
            raise SystemExit(f"Missing perf task-clock in milliseconds\n{report}")
        result["cpu_ms"] = float(m[1])
    return result
