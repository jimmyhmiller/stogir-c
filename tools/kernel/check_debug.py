#!/usr/bin/env python3
"""Check GDB's view of the linked kernel against Kbuild's assembly offsets."""
import argparse
import os
from pathlib import Path
import re
import subprocess


def offsets(header):
    """Read the simple field paths and register array indices Kbuild emits."""
    checks = {}
    for line in header.splitlines():
        match = re.fullmatch(
            r"#define (\w+) (\d+) /\* offsetof\(struct (task_struct|pt_regs), "
            r"(\w+(?:\.\w+|\[\d+\])*)\) \*/", line)
        if match:
            symbol, value, tag, member = match.groups()
            checks[symbol] = (int(value), f"&((struct {tag} *)0)->{member}")
        match = re.fullmatch(r"#define (\w+) (\d+) /\* sizeof\(struct pt_regs\) \*/", line)
        if match:
            symbol, value = match.groups()
            checks[symbol] = (int(value), "sizeof(struct pt_regs)")
    for tag in ("task_struct", "pt_regs"):
        if not any(f"struct {tag} *" in expr for _, expr in checks.values()):
            raise ValueError(f"No field offsets found for struct {tag}")
    return checks


def verify(checks, output):
    if "type = struct task_struct" not in output.splitlines():
        raise ValueError("Incorrect declared type for init_task")
    if not re.search(r'^\$\d+ = "swapper(?:\\000|")', output, re.M):
        raise ValueError("Unexpected init_task.comm")
    values = dict(re.findall(r"^(\w+) (\d+)$", output, re.M))
    for name, (expected, expr) in checks.items():
        if values.get(name) != str(expected):
            raise ValueError(f"{name} ({expr}) expected {expected}, got {values.get(name, 'no value')}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="Kbuild output directory with debug information")
    parser.add_argument("--gdb", default="gdb", help="use gdb-multiarch for cross builds")
    args = parser.parse_args()
    header = args.build / "include/generated/asm-offsets.h"
    checks = offsets(header.read_text())
    cmd = [args.gdb, "-nx", "-q", "-batch", "-iex", "set auto-load off",
           "-ex", "whatis init_task", "-ex", "print init_task.comm"]
    for name, (_, expr) in checks.items():
        cmd += ["-ex", f'printf "{name} %lu\\n", (unsigned long)({expr})']
    result = subprocess.run([*cmd, str(args.build / "vmlinux")], text=True,
                            capture_output=True, env={**os.environ, "LC_ALL": "C"})
    try:
        verify(checks, result.stdout)
        result.check_returncode()
    except (ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(f"{error}\n{result.stdout}{result.stderr}") from error
    print(f"Verified init_task and {len(checks)} Kbuild layout constants in GDB")


if __name__ == "__main__":
    main()
