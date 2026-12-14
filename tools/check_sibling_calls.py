"""Check sibling calls, including cases where the caller's frame must stay live."""
import os
from pathlib import Path
import re
import subprocess
import tempfile


def check(cc, ref, runner=(), objdump="objdump"):
    src = Path(__file__).resolve().parents[1] / "tests/visibility/sibling-calls.c"
    env = dict(os.environ)
    env.setdefault("DECLARATIVE_CHECK", "1")

    def run(*cmd):
        return subprocess.check_output(cmd, text=True, env=env, timeout=60)

    with tempfile.TemporaryDirectory() as work:
        obj = Path(work) / "calls.o"
        driver = Path(work) / "driver.o"
        exe = Path(work) / "calls"
        run(*ref, "-O0", "-DDRIVER", "-c", src, "-o", driver)
        enable = "-foptimize-sibling-calls"
        disable = "-fno-optimize-sibling-calls"
        wrappers = ("discarded", "floating", "indirect", "returned",
                    "selected", "initialized", "assigned")
        keep = ("local", "publish", "publish_return", "variadic", "stack_args",
                "falling", "pinned", "narrowed", "escaped", "with_cleanup")
        for flags, optimize in (
            (("-O0",), False), (("-O2",), True), (("-O2", disable), False),
            (("-O2", disable, enable), True), (("-O2", enable, disable), False),
        ):
            run(*cc, *flags, "-fno-inline", "-c", src, "-o", obj)
            run(*ref, driver, obj, "-o", exe)
            run(*runner, exe)
            for name in (*wrappers, *keep, "count", "gcd", "barrier"):
                asm = run(objdump, "-d", f"--disassemble={name}", obj).partition(f"<{name}>:")[2]
                call = re.search(r"\s(callq?|bl|blr)\s", asm)
                jump = re.search(r"\s(jmpq?|b|br)\s", asm)
                if name == "barrier":
                    ok = re.search(r"\bnop\b", asm) and not call
                elif optimize and name in ("count", "gcd"):
                    ok = asm and not call
                elif optimize and name in wrappers:
                    ok = jump and not call
                else:
                    ok = call
                if not ok:
                    raise RuntimeError(f"unexpected sibling call policy for {name} {flags}\n{asm}")
