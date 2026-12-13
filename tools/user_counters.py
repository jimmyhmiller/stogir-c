"""User-mode Linux perf counters for the C benchmark drivers."""

import re


EVENTS = ("cycles", "instructions", "branches", "branch-misses")


def perf_command(argv):
    events = ",".join(e + ":u" for e in EVENTS)
    return ["perf", "stat", "--no-big-num", "-x,", "-e", events, "--", *argv]


def parse_counters(report):
    result = {}
    for event in EVENTS:
        m = re.search(rf"^([0-9]+),[^,]*,{event}:u,", report, re.M)
        if not m:
            raise SystemExit(f"Missing perf counter {event}\n{report}")
        result[event] = int(m[1])
    return result
