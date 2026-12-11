#!/usr/bin/env python3
"""Differential C11/C17 compliance test runner for stogir-cc vs clang."""
import glob
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STOGIR_CC = os.path.join(ROOT, "out", "bin", "stogir-cc")
TESTS_DIR = os.path.join(ROOT, "tests")
# The reference compiler: clang by name (on Linux `cc` is usually gcc, which only
# warns on several constraint violations the error tests rely on clang rejecting).
CLANG = os.environ.get("CLANG", "clang")
ENV = dict(os.environ)
ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")


def run_cmd(cmd, timeout=30):
    return subprocess.run(cmd, env=ENV, capture_output=True, text=True, timeout=timeout)


def test_single(c_file, opts=("-O0", "-O2")):
    name = os.path.relpath(c_file, TESTS_DIR)
    with tempfile.TemporaryDirectory() as td:
        ref_bin = os.path.join(td, "ref")
        r = run_cmd([CLANG, "-std=c11", "-Wno-everything", c_file, "-lm", "-o", ref_bin])
        if r.returncode != 0:
            return False, f"{name}: reference cc failed:\n{r.stderr}"
        ref_run = run_cmd([ref_bin])

        for opt in opts:
            cand_bin = os.path.join(td, f"cand_{opt.lstrip('-')}")
            c = run_cmd([STOGIR_CC, opt, c_file, "-lm", "-o", cand_bin])
            if c.returncode != 0:
                return False, f"{name} ({opt}): stogir-cc failed (rc={c.returncode}):\n{c.stderr}\n{c.stdout}"
            cand_run = run_cmd([cand_bin])
            if cand_run.returncode != ref_run.returncode or cand_run.stdout != ref_run.stdout:
                return False, (
                    f"{name} ({opt}): MISMATCH vs cc!\n"
                    f"  ref  rc={ref_run.returncode} stdout={ref_run.stdout!r}\n"
                    f"  cand rc={cand_run.returncode} stdout={cand_run.stdout!r}\n"
                    f"  cand stderr={cand_run.stderr!r}"
                )
    return True, f"PASS {name} ({', '.join(opts)})"


def test_abi_crosslink():
    """Compile caller with clang and callee with stogir-cc (and vice versa) to prove binary C ABI match."""
    a_c = os.path.join(TESTS_DIR, "abi_cross", "callee.c")
    b_c = os.path.join(TESTS_DIR, "abi_cross", "caller.c")
    if not (os.path.exists(a_c) and os.path.exists(b_c)):
        return True, "SKIP abi_cross"
    with tempfile.TemporaryDirectory() as td:
        ref_bin = os.path.join(td, "ref")
        r = run_cmd([CLANG, "-std=c11", a_c, b_c, "-o", ref_bin])
        if r.returncode != 0:
            return False, f"abi_cross ref cc failed:\n{r.stderr}"
        ref_run = run_cmd([ref_bin])

        for opt in ("-O0", "-O2"):
            for mode in ("stogir_callee", "stogir_caller", "both_stogir"):
                o1 = os.path.join(td, f"callee_{opt}_{mode}.o")
                o2 = os.path.join(td, f"caller_{opt}_{mode}.o")
                exe = os.path.join(td, f"bin_{opt}_{mode}")
                if mode in ("stogir_callee", "both_stogir"):
                    c1 = run_cmd([STOGIR_CC, opt, "-c", a_c, "-o", o1])
                else:
                    c1 = run_cmd([CLANG, "-std=c11", "-c", a_c, "-o", o1])
                if c1.returncode != 0:
                    return False, f"abi_cross ({opt}/{mode}) callee compile failed:\n{c1.stderr}"
                if mode in ("stogir_caller", "both_stogir"):
                    c2 = run_cmd([STOGIR_CC, opt, "-c", b_c, "-o", o2])
                else:
                    c2 = run_cmd([CLANG, "-std=c11", "-c", b_c, "-o", o2])
                if c2.returncode != 0:
                    return False, f"abi_cross ({opt}/{mode}) caller compile failed:\n{c2.stderr}"
                lk = run_cmd([CLANG, o1, o2, "-o", exe])
                if lk.returncode != 0:
                    return False, f"abi_cross ({opt}/{mode}) link failed:\n{lk.stderr}"
                rr = run_cmd([exe])
                if rr.returncode != ref_run.returncode or rr.stdout != ref_run.stdout:
                    return False, (
                        f"abi_cross ({opt}/{mode}) MISMATCH:\n"
                        f"  ref  rc={ref_run.returncode} out={ref_run.stdout!r}\n"
                        f"  cand rc={rr.returncode} out={rr.stdout!r}"
                    )
    return True, "PASS abi_cross (clang<->stogir-cc both directions, -O0 & -O2)"


