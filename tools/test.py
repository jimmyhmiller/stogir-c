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


def link_flags(c_file):
    """`-lm`, and on Linux the libraries a `// link-linux:` line names (libatomic,
    say, which macOS keeps in libSystem)."""
    flags = ["-lm"]
    if sys.platform.startswith("linux"):
        with open(c_file) as f:
            for line in f:
                if line.startswith("// link-linux:"):
                    flags += line.split(":", 1)[1].split()
    return flags


class Expected:
    """The output a test whose `// clang-wrong:` line says why Clang cannot be its
    reference must give, from the `.expected` file beside it, with exit status 0."""
    def __init__(self, path):
        with open(path) as f:
            self.stdout = f.read()
        self.returncode = 0


def clang_wrong(c_file):
    with open(c_file) as f:
        return any(line.startswith("// clang-wrong:") for line in f)


def test_single(c_file, opts=("-O0", "-O2")):
    name = os.path.relpath(c_file, TESTS_DIR)
    libs = link_flags(c_file)
    with tempfile.TemporaryDirectory() as td:
        if clang_wrong(c_file):
            ref_run = Expected(os.path.splitext(c_file)[0] + ".expected")
        else:
            ref_bin = os.path.join(td, "ref")
            r = run_cmd([CLANG, "-std=c11", "-Wno-everything", c_file, *libs, "-o", ref_bin])
            if r.returncode != 0:
                return False, f"{name}: reference cc failed:\n{r.stderr}"
            ref_run = run_cmd([ref_bin])

        for opt in opts:
            cand_bin = os.path.join(td, f"cand_{opt.lstrip('-')}")
            c = run_cmd([STOGIR_CC, opt, c_file, *libs, "-o", cand_bin])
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


CMDLINE_MACROS = ["-DNAMED(x)=my_##x", "-DVALUE=21", "-DGONE", "-UGONE", "-DAGAIN=1", "-UAGAIN",
                  "-DAGAIN=2", "-DPLAIN", "-D", "WORD=\"w\""]


def test_cmdline_macros():
    """-D and -U in command-line order, function-like -D included."""
    src = os.path.join(TESTS_DIR, "cmdline", "macros.c")
    with tempfile.TemporaryDirectory() as td:
        ref_bin = os.path.join(td, "ref")
        r = run_cmd([CLANG, "-std=c11", *CMDLINE_MACROS, src, "-o", ref_bin])
        if r.returncode != 0:
            return False, f"cmdline_macros ref cc failed:\n{r.stderr}"
        ref_run = run_cmd([ref_bin])
        cand_bin = os.path.join(td, "cand")
        c = run_cmd([STOGIR_CC, *CMDLINE_MACROS, src, "-o", cand_bin])
        if c.returncode != 0:
            return False, f"cmdline_macros: stogir-cc failed:\n{c.stderr}"
        rr = run_cmd([cand_bin])
        if rr.returncode != ref_run.returncode or rr.stdout != ref_run.stdout:
            return False, f"cmdline_macros MISMATCH:\n  ref  {ref_run.stdout!r}\n  cand {rr.stdout!r}"
    return True, "PASS cmdline_macros (-D/-U in order, function-like -D)"


def test_assembly():
    """A .S input goes to the system's assembler, preprocessed with -D, and links with C."""
    adir = os.path.join(TESTS_DIR, "asm")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "asm")
        c = run_cmd([STOGIR_CC, "-DANSWER=42", os.path.join(adir, "answer.S"),
                     os.path.join(adir, "main.c"), "-o", exe])
        if c.returncode != 0:
            return False, f"assembly: stogir-cc failed:\n{c.stderr}"
        obj = os.path.join(td, "answer.o")
        c = run_cmd([STOGIR_CC, "-c", "-DANSWER=7", os.path.join(adir, "answer.S"), "-o", obj])
        if c.returncode != 0 or not os.path.exists(obj):
            return False, f"assembly -c: stogir-cc failed:\n{c.stderr}"
        rr = run_cmd([exe])
        if rr.returncode != 0 or rr.stdout != "42\n":
            return False, f"assembly: got rc={rr.returncode} out={rr.stdout!r}, want '42\\n'"
    return True, "PASS assembly (.S through the system assembler, with -D)"