def test_x64_elf_cross():
    """Verify cross-emitting valid x86-64 Linux ELF64 relocatable objects at -O0 and -O2."""
    src = os.path.join(TESTS_DIR, "01_arith_conv.c")
    if not os.path.exists(src):
        return True, "SKIP x64_elf"
    with tempfile.TemporaryDirectory() as td:
        for opt in ("-O0", "-O2"):
            obj = os.path.join(td, f"x64_{opt.lstrip('-')}.o")
            c = run_cmd([STOGIR_CC, opt, "-target", "x86_64-unknown-linux-gnu", "-c", src, "-o", obj])
            if c.returncode != 0:
                return False, f"x64_elf ({opt}) compile failed:\n{c.stderr}"
            data = open(obj, "rb").read()
            if data[:4] != b"\x7fELF" or data[4] != 2 or data[18] != 62:
                return False, f"x64_elf ({opt}) invalid ELF64 x86-64 header!"
            if len(data) < 256:
                return False, f"x64_elf ({opt}) object too small ({len(data)} bytes)"
    return True, "PASS x64_elf (valid ELF64 x86-64 relocatable objects at -O0 & -O2)"


def test_multi_tu():
    """Compile multiple translation units with shared static symbol names, headers, and externs."""
    mdir = os.path.join(TESTS_DIR, "multi")
    srcs = [os.path.join(mdir, f) for f in ("unit_a.c", "unit_b.c", "main.c")]
    if not all(os.path.exists(s) for s in srcs):
        return True, "SKIP multi_tu"
    with tempfile.TemporaryDirectory() as td:
        ref_bin = os.path.join(td, "ref")
        r = run_cmd([CLANG, "-std=c11", *srcs, "-o", ref_bin])
        if r.returncode != 0:
            return False, f"multi_tu ref cc failed:\n{r.stderr}"
        ref_run = run_cmd([ref_bin])
        for opt in ("-O0", "-O2"):
            cand_bin = os.path.join(td, f"cand_{opt.lstrip('-')}")
            c = run_cmd([STOGIR_CC, opt, *srcs, "-o", cand_bin])
            if c.returncode != 0:
                return False, f"multi_tu ({opt}) failed:\n{c.stderr}"
            rr = run_cmd([cand_bin])
            if rr.returncode != ref_run.returncode or rr.stdout != ref_run.stdout:
                return False, f"multi_tu ({opt}) MISMATCH:\n  ref={ref_run.stdout!r}\n  cand={rr.stdout!r}"
    return True, "PASS multi_tu (separate TUs, static isolation, #pragma once, -O0 & -O2)"


def test_errors():
    """Each tests/errors/*.c violates a C11 constraint: stogir-cc must reject it with
    every `// expect-error:` message. Clang must reject it too (proving the test is
    invalid C), unless the file is marked `// clang-accepts:`."""
    files = sorted(glob.glob(os.path.join(TESTS_DIR, "errors", "*.c")))
    problems = []
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "out.o")
        for f in files:
            name = os.path.relpath(f, TESTS_DIR)
            src = open(f).read()
            expected = [l.split("expect-error:", 1)[1].strip()
                        for l in src.splitlines() if "expect-error:" in l]
            if not expected:
                problems.append(f"{name}: no `// expect-error:` lines")
                continue
            if "clang-accepts:" not in src:
                r = run_cmd([CLANG, "-std=c11", "-c", f, "-o", obj])
                if r.returncode == 0:
                    problems.append(f"{name}: clang accepts it, so it is not a constraint violation")
                    continue
            c = run_cmd([STOGIR_CC, "-c", f, "-o", obj])
            if c.returncode == 0:
                problems.append(f"{name}: stogir-cc accepted invalid code")
                continue
            for msg in expected:
                if msg not in c.stderr:
                    problems.append(f"{name}: missing error {msg!r}; got:\n{c.stderr}")
    if problems:
        return False, "errors: FAIL\n  " + "\n  ".join(problems)
    return True, f"PASS errors ({len(files)} constraint violations rejected)"


def main():
    files = sorted(glob.glob(os.path.join(TESTS_DIR, "*.c")))
    if len(sys.argv) > 1:
        filt = sys.argv[1:]
        files = [f for f in files if any(x in os.path.basename(f) for x in filt)]
    passed = 0
    failed = 0
    for f in files:
        ok, msg = test_single(f)
        print(msg)
        if ok:
            passed += 1
        else:
            failed += 1
    if len(sys.argv) <= 1:
        for extra in (test_abi_crosslink, test_multi_tu, test_x64_elf_cross, test_errors):
            ok, msg = extra()
            print(msg)
            if ok:
                passed += 1
            else:
                failed += 1
    print(f"\nSummary: {passed} passed, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