def test_link_order():
    """Linker flags and files reach the linker in the order given, as GCC passes
    them: an archive between whole-archive flags (force_load on macOS) is linked
    whole, so its unreferenced member is in the program."""
    ldir = os.path.join(TESTS_DIR, "link")
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "marker.o")
        lib = os.path.join(td, "libmarker.a")
        c = run_cmd([STOGIR_CC, "-c", os.path.join(ldir, "marker.c"), "-o", obj])
        if c.returncode != 0:
            return False, f"link_order: stogir-cc -c failed:\n{c.stderr}"
        c = run_cmd(["ar", "rcs", lib, obj])
        if c.returncode != 0:
            return False, f"link_order: ar failed:\n{c.stderr}"
        if sys.platform == "darwin":
            whole = ["-Wl,-force_load", lib]
        else:
            whole = ["-Wl,--whole-archive", lib, "-Wl,--no-whole-archive"]
        for name, libargs, want in (("whole", whole, True), ("plain", [lib], False)):
            exe = os.path.join(td, name)
            c = run_cmd([STOGIR_CC, os.path.join(ldir, "main.c"), *libargs, "-o", exe])
            if c.returncode != 0:
                return False, f"link_order ({name}): stogir-cc failed:\n{c.stderr}"
            rr = run_cmd([exe])
            if rr.returncode != 0 or rr.stdout != "linked\n":
                return False, f"link_order ({name}): got rc={rr.returncode} out={rr.stdout!r}"
            has = "whole_archive_marker" in run_cmd(["nm", exe]).stdout
            if has != want:
                return False, f"link_order ({name}): marker {'missing' if want else 'present'}"
    return True, "PASS link_order (-Wl flags and archives in the order given)"


def exported_symbols(lib):
    """The names a shared library exports (defined, global, not hidden)."""
    if sys.platform == "darwin":
        out = run_cmd(["nm", "-g", "-U", lib]).stdout
        return {ln.split()[-1][1:] for ln in out.splitlines() if ln.strip()}
    out = run_cmd(["nm", "-D", "--defined-only", lib]).stdout
    return {ln.split()[-1] for ln in out.splitlines() if ln.strip()}


# Every symbol tests/visibility/lib.c defines.
VISIBILITY_NAMES = {"api_func", "api_data", "internal_func", "internal_data", "hidden_func",
                    "helper_proto", "pushed_func", "pushed_hidden", "after_pop", "file_local",
                    "uses_all"}


def test_visibility():
    """-fvisibility=hidden, visibility attributes (merged from a prototype into
    its definition) and #pragma GCC visibility decide what a shared library
    exports: the same names as Clang's, with and without -fvisibility=hidden."""
    src = os.path.join(TESTS_DIR, "visibility", "lib.c")
    with tempfile.TemporaryDirectory() as td:
        for flags in (["-fvisibility=hidden"], []):
            got = {}
            for cc in (CLANG, STOGIR_CC):
                lib = os.path.join(td, f"lib{len(got)}.so")
                c = run_cmd([cc, "-shared", "-fPIC", *flags, src, "-o", lib])
                if c.returncode != 0:
                    return False, f"visibility {flags}: {cc} failed:\n{c.stderr}"
                got[cc] = exported_symbols(lib)
            ours = got[STOGIR_CC] & VISIBILITY_NAMES
            ref = got[CLANG] & VISIBILITY_NAMES
            if ours != ref:
                return False, f"visibility {flags}: exported {sorted(ours)}, Clang {sorted(ref)}"
            if flags and ("internal_func" in ours or "api_func" not in ours):
                return False, f"visibility {flags}: reference itself unexpected: {sorted(ref)}"
    return True, "PASS visibility (-fvisibility=hidden, attributes, #pragma GCC visibility; same exports as Clang)"


def calls_to(obj, name):
    """How many times obj's code or relocations name `name`, its own label aside."""
    out = run_cmd(["objdump", "-dr", obj]).stdout
    n = 0
    for line in out.splitlines():
        words = line.replace("<", " ").replace(">", " ").split()
        if (name in words or "_" + name in words) and not line.rstrip().endswith(":"):
            n += 1
    return n


def test_inline_attributes():
    """At -O2 a noinline or weak function is called even though it is small, and
    an always_inline one is not called even though it is large."""
    src = os.path.join(TESTS_DIR, "inline", "attrs.c")
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "attrs.o")
        c = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if c.returncode != 0:
            return False, f"inline attributes: stogir-cc failed:\n{c.stderr}"
        for name, called in (("slow_path", True), ("weak_hook", True), ("forced", False)):
            n = calls_to(obj, name)
            if (n > 0) != called:
                return False, f"inline attributes: {n} calls to {name}, expected {'some' if called else 'none'}"
        ref_bin = os.path.join(td, "ref")
        our_bin = os.path.join(td, "ours")
        for cc, out in ((CLANG, ref_bin), (STOGIR_CC, our_bin)):
            c = run_cmd([cc, "-O2", src, "-o", out])
            if c.returncode != 0:
                return False, f"inline attributes: {cc} failed:\n{c.stderr}"
        ref = run_cmd([ref_bin]).stdout
        ours = run_cmd([our_bin]).stdout
        if ref != ours:
            return False, f"inline attributes: printed {ours!r}, Clang's {ref!r}"
    return True, "PASS inline attributes (noinline, weak and always_inline at -O2)"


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
        for extra in (test_abi_crosslink, test_multi_tu, test_cmdline_macros, test_assembly, test_link_order, test_visibility, test_inline_attributes, test_x64_elf_cross, test_errors):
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
