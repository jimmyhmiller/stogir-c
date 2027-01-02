#!/usr/bin/env python3
"""Differential C11/C17 compliance test runner for stogir-cc vs clang."""
import concurrent.futures
import ctypes.util
import glob
import os
import platform
import random
import re
import shutil
import subprocess
import sys
import tempfile

import check_rules
import check_crc
import check_vector_targets
import check_interposition
import check_sibling_calls

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STOGIR_CC = os.getenv("STOGIR_CC", os.path.join(ROOT, "out", "bin", "stogir-cc"))
TESTS_DIR = os.path.join(ROOT, "tests")
# The reference compiler: clang by name (on Linux `cc` is usually gcc, which only
# warns on several constraint violations the error tests rely on clang rejecting).
CLANG = os.environ.get("CLANG", "clang")
ENV = dict(os.environ)
ENV.setdefault("DECLARATIVE_CHECK", "1")
ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")


LEVELS = ("-O0", "-O1", "-O2", "-O3", "-Os", "-Oz")


def run_cmd(cmd, timeout=30, **more):
    return subprocess.run(cmd, env=ENV, capture_output=True, text=True, timeout=timeout, **more)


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


def test_single(c_file, opts=LEVELS, flags=()):
    name = os.path.relpath(c_file, TESTS_DIR)
    libs = link_flags(c_file)
    with tempfile.TemporaryDirectory() as td:
        if clang_wrong(c_file):
            ref_run = Expected(os.path.splitext(c_file)[0] + ".expected")
        else:
            ref_bin = os.path.join(td, "ref")
            r = run_cmd([CLANG, *flags, "-std=c11", "-Wno-everything", c_file, *libs, "-o", ref_bin])
            if r.returncode != 0:
                return False, f"{name}: reference cc failed:\n{r.stderr}"
            ref_run = run_cmd([ref_bin])

        for opt in opts:
            cand_bin = os.path.join(td, f"cand_{opt.lstrip('-')}")
            c = run_cmd([STOGIR_CC, *flags, opt, c_file, *libs, "-o", cand_bin])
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
        return None, "SKIP abi_cross"
    with tempfile.TemporaryDirectory() as td:
        ref_bin = os.path.join(td, "ref")
        r = run_cmd([CLANG, "-std=c11", a_c, b_c, "-o", ref_bin])
        if r.returncode != 0:
            return False, f"abi_cross ref cc failed:\n{r.stderr}"
        ref_run = run_cmd([ref_bin])

        for opt in LEVELS:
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
                    # Exercise the same arguments with dynamic stack space.
                    # Clang 20/21 round VLA allocations to 16 even when a
                    # subsequent call requires a 64-byte stack boundary.
                    c2 = run_cmd([STOGIR_CC, opt, "-DTEST_DYNAMIC_FRAME", "-c", b_c, "-o", o2])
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
    return True, "PASS abi_cross (clang<->stogir-cc both directions, -O0, -O2 & -O3)"


def test_array_abi():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP SysV x86-64 array placement"
    src = os.path.join(TESTS_DIR, "abi_cross", "arrays.c")
    with tempfile.TemporaryDirectory() as td:
        provider, consumer, exe = (os.path.join(td, name) for name in ("arrays.o", "use.o", "test"))
        for opt in LEVELS:
            for a, b, extra in ((STOGIR_CC, CLANG, ["-DDIRECT"]), (STOGIR_CC, CLANG, []),
                                (CLANG, STOGIR_CC, [])):
                for cmd in ([a, opt, "-fPIC", "-DPROVIDER", *extra, "-c", src, "-o", provider],
                            [b, "-O2", "-fPIC", "-c", src, "-o", consumer],
                            [CLANG, provider, consumer, "-o", exe], [exe]):
                    r = run_cmd(cmd)
                    if r.returncode:
                        return False, f"FAIL array placement {a} {opt} {cmd}, exit {r.returncode}\n{r.stderr}"
                if extra:
                    continue
                sections = run_cmd(["objdump", "-h", provider])
                if not any(".one" in row.split() and row.split()[-1] == "2**0"
                           for row in sections.stdout.splitlines()):
                    return False, f"FAIL explicit array section alignment {a} {opt}"
    return True, "PASS SysV x86-64 array placement and cross-compiler copies"


def nine_pairs(source, target=(), levels=("-O0", "-O2")):
    """What goes wrong between a caller and a callee of clang's or ours, in any of the pairs; or nothing."""
    src = os.path.join(TESTS_DIR, "abi_cross", source)
    variants = {"clang": (CLANG, "-O2"), **{level: (STOGIR_CC, level) for level in levels}}
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "probe")
        for name, flags in variants.items():
            for role, opts in (("caller", []), ("callee", ["-DCALLEE"])):
                obj = os.path.join(td, f"{role}-{name}.o")
                r = run_cmd([*flags, "-w", *target, *opts, "-c", src, "-o", obj])
                if r.returncode:
                    return f"{role} {name} failed to compile\n{r.stderr}"
        for caller in variants:
            for callee in variants:
                r = run_cmd([CLANG, *target, os.path.join(td, f"caller-{caller}.o"),
                             os.path.join(td, f"callee-{callee}.o"), "-o", exe])
                if not r.returncode:
                    r = run_cmd([exe])
                if r.returncode:
                    return f"{caller}/{callee} exited {r.returncode}\n{r.stdout}{r.stderr}"
    return ""


def test_vector_abi():
    """Use both compilers at each end of the SysV register/stack boundary."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP wide SysV vector ABI (requires Linux x86-64)"
    targets = ["-march=x86-64"]
    try:
        with open("/proc/cpuinfo") as cpu:
            features = [line.split() for line in cpu if line.startswith("flags")]
        for isa in ("avx", "avx2", "avx512f"):
            if features and all(isa in row for row in features):
                targets.append("-m" + isa)
    except OSError:
        pass
    for target in targets:
        for width in (32, 64):
            wrong = nine_pairs("vectors.c", [target, f"-DWIDTH={width}"], ("-O0", "-O3"))
            if wrong:
                return False, f"FAIL SysV {width}-byte vectors {target} {wrong}"
    return True, f"PASS SysV wide vectors in both directions ({', '.join(targets)})"


def test_half_abi(target=()):
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP binary16 SysV ABI"
    wrong = nine_pairs("half.c", target)
    return not wrong, f"binary16 {wrong}" if wrong else "PASS binary16 SysV ABI, all nine caller/callee pairs"


def test_members_abi():
    wrong = nine_pairs("members.c")
    return not wrong, (f"FAIL records with empty members and kept halves, {wrong}" if wrong else
                       "PASS records with empty members and kept halves, all nine caller/callee pairs")


def test_ifunc(flags=()):
    """The global IFUNC is exported. Its resolver and hidden sibling stay local."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP indirect functions (requires Linux x86)"
    src = os.path.join(TESTS_DIR, "gnu", "ifunc.c")
    with tempfile.TemporaryDirectory() as td:
        lib = os.path.join(td, "indirect.so")
        exe = os.path.join(td, "caller")
        caller = os.path.join(td, "caller.c")
        with open(caller, "w") as f:
            f.write("extern int plus(int, int), run(void);\n"
                    "int main(void) { return run() || plus(34, 8) != 42; }\n")
        for opt in LEVELS:
            c = run_cmd([STOGIR_CC, *flags, opt, "-fPIC", "-shared", "-DSHARED", src, "-o", lib])
            if c.returncode:
                return False, f"FAIL IFUNC shared library {opt}\n{c.stderr}"
            symbols = run_cmd(["readelf", "--dyn-syms", "-W", lib])
            exported = {line.split()[-1] for line in symbols.stdout.splitlines() if " IFUNC " in line}
            if exported != {"plus"}:
                return False, f"FAIL IFUNC exports {exported}\n{symbols.stderr}"
            if platform.libc_ver()[0] == "glibc":
                c = run_cmd([CLANG, *flags, caller, lib, "-o", exe])
                if c.returncode or run_cmd([exe]).returncode:
                    return False, f"FAIL IFUNC resolution {opt}\n{c.stderr}"
        with open(caller, "w") as f:
            f.write('extern int missing(void) __attribute__((ifunc("unknown")));\n')
        c = run_cmd([STOGIR_CC, *flags, "-c", caller, "-o", exe])
        if not c.returncode or "undefined ifunc resolver" not in c.stderr:
            return False, f"FAIL IFUNC missing resolver diagnostic\n{c.stderr}"
    return True, "PASS ELF indirect functions and resolver visibility"


def test_elf_tls(flags=()):
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP ELF TLS (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "abi_cross", "tls.c")
    with tempfile.TemporaryDirectory() as td:
        binary = os.path.join(td, "tls")
        for opt in LEVELS:
            for shared in (False, True):
                for provider, caller in ((STOGIR_CC, CLANG), (CLANG, STOGIR_CC)):
                    obj = binary + (".so" if shared else ".o")
                    mode = ["-shared", "-fPIC"] if shared else ["-c"]
                    for cmd in ([provider, *flags, opt, *mode, "-DPROVIDER", src, "-o", obj],
                                [caller, *flags, opt, src, obj, "-pthread", "-o", binary], [binary]):
                        r = run_cmd(cmd)
                        if r.returncode:
                            return False, (f"FAIL ELF TLS provider={provider}, {opt}, shared={shared}, "
                                           f"command {cmd} rc={r.returncode}\n{r.stderr}")
    return True, "PASS ELF thread-local storage, mixed objects and shared libraries"


def test_segments(flags=()):
    """Exercise real thread-relative reads and writes, including asm operands."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP named address spaces (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "gnu", "segments.c")
    invalid = (
        "int __seg_gs __seg_fs *p;",
        "struct S { int __seg_gs x; };",
        "int f(int __seg_fs x) { return x; }",
        "void f(void) { int __seg_gs x[4]; }",
        "int *f(int __seg_fs *p) { return p; }",
        "void f(int __seg_gs *p) { int __seg_fs *q = p; }",
        "int f(int __seg_fs *p, int *q) { return *(p ? p : q); }",
        "int f(int __seg_fs *p, int __seg_gs *q) { return p - q; }",
        "void f(int __seg_gs *p) { __builtin_memset(p, 0, 4); }",
        "int f(int __seg_fs *p) { return __atomic_load_n(p, 0); }",
    )
    with tempfile.TemporaryDirectory() as td:
        binary = os.path.join(td, "segments")
        for opt in LEVELS:
            for cmd in ([STOGIR_CC, *flags, opt, src, "-o", binary], [binary]):
                r = run_cmd(cmd)
                if r.returncode:
                    return False, f"FAIL named address spaces {opt} {cmd} rc={r.returncode}\n{r.stderr}"
        for code in invalid:
            with open(binary + ".c", "w") as f:
                f.write(code + "\n")
            r = run_cmd([STOGIR_CC, *flags, "-c", binary + ".c", "-o", binary + ".o"])
            if r.returncode <= 0 or "address space" not in r.stderr:
                return False, f"FAIL expected address space diagnostic for {code}\n{r.stderr}"
    return True, "PASS x86 named address spaces, asm operands and record copies"


def test_qualified_members():
    """Check member pointer types and the volatile operations surviving optimization."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP cross-target member qualifiers (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "gnu", "qualified-members.c")
    with tempfile.TemporaryDirectory() as td:
        for flags in ([], ["-m32"], ["--target=aarch64-linux-gnu"]):
            cmd = [STOGIR_CC, *flags, "-O2", "-ffreestanding", "-fno-pie", "-c", src,
                   "-o", os.path.join(td, "members.o")]
            p = subprocess.run(cmd, env=dict(ENV, DECLARATIVE_SHOW="observe"),
                               capture_output=True, text=True, timeout=30)
            if p.returncode:
                return False, f"FAIL member qualifiers {flags}\n{p.stderr}"
            if "-m32" in flags:  # The i386 emitter has no optimizing graph.
                continue
            graph = p.stdout.partition("; observe as compiled")[2]
            ops = [row[1] for row in map(str.split, graph.splitlines())
                   if len(row) >= 4 and row[1] in ("LOAD", "STORE") and row[3] == "#1"]
            if ops.count("LOAD") != 6 or ops.count("STORE") != 2:
                return False, f"FAIL volatile member operations {flags}\n{graph}"
    return True, "PASS qualified members, volatile loads and stores"


def test_inlining(flags=()):
    """Check both interposition at link time and the actual calls emitted."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP inline policy (requires Linux x86-64)"
    try:
        check_interposition.check([STOGIR_CC, *flags], [CLANG, *flags])
        if "-m32" in flags:
            check_interposition.check_literal([STOGIR_CC, *flags], [CLANG, *flags], "R_386_32")
        if not flags:
            check_sibling_calls.check([STOGIR_CC], [CLANG])
    except (subprocess.SubprocessError, RuntimeError) as exc:
        return False, f"FAIL inlining or sibling calls {flags}\n{exc}"
    src = os.path.join(TESTS_DIR, "gnu", "inline-policy.c")
    with tempfile.TemporaryDirectory() as td:
        binary = os.path.join(td, "inline")
        obj = binary + ".o"
        separate = {"once", "middle", "forward", "set_bit", "lookup"}
        for options, no_inline, kept in (
                (("-O0",), True, separate),
                # At -O1 these stay calls: one is too large even for its only caller, one has several.
                (("-O1",), False, {"once", "lookup"}),
                (("-O1", "-fno-inline-functions"), False, separate),
                (("-O1", "-fno-inline-functions-called-once"), False, {"once", "middle", "lookup"}),
                (("-O2",), False, set()),
                (("-O2", "-fno-inline"), True, separate),
                (("-O2", "-fno-inline-functions"), False, separate),
                (("-O2", "-fno-inline-functions-called-once"), False, {"once", "middle"}),
                (("-O2", "-fno-inline", "-finline-functions"), True, separate),
                (("-O2", "-fno-inline", "-finline"), False, set()),
                (("-O2", "-fno-inline-functions-called-once", "-finline-functions-called-once"),
                 False, set())):
            opt = " ".join(options)
            if "-m32" in flags and not no_inline and "-fno-inline-functions" not in options:
                # The limits above are the backend's, which has whole units of 64-bit code only. For i386
                # the front end puts bodies in place of calls, by one limit at -O1 and -O2, which only
                # the largest is over.
                kept = {"once"} if options[-1] == "-fno-inline-functions-called-once" else set()
            cc = [STOGIR_CC, *flags, *options]
            r = run_cmd([*cc, "-E", "-dM", src])
            if r.returncode or ("#define __NO_INLINE__ 1" in r.stdout) != no_inline:
                return False, f"FAIL inline {opt} __NO_INLINE__\n{r.stderr}"
            if "set_bit" in kept:
                cc.append("-DTEST_OUT_OF_LINE")
            for cmd in ([*cc, "-fno-pie", "-c", src, "-o", obj],
                        [CLANG, *flags, "-DDRIVER", "-no-pie", src, obj, "-o", binary],
                        [binary]):
                r = run_cmd(cmd)
                if r.returncode:
                    return False, f"FAIL inline {opt} {cmd} rc={r.returncode}\n{r.stderr}"
            r = run_cmd(["nm", obj])
            symbols = {line.split()[-1] for line in r.stdout.splitlines() if line.strip()}
            if r.returncode or symbols & separate != kept:
                return False, f"FAIL inline {opt} expected {kept} out of line\n{r.stdout}{r.stderr}"
            if "forward" not in kept and "section_start" in symbols:
                return False, f"FAIL inline {opt} retained unused section reference\n{r.stdout}"
            expected = {"run": 3, "force_call": 0, "once_call": int("once" in kept),
                        "nested_calls": 2, "repeated_calls": 2, "nested_once": int("once" in kept),
                        "big_wrapper": 0, "repeated": 0}
            if options[0] == "-O2":
                expected.update(many_calls=6, taken_call=1,
                                shared_calls=2, alias_call=1, used_call=1)
            for name, count in expected.items():
                r = run_cmd(["objdump", "-d", "--no-show-raw-insn", "--disassemble=" + name, obj])
                # Include tail calls. The wrappers are straight-line code.
                calls = sum(len(row) >= 2 and row[1] in ("call", "jmp")
                            for row in map(str.split, r.stdout.splitlines()))
                if r.returncode or f"<{name}>:" not in r.stdout or calls != count:
                    return False, f"FAIL inline {opt} expected {count} calls in {name}\n{r.stdout}{r.stderr}"
        src = os.path.join(TESTS_DIR, "gnu", "error-attribute.c")
        cmd = [STOGIR_CC, *flags, "-O2", "-c", src, "-o", obj]
        for opts, invalid in (((), "-DINVALID"), (("-fno-inline-functions-called-once",), "-DINVALID_COPY")):
            r = run_cmd([*cmd, *opts])
            if r.returncode:
                return False, f"FAIL unexpected error attribute diagnostic {opts}\n{r.stderr}"
            r = run_cmd([*cmd, *opts, invalid])
            if r.returncode <= 0 or "error: call to 'bad_width'" not in r.stderr or "invalid width" not in r.stderr:
                return False, f"FAIL missing error attribute diagnostic {invalid}\n{r.stderr}"
    return True, "PASS inline flags, attributes, strong override, expression cost and single-use chains"


def test_opt_levels():
    """-O… is the level Clang takes it for, or an error: never silently none."""
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "level.c")
        with open(src, "w") as f:
            f.write("#include <math.h>\nint sum(const int *a, int n) { int s = 0; for (int i = 0; i < n; i++) s += a[i]; return s; }\n"
                    "double root(double x) { return sqrt(x); }\n")

        def made(*opts):
            obj = os.path.join(td, "level.o")
            r = run_cmd([STOGIR_CC, *opts, "-c", src, "-o", obj])
            if r.returncode:
                return None, r.stderr
            with open(obj, "rb") as f:
                return f.read(), r.stderr
        for option, same, warning in (("-O", ["-O1"], ""), ("-Og", ["-O1"], ""), ("-O4", ["-O3"], "using '-O3' instead"),
                                      ("-O9", ["-O3"], "using '-O3' instead"), ("-O123", ["-O3"], "using '-O3' instead"),
                                      ("-Ofast", ["-O3", "-ffast-math"], "'-Ofast' is deprecated")):
            got, err = made(option)
            if got is None or got != made(*same)[0] or (warning not in err if warning else err):
                return False, f"FAIL {option} is not {' '.join(same)}\n{err}"
        if made("-Ofast", "-O2")[0] != made("-O2")[0]:
            return False, "FAIL -O2 after -Ofast leaves its fast math"
        for option in ("-Osize", "-Oq", "-O2x", "-O-1"):
            got, err = made(option)
            if got is not None or "invalid optimization level" not in err:
                return False, f"FAIL {option} is accepted"
    return True, "PASS optimization levels"


FLOAT_FLAGS = ("-ffast-math", "-Ofast", "-Ofast -O2", "-ffast-math -fno-fast-math", "-fno-fast-math -Ofast",
               "-O2 -Ofast -fno-fast-math", "-ffinite-math-only", "-ffast-math -fno-finite-math-only",
               "-ffast-math -fmath-errno", "-ffast-math -ffp-contract=off", "-ffast-math -ftrapping-math",
               "-fno-math-errno", "-fmath-errno", "-O2")


def test_float_macros():
    """What the flags of floating point say of themselves to a program is what Clang's do."""
    told = ("__FAST_MATH__", "__FINITE_MATH_ONLY__", "__NO_MATH_ERRNO__", "__ARM_FP_FAST")
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "none.c")
        open(src, "w").close()
        for flags in FLOAT_FLAGS:
            ours, theirs = ([line for line in sorted(run_cmd([cc, *flags.split(), "-dM", "-E", src]).stdout.splitlines())
                             if line.split()[1:2] and line.split()[1] in told] for cc in (STOGIR_CC, CLANG))
            if ours != theirs or not ours:
                return False, f"FAIL macros of {flags}: {ours}, and Clang's {theirs}"
    return True, f"PASS macros of floating-point flags ({len(FLOAT_FLAGS)} choices)"


def test_loop_flags():
    """Check the two independent controls and last-option wins."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP loop flags (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "loop.o")
        # The scalar recurrence shifts once per iteration. Unrolling copies it.
        for filename, function, op, scalar_count, disable, enable in (
                ("73_counted_loops.c", "record", "shl", 1, "-fno-unroll-loops", "-funroll-loops"),
                ("78_byte_loads.c", "sum", "paddq", 0, "-fno-vectorize", "-ftree-loop-vectorize"),
                ("69_word_vectors.c", "mix", "xmm", 0, "-fno-tree-vectorize", "-fvectorize")):
            src = os.path.join(TESTS_DIR, filename)
            for opts, enabled in ((("-O2",), True), (("-O2", disable), False),
                                  (("-O2", disable, enable), True),
                                  (("-Os",), False), (("-O2", "-Oz"), False),
                                  (("-Os", "-O2"), True), ((enable, "-Oz"), True),
                                  (("-Os", enable), True)):
                # (What groups the rounds is off with the vectors where size is asked for.)
                if enable == "-funroll-loops" and enable in opts and len({"-Os", "-Oz"} & set(opts)):
                    continue
                r = run_cmd([STOGIR_CC, *opts, "-c", src, "-o", obj])
                if r.returncode:
                    return False, f"FAIL loop flags {opts} {filename}\n{r.stderr}"
                r = run_cmd(["objdump", "-d", "--no-show-raw-insn", "--disassemble=" + function, obj])
                count = r.stdout.count(op)
                valid = count > scalar_count if enabled else count == scalar_count
                if r.returncode or f"<{function}>:" not in r.stdout or not valid:
                    return False, f"FAIL loop flags {opts} in {function}\n{r.stdout}{r.stderr}"
        for opts, small in ((("-Os",), True), (("-O2", "-Oz"), True),
                            (("-Oz", "-O2"), False), (("-Os", "-O0"), False)):
            r = run_cmd([STOGIR_CC, *opts, "-dM", "-E", "-x", "c", os.devnull])
            if r.returncode or ("#define __OPTIMIZE_SIZE__ 1" in r.stdout) != small:
                return False, f"FAIL size macro with {opts}\n{r.stderr}"
    return True, "PASS scalar unrolling and loop vectorization flags"


def test_x64_elf_cross():
    """Verify cross-emitting valid x86-64 Linux ELF64 relocatable objects at -O0 and -O2."""
    src = os.path.join(TESTS_DIR, "01_arith_conv.c")
    if not os.path.exists(src):
        return None, "SKIP x64_elf"
    with tempfile.TemporaryDirectory() as td:
        for opt in LEVELS:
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
        probe = os.path.join(td, "probe.c")
        with open(probe, "w") as f:
            f.write("#define APPLY(x) x + 1\nint x = APPLY(3);\n")
        for flags, ok in [
            (["-DVALUE=1", "-DVALUE=2"], False),
            (["-DVALUE=1", "-UVALUE", "-DVALUE=2"], True),
            (["-DAPPLY(x)=x  + 1"], True),
            (["-DAPPLY(x)=x - 1"], False),
            (["-D__SIZEOF_INT128__=0"], False),
            (["-U__SIZEOF_INT128__", "-D__SIZEOF_INT128__=0"], True),
            (["-DVALUE=1", "-DVALUE=2", "-Wno-error"], True),
        ]:
            result = run_cmd([STOGIR_CC, "-Werror", *flags, "-E", probe])
            if (result.returncode == 0) != ok or (not ok and "redefined" not in result.stderr):
                return False, f"cmdline_macros redefinition check {flags}: {result.stderr}"
    return True, "PASS cmdline_macros (-D/-U in order, function-like -D)"


def test_target_aliases():
    for flags, arch, size in [
        (["--target=x86_64-linux-gnu"], "x86_64", 8),
        (["-target", "x86_64-pc-linux-gnu"], "x86_64", 8),
        (["--target", "i686-linux-gnu"], "i386", 4),
        (["-m64", "--target=i386-linux-gnu"], "x86_64", 8),
        (["--target=x86_64-linux-gnu", "-m32"], "i386", 4),
        (["--target=arm64-linux-gnu"], "aarch64", 8),
    ]:
        machine = run_cmd([STOGIR_CC, "-dumpmachine", *flags])
        if machine.returncode or machine.stdout.strip() != f"{arch}-unknown-linux-gnu":
            return False, f"FAIL target {flags} {machine.stdout} {machine.stderr}"
        pp = run_cmd([STOGIR_CC, *flags, "-E", "-dM", "-x", "c", os.devnull])
        macros = set(pp.stdout.splitlines())
        for name, value in [(f"__{arch}__", 1), ("__SIZEOF_POINTER__", size),
                            ("__SIZEOF_LONG__", size), ("__INT_MAX__", 2147483647)]:
            if pp.returncode or f"#define {name} {value}" not in macros:
                return False, f"FAIL target {flags} {name} {pp.stderr}"
    pp = run_cmd([STOGIR_CC, "--target=invalid-linux-gnu", "-E", "-x", "c", os.devnull])
    if not pp.returncode or "unsupported target" not in pp.stderr:
        return False, f"FAIL unsupported target diagnostic {pp.stderr}"
    return True, "PASS Linux target aliases, multilib and predefined macros"


def test_arch():
    """-arch names a macOS target's machine; any that is not compiled for is refused."""
    mac = ["-target", "arm64-apple-darwin"]
    with tempfile.TemporaryDirectory() as td:
        src, asm, out = (os.path.join(td, name) for name in ("a.c", "a.S", "a.o"))
        with open(src, "w") as f:
            f.write("int main(void) { return 0; }\n")
        with open(asm, "w") as f:
            f.write(".globl f\nf: ret\n")
        only = "arm64 is the only one supported on macOS"
        elf = "unsupported option '-arch' for target"
        refused = [
            ([*mac, "-arch", "x86_64"], f"unsupported architecture '-arch x86_64': {only}"),
            (["-arch", "x86_64", *mac], f"unsupported architecture '-arch x86_64': {only}"),
            ([*mac, "-arch", "arm64", "-arch", "x86_64"], f"unsupported architecture '-arch x86_64': {only}"),
            ([*mac, "-arch", "arm64e"], f"unsupported architecture '-arch arm64e': {only}"),
            ([*mac, "-arch", "sparc"], f"unsupported architecture '-arch sparc': {only}"),
            ([*mac, "-arch"], "missing argument to '-arch'"),
            (["-target", "x86_64-unknown-linux-gnu", "-arch", "x86_64"], elf),
            (["-arch", "arm64", "--target=aarch64-linux-gnu"], elf),
        ]
        if platform.system() == "Darwin":
            refused.append((["-arch", "x86_64"], only))
        for flags, message in refused:
            for mode in (["-c", src], ["-S", src], ["-E", src], ["-c", asm], ["-dumpmachine"], [src]):
                if os.path.exists(out):
                    os.remove(out)
                r = run_cmd([STOGIR_CC, *mode, "-o", out, *flags])
                if r.returncode != 1 or message not in r.stderr or os.path.exists(out):
                    return False, f"FAIL -arch {mode} {flags}: exit {r.returncode}, expected {message!r}\n{r.stderr}"
        for flags in ([*mac, "-arch", "arm64"], [*mac, "-arch", "arm64", "-arch", "arm64"],
                      ["-arch", "arm64", "-target", "x86_64-apple-darwin"]):
            machine = run_cmd([STOGIR_CC, "-dumpmachine", *flags])
            macros = run_cmd([STOGIR_CC, "-E", "-dM", src, *flags])
            if machine.stdout != "arm64-apple-darwin\n" or "#define __arm64__ 1" not in macros.stdout:
                return False, f"FAIL -arch {flags}\n{machine.stdout}{machine.stderr}{macros.stderr}"
            r = run_cmd([STOGIR_CC, "-c", src, "-o", out, *flags])
            if r.returncode:
                return False, f"FAIL -arch {flags}\n{r.stderr}"
            with open(out, "rb") as f:
                if f.read(8) != bytes.fromhex("cffaedfe0c000001"):
                    return False, f"FAIL -arch {flags} did not write an arm64 Mach-O object"
        if platform.system() == "Darwin":
            exe = os.path.join(td, "a")
            r = run_cmd([STOGIR_CC, "-arch", "arm64", src, asm, "-o", exe])
            if r.returncode or run_cmd([exe]).returncode:
                return False, f"FAIL -arch arm64 did not link a program that runs\n{r.stderr}"
    return True, "PASS -arch"


def test_dialects():
    src = os.path.join(TESTS_DIR, "cmdline", "gnu89.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "dialect")
        for opts in (["-std=gnu89", "-DLEGACY"], ["-ansi", "-DLEGACY"],
                     ["-std=gnu11", "-fgnu89-inline", "-Wno-implicit-function-declaration"]):
            for level in LEVELS:
                cc = run_cmd([STOGIR_CC, *opts, level, src, "-o", exe])
                if cc.returncode or run_cmd([exe]).returncode:
                    return False, f"FAIL {opts} {level} {cc.stderr}"
        for opts in (["-std=c99"], ["-std=gnu89", "-Werror=implicit-function-declaration"]):
            cc = run_cmd([STOGIR_CC, *opts, "-fgnu89-inline", "-c", src, "-o", exe])
            if not cc.returncode or "call to undeclared function 'later'" not in cc.stderr:
                return False, f"FAIL implicit declaration diagnostic with {opts} {cc.stderr}"
        src = os.path.join(TESTS_DIR, "cmdline", "implicit_math.c")
        for opts in (["-std=gnu89"], ["-std=gnu17", "-Wno-implicit-function-declaration"]):
            for level in LEVELS:
                cc = run_cmd([STOGIR_CC, *opts, level, src, "-lm", "-o", exe])
                if cc.returncode or run_cmd([exe]).returncode:
                    return False, f"FAIL implicit math declarations {opts} {level} {cc.stderr}"
        for opts in (["-DOTHER_DECLARATIONS"], ["-DDISABLED", "-fno-builtin"],
                     ["-DDISABLED", "-fno-builtin-sqrt", "-fno-builtin-fabs"]):
            cc = run_cmd([STOGIR_CC, "-std=gnu89", "-O3", *opts, "-c", src, "-o", exe])
            if cc.returncode:
                return False, f"FAIL nonstandard math declarations {opts} {cc.stderr}"
        src = os.path.join(TESTS_DIR, "cmdline", "names.c")
        for std, names in (("gnu89", 1), ("c89", 2), ("iso9899:199409", 2), ("c99", 0), ("gnu99", 0), ("gnu17", 0), ("", 0)):
            for level in LEVELS:
                cc = run_cmd([STOGIR_CC, *(["-std=" + std] if std else []), f"-DNAMES={names}", level, src, "-o", exe])
                if cc.returncode or run_cmd([exe]).returncode:
                    return False, f"FAIL names and keywords of {std} {level} {cc.stderr}"
        # What each says it is, and none is GNU C17.
        macros = os.path.join(td, "macros.c")
        with open(macros, "w") as f:
            f.write("__STRICT_ANSI__ __STDC_VERSION__\n")
        for std, version in (("89", None), ("99", 199901), ("11", 201112), ("17", 201710), ("2x", 202311), ("23", 202311), (None, 201710)):
            for kind, strict in (("gnu", "__STRICT_ANSI__"), ("c", "1")) if std else ((None, "__STRICT_ANSI__"),):
                said = run_cmd([STOGIR_CC, *([f"-std={kind}{std}"] if std else []), "-E", "-P", macros]).stdout.split()
                if said != [strict, f"{version}L" if version else "__STDC_VERSION__"]:
                    return False, f"FAIL macros of {kind}{std}: {said}"
        # Each is a keyword where it is one.
        for std, names in (("gnu89", 2), ("c99", 1), ("gnu17", 1)):
            if run_cmd([STOGIR_CC, "-std=" + std, f"-DNAMES={names}", "-c", src, "-o", exe]).returncode == 0:
                return False, f"FAIL keywords of {std} taken for names"
        src = os.path.join(TESTS_DIR, "cmdline", "tokens.c")
        for std in ("c90", "iso9899:199409", "c99"):
            cc = run_cmd([STOGIR_CC, "-std=" + std, "-O2", src, "-o", exe])
            if cc.returncode or run_cmd([exe]).returncode:
                return False, f"FAIL preprocessing token boundaries in {std} {cc.stderr}"
        src = os.path.join(TESTS_DIR, "cmdline", "array_qualifiers.c")
        for std in ("c11", "gnu11", "c17", "c23", "gnu23"):
            cc = run_cmd([STOGIR_CC, "-std=" + std, "-O2", src, "-o", exe])
            if cc.returncode or run_cmd([exe]).returncode:
                return False, f"FAIL array parameters and conditional types in {std} {cc.stderr}"
        src = os.path.join(TESTS_DIR, "cmdline", "float_versions.c")
        for std in ("c90", "c99", "c11", "c17", "c23"):
            cc = run_cmd([STOGIR_CC, "-std=" + std, "-fsyntax-only", src])
            if cc.returncode:
                return False, f"FAIL float.h macro visibility in {std}\n{cc.stderr}"
        src = os.path.join(TESTS_DIR, "cmdline", "conversions.c")
        opts = ["-std=gnu17", "-Wno-implicit-function-declaration", "-Wno-int-conversion",
                "-flax-vector-conversions"]
        cc = run_cmd([STOGIR_CC, *opts, "-O2", src, "-o", exe])
        if cc.returncode or run_cmd([exe]).returncode:
            return False, f"FAIL GNU conversions {cc.stderr}"
        for switch, message in (("-Werror=int-conversion", "pointer to integer conversion"),
                                ("-fno-lax-vector-conversions", "incompatible vector conversion")):
            cc = run_cmd([STOGIR_CC, *opts, switch, "-c", src, "-o", exe])
            if not cc.returncode or message not in cc.stderr:
                return False, f"FAIL {switch} {cc.stderr}"
    return True, "PASS GNU89 promotions, inline linkage and GNU conversions"


def test_conditional_directives():
    src = os.path.join(TESTS_DIR, "cmdline", "pp_conditions.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "conditions")
        for opts in (["-std=c11"], ["-std=c2x", "-DC23", "-DEXTENSIONS"],
                     ["-std=gnu11", "-DGNU_MODE", "-DEXTENSIONS"],
                     ["-std=gnu23", "-DGNU_MODE", "-DC23", "-DEXTENSIONS"]):
            r = run_cmd([STOGIR_CC, *opts, "-Achoice=first", "-A", "choice(second)",
                         "-A-choice=second", "-I", os.path.dirname(src), "-O2", src, "-o", exe])
            if r.returncode or run_cmd([exe]).returncode:
                return False, f"FAIL conditional directives {opts}\n{r.stderr}"
        queries = os.path.join(td, "queries.c")
        with open(queries, "w") as f:
            f.write("#define A aligned\n__has_attribute(A)\n__has_c_attribute(nodiscard)\n"
                    "__has_builtin(__builtin_memcpy)\n")
        r = run_cmd([STOGIR_CC, "-E", "-P", "-std=c23", queries])
        if r.returncode or r.stdout.strip().splitlines() != ["1", "202003L", "1"]:
            return False, f"FAIL feature query line boundaries\n{r.stdout}{r.stderr}"
        # A probe can be an object-like alias. Resolve quoted names and
        # include_next at the use site, even when the alias came from outside.
        first, second = (os.path.join(td, s) for s in ("first", "second"))
        os.mkdir(first)
        os.mkdir(second)
        for folder, name in ((first, "local.h"), (second, "next.h")):
            with open(os.path.join(folder, name), "w") as f:
                f.write("#error a header probe must not include its operand\n")
        with open(os.path.join(first, "probe.h"), "w") as f:
            f.write('''#define TARGET "local.h"
#define local renamed
#define OPEN HAS(
#define QUOTE(x) #x
#if !HAS(TARGET) || !OPEN <local.h>) || HAS(<absent.h>)
#error header aliases or unexpanded angle name
#elif !NEXT(QUOTE(next.h)) || NEXT(<local.h>)
#error wrong include_next starting directory
#endif
''')
        with open(queries, "w") as f:
            f.write("#define HAS __has_include\n#define NEXT __has_include_next\n#include <probe.h>\n")
        r = run_cmd([STOGIR_CC, "-E", "-P", "-I", first, "-I", second, queries])
        if r.returncode:
            return False, f"FAIL macro-expanded header probes\n{r.stderr}"
        invalid = os.path.join(td, "invalid.c")
        for text, message in (
            ("#elifdef A", "#elifdef without #if"),
            ("#if 0\n#elifndef 7\n#endif", "macro names must be identifiers"),
            ("#if 1\n#else\n#elifdef B\n#endif", "#elifdef after #else"),
            ("#ifdef X\n#else\n#else\n#endif", "#else after #else"),
            ("#if 0", "unterminated conditional"),
            ("#if 1 && (0 ? 1 : 2 / 0)\n#endif", "division by zero"),
            ("#if 0 && (1 + )\n#endif", "preprocessor expression"),
            ("#if defined(3)\n#endif", "defined requires a macro name"),
            ("#define HAS __has_include\n#if HAS(<stddef.h>\n#endif", "missing ')' after __has_include"),
            ("#if __has_include()\n#endif", "expected a header name"),
            ("#define BAD(x) x ##", "'##' cannot appear"),
            ("#define BAD(x) # missing", "not followed by a macro parameter"),
            ("#define JOIN(x,y) x ## y\nJOIN(+,*)", "valid preprocessing token"),
        ):
            with open(invalid, "w") as f:
                f.write(text + "\n")
            r = run_cmd([STOGIR_CC, "-E", "-std=c23", invalid])
            if not r.returncode or message not in r.stderr:
                return False, f"FAIL expected {message!r} for {text!r}\n{r.stderr}"
    return True, "PASS conditional directives, macro rescan and paste diagnostics"


def test_preprocessor_diagnostics():
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "input.c")

        def compile_text(text, mode="-E", std="c11"):
            with open(src, "w") as f:
                f.write(text + "\n")
            return run_cmd([STOGIR_CC, "-std=" + std, mode, src])

        for text, message in (
            ("#define 123 x", "macro identifier"),
            ("#define defined 1", "macro identifier"),
            ("#define F(x x) x", "invalid parameter list"),
            ("#define F(x, x) x", "duplicate macro parameter"),
            ("#define F(" + ",".join(f"x{i}" for i in range(20)) + ",x3) x3",
             "duplicate macro parameter"),
            ("#define F(..., x) x", "invalid parameter list"),
            ("#define F(x, y, ...) x\nF(1)", "wrong number of arguments"),
            ("#define F(x) x\nF(1, 2)", "wrong number of arguments"),
            ("#define F() 42\nF(,)", "wrong number of arguments"),
            ("#undef 123", "macro identifier"),
            ("#misspelled", "invalid preprocessing directive"),
            ("_Pragma 42", "_Pragma requires"),
            ("#if 0\n/*", "unterminated comment"),
        ):
            r = compile_text(text)
            if not r.returncode or message not in r.stderr:
                return False, f"FAIL expected {message!r} for {text!r}\n{r.stderr}"

        for literal, message in (
            ("0xe-1", "invalid integer constant"),
            ("08", "invalid integer constant"),
            ("0x", "invalid integer constant"),
            ("0b102", "invalid integer constant"),
            ("1lL", "invalid integer constant"),
            ("1uul", "invalid integer constant"),
            ("''", "empty character constant"),
            ("L''", "empty character constant"),
            (r"'\x'", "hex escape"),
            (r"U'\u123'", "incomplete universal character"),
            (r"U'\ud800'", "invalid universal character"),
            (r"U'\U00110000'", "invalid universal character"),
        ):
            for text, mode in ((f"#if {literal}\n#endif", "-E"),
                               (f"int value = {literal};", "-fsyntax-only")):
                r = compile_text(text, mode)
                if not r.returncode or message not in r.stderr:
                    return False, f"FAIL expected {message!r} for {text!r}\n{r.stderr}"

        with open(os.path.join(td, "system.h"), "w") as f:
            f.write("#pragma GCC system_header\n// comment in a system header\nint ok;\n")
        r = compile_text('#include "system.h"\n#if 0\n// ignored\n#endif\n'
                         'int value = 12 //**/ 3;', "-fsyntax-only", "c90")
        if r.returncode:
            return False, f"FAIL C90 comment handling\n{r.stderr}"
        r = compile_text("// invalid", "-E", "c90")
        if not r.returncode or "ISO C90" not in r.stderr:
            return False, f"FAIL expected C90 comment diagnostic\n{r.stderr}"
        r = compile_text(r"""
#define STR(x) #x
#define EMPTY(x) 1
#if EMPTY() != 1 || 0xF'FLLU != 255 || 0'7 != 7 || U'\u0061' != 97
#error literal or empty macro argument
#endif
#if 0
#bad
#if 0xe-1
#endif
#endif
const char *a = STR(\);
const char *b = STR(\\);
const char *c = "\\x";
""", "-fsyntax-only", "c23")
        if r.returncode:
            return False, f"FAIL literal, stringification or skipped group\n{r.stderr}"
    return True, "PASS macro arguments, C90 comments and literal diagnostics"


def test_builtin_flags():
    src = os.path.join(TESTS_DIR, "cmdline", "builtins.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "builtins")
        for opt, expected in (("-fno-builtin-llabs", -2), ("-fno-builtin", -2),
                              ("-ffreestanding", -2), ("-fno-builtin-abs", 9)):
            for level in LEVELS:
                cc = run_cmd([STOGIR_CC, opt, f"-DEXPECTED={expected}", level, src, "-o", exe])
                if cc.returncode:
                    return False, f"FAIL {opt} {level} {cc.stderr}"
                result = run_cmd([exe])
                if result.returncode:
                    return False, f"FAIL {opt} {level} builtin control, exit {result.returncode}"
    return True, "PASS library builtin flags and explicit intrinsics"


def test_kept_calls():
    """What the flags say is no builtin is called, though the backend knows the library's by name."""
    src = os.path.join(TESTS_DIR, "cmdline", "kept_calls.c")
    names = {n: n for n in ("memcpy", "memmove", "memset", "memcmp", "bcmp", "strlen", "strcmp", "strncmp", "pow", "powf")}
    names["unread"] = "memcmp"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "kept.o")
        for level in LEVELS:
            for call, routine in names.items():
                for flag in ("", "-fno-builtin", "-ffreestanding", f"-fno-builtin-{routine}"):
                    if not flag and level == "-O0":
                        continue
                    cc = run_cmd([STOGIR_CC, level, "-fno-math-errno", *([flag] if flag else []), f"-DCALL={call}_", "-c", src, "-o", obj])
                    if cc.returncode:
                        return False, f"FAIL {level} {flag} {call}\n{cc.stderr}"
                    nm = run_cmd(["nm", "-u", obj])
                    found = {line.split()[-1].removeprefix("_") for line in nm.stdout.splitlines() if line.strip()}
                    if nm.returncode or (routine in found) != bool(flag):
                        return False, f"FAIL {level} {flag} {call}: calls {found}"
    return True, "PASS calls that are to stay"


def test_literal_append():
    src = os.path.join(TESTS_DIR, "cmdline", "append_contract.c")
    checks = (("", "strlen"), ("-DOTHER", "strcat"), ("-DRENAME", "my_append"),
              ("-DWEAK", "strcat"), ("-DCHECKED", "strcat_chk"),
              ("-ffreestanding", "strcat"), ("-fno-builtin", "strcat"),
              ("-fno-builtin-strlen", "strcat"), ("-fno-builtin-strcat", "strcat"))
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "append.o")
        for level in ("-O2", "-O3"):
            for flag, expected in checks:
                cc = run_cmd([STOGIR_CC, level, "-w", *([flag] if flag else []), "-c", src, "-o", obj])
                if cc.returncode:
                    return False, f"FAIL literal append {flag} {level} {cc.stderr}"
                nm = run_cmd(["nm", "-u", obj])
                names = {line.split()[-1].lstrip("_") for line in nm.stdout.splitlines() if line.strip()}
                actual = names.intersection({sym for _, sym in checks})
                if nm.returncode or actual != {expected}:
                    return False, f"FAIL {level} {flag} expected {expected}, got {names} {nm.stderr}"
    return True, "PASS literal append declarations, bounds checks and builtin permissions"


def test_integer_format():
    src = os.path.join(TESTS_DIR, "cmdline", "integer_format.c")
    fallback = os.path.join(TESTS_DIR, "cmdline", "format_contract.c")
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "format.o")
        exe = os.path.join(td, "format")
        for level in ("-O2", "-O3"):
            cc = run_cmd([STOGIR_CC, level, "-c", src, "-o", obj])
            if cc.returncode:
                return False, f"FAIL {level} integer format {cc.stderr}"
            nm = run_cmd(["nm", "-u", obj])
            if nm.returncode or "sprintf" in nm.stdout:
                return False, f"FAIL {level} expected inline integer output {nm.stdout} {nm.stderr}"
            cc = run_cmd([CLANG, "-O0", "-DDRIVER", src, obj, "-o", exe])
            if cc.returncode:
                return False, f"FAIL integer format driver {cc.stderr}"
            r = run_cmd([exe])
            if r.returncode:
                return False, f"FAIL {level} integer output {r.stderr} exit {r.returncode}"
        for flag in ("-DOTHER", "-DWEAK", "-DRENAME", "-DSMALL", "-DSIDE_EFFECT", "-DPAD", "-DLONG",
                     "-DMORE", "-DVARIABLE", "-ffreestanding", "-fno-builtin", "-fno-builtin-sprintf", "-Os"):
            cc = run_cmd([STOGIR_CC, "-O2", flag, "-w", "-c", fallback, "-o", obj])
            if cc.returncode:
                return False, f"FAIL format contract {flag} {cc.stderr}"
            nm = run_cmd(["nm", "-u", obj])
            names = {s.split()[-1].lstrip("_") for s in nm.stdout.splitlines() if s.strip()}
            expected = ("other_format" if flag == "-DRENAME" else
                        "sprintf_chk" if flag in ("-DSMALL", "-DSIDE_EFFECT") else "sprintf")
            if nm.returncode or expected not in names:
                return False, f"FAIL {flag} expected {expected}, got {names} {nm.stderr}"
    return True, "PASS integer formatting, exact writes, checked bounds and library overrides"


def test_own_memory():
    """A program's own memcpy, memmove, memset and bzero never come to call themselves."""
    src = os.path.join(TESTS_DIR, "cmdline", "own_memory.c")
    ways = ("written out", "in functions they call", "by asm label", "by alias", "by the compiler's own")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "own_memory")
        for how, way in enumerate(ways):
            if way == "by alias" and sys.platform == "darwin":
                continue  # Mach-O has no aliases
            for size in (64, 200, 4096):
                for level in LEVELS:
                    for flags in ((), ("-ffreestanding",)):
                        cc = run_cmd([STOGIR_CC, level, *flags, f"-DHOW={how}", f"-DSIZE={size}", src, "-o", exe])
                        if cc.returncode:
                            return False, f"FAIL {way}, {size} bytes, {level} {cc.stderr}"
                        result = run_cmd([exe])
                        if result.returncode:
                            return False, (f"FAIL {way}, {size} bytes, {level} {' '.join(flags)}: "
                                           f"exit {result.returncode}\n{result.stdout}")
    return True, "PASS a program's own memcpy, memmove, memset and bzero"


def test_copy_loops():
    """Check both the decision to introduce memcpy and every byte the loop visits."""
    src = os.path.join(TESTS_DIR, "cmdline", "copy_loops.c")
    apple_arm = sys.platform == "darwin" and platform.machine() == "arm64"
    linux_x64 = sys.platform == "linux" and platform.machine() == "x86_64"
    options = ("", "-DWRAP", "-DSPARSE", "-DFIXED", "-DALIAS", "-DVOLATILE",
               "-DRENAME", "-DOVERRIDE", "-ffreestanding", "-fno-builtin-memcpy", "-fno-builtin")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "copy")
        obj = exe + ".o"
        for level in ("-O2", "-O3"):
            for flag in options:
                cmd = [STOGIR_CC, level, *([flag] if flag else []), src]
                cc = run_cmd([*cmd, "-c", "-o", obj])
                if cc.returncode:
                    return False, f"FAIL copy loop {level} {flag} {cc.stderr}"
                nm = run_cmd(["nm", "-u", obj])
                names = {line.split()[-1].lstrip("_") for line in nm.stdout.splitlines() if line.strip()}
                if nm.returncode or ("memcpy" in names) != ((apple_arm or linux_x64) and not flag) or "special_copy" in names:
                    return False, f"FAIL copy loop symbols {level} {flag} {names} {nm.stderr}"
                cc = run_cmd([*cmd, "-DRUN", "-o", exe])
                if cc.returncode:
                    return False, f"FAIL copy loop link {level} {flag} {cc.stderr}"
                r = run_cmd([exe])
                if r.returncode:
                    return False, f"FAIL copy loop {level} {flag} exit {r.returncode} {r.stderr}"
    return True, "PASS whole-loop copies, address steps, aliasing and library permissions"


def test_record_registers():
    """Records of misaligned fields and of vectors go between our objects and those of the system's compiler."""
    src = os.path.join(TESTS_DIR, "cmdline", "misaligned_fields.c")
    other = shutil.which("gcc") or shutil.which("clang")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "fields")
        makers = [(STOGIR_CC, STOGIR_CC)] + ([(STOGIR_CC, other), (other, STOGIR_CC)] if other else [])
        for level in ("-O0", "-O1", "-O2", "-Oz"):
            for pair in makers:
                objects = []
                for who, cc in enumerate(pair, 1):
                    objects.append(os.path.join(td, f"{who}.o"))
                    made = run_cmd([cc, level if cc == STOGIR_CC else "-O1", "-w", f"-DWHO={who}",
                                    *(["-DMIXED"] if pair[0] != pair[1] else []), "-c", src, "-o", objects[-1]])
                    if made.returncode:
                        return False, f"FAIL records of misaligned fields and vectors, {level} {cc}: {made.stderr}"
                linked = run_cmd([other or STOGIR_CC, *objects, "-o", exe])
                result = run_cmd([exe]) if linked.returncode == 0 else linked
                if result.returncode:
                    return False, f"FAIL records of misaligned fields and vectors, {level} {pair}: {result.stdout}{result.stderr}"
    return True, "PASS records of misaligned fields and of vectors, with another compiler's"


def last_calls(seed, count=120):
    """C whose functions end by calling another, with more of each kind of argument than there are
    registers for, in another order, some more than once. Half are in WHO 1 and half in 2, each called from the other."""
    draw = random.Random(seed)
    kinds = {"i": ("int", "{}", "{}"), "l": ("long", "{}", "{}"), "f": ("float", "{}", "{}"), "d": ("double", "{}", "{}"), "h": ("_Float16", "{}", "{}"), "R": ("R", "(R){{ {0}, {0} + 1, {0} + 2 }}", "((double){0}.a + (double){0}.b * 3 + (double){0}.c * 5)"),
             "V": ("V", "(V){{ {0}000000007L, {0}000000013L }}", "({0}[0] % 100003 * 3 + {0}[1] % 100019)"), "F": ("F", "(F){{ {0}, {0} + 1, {0} + 2, {0} + 3 }}", "({0}[0] + {0}[1] * 3 + {0}[2] * 5 + {0}[3] * 7)"),
             "P": ("P", "(P){{ {0}, {0} + 9 }}", "({0}.a + {0}.b * 3)"), "Q": ("Q", "(Q){{ {0}, {0} + 4 }}", "({0}.a + {0}.b * 5)")}
    kinds["T"] = ("T", "(T){{ {{ {0}, {0} + 1, {0} + 2 }} }}", "({0}.a[0] + {0}.a[1] * 3 + {0}.a[2] * 5)")
    kinds["U"] = ("U", "(U){{ {{ {0}, {0} + 1, {0} + 2, {0} + 3, {0} + 4 }} }}", "({0}.a[0] + {0}.a[1] * 3 + {0}.a[4] * 5)")
    out = ["#include <stdio.h>", "typedef long V __attribute__((vector_size(16))); typedef float F __attribute__((vector_size(16)));",
           "typedef struct { long a, b; } P; typedef struct { double a, b; } Q; typedef struct { _Float16 a, b, c; } R;",
           "typedef struct { long a[3]; } T; typedef struct { long a[5]; } U;"]
    calls = []
    for k in range(count):
        given = [draw.choice(draw.choice(("V", "F", "VF", "VFdf", "ilVF", "ildfVFPQ", "dfQ", "ilP", "h", "hfdV", "RRh", "hlRi", "T", "TU", "TUlV", "UdiP"))) for _ in range(draw.randint(1, 22))]
        order = list(range(len(given)))
        for i, a in enumerate(given):        # exchanged only with others of its kind, so that a jump can do
            j = draw.choice([j for j, b in enumerate(given) if a == b])
            order[i], order[j] = order[j], order[i]
        if draw.random() < 0.4:              # and some of them passed more than once, in the place of others
            order = [draw.choice([j for j, b in enumerate(given) if a == b]) if draw.random() < 0.5 else order[i]
                     for i, a in enumerate(given)]
        params = ", ".join(f"{kinds[a][0]} a{i}" for i, a in enumerate(given))
        weigh = " + ".join(f"{i + 1} * (double){kinds[a][2].format(f'a{i}')}" for i, a in enumerate(given))
        out.append(f"double end{k}({params}); double begin{k}({params});")
        out.append(f"#if WHO == {k % 2 + 1}\ndouble end{k}({params}) {{ return {weigh}; }}\n#else")
        out.append(f"double begin{k}({params}) {{ return end{k}({', '.join(f'a{i}' for i in order)}); }}\n#endif")
        values = [draw.randint(1, 1000) for _ in given]
        passed = ", ".join(kinds[a][1].format(v) for a, v in zip(given, values))
        def one(a, v):
            return {"V": (v * 10**9 + 7) % 100003 * 3 + (v * 10**9 + 13) % 100019, "F": v * 16 + 34, "P": v * 4 + 27, "Q": v * 6 + 20, "R": v * 9 + 13, "T": v * 9 + 13, "U": v * 9 + 23}.get(a, v)
        want = sum((i + 1) * one(given[j], values[j]) for i, j in enumerate(order))
        calls.append(f"    if (begin{k}({passed}) != {want}) {{ printf(\"{k}: {''.join(given)}\\n\"); bad = 1; }}")
    out += ["#if WHO == 1", "int main(void)", "{", "    int bad = 0;", *calls, "    return bad;", "}", "#endif"]
    return "\n".join(out) + "\n"


def test_last_calls():
    """Calls that a function ends with, of more arguments than registers, with another compiler's code."""
    other = shutil.which("gcc") or shutil.which("clang")
    whose = [(STOGIR_CC, level) for level in ("-O0", "-O1", "-O2", "-Oz")] + ([(other, "-O1")] if other else [])
    with tempfile.TemporaryDirectory() as td, concurrent.futures.ThreadPoolExecutor(4) as pool:
        def at(seed, k, who):
            return os.path.join(td, f"{seed}-{k}-{who}.o")

        def compiled(job):
            seed, k, who = job
            cc, level = whose[k]
            made = run_cmd([cc, level, "-w", *(["-Wno-psabi"] if cc != STOGIR_CC else []), f"-DWHO={who}",
                            "-c", os.path.join(td, f"{seed}.c"), "-o", at(*job)])
            return f"seed {seed} {level} {cc}: {made.stderr}" if made.returncode else ""

        def ran(job):
            seed, one, two = job
            exe = os.path.join(td, f"{seed}-{one}-{two}")
            linked = run_cmd([other or STOGIR_CC, at(seed, one, 1), at(seed, two, 2), "-o", exe])
            result = run_cmd([exe]) if linked.returncode == 0 else linked
            return f"seed {seed} {whose[one]} {whose[two]}: {result.stdout}{result.stderr}" if result.returncode else ""

        seeds = range(2)
        for seed in seeds:
            with open(os.path.join(td, f"{seed}.c"), "w") as f:
                f.write(last_calls(seed))
        n = len(whose)
        jobs = [(seed, k, who) for seed in seeds for k in range(n) for who in (1, 2)]
        pairs = [(seed, a, b) for seed in seeds for a in range(n) for b in range(n) if a == b or (other and n - 1 in (a, b))]
        for bad in [*pool.map(compiled, jobs)]:
            if bad:
                return False, f"FAIL last calls, {bad}"
        for bad in pool.map(ran, pairs):
            if bad:
                return False, f"FAIL last calls, {bad}"
    return True, "PASS calls that a function ends with, of more arguments than registers"


def test_header_macros():
    """A header and the same definitions in the main file must expand identically."""
    definitions = r"""
#define FACTOR 13
#define SCALE(x, y) (((x) * FACTOR + (y)) + ((y) * FACTOR + (x)))
#define CONSTANT (((FACTOR << 1) + FACTOR + 1) * (1 + FACTOR))
#define DUMP_ONLY (1 + 2 + 3 + 4 + 5 + 6 + 7 + 8 + 9 + 10)
#define ESCAPED "macro replacement lists with a quoted \" character"
#define PASTE(a, b) a ## b + CONSTANT + 1 + 2 + 3 + 4 + 5
#define OPTIONAL(...) SCALE(1, 3) + (15 * 5) __VA_OPT__(+ __VA_ARGS__)
#define COMMENTED 5 + /* a comment longer than thirty two characters
                      on two physical lines */ 6
#define JOINED 1 + 2 + 3 + 4 + 5 + 6 + 7 + 8 + 9 + 10 + \
               11
#define PLACE ((1 + 2 + 3 + 4 + __LINE__) + (1 + 2 + 3 + 4))
#if 0
#define MISSING(x) long unused replacement list (x) with arbitrary tokens
#endif
"""
    # Expansion batches have short-lived arenas. Reuse a replacement
    # first encountered after entering one, including through push/pop.
    padding = " + ".join(["FACTOR"] * 1800)
    use = f"""
#line 100 "same.c"
int value = {padding} + CONSTANT + SCALE(4, 5);
#pragma push_macro("SCALE")
#undef SCALE
#define SCALE(x, y) 0
int zero = SCALE(1, 2);
#pragma pop_macro("SCALE")
int x = SCALE(9, 11) + CONSTANT + OPTIONAL(5) + JOINED + COMMENTED + PLACE;
int y = PASTE(CONST, ANT);
const char *str = ESCAPED;
"""
    with tempfile.TemporaryDirectory() as td:
        header = os.path.join(td, "definitions.h")
        source = os.path.join(td, "probe.c")
        with open(header, "w") as f:
            f.write(definitions)
        for flags in ([], ["-dD"], ["-dM"]):
            outputs = []
            for prefix in (definitions, '#include "definitions.h"\n'):
                with open(source, "w") as f:
                    f.write(prefix + use)
                result = run_cmd([STOGIR_CC, "-std=c23", "-E", *flags, source])
                if result.returncode:
                    return False, f"FAIL header definitions {flags}\n{result.stderr}"
                outputs.append(result.stdout)
            if outputs[0] != outputs[1]:
                return False, f"FAIL header definitions {flags} changed macro expansion"
        for definition in ("#define BAD(x) # unknown + 1 + 2 + 3 + 4 + 5 + 6 + 7 + 8",
                           "#define BAD(x) x + 1 + 2 + 3 + 4 + 5 + 6 + 7 + 8 ##",
                           "#define BAD(...) __VA_OPT__(1 + 2 + 3 + 4 + 5 + 6 + 7 + 8",
                           "#define BAD(x) a long unterminated block comment /*"):
            with open(header, "w") as f:
                f.write(definition + "\n")
            result = run_cmd([STOGIR_CC, "-std=c23", "-E", source])
            if not result.returncode or "definitions.h" not in result.stderr:
                return False, f"FAIL missing definition-time error for {definition}"
    return True, "PASS header macro expansion, dumps and invalid unused definitions"


def test_macro_dumps():
    with tempfile.TemporaryDirectory() as td:
        defs = os.path.join(td, "from_macros.h")
        force = os.path.join(td, "forced.h")
        source = os.path.join(td, "probe.c")
        with open(defs, "w") as f:
            f.write("ignored text\n#define BASE 13\n#define GONE 8\n#define SUM(a,...) a + __VA_ARGS__\n")
        with open(force, "w") as f:
            f.write("#if BASE != 13\n#error imacros must precede include\n#endif\nint forced = BASE;\n")
        with open(source, "w") as f:
            f.write('#ifndef __has_include\n#error missing __has_include\n#endif\n'
                    '#define HEADER(x) #x\n#if !defined(__has_include) || !__has_include(HEADER(forced.h))\n'
                    '#error missing local header\n#endif\n'
                    '#undef GONE\n#define REF BASE\n#define NAMED(x,rest...) x,rest\nint v = SUM(REF, 4);\n')
        args = [STOGIR_CC, "-include", force, "-imacros", defs, source]
        r = run_cmd([*args, "-fsyntax-only"])
        if r.returncode:
            return False, f"FAIL -imacros\n{r.stderr}"
        for mode in ("-dD", "-dM"):
            r = run_cmd([*args, "-E", mode])
            lines = r.stdout.splitlines()
            for item in ("#define BASE 13", "#define REF BASE", "#define SUM(a,...) a + __VA_ARGS__",
                         "#define NAMED(x,rest...) x,rest"):
                if r.returncode or lines.count(item) != 1 or "ignored text" in r.stdout:
                    return False, f"FAIL {mode} for {item}\n{r.stderr}"
            ordered = ["#define GONE 8", "int forced = 13;", "#undef GONE", "int v = 13 + 4;"]
            if mode == "-dD":
                if not all(x in lines for x in ordered) or sorted(ordered, key=lines.index) != ordered:
                    return False, f"FAIL -dD order\n{r.stdout[-400:]}"
            elif any(x in lines for x in ordered) or not all(x.startswith("#define ") for x in lines if x):
                return False, f"FAIL -dM left non-definitions\n{r.stdout[-400:]}"
    return True, "PASS macro dumps, macro-only headers and include queries"


def test_physical_lines():
    """Normalize trigraphs and line endings before removing a physical line."""
    cases = [
        (b"??=define VAL 38??/\r\n9\r\nVAL __LINE__\rnext __LINE__\r\n", b"389 3 next 4"),
        (b"alpha\\\rbravo __LINE__\ncharlie??/\ndelta __LINE__\r\n", b"alphabravo 2 charliedelta 4"),
        (b'"??=??(??)??!??<??>??-??\'" __LINE__\n', b'"#[]|{}~^" 1'),
        (b'"????!??x" __LINE__\r\n', b'"??|??x" 1'),
        (b'"?\\\n?=" __LINE__\n', b'"??=" 2'),
        (b"A\\\r\n??/\rB\\\nC __LINE__\n", b"ABC 4"),
        (b"//aa??/\r\nbb\r\nword __LINE__\r", b"word 3"),
        (b" " * 65534 + b"X??/\r\nY __LINE__\n", b"XY 2"),
        (b'"??x" __LINE__\n', b'"??x" 1'),
    ]
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "lines.c")
        for data, expected in cases:
            with open(src, "wb") as f:
                f.write(data)
            p = subprocess.run([STOGIR_CC, "-std=c11", "-E", "-P", src],
                               env=ENV, capture_output=True, timeout=30)
            if p.returncode or p.stdout.split() != expected.split():
                return False, f"FAIL physical lines {data[-80:]!r}: {p.stdout[:160]!r} {p.stderr[:160]!r}"
    return True, "PASS trigraphs, mixed physical line endings and line splicing"


def test_large_macros():
    """Cross multiple expansion batches with nested macros still on the rescan stack."""
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "large.c")
        with open(src, "w") as f:
            f.write("#define ITEM(n) x##n #n __COUNTER__ __LINE__\n")
            f.write("#define LATE(n) ITEM(n) __DATE__ __TIME__\n")
            f.write("#define ROW(x) " + "ITEM(x) " * 87 + "\n")
            f.write("#define GROUP(x) " + "ROW(x) " * 11 + "\n")
            for i in range(100):
                f.write(f"GROUP({i})\n")
                if i > 50:
                    f.write(f"LATE({i})\n")
            f.write("#define FINISH(n) LATE(n)\nFINISH(end)\n")
        env = dict(ENV, SOURCE_DATE_EPOCH="1640995200")
        results = []
        for cc in (CLANG, STOGIR_CC):
            r = subprocess.run([cc, "-E", "-P", src], env=env, capture_output=True,
                               text=True, timeout=30)
            if r.returncode:
                return False, f"large_macros {cc} failed: {r.stderr[:400]}"
            results.append(r.stdout.split())
        ref, cand = results
        if ref != cand:
            i = next((i for i, pair in enumerate(zip(ref, cand)) if pair[0] != pair[1]),
                     min(len(ref), len(cand)))
            return False, f"large_macros word {i}: expected {ref[i:i+6]}, got {cand[i:i+6]}"
    return True, "PASS large_macros (batched rescans, token pasting and builtins)"


def test_translation_limits():
    """Stress declarator/statement depth and offsets larger than a signed disp32."""
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "limits.c")
        obj = os.path.join(td, "limits.o")
        depth = 6000
        with open(src, "w") as f:
            f.write("extern int " + "(" * depth + "value" + ")" * depth + ";\n")
            f.write("extern int " + "*" * depth + "indirect;\n")
            f.write("int get(void) { return " + "(" * depth + "value" + ")" * depth + "; }\n")
            f.write("int range(int n) { switch (n) {\n")
            for i in range(12000):
                f.write(f"case {i}:\n")
            f.write("return 1; default: return 0; } }\n")
            # Compile only. A frame this large must not need thousands of
            # instructions to probe the stack or address its last byte.
            f.write("""
extern void take(char *);
void huge(void) {
    _Alignas(64) char a[3000000001ULL];
    a[17] = 7;
    a[3000000000ULL] = 9;
    take(a);
}
void medium(void) { char a[3200000]; take(a); }
""")
        for target in ("x86_64-unknown-linux-gnu", "arm64-apple-darwin"):
            for opt in LEVELS:
                r = run_cmd([STOGIR_CC, "-target", target, "-ffreestanding", opt, "-c", src, "-o", obj])
                if r.returncode:
                    return False, f"FAIL limits {target} {opt} ({r.returncode})\n{r.stderr[:500]}"
                if not 0 < os.stat(obj).st_size < 1024 * 1024:
                    return False, f"FAIL limits {target} {opt} object size {os.stat(obj).st_size}"
        # Each closing group can be followed by a different operator. Preserve
        # its precedence and the innermost cast, compound or statement expression.
        def grouped(inner, *tails):
            return "(" * (depth + len(tails)) + inner + ")" * depth + "".join(t + ")" for t in tails)

        call = grouped("inc", "(3)", " + 2 * 3", " == 10 ? 27 : 0")
        assign = grouped("x", " = 5", ", x += 6", " * 2")
        array = grouped("(int[]){3, 7}", "[1]", " - 3")
        cast = grouped("(unsigned char)258", " << 1")
        stmt = grouped("({ int y = 3; y + 1; })", " * 2")
        with open(src, "w") as f:
            f.write("int inc(int n) { return n + 1; }\nint main(void) { int x = 0;\n")
            f.write(f"if ({call} != 27 || {assign} != 22 || x != 11) return 1;\n")
            f.write(f"return {array} != 4 || {cast} != 4 || {stmt} != 8; }}\n")
        exe = os.path.join(td, "groups")
        for opt in LEVELS:
            r = run_cmd([STOGIR_CC, opt, src, "-o", exe])
            if r.returncode:
                return False, f"FAIL nested operators {opt} ({r.returncode})\n{r.stderr[:500]}"
            r = run_cmd([exe])
            if r.returncode:
                return False, f"FAIL nested operator results {opt} ({r.returncode})"
        with open(src, "w") as f:
            f.write("int get(void) { return " + "(" * depth + "1" + ")" * (depth - 1) + "; }\n")
        r = run_cmd([STOGIR_CC, "-c", src, "-o", obj])
        if r.returncode <= 0 or "expected ')'" not in r.stderr:
            return False, f"FAIL unmatched group diagnostic ({r.returncode})\n{r.stderr[:500]}"
    return True, "PASS deep declarators, expressions, switch labels and large stack frames"


def test_source_locations():
    """Dates use a single wall clock or reproducible UTC, and #line is scoped to a file."""
    with tempfile.TemporaryDirectory() as td:
        header = os.path.join(td, "sub.h")
        with open(header, "w") as f:
            f.write('#line 333 "inner.c"\nINNER __FILE__ __LINE__ __INCLUDE_LEVEL__\n')
        src = os.path.join(td, "probe.c")
        with open(src, "w") as f:
            f.write(r'''#define LOCATION __FILE__ __LINE__ __INCLUDE_LEVEL__
#define NUMBER 017
#line NUMBER "outer.c"
BEFORE LOCATION
#include "sub.h"
AFTER LOCATION
#line 64
RESET LOCATION
# 205 "marker.c" 2
MARK LOCATION
STAMP __DATE__ __TIME__
''')
        cmd = [STOGIR_CC, "-E", src]
        for epoch, stamp in [("0", '"Jan  1 1970" "00:00:00"'),
                             ("951827696", '"Feb 29 2000" "12:34:56"')]:
            env = dict(ENV, SOURCE_DATE_EPOCH=epoch, TZ="GMT+8")
            r = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30)
            lines = [s.strip() for s in r.stdout.splitlines() if s.strip()]
            if r.returncode or lines != ['BEFORE "outer.c" 17 0', 'INNER "inner.c" 333 1',
                                          'AFTER "outer.c" 19 0', 'RESET "outer.c" 64 0',
                                          'MARK "marker.c" 205 0', 'STAMP ' + stamp]:
                return False, f"FAIL preprocessor locations or time ({epoch})\n{r.stderr}{r.stdout}"
        for epoch in ["-1", "1z", "253402300800"]:
            r = subprocess.run(cmd, env=dict(ENV, SOURCE_DATE_EPOCH=epoch),
                               capture_output=True, text=True, timeout=30)
            if r.returncode == 0 or "SOURCE_DATE_EPOCH" not in r.stderr:
                return False, f"FAIL accepted invalid SOURCE_DATE_EPOCH {epoch}"
        with open(header, "w") as f:
            f.write("__FILE__ __BASE_FILE__\n")
        with open(src, "w") as f:
            f.write('#include "sub.h"\n__FILE__ __BASE_FILE__\n')
        dep = os.path.join(td, "deps.d")
        r = run_cmd([STOGIR_CC, "-E", "-P", f"-Wp,-MMD,{dep}",
                     f"-fmacro-prefix-map={td}/=", f"-ffile-prefix-map={header}=inc/unit.h", src])
        base = os.path.basename(src)
        if r.returncode or r.stdout.split() != ['"inc/unit.h"', f'"{base}"', f'"{base}"', f'"{base}"']:
            return False, f"FAIL macro prefix maps\n{r.stderr}{r.stdout}"
        if not os.path.exists(dep) or header not in open(dep).read():
            return False, "FAIL source prefix map changed dependency paths"
        if not run_cmd([STOGIR_CC, "-E", "-fmacro-prefix-map=missing", src]).returncode:
            return False, "FAIL accepted malformed source prefix map"
    return True, "PASS #line, prefix maps, linemarkers and SOURCE_DATE_EPOCH"


def test_asm_preprocessor():
    """Linux device trees contain properties whose names begin with #."""
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "tree.S")
        with open(src, "w") as f:
            f.write("""#if !defined(__ASSEMBLER__) || defined(__STDC_VERSION__) || defined(__GNUC__) || defined(__OPTIMIZE__)
#error unexpected built-ins
#endif
#define CELLS (N + 1)
#address-cells = <CELLS>;
#if 0
#size-cells = <0>;
#else
#size-cells = <N>;
#endif
""")
        opts = [STOGIR_CC, "-E", "-P", "-undef", "-nostdinc", "-O2", "-DN=2"]
        for flags in ([], ["-x", "assembler-with-cpp"]):
            r = run_cmd([*opts, *flags, src])
            if r.returncode or "".join(r.stdout.split()) != "#address-cells=<(2+1)>;#size-cells=<2>;":
                return False, f"FAIL assembler directives {flags}\n{r.stderr}{r.stdout}"
        # Generated data needs ordinary whitespace and comment handling.
        # An identifier after a dot can itself name a macro.
        row = "\t.byte  0x05,/**/0xff, 0x7b\t/* input */\n"
        with open(src, "w") as f:
            f.write('.section .rodata, "a"\n\n' + row * 512 +
                    ' .long _text - . + (3)\n .asciz " keep  /* this */  intact  "\n')
        header = os.path.join(td, "values.h")
        with open(header, "w") as f:
            f.write("#define _text base\n")
        expected = ('.section .rodata, "a"\n' + '.byte 0x05, 0xff, 0x7b\n' * 512 +
                    '.long _text - . + (3)\n.asciz " keep  /* this */  intact  "')
        for flags, want in (([], expected), (["-Dbyte=short"], expected.replace(".byte", ".short")),
                            (["-include", header], expected.replace("_text", "base"))):
            r = run_cmd([*opts, *flags, src])
            if r.returncode or r.stdout.rstrip("\n") != want:
                return False, f"FAIL generated assembly {flags}\n{r.stderr}{r.stdout[:160]}"
        with open(src, "w") as f:
            f.write("__STDC__ __STDC_HOSTED__ __STDC_VERSION__ __GNUC__ N __ASSEMBLER__\n")
        for flags, version in ((["-x", "c", "-std=c17"], "201710L"),
                               (["-U__ASSEMBLER__"], "__STDC_VERSION__")):
            r = run_cmd([*opts, "-ffreestanding", *flags, src])
            if r.returncode or r.stdout.split() != ["1", "0", version, "__GNUC__", "2", "__ASSEMBLER__"]:
                return False, f"FAIL -undef {flags}\n{r.stderr}{r.stdout}"
    return True, "PASS assembler preprocessing, device tree properties and -undef"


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
        if sys.platform == "linux" and platform.machine() == "x86_64":
            source = os.path.join(td, "value.in")
            header = os.path.join(td, "value.h")
            dep = os.path.join(td, "value.d")
            with open(header, "w") as f:
                f.write("#define VALUE 42\n#define OUT %eax\n")
            with open(source, "w") as f:
                f.write("""#include "value.h"
#if !defined(__ASSEMBLER__) || __GNUC_MINOR__ != 97
#error wrong preprocessor
#endif
#define EMPTY
#define PAIR(a,b) movl a,b
#define LOAD(reg) PAIR($VALUE, ##reg)
.text
.globl asm_answer
asm_answer:
    nop # EMPTY
    EMPTY LOAD(
       OUT)
    ret
.section .note.GNU-stack,"",@progbits
""")
            opts = [STOGIR_CC, "-fgnuc-version=13.97.0", "-x", "assembler-with-cpp"]
            c = run_cmd([*opts, "-c", f"-Wp,-MMD,{dep}", "-Wa,--fatal-warnings", source, "-o", obj])
            if c.returncode or not os.path.isfile(dep) or header not in open(dep).read():
                return False, f"FAIL preprocessed assembly or dependencies\n{c.stderr}"
            c = run_cmd([*opts, source, "-x", "none", os.path.join(adir, "main.c"), "-o", exe])
            if c.returncode:
                return False, f"FAIL mixed languages after -x none\n{c.stderr}"
        rr = run_cmd([exe])
        if rr.returncode != 0 or rr.stdout != "42\n":
            return False, f"assembly: got rc={rr.returncode} out={rr.stdout!r}, want '42\\n'"
    return True, "PASS assembly (.S through the system assembler, with -D)"


def test_arm_bit_branches():
    """Check the symbolic branch operands before GNU as is involved."""
    src = os.path.join(TESTS_DIR, "arm64", "bit-branches.c")
    with tempfile.TemporaryDirectory() as td:
        path = os.path.join(td, "bit-branches.s")
        cmd = [STOGIR_CC, "--target=aarch64-linux-gnu", "-O2", "-S", src, "-o", path]
        result = run_cmd(cmd)
        if result.returncode:
            return False, f"FAIL AArch64 bit tests\n{result.stderr}"
        with open(path) as f:
            text = f.read()
        branches = re.findall(r"^(tbn?z) ([wx])\d+, #(\d+), \.Lstogir_b\d+$", text, re.M)
        bits = {(reg, int(bit)) for _, reg, bit in branches}
        if (".error" in text or {op for op, _, _ in branches} != {"tbz", "tbnz"}
                or not {("w", 0), ("w", 31), ("x", 32), ("x", 63)} <= bits):
            return False, f"FAIL AArch64 bit-test branch labels or operands\n{text}"
    return True, "PASS AArch64 test-bit branches across inline assembly"


def test_inline_assembly():
    """Constraints, modifiers and operands of asm at every level, and what is said of one that is wrong."""
    if platform.machine() not in ("arm64", "aarch64"):
        return True, "SKIP AArch64 inline assembly (another machine)"
    src = os.path.join(TESTS_DIR, "arm64", "inline-asm.c")
    wrong = [
        ('__asm__("nop\\nfrobnicate %0" : : "r"(x));', "a.c:2: error: asm: "),
        ('__asm__("nop" : : "I"(5000));', "a.c:1: error: asm: "),
        ('__asm__("mov %0, %1" : "=r"(x));', "a.c:1: error: asm: "),
        ('__asm__("mov %[y], #1" : [x] "=r"(x));', "unknown operand 'y'"),
        ('__asm__("nop" : : : "x99");', "x99"),
    ]
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "asm")
        for level in ("-O0", "-O1", "-O2", "-O3", "-Os"):
            r = run_cmd([STOGIR_CC, level, src, "-o", exe])
            rr = run_cmd([exe]) if r.returncode == 0 else r
            if rr.returncode != 0 or rr.stdout != "ok\n":
                return False, f"FAIL inline assembly at {level}\n{rr.stdout}{rr.stderr}"
        for text, said in wrong if sys.platform == "darwin" else ():
            bad = os.path.join(td, "a.c")
            with open(bad, "w") as f:
                f.write(f"long f(long x) {{ {text} return x; }}\n")
            r = run_cmd([STOGIR_CC, "-c", bad, "-o", os.path.join(td, "a.o")])
            if r.returncode == 0 or said not in r.stderr:
                return False, f"FAIL wrong inline assembly: {text}\n{r.stderr}"
    return True, "PASS AArch64 inline assembly at five levels, and its errors"


def test_temporary_files():
    """Assembly and link intermediates respect TMPDIR and are removed on errors too."""
    adir = os.path.join(TESTS_DIR, "asm")
    asm = os.path.join(adir, "answer.S")
    main = os.path.join(adir, "main.c")
    with tempfile.TemporaryDirectory() as td:
        scratch = os.path.join(td, "temp files")
        env = dict(ENV, TMPDIR=scratch)
        out = os.path.join(td, "out")

        def compile_with_tmp(*args):
            return subprocess.run([STOGIR_CC, "-DANSWER=42", *args, "-o", out],
                                  env=env, capture_output=True, text=True, timeout=30)

        # An empty directory after compilation alone can't distinguish cleanup
        # from ignoring TMPDIR entirely. Start with a missing directory.
        cases = [(main, asm), ("-c", asm)]
        if sys.platform == "linux":
            cases.append(("-g", "-c", main))
        for args in cases:
            c = compile_with_tmp(*args)
            if not c.returncode or scratch not in c.stderr:
                return False, f"FAIL expected TMPDIR diagnostic for {args}\n{c.stderr}"
        c = compile_with_tmp("-fsyntax-only", main)
        if c.returncode:
            return False, f"FAIL syntax checking required a temporary file\n{c.stderr}"

        os.mkdir(scratch)
        bad = os.path.join(td, "bad.c")
        with open(bad, "w") as f:
            f.write("#error deliberate failure\n")
        for args, success in [((main, asm), True), ((main, bad), False), ((main,), False)]:
            c = compile_with_tmp(*args)
            left = os.listdir(scratch)
            if (c.returncode == 0) != success or left:
                return False, f"FAIL temporary files for {args}, left {left}\n{c.stderr}"
    return True, "PASS TMPDIR and cleanup after compilation and link errors"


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


def test_weak_references():
    """A program runs without a weak symbol that the library it was linked with no longer has, whose address is
    0 then, as Clang's does; `weak_import` is that too, but of what is defined in the unit it says nothing."""
    if sys.platform != "darwin":
        return None, "SKIP weak references to a library (requires macOS)"
    program = """extern int there(void) __attribute__((%s));
extern int number __attribute__((%s));
int here(void) __attribute__((%s)); int here(void) { return 7; }
int main(void) { return (&there ? there() : 0) + (&number ? number : 0) + here(); }
"""
    with tempfile.TemporaryDirectory() as td:
        src, obj, lib, exe = (os.path.join(td, name) for name in ("use.c", "use.o", "lib.dylib", "use"))
        def library(text):
            return run_cmd([CLANG, "-dynamiclib", "-x", "c", "-", "-install_name", lib, "-o", lib], input=text)
        for attribute in ("weak", "weak_import", "__weak_import__"):
            with open(src, "w") as f:
                f.write(program % ((attribute,) * 3))
            for level in LEVELS:
                said = []
                for cc in (CLANG, STOGIR_CC):
                    if library("int there(void) { return 20; } int number = 300 - 200;").returncode:
                        return False, "FAIL weak references: no library"
                    c = run_cmd([cc, "-w", level, "-c", src, "-o", obj])
                    l = run_cmd([CLANG, obj, lib, "-o", exe])
                    if c.returncode or l.returncode:
                        return False, f"FAIL weak references {attribute} {level} with {cc}\n{c.stderr}{l.stderr}"
                    whole = run_cmd([exe]).returncode
                    library("int other;")
                    said.append((whole, run_cmd([exe]).returncode,
                                 "weak" in "".join(x for x in run_cmd(["nm", "-m", obj]).stdout.splitlines() if x.endswith(" _here"))))
                if said[0] != said[1] or said[1][:2] != (127, 7):
                    return False, f"FAIL weak references {attribute} {level}: with and without, and here weak: {said[1]}, Clang {said[0]}"
    return True, "PASS weak references to what a library may not have (weak, weak_import)"


def test_own_sections():
    """-ffunction-sections and -fdata-sections name the sections of functions and variables as Clang does, and a
    link with --gc-sections drops those that nothing uses. Without them the usual sections stay whole."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP sections of their own (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "gnu", "own-sections.c")
    names = {"numbers", "fixed", "empty", "to_number", "each", "each_empty", "dropped_data", "dropped_empty",
             "only_unused", "unused", "table", "main"}
    def sections(obj):
        found = set()
        for line in run_cmd(["readelf", "-SW", obj]).stdout.splitlines():
            m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+(PROGBITS|NOBITS)\s+\S+\s+\S+\s+\S+\s+\S+\s+([A-Z]*)\s", line)
            # Where a compiler has the table of a switch (Clang's .rodata.table) is its own affair.
            if m and m[1].rsplit(".", 1)[-1] in names and not (m[1].startswith(".rodata") and m[1].endswith(".table")):
                found.add(m.groups())
        return found
    with tempfile.TemporaryDirectory() as td:
        obj, exe = os.path.join(td, "own.o"), os.path.join(td, "own")
        for opt in LEVELS:
            for flags in ([], ["-ffunction-sections"], ["-fdata-sections"], ["-ffunction-sections", "-fdata-sections"],
                          ["-ffunction-sections", "-fdata-sections", "-g"],
                          ["-ffunction-sections", "-fdata-sections", "-fno-function-sections", "-fno-data-sections"]):
                got = []
                for cc in (CLANG, STOGIR_CC):
                    c = run_cmd([cc, opt, "-fPIC", *flags, "-c", src, "-o", obj])
                    if c.returncode:
                        return False, f"FAIL sections {opt} {flags}: {cc}\n{c.stderr}"
                    got.append(sections(obj))
                if got[0] != got[1]:
                    return False, f"FAIL sections {opt} {flags}: only Clang {sorted(got[0] - got[1])}, only ours {sorted(got[1] - got[0])}"
                c = run_cmd([CLANG, "-Wl,--gc-sections", obj, "-o", exe])
                if c.returncode:
                    return False, f"FAIL sections {opt} {flags}: link\n{c.stderr}"
                r = run_cmd([exe])
                if r.returncode or r.stdout != "3 20 2 6 7 6 -1 ok\n":
                    return False, f"FAIL sections {opt} {flags}: {r.stdout}{r.stderr}"
                left = {line.split()[-1] for line in run_cmd(["nm", exe]).stdout.splitlines()}
                both = flags[:2] == ["-ffunction-sections", "-fdata-sections"] and len(flags) < 4
                if not {"kept_for_retain", "kept_function"} <= left:
                    return False, f"FAIL sections {opt} {flags}: retain is dropped"
                if both and left & {"unused", "only_unused", "dropped_data", "dropped_empty"}:
                    return False, f"FAIL sections {opt} {flags}: kept {sorted(left)}"
    # In the kernel's code a jump table is named by its section, and its entries by the function's.
    code = "int g(int); int f(int x) { switch (x) { case 0: return g(3); case 1: return g(9); case 2: return g(4); case 3: return 7; " \
           "case 4: return g(1); case 5: return g(8); case 6: return x * x; case 7: return g(77); case 8: return g(5); } return 0; }\n"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "table.o")
        c = run_cmd([STOGIR_CC, "-O2", "-mcmodel=kernel", "-ffunction-sections", "-c", "-x", "c", "-", "-o", obj], input=code)
        moved = run_cmd(["readelf", "-rW", obj]).stdout
        if c.returncode or "stogir_" in moved or not re.search(r"R_X86_64_64\s+\S+\s+\.text\.f \+", moved):
            return False, f"FAIL sections: a jump table in the kernel's code\n{moved}{c.stderr}"
    # A second writer, of assembly: what it says a variable is at a multiple of is what its address was used as.
    code = "static struct S { char c[16]; } s; long f(void) { long x; __builtin_memcpy(&x, &s, 8); return x; } void g(int i) { s.c[i] = i; }\n"
    for target in ([], ["--target=aarch64-linux-gnu"]):
        c = run_cmd([STOGIR_CC, *target, "-O2", "-S", "-x", "c", "-", "-o", "-"], input=code)
        if c.returncode or not re.search(r"\.balign 16\n(?:\.type s,.*\n)?s:", c.stdout):
            return False, f"FAIL sections: s is not at a multiple of 16 for {target}\n{c.stdout}{c.stderr}"
    return True, "PASS sections of their own for functions and variables, dropped if unused"


def test_few_bytes():
    """At -O0 few bytes, as many as are known, are copied and filled without a call; others are not."""
    code = """typedef unsigned long size_t; void *memcpy(void *, const void *, size_t); void *memmove(void *, const void *, size_t); void *memset(void *, int, size_t);
unsigned word(const void *p) { unsigned v; memcpy(&v, p, 4); return v; }
void some(char *d, const char *s) { memcpy(d, s, 13); memcpy(d, s, 64); memmove(d, s, 8); memset(d, 0, 40); memset(d, -1, 8); }
void builtins(char *d, const char *s) { __builtin_memcpy(d, s, 13); __builtin_memmove(d, s, 2); __builtin_memset(d, 0, 9); }
"""
    others = code + "void many(char *d, const char *s, size_t n) { memcpy(d, s, n); memmove(d, s, 24); memset(d, 1, 24); }\n"
    for target in (["--target=aarch64-linux-gnu"], ["--target=x86_64-linux-gnu"]):
        for flags, text, calls in (([], code, 0), ([], others, 3), (["-fno-builtin"], code, 6)):
            c = run_cmd([STOGIR_CC, *target, *flags, "-O0", "-S", "-x", "c", "-", "-o", "-"], input=text)
            found = len(re.findall(r"^\s*(?:bl\s+|\.reloc .*PLT32, )mem(?:cpy|move|set)\b", c.stdout, re.M))
            if c.returncode or found != calls:
                return False, f"FAIL few bytes {target} {flags}: {found} calls, not {calls}\n{c.stderr}"
    return True, "PASS few bytes copied and filled in place at -O0"


def test_private_addresses():
    """A deferred static body still has a local address in a shared object."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP private address relocations (requires Linux x86-64)"
    try:
        check_interposition.check_literal([STOGIR_CC], [CLANG], "R_X86_64_64")
    except (subprocess.SubprocessError, RuntimeError) as exc:
        return False, f"FAIL private string pointers\n{exc}"
    src = os.path.join(TESTS_DIR, "visibility", "addresses.c")
    with tempfile.TemporaryDirectory() as td:
        obj, lib, exe = (os.path.join(td, name) for name in ("addresses.o", "libaddresses.so", "driver"))
        r = run_cmd([STOGIR_CC, "-O2", "-fPIC", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"private addresses: {r.stderr}"
        r = run_cmd(["readelf", "-Wr", obj])
        for sym in ("local_data", "local_func"):
            lines = [line for line in r.stdout.splitlines() if sym in line.split()]
            if not lines or any("R_X86_64_PC32" not in line for line in lines):
                return False, f"private address of {sym}: {lines} {r.stderr}"
        r = run_cmd([CLANG, "-shared", obj, "-o", lib])
        if r.returncode:
            return False, f"private addresses: {r.stderr}"
        for flags in ([], ["-DPROVIDE"]):
            r = run_cmd([CLANG, "-DDRIVER", *flags, "-Wl,--export-dynamic", src, lib, "-o", exe])
            if r.returncode:
                return False, f"address driver: {r.stderr}"
            r = run_cmd([exe])
            if r.returncode:
                return False, f"address driver {flags} exited {r.returncode}: {r.stderr}"
    return True, "PASS local addresses, interposed definitions and optional weak references"


def calls_to(obj, name):
    """How many times obj's code or relocations name `name`, its own label aside."""
    out = run_cmd(["objdump", "-dr", obj]).stdout
    n = 0
    for line in out.splitlines():
        # An ELF relocation has an offset after the name.
        if re.search(rf"(?<![\w.])_?{name}(?!\w)", line) and not line.rstrip().endswith(":"):
            n += 1
    return n


def test_inline_choices():
    """A fixed selector skips the unused arm before backend simplification."""
    src = os.path.join(TESTS_DIR, "211_inline_choices.c")
    with tempfile.TemporaryDirectory() as td:
        for opt in ("-O2", "-O3"):
            cmd = [STOGIR_CC, opt, "-c", src, "-o", os.path.join(td, "choices.o")]
            for name, needed in (("literal", False), ("skip", False), ("dynamic", True)):
                r = subprocess.run(cmd, env=dict(ENV, DECLARATIVE_SHOW="cir:" + name),
                                   capture_output=True, text=True, timeout=30)
                if (r.returncode or f"fn @{name}(" not in r.stdout
                        or ("call @slow(" in r.stdout) != needed or ("condbr " in r.stdout) != needed):
                    return False, f"FAIL inline selector {name} {opt}\n{r.stdout}{r.stderr}"
    return True, "PASS literal and dynamic inline selectors in CIR"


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
        return None, "SKIP multi_tu"
    with tempfile.TemporaryDirectory() as td:
        ref_bin = os.path.join(td, "ref")
        r = run_cmd([CLANG, "-std=c11", *srcs, "-o", ref_bin])
        if r.returncode != 0:
            return False, f"multi_tu ref cc failed:\n{r.stderr}"
        ref_run = run_cmd([ref_bin])
        for opt in LEVELS:
            cand_bin = os.path.join(td, f"cand_{opt.lstrip('-')}")
            c = run_cmd([STOGIR_CC, opt, *srcs, "-o", cand_bin])
            if c.returncode != 0:
                return False, f"multi_tu ({opt}) failed:\n{c.stderr}"
            rr = run_cmd([cand_bin])
            if rr.returncode != ref_run.returncode or rr.stdout != ref_run.stdout:
                return False, f"multi_tu ({opt}) MISMATCH:\n  ref={ref_run.stdout!r}\n  cand={rr.stdout!r}"
    return True, "PASS multi_tu (separate TUs, static isolation, #pragma once, -O0 & -O2)"


def test_external_names():
    """Check linkage across declarations and a separate preprocessing step."""
    directory = os.path.join(TESTS_DIR, "extname")
    src = os.path.join(directory, "external.c")
    other = os.path.join(directory, "other.c")
    with tempfile.TemporaryDirectory() as td:
        pp = os.path.join(td, "external.i")
        exe = os.path.join(td, "names")
        result = run_cmd([STOGIR_CC, "-E", "-P", src, "-o", pp])
        if result.returncode:
            return False, f"FAIL redefine_extname preprocessing\n{result.stderr}"
        for unit in (src, pp):
            for opt in LEVELS:
                result = run_cmd([STOGIR_CC, opt, unit, other, "-o", exe])
                if result.returncode:
                    return False, f"FAIL redefine_extname link {unit} {opt}\n{result.stderr}"
                result = run_cmd([exe])
                if result.returncode:
                    return False, f"FAIL redefine_extname {unit} {opt} returned {result.returncode}"
                if opt == "-O0":
                    symbols = run_cmd(["nm", exe])
                    if symbols.returncode or "ignored_private" in symbols.stdout:
                        return False, f"FAIL redefine_extname static object {unit}\n{symbols.stderr}"
    return True, "PASS #pragma redefine_extname, _Pragma and explicit assembler labels"


def test_constexpr():
    """Exercise C23 named constants, storage, linkage and diagnostic locations."""
    directory = os.path.join(TESTS_DIR, "constexpr")
    units = [os.path.join(directory, name) for name in ("objects.c", "other.c")]
    invalid = os.path.join(directory, "invalid.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "objects")
        for opt in LEVELS:
            result = run_cmd([STOGIR_CC, "-std=c23", opt, *units, "-o", exe])
            if result.returncode:
                return False, f"FAIL C23 constexpr link {opt}\n{result.stderr}"
            result = run_cmd([exe])
            if result.returncode:
                return False, f"FAIL C23 constexpr {opt} returned {result.returncode}"
        obj = os.path.join(td, "invalid.o")
        result = run_cmd([STOGIR_CC, "-std=c23", "-c", invalid, "-o", obj])
        if not result.returncode:
            return False, "FAIL accepted invalid constexpr declarations"
        with open(invalid) as source:
            for number, line in enumerate(source, 1):
                _, marker, text = line.partition("// error:")
                if marker and not any(f":{number}: error:" in msg and text.strip() in msg
                                      for msg in result.stderr.splitlines()):
                    return False, f"FAIL constexpr line {number}, expected {text.strip()}\n{result.stderr}"
    return True, "PASS C23 constexpr objects and diagnostics"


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
            c = run_cmd([STOGIR_CC, "-std=c11", "-c", f, "-o", obj])
            if c.returncode == 0:
                problems.append(f"{name}: stogir-cc accepted invalid code")
                continue
            for msg in expected:
                if msg not in c.stderr:
                    problems.append(f"{name}: missing error {msg!r}; got:\n{c.stderr}")
    if problems:
        return False, "errors: FAIL\n  " + "\n  ".join(problems)
    return True, f"PASS errors ({len(files)} constraint violations rejected)"


def test_i386():
    """No multilib libc is needed. The entry point uses int 0x80."""
    import shutil
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP i386 ABI (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "i386", "abi.c")
    gcc = shutil.which("gcc")
    with tempfile.TemporaryDirectory() as td:
        binary = os.path.join(td, "test32")
        asm16 = os.path.join(td, "realmode.o")
        r = run_cmd([STOGIR_CC, "-m16", "-mregparm=3", "-ffreestanding", "-fno-pic",
                     "-DPROVIDER", "-c", src, "-o", asm16])
        if r.returncode:
            return False, "FAIL .code16gcc\n" + r.stderr
        with open(asm16, "rb") as f:
            header = f.read(20)
        if header[:5] != b"\x7fELF\x01" or header[18:20] != b"\x03\0":
            return False, "FAIL .code16gcc did not produce an i386 ELF object"
        cases = [(src, n, []) for n in range(4)]
        cases.append((src, 3, ["-mpreferred-stack-boundary=2", "-mno-sse"]))
        alignment = os.path.join(TESTS_DIR, "i386", "alignment.c")
        cases.append((alignment, 3, ["-mpreferred-stack-boundary=2", "-mno-sse"]))
        vectors = os.path.join(TESTS_DIR, "i386", "vectors.c")
        cases.extend((vectors, n, [opt]) for n in (0, 3)
                     for opt in ("-mno-sse", "-mmmx", "-msse2"))
        for source, nregs, features in cases:
            mode = f"{os.path.basename(source)} regparm={nregs} {' '.join(features)}".strip()
            objects = []
            for label, cc in [("stogir", STOGIR_CC)] + ([("gcc", gcc)] if gcc else []):
                pair = []
                for role, flags in [("caller", []), ("callee", ["-DPROVIDER"])]:
                    obj = os.path.join(td, label + role + ".o")
                    r = run_cmd([cc, "-m32", f"-mregparm={nregs}", "-ffreestanding",
                                 "-fno-pic", "-O2", *features, "-c", source, *flags, "-o", obj])
                    if r.returncode:
                        return False, f"FAIL i386 {label} {role} {mode}\n{r.stderr}"
                    pair.append(obj)
                objects.append(pair)
            for caller, _ in objects:
                for _, callee in objects:
                    r = run_cmd(["ld", "-m", "elf_i386", "-o", binary, caller, callee])
                    if r.returncode:
                        return False, "FAIL i386 link\n" + r.stderr
                    try:
                        r = run_cmd([binary])
                    except OSError as exc:
                        if exc.errno == 8:  # ENOEXEC, host kernel has no IA32_EMULATION
                            return None, "SKIP i386 execution (host cannot run i386 ELF)"
                        raise
                    if r.returncode:
                        return False, (f"FAIL i386 {mode} {os.path.basename(caller)} + "
                                       f"{os.path.basename(callee)} rc={r.returncode}")
    return True, "PASS .code16gcc, i386 ABI, regparm 0..3, MMX and SSE2 vectors" + (" cross-linked with GCC" if gcc else "")


def check_shared_dispatch(td, path):
    """Load both object and assembly output with text relocations forbidden."""
    for option, suffix in (("-c", ".o"), ("-S", ".s")):
        obj = os.path.join(td, "dispatch" + suffix)
        so = obj + ".so"
        compile_result = run_cmd([STOGIR_CC, "-O2", "-fPIC", option, path, "-o", obj])
        if compile_result.returncode:
            return False, f"FAIL dispatch {option}\n{compile_result.stderr}"
        if option == "-S":
            with open(obj) as asm:
                if "__stogir_static_interpret_targets_" in asm.read():
                    return False, "FAIL dispatch kept a redundant table of label numbers"
        link = run_cmd([CLANG, "-shared", "-Wl,-z,text,-z,relro,-z,now,-z,defs",
                        obj, "-o", so])
        if link.returncode:
            return False, f"FAIL dispatch {option} shared link\n{link.stderr}"
        result = run_cmd([sys.executable, "-c",
                          "import ctypes, sys\nsys.exit(ctypes.CDLL(sys.argv[1]).main())", so])
        if result.returncode:
            return False, f"FAIL dispatch {option} shared exit {result.returncode}\n{result.stderr}"
    return True, "PASS shared dispatch"


def test_gnu_functions(flags=()):
    """Run self-checking cases for GNU extensions and link-time assertions."""
    with tempfile.TemporaryDirectory() as td:
        cases = [(name, LEVELS) for name in (
            "nested.c", "arg-pack.c", "variable-record.c", "vla-bounds.c", "powi.c", "context.c", "designators.c",
            "shuffle.c", "stack.c", "predicates.c", "tgmath.c")]
        if sys.platform == "linux" and platform.machine() == "x86_64":
            cases.append(("prefetch.c", LEVELS))
            cases.append(("checks.c", ["-O2"]))
            cases.append(("padding.c", LEVELS))
            cases.append(("storage-order.c", LEVELS))
            cases.append(("operands.c", LEVELS))
            cases.append(("pairs.c", LEVELS))
            cases.append(("pure.c", ["-O2"]))
            cases.append(("labels.c", LEVELS))
            cases.append(("entry.c", LEVELS))
            cases.append(("dispatch.c", LEVELS))
            cases.append(("field-offset.c", LEVELS))
            cases.append(("scope.c", LEVELS))
            cases.append(("range-init.c", LEVELS))
            cases.append(("predefines.c", ["-O2"]))
            cases.append(("ms-layout.c", LEVELS))
            cases.append(("disabled.c", ["-Os", "-O2"]))
            cases.append(("dead-branches.c", LEVELS))
            cases.append(("literal.c", LEVELS))
            cases.append(("c23.c", LEVELS))
            cases.append(("spelling.c", LEVELS))
            cases.append(("cpuid.c", LEVELS))
            cases.append(("atomic.c", LEVELS))
            cases.append(("division.c", LEVELS))
            cases.append(("decimal.c", LEVELS))
            cases.append(("floatn.c", LEVELS))
            cases.append(("half-math.c", LEVELS))
            cases.append(("sincos.c", LEVELS))
            cases.append(("registers.c", LEVELS))
            cases.append(("apply.c", LEVELS))
            cases.append(("instrument.c", LEVELS))
            cases.append(("autoinit.c", LEVELS))
            cases.append(("protector.c", LEVELS))
            # A captured callback uses the non-executable-stack trampoline
            # helpers in recent libgcc. Check the target runtime, including
            # multilib systems where only one ABI has these symbols.
            probe = os.path.join(td, "runtime.c")
            with open(probe, "w") as out:
                out.write("extern void __gcc_nested_func_ptr_deleted(void);\n"
                          "int main(void) { __gcc_nested_func_ptr_deleted(); }\n")
            if not run_cmd([CLANG, *flags, probe, "-o", os.path.join(td, "runtime")]).returncode:
                cases.append(("callbacks.c", LEVELS))
        mpfr = ctypes.util.find_library("mpfr") == "libmpfr.so.6"
        for name, options in cases:
            path = os.path.join(TESTS_DIR, "gnu", name)
            variants = {
                "half-math.c": [["-msse2", "-DFOLD"]] if mpfr else [["-msse2"]],
                "prefetch.c": [["-msse2"]],
                "entry.c": [["-fpatchable-function-entry=5,3", "-fcf-protection=" + mode]
                            for mode in ("none", "branch", "return", "full")],
                "dispatch.c": [["-fPIC"], ["-fno-jump-tables"]],
                "field-offset.c": [[], ["-fPIC"], ["-DFILE_ASM"]],
                "predefines.c": [["-fPIC", "-DWANT_PIC=2"], ["-fpie", "-DWANT_PIC=1", "-DWANT_PIE=1"],
                                  ["-fPIE", "-fno-pie", "-fshort-wchar"]],
                "ms-layout.c": [[], ["-mms-bitfields", "-DMS_DEFAULT"],
                                ["-mms-bitfields", "-mno-ms-bitfields"]],
                "instrument.c": [["-finstrument-functions"]],
                "c23.c": [["-std=c23", "-fsignaling-nans"]],
                "tgmath.c": [["-std=c99"], ["-std=c23"]],
                "designators.c": [[], ["-std=c11"]],
                "protector.c": [
                    [mode, "-mstack-protector-guard=global", "-DCHECK_GLOBAL"]
                    for mode in ("-fstack-protector", "-fstack-protector-all",
                                 "-fstack-protector-strong", "-fstack-protector-explicit")
                ] + [["-fstack-protector-all"], ["-fstack-protector", "-DCHECK_INLINE",
                       "-mstack-protector-guard=global", "-DCHECK_GLOBAL"]],
                "autoinit.c": [["-ftrivial-auto-var-init=zero", "-DFILL=0"],
                               ["-ftrivial-auto-var-init=pattern", "-DFILL=254"]],
            }.get(name, [[]])
            for opt in options:
                for extra in variants:
                    exe = os.path.join(td, "gnu")
                    label = " ".join([name, opt, *extra])
                    cc = run_cmd([STOGIR_CC, *flags, "-std=gnu11", opt, *extra, path, *link_flags(path), "-o", exe])
                    if cc.returncode:
                        return False, f"FAIL {label} compile or link\n{cc.stderr}"
                    if name == "prefetch.c":
                        code = run_cmd(["objdump", "-d", "--disassemble=hints", exe]).stdout
                        for hint in ("prefetchnta", "prefetcht2", "prefetcht1", "prefetcht0"):
                            if code.count(hint) != 2:
                                return False, f"FAIL {label} expected two {hint} instructions"
                    result = run_cmd([exe])
                    if result.returncode:
                        return False, f"FAIL {label} exit {result.returncode}\n{result.stderr}"
        if not flags and sys.platform == "linux" and platform.machine() == "x86_64":
            ok, message = check_shared_dispatch(td, os.path.join(TESTS_DIR, "gnu", "dispatch.c"))
            if not ok:
                return False, message
    return True, "PASS " + ", ".join(name for name, _ in cases)


def test_sse(flags=()):
    """Compare the intrinsic headers on the host's supported ISA."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP x86 intrinsics (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "64_x86_intrinsics.c")
    levels = ["-msse2"]
    features = []
    try:
        with open("/proc/cpuinfo") as cpu:
            features = [line.split() for line in cpu if line.startswith("flags")]
        if features and all("sse4_2" in row for row in features):
            levels.append("-msse4.2")
    except OSError:
        pass
    for level in levels:
        ok, msg = test_single(src, flags=[*flags, level])
        if not ok:
            return False, f"FAIL {level} {msg}"
    if features and "-m32" not in flags and all("avx2" in row for row in features):
        extra = ["-DTEST_PCLMUL"] if all("pclmulqdq" in row for row in features) else []
        if all("bmi2" in row for row in features):
            extra.append("-DTEST_BMI2")
        src = os.path.join(TESTS_DIR, "gnu", "avx2.c")
        ok, msg = test_single(src, flags=[*flags, "-mavx2", *extra])
        if not ok:
            return False, f"FAIL -mavx2 {msg}"
        levels.append("-mavx2")
    # The native x86-64 asm path and the textual one used with debug
    # info must agree on the width, register names and clobbers.
    if features and "-m32" not in flags:
        for isa, width in (("avx", 32), ("avx2", 32), ("avx512f", 64)):
            if not all(isa in row for row in features):
                continue
            src = os.path.join(TESTS_DIR, "gnu", "asm-vectors.c")
            for debug in ([], ["-g"]):
                ok, msg = test_single(src, flags=[*flags, f"-m{isa}", f"-DWIDTH={width}", *debug])
                if not ok:
                    return False, f"FAIL vector asm -m{isa} {debug} {msg}"
    return True, f"PASS x86 intrinsics ({', '.join(levels)})"


def test_i386_hosted():
    """Exercise ILP32 libc, TLS and libatomic if the host has multilib."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP i386 hosted (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        probe = os.path.join(td, "probe")
        src = probe + ".c"
        with open(src, "w") as f:
            f.write("#include <stdio.h>\n#include <pthread.h>\nint main(void) { return 0; }\n")
        flags = ["-m32"]
        r = run_cmd([CLANG, *flags, src, "-o", probe, "-pthread", "-latomic"])
        if r.returncode:
            return None, "SKIP i386 hosted (requires multilib with libatomic)"
        try:
            r = run_cmd([probe])
        except OSError:
            return None, "SKIP i386 hosted (cannot run 32-bit binaries)"
        if r.returncode:
            return None, "SKIP i386 hosted (cannot run 32-bit binaries)"
        for name in ("05_atomics_variadics_builtins.c", "11_realworld_regressions.c",
                     "13_vla.c", "14_vla_scopes.c", "18_atomic_conversions.c", "19_stdint.c", "20_transparent_union.c",
                     "29_gnu_vectors.c", "40_overflow.c", "42_byte_series.c",
                     "46_fp_asm.c", "47_complex.c", "49_vector_sizes.c", "50_atomic_updates.c",
                     "60_library_builtins.c", "61_bitfield_promotions.c",
                     "62_bitfield_width.c", "63_packed.c", "65_narrow_return.c",
                     "68_unsigned_streams.c", "69_word_vectors.c", "70_unsigned_division.c",
                     "71_narrow_arithmetic.c", "72_membership.c", "73_counted_loops.c",
                     "74_word_factors.c", "76_word_masks.c", "77_inline_loops.c"):
            ok, msg = test_single(os.path.join(TESTS_DIR, name), flags=flags)
            if not ok:
                return False, "FAIL i386 " + msg
        ok, msg = test_fp_comparisons(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_dynamic_sizes(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_half_abi((*flags, "-msse2"))
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_sse(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_gnu_functions(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_ifunc(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_elf_tls(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_segments(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        ok, msg = test_inlining(flags)
        if not ok:
            return False, "FAIL i386 " + msg
        for regparm in (0, 3):
            ok, msg = test_debug_info([*flags, f"-mregparm={regparm}"])
            if not ok:
                return False, f"FAIL i386 regparm={regparm} {msg}"
    return True, "PASS i386 hosted, mixed TLS and atomics"


def test_object_limits():
    # Syntax only. The largest valid examples must never be materialized.
    cases = (
        ("char a[-1];", "array size is negative"),
        ("char a[(__int128)1 << 82];", "too large"),
        ("long long a[__PTRDIFF_MAX__ / 8 + 1];", "array is too large"),
        ("typedef char (*p)[__PTRDIFF_MAX__ + 1ULL];", "too large"),
        ("int (*p(int))[1000000000][1000000000][100];", "array is too large"),
        ("struct A { char a[__PTRDIFF_MAX__]; int b; };", "record is too large"),
        ("struct A { char a[__PTRDIFF_MAX__]; char b[]; } x = {{0}, {1}};",
         "flexible array member is too large"),
        ("char a[] = {[__PTRDIFF_MAX__ - 1] = 1, 2};", "invalid array designator"),
        ("long a[] = {[__PTRDIFF_MAX__ / sizeof(long)] = 1};", "invalid array designator"),
        ("int a[] = {[(void *)0] = 1};", "array designator must be an integer constant"),
        ("void f(int n) { int a[] = {[n] = 1}; }", "array designator must be an integer constant"),
        ("typedef char Huge[__PTRDIFF_MAX__]; Huge *ptr;", ""),
        ("struct A { char a[__PTRDIFF_MAX__]; };", ""),
        ("char a[] = {[__PTRDIFF_MAX__ - 1] = 1};", ""),
        ("void f(int n) { int a[n][32]; }", ""),
    )
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "limit.c")
        for bits in (32, 64):
            # -m32 selects the i386 ABI and requires an x86 target even
            # for syntax-only tests on an AArch64 host.
            target = ["--target=x86_64-linux-gnu"] if bits == 32 else []
            matrix = ("int a[65536][65536];", "array is too large" if bits == 32 else "")
            for code, error in (*cases, matrix):
                with open(src, "w") as f:
                    f.write(code + "\n")
                r = run_cmd([STOGIR_CC, *target, f"-m{bits}", "-fsyntax-only", src])
                if r.returncode != int(bool(error)) or error not in r.stderr:
                    return False, f"FAIL -m{bits} {code} expected {error!r}, got {r.returncode}\n{r.stderr}"
    return True, "PASS array, record and initialized object limits on -m32 and -m64"


def test_zero_storage():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP ELF zero storage (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "cmdline", "zero_storage.c")
    off, on = "-fno-zero-initialized-in-bss", "-fzero-initialized-in-bss"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "zero.o")
        for target in ("-m32", "-m64"):
            for opts, section in (([], "B"), ([off], "D"), ([off, on], "B")):
                r = run_cmd([STOGIR_CC, target, *opts, "-O2", "-c", src, "-o", obj])
                if r.returncode:
                    return False, f"FAIL zero storage {target} {opts}\n{r.stderr}"
                symbols = {}
                for row in run_cmd(["nm", "-S", "--defined-only", obj]).stdout.splitlines():
                    fields = row.split()
                    if len(fields) == 4:
                        symbols[fields[3]] = (fields[2], int(fields[1], 16))
                expected = dict(sparse=section, empty=section, first=section, null_pointer=section,
                                uninitialized="B", written="D", relocated="D", readonly="R",
                                negative_zero="D", placed="D")
                for name, kind in expected.items():
                    if name not in symbols or symbols[name][0] != kind:
                        return False, f"FAIL zero storage {target} {opts}, expected {name} in {kind}, got {symbols}"
                if symbols["sparse"][1] != 1 << 20 or (os.path.getsize(obj) < 1 << 20) != (section == "B"):
                    return False, f"FAIL sparse zero object extent or file size {target} {opts}"
                if ".my_data" not in run_cmd(["readelf", "-SW", obj]).stdout:
                    return False, "FAIL lost explicit section for zero initializer"
    return True, "PASS sparse zero storage, explicit sections and -fno-zero-initialized-in-bss"


def test_flexible_sizes():
    """Reading a missing zero sentinel can appear to work because of linker padding."""
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP ELF flexible member sizes (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        for bits in (32, 64):
            obj = os.path.join(td, "flex.o")
            r = run_cmd([STOGIR_CC, f"-m{bits}", "-O2", "-c", os.path.join(TESTS_DIR, "43_flexible.c"), "-o", obj])
            if r.returncode:
                return False, f"FAIL -m{bits} flexible array\n{r.stderr}"
            word = bits // 8
            sizes = {k: (1 + 3 * n) * word for k, n in
                     (("pair", 2), ("single", 1), ("sparse", 4), ("partial", 1), ("none", 0), ("saved", 3))}
            sizes["text"] = 2 * word + 10
            actual = {}
            for line in run_cmd(["nm", "-S", "--defined-only", obj]).stdout.splitlines():
                fields = line.split()
                if len(fields) != 4:
                    continue
                name = "saved" if "_saved_" in fields[3] else fields[3]
                if name in sizes:
                    actual[name] = int(fields[1], 16)
            if actual != sizes:
                return False, f"FAIL -m{bits} flexible array sizes: expected {sizes}, got {actual}"
    return True, "PASS flexible array symbol sizes for -m32 and -m64"


def test_unsigned_streams():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP packed streams (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "68_unsigned_streams.c")
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "streams.o")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL unsigned streams\n{r.stderr}"
        for name, opcode in (("scale", "mulps"), ("add", "addpd"),
                             ("sum", "paddd"), ("count", "pcmpgtd")):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            if dis.returncode or opcode not in dis.stdout.split():
                return False, f"FAIL unsigned streams, expected {opcode} in {name}\n{dis.stderr}"
        dis = run_cmd(["objdump", "--disassemble=unchanged", obj])
        if (dis.returncode or "<unchanged>:" not in dis.stdout or
                re.search(r"\bmov\w*\s+[^\n]*\(", dis.stdout)):
            return False, f"FAIL self-copy should only update the index\n{dis.stdout}{dis.stderr}"
        src = os.path.join(TESTS_DIR, "69_word_vectors.c")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL word vectors\n{r.stderr}"
        for name, expected in (("mix", {"pslld", "psrld", "pxor"}), ("accumulate", {"shl", "paddd"}),
                               ("compare", {"pcmpeqd", "pcmpgtd"}), ("parity", {"pxor"}),
                               ("product", {"pmuludq"}), ("scale", {"pmuludq"}),
                               ("mixed_product", {"pmuludq", "pxor"}),
                               ("all_equal", {"pcmpeqd", "pand"}), ("bit_folds", {"por", "pand"}),
                               ("filtered", {"pcmpgtd", "pandn"}),
                               ("odd_mask", {"pcmpeqd"}), ("even_mask", {"movups"})):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            missing = expected.difference(dis.stdout.split())
            if dis.returncode or missing:
                return False, f"FAIL word vectors, expected {sorted(missing)} in {name}\n{dis.stderr}"
            if name == "even_mask" and "pcmpeqd" in dis.stdout.split():
                return False, "FAIL even equality mask still compares each input word"
            # Two in the loop over the last eight words, which runs at most once.
            if name == "accumulate" and dis.stdout.split().count("pslld") > 2:
                return False, "FAIL invariant shift remained inside the vector sum"
            if name in ("all_equal", "filtered") and "pmuludq" in dis.stdout.split():
                return False, f"FAIL {name} still multiplies by a comparison result"
        r = run_cmd([STOGIR_CC, "-O2", "-mno-sse", "-mno-sse2", "-c", src, "-o", obj])
        dis = run_cmd(["objdump", "-d", obj])
        if r.returncode or dis.returncode or "%xmm" in dis.stdout:
            return False, f"FAIL word vectors with SSE disabled\n{r.stderr}{dis.stderr}"
        src = os.path.join(TESTS_DIR, "83_indexed_stores.c")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL indexed stores\n{r.stderr}"
        for name in ("mix", "wide", "series", "tags"):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            if dis.returncode or "paddd" not in dis.stdout.split():
                return False, f"FAIL indexed stores, expected packed increments in {name}\n{dis.stderr}"
        src = os.path.join(TESTS_DIR, "76_word_masks.c")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL word masks\n{r.stderr}"
        dis = run_cmd(["objdump", "--disassemble=shifted", obj])
        if dis.returncode or "pslld" not in dis.stdout.split():
            return False, f"FAIL expected packed shifts\n{dis.stderr}"
        if {"pmuludq", "pmulld"}.intersection(dis.stdout.split()):
            return False, "FAIL full-width multiply by a shifted comparison"
        dis = run_cmd(["objdump", "--disassemble=selected", obj])
        ops = set(dis.stdout.split())
        if dis.returncode or "pand" not in ops or {"pmuludq", "pmulld"}.intersection(ops):
            return False, f"FAIL expected a mask for the product of combined predicates\n{dis.stderr}"
        for name in ("between", "outside"):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            ops = dis.stdout.split()
            if dis.returncode or "pcmpeqd" not in ops or "pcmpgtd" in ops:
                return False, f"FAIL expected a packed equality in {name}\n{dis.stdout}{dis.stderr}"
        for name in ("clear_high", "fill_bytes"):
            dis = run_cmd(["objdump", "-dr", f"--disassemble={name}", obj])
            if dis.returncode or "memset" not in dis.stdout:
                return False, f"FAIL expected a byte fill in {name}\n{dis.stderr}"
        for flag in ("-ffreestanding", "-fno-builtin", "-fno-builtin-memset"):
            r = run_cmd([STOGIR_CC, "-O2", flag, "-c", src, "-o", obj])
            symbols = run_cmd(["nm", "-u", obj])
            if r.returncode or symbols.returncode or "memset" in symbols.stdout.split():
                return False, f"FAIL word fills with {flag}\n{r.stderr}{symbols.stdout}{symbols.stderr}"
        src = os.path.join(TESTS_DIR, "81_word_guards.c")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL word guards\n{r.stderr}"
        dis = run_cmd(["objdump", "--disassemble=impossible", obj])
        if (dis.returncode or "<impossible>:" not in dis.stdout or
                re.search(r"\bj\w+\s|\(%rdi|%xmm", dis.stdout)):
            return False, f"FAIL impossible guard still scans its input\n{dis.stdout}{dis.stderr}"
        dis = run_cmd(["objdump", "--disassemble=enabled", obj])
        prefix, vector, _ = dis.stdout.partition("%xmm")
        # Both the trip count and the invariant predicate can skip the vector loop.
        if dis.returncode or not vector or len(re.findall(r"\bj(?!mp)\w+\s", prefix)) < 2:
            return False, f"FAIL missing invariant predicate guard\n{dis.stdout}{dis.stderr}"
    return True, "PASS packed floating-point streams, word operations and reductions"


def test_unsigned_division():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP unsigned constant division (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "division.o")
        r = run_cmd([STOGIR_CC, "-O2", "-c", os.path.join(TESTS_DIR, "70_unsigned_division.c"), "-o", obj])
        if r.returncode:
            return False, f"FAIL unsigned constant division\n{r.stderr}"
        for name in ("decimal64", "sevenths64", "decimal32", "sevenths32"):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            ops = dis.stdout.split()
            # The quotient of a word may be from a product of 64 bits, shifted down: that one, and the
            # quotient times the divisor.
            whole = name == "decimal32" and ops.count("imul") == 2 and "mul" not in ops
            if dis.returncode or "div" in ops or not (ops.count("mul") == 1 or whole):
                return False, f"FAIL {name} should share one product\n{dis.stdout}{dis.stderr}"
    return True, "PASS constant unsigned quotient and remainder share one multiply"


def test_integer_widths():
    """Keep Boolean and unsigned accumulators narrow across loop edges."""
    src = os.path.join(TESTS_DIR, "187_integer_widths.c")
    with tempfile.TemporaryDirectory() as td:
        cmd = [STOGIR_CC, "-O2", "-c", src, "-o", os.path.join(td, "widths.o")]
        for bits in (1, 8, 16, 32):
            name = "parity" if bits == 1 else f"accumulate{bits}"
            result = subprocess.run(cmd, env=dict(ENV, DECLARATIVE_SHOW="cir:" + name),
                                    capture_output=True, text=True, timeout=30)
            body = result.stdout
            if (result.returncode or f"fn @{name}(" not in body
                    or not re.search(rf"^b[0-9]+\(.*: i{bits}\):", body, re.MULTILINE)
                    or f"[bits={bits}]" not in body):
                return False, f"FAIL expected i{bits} loop parameter in {name}\n{body}{result.stderr}"
            if bits == 1:
                loop = re.search(r"^b[0-9]+\(.*(%v[0-9]+): i1\):", body, re.MULTILINE)
                xors = re.findall(r"= xor (%v[0-9]+), (%v[0-9]+)", body)
                if not loop or not any(loop[1] in pair for pair in xors):
                    return False, f"FAIL expected XOR on the Boolean loop parameter\n{body}"
    return True, "PASS typed CIR loop parameters for Boolean and unsigned accumulators"


def test_narrow_arithmetic():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP narrow arithmetic (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "narrow.o")
        src = os.path.join(TESTS_DIR, "71_narrow_arithmetic.c")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL narrow arithmetic\n{r.stderr}"
        for name in ("add32", "sub32", "mul32", "compare"):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            if dis.returncode or f"<{name}>:" not in dis.stdout or dis.stdout.split().count("movslq") > 1:
                return False, f"FAIL {name} should extend only the result\n{dis.stdout}{dis.stderr}"
    return True, "PASS narrow arithmetic"


def test_rotates():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP rotates (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "rotates.o")
        src = os.path.join(TESTS_DIR, "75_rotates.c")
        result = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if result.returncode:
            return False, f"FAIL rotates\n{result.stderr}"
        positive = ("fixed32", "fixed_long", "variable32", "masked32", "masked64", "sum32", "from_ptr")
        negative = ("observe_twice", "signed_right", "unequal", "narrow_count", "different")
        for name in positive + negative:
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            rotates = sum(op in ("rol", "ror") for op in dis.stdout.split())
            if dis.returncode or f"<{name}>:" not in dis.stdout or rotates != int(name in positive):
                return False, f"FAIL rotate recognition in {name}\n{dis.stdout}{dis.stderr}"
    return True, "PASS constant, variable and masked rotates"


def test_membership():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP membership code generation (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "sets.o")
        src = os.path.join(TESTS_DIR, "72_membership.c")
        r = run_cmd([STOGIR_CC, "-O2", "-c", src, "-o", obj])
        if r.returncode:
            return False, f"FAIL membership\n{r.stderr}"
        for name, op, count in (("member", "bt", 1), ("dense", "cmp", 1), ("mixed", "bt", 2)):
            dis = run_cmd(["objdump", f"--disassemble={name}", obj])
            if dis.returncode or dis.stdout.split().count(op) != count:
                return False, f"FAIL expected {count} {op} in {name}\n{dis.stdout}{dis.stderr}"
    return True, "PASS membership ranges and bit tests"


def test_kernel_branches():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP kernel jumps (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "coverage", "kernel_branches.c")
    with tempfile.TemporaryDirectory() as td:
        obj, exe = os.path.join(td, "branches.o"), os.path.join(td, "branches")
        # Exercise direct ELF and assembly output. Inline tables in .text are
        # decoded as instructions by objtool, even when the program runs.
        for mode in ("-g0", "-g2", "-fno-jump-tables"):
            r = run_cmd([STOGIR_CC, "-O2", "-mcmodel=kernel", "-fno-pic",
                         "-fno-omit-frame-pointer", mode, "-c", src, "-o", obj])
            if r.returncode:
                return False, f"FAIL kernel jumps {mode}\n{r.stderr}"
            relocs = run_cmd(["readelf", "-rW", obj]).stdout.splitlines()
            table = any("R_X86_64_32S" in line and ".rodata " in line for line in relocs)
            targets = sum("R_X86_64_64 " in line and ".text " in line for line in relocs)
            if table != (mode != "-fno-jump-tables") or (table and targets < 16):
                return False, f"FAIL kernel switch relocations {mode} ({table=}, {targets=})"
            dis = run_cmd(["objdump", "--disassemble=wrapper", "--no-show-raw-insn", obj])
            insns = [s.split() for s in dis.stdout.splitlines() if ":\t" in s]
            if dis.returncode or not insns:
                return False, f"FAIL disassembling kernel returns {mode}\n{dis.stderr}"
            labels = {s[2] for s in insns if s[1].startswith("j") and len(s) > 2}
            for prev, cur in zip(insns, insns[1:]):
                if (prev[1] in ("jmp", "ret") and cur[1] == "ret"
                        and cur[0][:-1] not in labels):
                    return False, f"FAIL unreachable return {mode}\n{dis.stdout}"
            r = run_cmd([CLANG, "-no-pie", obj, "-o", exe])
            if r.returncode or run_cmd([exe]).returncode:
                return False, f"FAIL running kernel jumps {mode}\n{r.stderr}"
    return True, "PASS kernel jump tables and shared returns"


def test_kernel_masks():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP cross-target kernel masks (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "coverage", "kernel_masks.c")
    required = {"restore", "enabled", "either_used", "right_used", "masked_used",
                "mutated_used", "jumped_used", "toggled_used", "vol_used", "atomic_used"}
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "masks.o")
        for target in ("-m64", "-m32", "--target=aarch64-linux-gnu"):
            r = run_cmd([STOGIR_CC, target, "-Os", "-fno-inline-functions-called-once",
                         "-c", src, "-o", obj])
            if r.returncode:
                return False, f"FAIL kernel masks {target}\n{r.stderr}"
            r = run_cmd(["nm", obj])
            names = set(r.stdout.split())
            if r.returncode or "unavailable" in names or required - names:
                return False, f"FAIL kernel masks {target}\n{r.stdout}{r.stderr}"
    return True, "PASS disabled kernel features in out-of-line helpers"


def test_kernel_index():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP cross-target kernel bounds (requires Linux x86-64)"
    src = os.path.join(TESTS_DIR, "coverage", "kernel_index.c")
    with tempfile.TemporaryDirectory() as td:
        for target in ("-m64", "-m32", "--target=aarch64-linux-gnu"):
            cmd = [STOGIR_CC, target, "-Os", "-fno-unroll-loops", "-fno-inline-functions-called-once",
                   "-S", src, "-o", os.path.join(td, "index.s")]
            r = run_cmd(cmd)
            if r.returncode:
                return False, f"FAIL valid fixed counter {target}\n{r.stderr}"
            for case in ("NEGATIVE", "OUTSIDE", "TOO_MANY", "WRITE", "ALIAS", "JUMP",
                         "CAST", "PARAMETER", "ADDRESS"):
                r = run_cmd([*cmd, "-D" + case])
                if r.returncode <= 0 or "invalid fixed counter index" not in r.stderr:
                    return False, f"FAIL missing diagnostic for {case} {target}\n{r.stderr}"
    return True, "PASS fixed counter checks without loop unrolling"


def test_x64_switches():
    """-march and the -m switches of x86-64: only what they allow is in the code, which
    gives the same as Clang's, and the macros say what Clang's say."""
    target = ["-target", "x86_64-linux-gnu"]
    later = {"lzcnt": r"\blzcnt", "bmi": r"\b(tzcnt|rep bsf|andn|blsr|blsi)\b", "popcnt": r"\bpopcnt", "sse4.1": r"\bv?rounds[sd]"}
    # What is only there where something says so, and at which levels it then is.
    beyond = {"avx": (r"\bv[a-z0-9]+ .*%[xy]mm", ("-O1", "-O2", "-O3", "-Os", "-Oz")), "avx2": (r"%ymm", ("-O2", "-O3")),
            "bmi2": (r"\b(shlx|shrx|sarx|bzhi)\b", ("-O1", "-O2", "-O3"))}
    newer = {"-march=x86-64-v3": set(beyond), "-mno-avx": {"bmi2"}, "-mno-avx2": {"avx", "bmi2"}, "-mno-bmi2": {"avx", "avx2"}, "-mno-bmi": {"avx", "avx2", "bmi2"},
             "-mno-sse3": {"bmi2"}, "-march=sandybridge": {"avx"}, "-mavx2": {"avx", "avx2"}, "-mbmi2": {"bmi2"}}
    # The switches, and what may not be there with them.
    cases = [([], ()), (["-march=x86-64"], tuple(later)), (["-march=x86-64-v2"], ("lzcnt", "bmi")), (["-march=x86-64-v3"], ()),
             (["-march=x86-64", "-mpopcnt"], ("lzcnt", "bmi", "sse4.1")), (["-march=x86-64-v3", "-mno-sse3"], ("sse4.1",))]
    cases += [(["-march=x86-64-v3", no], ()) for no in ("-mno-avx", "-mno-avx2", "-mno-bmi2")]
    cases += [(["-march=x86-64", "-mbmi2"], ("bmi",)), (["-march=x86-64-v3", "-mno-bmi"], ("bmi",))]
    cases += [([one], ()) for one in ("-march=sandybridge", "-mavx2", "-mbmi2")]
    cases += [([f"-mno-{name}"], (name,)) for name in later]
    macros = ("__SSE3__", "__SSSE3__", "__SSE4_1__", "__SSE4_2__", "__POPCNT__", "__LZCNT__")
    runs = sys.platform == "linux" and platform.machine() == "x86_64"
    src = os.path.join(TESTS_DIR, "x64_switches", "bits.c")
    with tempfile.TemporaryDirectory() as td:
        said = os.path.join(td, "macros.c")
        with open(said, "w") as f:
            f.write(" ".join(macros) + "\n")
        for flags, _ in cases + [([f"-march={cpu}"], ()) for cpu in ("k8", "core2", "penryn", "nehalem", "barcelona", "bdver1", "haswell", "znver4")]:
            ours, theirs = (run_cmd([cc, *target, *flags, "-E", "-P", said]).stdout.split() for cc in (STOGIR_CC, CLANG))
            if ours != theirs or len(ours) != len(macros):
                return False, f"FAIL macros of {' '.join(flags)}: {ours}, not {theirs}"
        r = run_cmd([STOGIR_CC, *target, "-march=no-such", "-E", said])
        if not r.returncode or "unknown x86-64 processor 'no-such'" not in r.stderr:
            return False, "FAIL an unknown x86-64 processor is accepted"
        if not runs:
            return True, "PASS macros of x86-64's -march and -m (its code requires Linux x86-64)"
        program, obj = os.path.join(td, "bits"), os.path.join(td, "bits.o")
        r = run_cmd([CLANG, "-O1", src, "-o", program, "-lm"])
        want = run_cmd([program]).stdout
        if r.returncode or not want:
            return False, f"FAIL clang bits.c\n{r.stderr}"
        for flags, absent in cases:
            for level in ("-O0", "-O1", "-O2", "-O3", "-Os", "-Oz"):
                label = " ".join([*flags, level])
                r = run_cmd([STOGIR_CC, *flags, level, "-c", src, "-o", obj])
                if r.returncode:
                    return False, f"FAIL {label}\n{r.stderr}"
                code = run_cmd(["objdump", "-d", "--no-show-raw-insn", obj]).stdout
                for name in absent:
                    if re.search(later[name], code):
                        return False, f"FAIL {label}: {name} is in the code"
                there = newer.get(flags[-1], set()) if flags and (len(flags) == 2 or not flags[0].startswith("-mno")) else set()
                for name, (looks, levels) in beyond.items():
                    if name not in there and re.search(looks, code):
                        return False, f"FAIL {label}: {name} is in the code"
                    if name in there and level in levels and not re.search(looks, code):
                        return False, f"FAIL {label}: {name} is not made use of"
                if not flags and any(not re.search(later[name], code) for name in later if level != "-O0"):
                    return False, f"FAIL {label}: the disassembly does not show what it is searched for"
                r = run_cmd([CLANG, obj, "-o", program, "-lm"])
                got = run_cmd([program]).stdout
                if r.returncode or got != want:
                    return False, f"FAIL {label}: gives something else than Clang's\n{r.stderr}"
    return True, f"PASS x86-64's -march and -m ({len(cases)} choices at six levels)"


def test_x86_kernel_flags():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        return None, "SKIP x86 kernel flags (requires Linux x86-64)"
    with tempfile.TemporaryDirectory() as td:
        # Positive cc-option results select code paths that require
        # the corresponding builtins and instrumentation.
        for feature in ("-falloc-token-max=123", "-fsanitize=thread", "-mrecord-mcount",
                        "-fsanitize-coverage-stack-depth-callback-min=1", "-finline-stringops=memset"):
            r = run_cmd([STOGIR_CC, "-x", "c", "-c", "/dev/null", feature, "-o", os.devnull])
            if not r.returncode or "unsupported option" not in r.stderr:
                return False, f"FAIL unsupported feature probe {feature}"
        ok, msg = test_single(os.path.join(TESTS_DIR, "coverage", "switch_trap.c"))
        if not ok:
            return False, msg
        aligned = os.path.join(td, "aligned.c")
        with open(aligned, "w") as f:
            f.write("int first(void) { return 1; }\n"
                    "int second(void) { return 2; }\n"
                    "int third(void) __attribute__((aligned(256)));\n"
                    "int third(void) { return 3; }\n")
        for bits in ("-m32", "-m64"):
            obj = os.path.join(td, "aligned.o")
            r = run_cmd([STOGIR_CC, bits, "-fmin-function-alignment=64", "-falign-functions=8",
                         "-c", aligned, "-o", obj])
            if r.returncode:
                return False, f"FAIL function alignment {bits}\n{r.stderr}"
            r = run_cmd(["nm", "-n", obj])
            symbols = {s: int(v, 16) for v, ty, s in map(str.split, r.stdout.splitlines()) if ty == "T"}
            if r.returncode or symbols.get("second", -1) % 64 or symbols.get("third", -1) % 256:
                return False, f"FAIL function alignment {bits}\n{r.stdout}{r.stderr}"
        checks = os.path.join(td, "bounds.o")
        r = run_cmd([STOGIR_CC, "-O2", "-c", os.path.join(TESTS_DIR, "coverage", "kernel_bounds.c"), "-o", checks])
        if r.returncode:
            return False, f"FAIL compiling static bounds checks\n{r.stderr}"
        r = run_cmd(["nm", "-u", checks])
        if r.returncode or " invalid" in r.stdout:
            return False, f"FAIL unresolved static bounds checks\n{r.stderr}{r.stdout}"
        missing = {"via_pointer", "truncated", "changed", "alternative",
                   "after_store", "escaped", "zero_input"} - set(r.stdout.split())
        if missing:
            return False, f"FAIL static bounds removed reachable checks {sorted(missing)}"
        src, asm = os.path.join(td, "flags.c"), os.path.join(td, "out.s")
        with open(src, "w") as f:
            f.write("""
int call_it(int (*fn)(int), int x) { return fn(x)+2; }
__attribute__((indirect_branch("keep"), function_return("keep"), no_instrument_function))
int raw(int (*fn)(int), int x) { return fn(x)+3; }
extern int value;
int get(void) { return value; }
int *address(void) { return &value; }
static const int ids[] = { 5, 9, 0 };
static __typeof__(ids) local_ids __attribute__((used, alias("ids")));
extern int absent __attribute__((visibility("hidden")));
void *dead_asm(int x) {
    void *p = 0;
    if (__builtin_constant_p(x))
        __asm__ ("leaq %c1(%%rip),%0" : "=r"(p) : "i"(&absent));
    return p;
}
static void only_in_comment(void) { value = 52; }
static void cpuid(void) { value = 42; }
void order(void) {
    __asm__ volatile("# only_in_comment");
    __asm__ volatile("1: cpuid; cpuid" ::: "eax", "ebx", "ecx", "edx");
    __asm__ volatile("" : : : "memory");
    __atomic_signal_fence(5);
}
void thread(void) { __atomic_thread_fence(5); }
""")
        for level in LEVELS:
            for mode in ["thunk-extern", "thunk-inline"]:
                r = run_cmd([STOGIR_CC, "-S", "-pg", "-mfentry", level, "-fno-pic",
                             "-mcmodel=kernel", "-mindirect-branch-register",
                             "-mindirect-branch=" + mode, "-mfunction-return=thunk-extern",
                             src, "-o", asm])
                if r.returncode:
                    return False, f"FAIL x86 kernel flags {level}\n{r.stderr}"
                with open(asm) as f:
                    text = f.read()
                def body(name):
                    return text.split("\n" + name + ":\n", 1)[1].split(".size ", 1)[0]
                fn, raw = body("call_it"), body("raw")
                thunk = "call __x86_indirect_thunk_" if mode == "thunk-extern" else "pause\nlfence"
                if thunk not in fn or "jmp __x86_return_thunk" not in fn or not fn.startswith("call __fentry__"):
                    return False, f"FAIL {level} {mode} missing instrumentation\n{fn}"
                if "__fentry__" in raw or "__x86_" in raw or "call *%" not in raw or "\nret\n" not in raw:
                    return False, f"FAIL {level} {mode} ignored attributes\n{raw}"
                if level == "-O2" and ("R_X86_64_32S" not in body("address") or
                                       "value - ." not in body("get")):
                    return False, "FAIL x86 kernel address and load relocations"
                r = run_cmd(["as", "--64", "-o", os.path.join(td, "flags.o"), asm])
                if r.returncode:
                    return False, f"FAIL kernel flag assembly {level}\n{r.stderr}"
                obj = os.path.join(td, "flags.o")
                def disassembled(name):
                    return run_cmd(["objdump", "-d", "--disassemble=" + name, obj]).stdout
                # A locked instruction that leaves memory as it was is the hardware's fence.
                fence = re.compile(r"mfence|lock orl? +\$0x0,-0x40\(%rsp\)")
                if fence.search(disassembled("order")) or not fence.search(disassembled("thread")):
                    return False, f"FAIL {level} compiler and hardware fences"
                symbols = run_cmd(["nm", obj]).stdout
                if level == "-O2" and " absent" in symbols:
                    return False, f"FAIL {level} undefined hidden symbol in dead asm"
                ids = [line.split() for line in symbols.splitlines()
                       if line.endswith((" ids", " local_ids"))]
                if len(ids) != 2 or ids[0][:2] != ids[1][:2] or ids[0][1] != "r":
                    return False, f"FAIL {level} alias must share local read-only storage {ids}"
                if "only_in_comment" in symbols or " cpuid" in symbols:
                    return False, f"FAIL {level} kept static symbol from a comment or mnemonic"
        with open(src, "w") as f:
            f.write("/* translation unit with everything configured out */\n")
        r = run_cmd([STOGIR_CC, "-O2", "-mfunction-return=thunk-extern", "-c", src, "-o", obj])
        if r.returncode or ".symtab" not in run_cmd(["readelf", "-S", obj]).stdout:
            return False, f"FAIL empty assembly object needs a symbol table for objtool\n{r.stderr}"
    return True, "PASS x86 kernel flags, function attributes, relocations and profiling"


def test_dynamic_sizes(flags=()):
    src = os.path.join(TESTS_DIR, "fortify", "dynamic.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "dynamic")
        r = run_cmd([STOGIR_CC, *flags, "-O2", src, "-o", exe])
        if r.returncode:
            return False, f"dynamic object size compile failed\n{r.stderr}"
        r = run_cmd([exe])
        if r.returncode:
            return False, f"dynamic object size failed at line {r.returncode}\n{r.stderr}"
    return True, "PASS dynamic object sizes"


def test_fortify():
    """Constant queries used by Linux fortify-string.h after inlining."""
    ok, msg = test_dynamic_sizes()
    if not ok:
        return False, msg
    src = os.path.join(TESTS_DIR, "fortify", "inline.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "fortify")
        for cc in (CLANG, STOGIR_CC):
            r = run_cmd([cc, "-O2", src, "-o", exe])
            if r.returncode:
                return False, f"{cc} fortify compile failed\n{r.stderr}"
            r = run_cmd([exe])
            if r.returncode or r.stdout != "1 0 1 0 0\n0 0 0 1\n":
                return False, f"{cc} fortify queries failed {r.returncode} {r.stdout!r}"
        if sys.platform == "linux" and platform.machine() == "x86_64":
            checks = os.path.join(TESTS_DIR, "fortify", "bounds.c")
            for bits in (32, 64):
                obj = os.path.join(td, "bounds.o")
                r = run_cmd([STOGIR_CC, "-O2", f"-m{bits}", "-ffreestanding", "-c", checks, "-o", obj])
                if r.returncode:
                    return False, f"fortify -m{bits} compile failed\n{r.stderr}"
                r = run_cmd(["objdump", "-r", obj])
                if (r.returncode or "too_many" not in r.stdout or "too_long" not in r.stdout
                        or "never_constant" in r.stdout or "should_fit" in r.stdout):
                    return False, f"fortify -m{bits} unexpected calls\n{r.stdout}{r.stderr}"
        if platform.libc_ver()[0] == "glibc":
            libc = os.path.join(TESTS_DIR, "fortify", "libc.c")
            for level in (2, 3):
                flags = ["-O2", f"-D_FORTIFY_SOURCE={level}"]
                for cmd in ([STOGIR_CC, *flags, libc, "-o", exe], [exe]):
                    r = run_cmd(cmd)
                    if r.returncode:
                        return False, f"glibc fortify level {level} failed {r.returncode}\n{r.stderr}"
                r = run_cmd(["nm", "-D", exe])
                if r.returncode or "__memcpy_chk" not in r.stdout:
                    return False, "glibc checked copy missing from executable"
        hdr = os.path.join(td, "check.h")
        dep = os.path.join(td, ".check.d")
        with open(hdr, "w") as f:
            f.write("typedef unsigned int value_t;\n")
        r = run_cmd([STOGIR_CC, "-fsyntax-only", "-Wp,-MMD," + dep,
                     "-include", hdr, "-x", "c", os.devnull])
        if r.returncode or not os.path.isfile(dep) or hdr not in open(dep).read():
            return False, f"missing -fsyntax-only header dependencies\n{r.stderr}"
    return True, "PASS inlined object sizes, string lengths and syntax-only dependencies"


def test_trace_pc():
    src = os.path.join(TESTS_DIR, "coverage", "trace_pc.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "trace")
        for opt in LEVELS:
            for flags in ([], ["-fno-sanitize-coverage=trace-pc", "-DDISABLED"]):
                c = run_cmd([STOGIR_CC, opt, "-fsanitize-coverage=trace-pc", *flags, src, "-o", exe])
                if c.returncode:
                    return False, f"FAIL trace-pc {opt} {flags}\n{c.stderr}"
                r = run_cmd([exe])
                if r.returncode:
                    return False, f"FAIL trace-pc {opt} {flags} exit {r.returncode}\n{r.stderr}"
    return True, "PASS trace-pc coverage, exclusions and variadic arguments"


def test_make_deps():
    """Exercise Make's interpretation of the emitted rules as well as their spelling."""
    cc = os.path.abspath(STOGIR_CC) if os.sep in STOGIR_CC else STOGIR_CC
    with tempfile.TemporaryDirectory() as td:
        def run(*args):
            return subprocess.run(args, cwd=td, env=ENV, capture_output=True, text=True, timeout=30)

        def put(name, text):
            with open(os.path.join(td, name), "w") as f:
                f.write(text)

        def read(name):
            with open(os.path.join(td, name)) as f:
                return f.read()

        os.mkdir(os.path.join(td, "src"))
        os.mkdir(os.path.join(td, "sys"))
        put("sys/one.h", '#include "two.h"\n')
        put("sys/two.h", "#define N 12\n")
        put("sys/root.h", '#include <nested.h>\n')
        put("src/nested.h", '#include "leaf.h"\n')
        put("src/leaf.h", "#ifndef LEAF_H\n#define LEAF_H\n#endif\n")
        put("src/desc.c", "#include <root.h>\n")
        put("src/late.c", '#include <root.h>\n#include "leaf.h"\n#include "leaf.h"\n')
        put("src/early.c", '#include "leaf.h"\n#include <root.h>\n')
        put("src/a #$.h", "#define M 3\n")
        put("src/u.c", '#include <one.h>\n#include "a #$.h"\nint n = N + M;\n')
        put("src/gen.c", '#include "made.h"\nnot valid C\n')
        put("src/empty.S", '#include <one.h>\n.text\n')
        cmd = [cc, "-nostdinc", "-isystem", "sys"]
        h = r"src/a\ \#$$.h"
        for flags, expected in (
            (["-MM", "-Isrc", "src/desc.c"], "desc.o: src/desc.c\n"),
            (["-M", "-Isrc", "src/desc.c"], "desc.o: src/desc.c sys/root.h src/nested.h src/leaf.h\n"),
            (["-MM", "-Isrc", "src/late.c"], "late.o: src/late.c src/leaf.h\n"),
            (["-MM", "-Isrc", "src/early.c"], "early.o: src/early.c src/leaf.h\n"),
            (["-M", "src/u.c"], f"u.o: src/u.c sys/one.h sys/two.h {h}\n"),
            (["-MM", "-MP", "src/u.c"], f"u.o: src/u.c {h}\n{h}:\n"),
            (["-MM", "-MQx y", "-MT", "$(out)", "src/u.c"], f"$(out) x\\ y: src/u.c {h}\n"),
            (["-M", "-MG", "src/gen.c"], "gen.o: src/gen.c made.h\n"),
            (["-M", "src/empty.S"], "empty.o: src/empty.S sys/one.h sys/two.h\n"),
        ):
            p = run(*cmd, *flags)
            if p.returncode or p.stdout != expected:
                return False, f"FAIL {flags}, expected {expected!r}, got {p.stdout!r}\n{p.stderr}"
        if run(*cmd, "-M", "src/gen.c").returncode == 0 or run(*cmd, "-MG", "-MD", "src/u.c").returncode == 0:
            return False, "FAIL missing headers or misplaced -MG went undiagnosed"
        p = run(*cmd, "-MM", "-MFout.d", "src/u.c")
        if p.returncode or p.stdout or read("out.d") != f"u.o: src/u.c {h}\n":
            return False, f"FAIL dependency file without compilation\n{p.stderr}"
        p = run(*cmd, "-c", "-MD", "src/u.c")
        if p.returncode or read("u.d") != f"u.o: src/u.c sys/one.h sys/two.h {h}\n":
            return False, f"FAIL default -MD output\n{p.stderr}"
        obj = "my #$.o"
        p = run(*cmd, "-c", "-MMD", "-MP", "src/u.c", "-o", obj)
        if p.returncode or read("my #$.d") != "my\\ \\#$$.o: src/u.c " + h + "\n" + h + ":\n":
            return False, f"FAIL quoted -MMD targets and prerequisites\n{p.stderr}"
        if shutil.which("make"):
            put("rules", read("my #$.d") + "%.o: src/u.c\n\t@echo rebuild\n")
            for name, t in (("src/u.c", 100), ("src/a #$.h", 110), (obj, 120)):
                os.utime(os.path.join(td, name), (t, t))
            make = ["make", "-r", "-q", "-f", "rules", obj]
            results = [run(*make).returncode]
            os.utime(os.path.join(td, "src/a #$.h"), (130, 130))
            results.append(run(*make).returncode)
            os.remove(os.path.join(td, "src/a #$.h"))
            results.append(run(*make).returncode)
            if results != [0, 1, 1]:
                return False, f"FAIL Make rebuild decisions {results}"
    return True, "PASS Make dependencies, generated headers, phony rules and system includes"


def test_stdin_deps():
    """Kbuild runs the preprocessor on stdin and feeds .d files to fixdep."""
    with tempfile.TemporaryDirectory() as td:
        depfile = os.path.join(td, "input.d")
        header = "space #$ header.h"
        with open(os.path.join(td, header), "w") as f:
            f.write("#define FROM_STDIN 42\n")
        r = subprocess.run([STOGIR_CC, "-x", "c", "-E", "-MD", "-MF", depfile,
                            "-MT", "probe.o", "-I", td, "-"],
                           input=f'#include "{header}"\nFROM_STDIN\n',
                           env=ENV, capture_output=True, text=True, timeout=30)
        if r.returncode or "42" not in r.stdout or not os.path.isfile(depfile):
            return False, f"FAIL stdin dependency generation\n{r.stderr}"
        with open(depfile) as f:
            deps = f.read().strip()
        if deps != "probe.o: " + os.path.join(td, r"space\ \#$$\ header.h"):
            return False, f"FAIL stdin prerequisites {deps!r}"
    return True, "PASS stdin dependency generation"


def test_member_access():
    """Count the loads left by directional access proofs on both native targets."""
    src = os.path.join(TESTS_DIR, "189_member_access.c")
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "members.o")
        for target in ("aarch64-linux-gnu", "x86_64-linux-gnu"):
            for name, count in (("distinct", 0), ("repeated", 0), ("inlined", 0),
                                ("extend", 2), ("dirty", 2), ("shared", 1), ("embedded", 1),
                                ("byte_read", 1), ("raw_read", 1), ("later", 1),
                                ("alias_type", 1), ("cast", 1), ("overlap", 1),
                                ("variant", 1), ("array_overlap", 1), ("changed", 1)):
                for strict in (True, False):
                    if not strict and count == 1:
                        continue
                    flag = "-fstrict-aliasing" if strict else "-fno-strict-aliasing"
                    cmd = [STOGIR_CC, "--target=" + target, "-O2", flag, "-c", src, "-o", obj]
                    result = subprocess.run(cmd, env=dict(ENV, DECLARATIVE_SHOW=name),
                                            capture_output=True, text=True, timeout=30)
                    graph = (result.stdout + result.stderr).partition(f"; {name} as compiled")[2]
                    expect = count if strict else count + 1
                    if result.returncode or not graph or graph.count(" LOAD ") != expect:
                        return False, (f"FAIL {target} {name} {flag} expected {expect} loads\n"
                                       + (graph or result.stderr)[:2400])
    return True, "PASS exact member loads, overlapping records, loop reloads and alias controls"


def test_o3_controls():
    """Check the optimized graph as well as the executable tests above."""
    cross = ("--target=aarch64-linux-gnu", "-ffreestanding")
    x64 = ("--target=x86_64-linux-gnu", "-ffreestanding")
    # Loops of any kind by vectors.
    vectors = [(src, name, (), op, ((("-O2",), True), (("-O2", "-fno-vectorize"), False)))
               for src, name, op in (("172_told_strides.c", "s1", "v128"), ("172_told_strides.c", "s5", "v128"),
                                     ("173_last_rounds.c", "s1", "v128"), ("173_last_rounds.c", "s3", "v128"),
                                     ("174_searches.c", "s1", "v128"), ("174_searches.c", "s3", "v128"),
                                     ("174_searches.c", "s8", "v128"))]
    wrong = []
    with tempfile.TemporaryDirectory() as td:
        obj = os.path.join(td, "check.o")
        for src, name, target, op, settings in (
            # The backend does not inline a function with a guard of its own,
            # so its callers need none. Unguarded it is inlined, and not emitted.
            ("143_callback_frames.c", "product", x64, "GUARDADDR", ((("-O3", "-fstack-protector-strong"), True),)),
            ("143_callback_frames.c", "product", cross, "GUARDADDR", ((("-O3", "-fstack-protector-strong"), True),)),
            ("143_callback_frames.c", "passed", x64, "GUARDADDR", (
                (("-O3", "-fstack-protector-strong"), False),
                (("-O3", "-fstack-protector"), False))),
            ("143_callback_frames.c", "saved", cross, "GUARDADDR", (
                (("-O3", "-fstack-protector-strong"), False),
                (("-O3", "-fno-stack-protector"), False))),
            ("144_loop_arguments.c", "direct", x64, "VMUL32", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-inline"), False),
                (("-O3", "-fno-vectorize"), False))),
            ("144_loop_arguments.c", "forwarded", cross, "VMUL32", ((("-O3",), True),)),
            ("144_loop_arguments.c", "selected", x64, "VMUL32", (
                (("-O3", "-fsemantic-interposition"), False),
                (("-O3", "-fno-semantic-interposition"), True),
                (("-O3", "-fno-semantic-interposition", "-DREPLACEABLE"), False))),
            ("144_loop_arguments.c", "changing", x64, "TAILCALL", ((("-O3", "-fno-inline"), True),)),
            ("144_loop_arguments.c", "dynamic", x64, "TAILCALL", ((("-O3", "-fno-inline"), True),)),
            ("145_loop_switches.c", "choices", x64, "VMUL32", (
                (("-O2",), False),
                (("-O3",), True),
                (("-O3", "-fno-unswitch-loops"), False),
                (("-O3", "-fno-unswitch-loops", "-funswitch-loops"), True),
                (("-O3", "-fno-vectorize"), False))),
            ("145_loop_switches.c", "choices", cross, "VXOR", ((("-O3",), True),)),
            ("145_loop_switches.c", "binary", cross, "VMUL32", ((("-O3",), True),)),
            ("145_loop_switches.c", "ternary", x64, "VMUL32", (
                (("-O3",), True),
                # Both sides are worked out, and one chosen.
                (("-O3", "-fno-unswitch-loops"), True),
                (("-O3", "-fno-unswitch-loops", "-fno-vectorize"), False))),
            ("145_loop_switches.c", "fallthrough", x64, "v128", ((("-O3",), False),)),
            ("145_loop_switches.c", "moving", x64, "v128", ((("-O3",), False),)),
            ("145_loop_switches.c", "observed", x64, "v128", ((("-O3",), False),)),
            ("146_word_choices.c", "distance", cross, "VABDU32", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False))),
            ("146_word_choices.c", "signed_distance", x64, "VABDI32", ((("-O3",), True),)),
            ("146_word_choices.c", "reversed", x64, "VABDU32", ((("-O3",), False),)),
            ("146_word_choices.c", "largest", x64, "VCGT32", ((("-O3",), True),)),
            ("146_word_choices.c", "least", cross, "SIMD2", ((("-O3",), True),)),
            ("146_word_choices.c", "different", x64, "VCEQ32", ((("-O3",), True),)),
            ("146_word_choices.c", "mixed", cross, "VCGT32", ((("-O3",), False),)),
            ("93_reductions.c", "indexed", x64, "v128", (
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False))),
            ("100_bounds.c", "indexed", x64, "ULE bool", (
                (("-O2",), True),
                (("-O3",), True))),
            ("100_bounds.c", "retry", cross, "AND bool", (
                (("-O2",), True),
                (("-O3",), True))),
            ("100_bounds.c", "either", cross, "OR bool", ((("-O3",), True),)),
            ("100_bounds.c", "guarded", cross, "AND bool", ((("-O3",), False),)),
            ("99_assembled.c", "big", cross, "LOAD u64", (
                (("-O2",), True),
                (("-O3",), True))),
            ("99_assembled.c", "changed", cross, "LOAD u64", ((("-O3",), False),)),
            ("99_assembled.c", "overlap", x64, "LOAD u64", ((("-O3",), False),)),
            ("113_shift_bytes.c", "back", cross, "LOAD u32", (
                (("-O2",), True),
                (("-O3",), True))),
            ("113_shift_bytes.c", "back", cross, "LE bool", ((("-O3",), False),)),
            ("113_shift_bytes.c", "front", x64, "ULE bool", ((("-O3",), True),)),
            ("113_shift_bytes.c", "long_shift", cross, "LOAD u64", ((("-O3",), True),)),
            ("113_shift_bytes.c", "fixed", x64, "LOAD u64", ((("-O3",), True),)),
            ("113_shift_bytes.c", "pair", cross, "LOAD u16", ((("-O3",), True),)),
            ("113_shift_bytes.c", "suffix", x64, "LOAD u32", ((("-O3",), True),)),
            ("113_shift_bytes.c", "reversed", x64, "LOAD u32", ((("-O3",), False),)),
            ("113_shift_bytes.c", "observable", cross, "LOAD u32", ((("-O3",), False),)),
            ("113_shift_bytes.c", "other_index", cross, "LOAD u32", ((("-O3",), False),)),
            ("113_shift_bytes.c", "broken", x64, "LOAD u32", ((("-O3",), False),)),
            ("115_bounded_difference.c", "classify", cross, "ULT bool", (
                (("-O2",), True),
                (("-O3",), True))),
            ("115_bounded_difference.c", "bounded", x64, "SUB", ((("-O3",), False),)),
            ("115_bounded_difference.c", "wrapping", cross, "SUB", ((("-O3",), True),)),
            ("115_bounded_difference.c", "wider", x64, "SUB", ((("-O3",), True),)),
            ("116_word_indices.c", "choose", cross, "COND i32", ((("-O3",), True),)),
            ("116_word_indices.c", "choose_word", x64, "COND i32", ((("-O3",), True),)),
            ("116_word_indices.c", "mixed", x64, "COND ptr", ((("-O3",), True),)),
            ("131_guarded_ranges.c", "dot", x64, "ULE bool", (
                (("-O2",), True),
                (("-O3",), True))),
            ("131_guarded_ranges.c", "product", cross, "VMUL32", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False))),
            # Products twice as wide as what is multiplied come whole from the lanes: pmulhw
            # (#1e5) and pmuludq (#1f4), umull2 (#6e20c000, #6e60c000), and smlal2 and umlal2
            # (#4e608000, #6ea08000), which add them to a sum.
            ("132_parallel_reductions.c", "signed_terms", x64, "SIMD2 v128 #1e5", (
                (("-O3",), True),
                (("-O3", "-fno-unroll-loops"), False))),
            ("132_parallel_reductions.c", "unsigned_terms", cross, "SIMD2 v128 #6e60c000", ((("-O3",), True),)),
            ("132_parallel_reductions.c", "filtered", x64, "v128", ((("-O3",), True),)),
            ("132_parallel_reductions.c", "neighbor", cross, "LOAD v128", ((("-O3",), False),)),
            ("133_subscript_ranges.c", "signed_rows", x64, "VMUL32", ((("-O3",), True),)),
            ("133_subscript_ranges.c", "wide_rows", cross, "VMUL32", ((("-O3",), True),)),
            # A product and its sum are one there (fmla, #4e20cc00 and #4e60cc00): x86-64 has no
            # such instruction unless told it has.
            ("134_ordered_rows.c", "floats", cross, "SIMD-ON2 v128 #4e20cc00", (
                (("-O3",), True),
                (("-O3", "-ffp-contract=off"), False))),
            ("134_ordered_rows.c", "floats", cross, "VFADD32", (
                (("-O3", "-ffp-contract=off"), True),
                (("-O3", "-ffp-model=strict"), False))),
            ("134_ordered_rows.c", "doubles", x64, "VFSUB64", (
                (("-O3",), True),
                (("-O3", "-frounding-math"), False))),
            ("135_reduction_seeds.c", "update", x64, "VADD32", ((("-O3",), True),)),
            ("135_reduction_seeds.c", "local_sum", cross, "VADD32", ((("-O3",), True),)),
            ("135_reduction_seeds.c", "add", cross, "SIMD-ON2 v128 #4e60cc00", ((("-O3",), True),)),
            ("135_reduction_seeds.c", "add", cross, "VFADD64", ((("-O3", "-ffp-contract=off"), True),)),
            ("135_reduction_seeds.c", "sum", x64, "VFADD32", ((("-O3",), True),)),
            # (Where its rows lie goes by a square, which may wrap: they cannot be told apart from `c`.)
            ("136_reduction_edges.c", "quadratic", (), "v128", ((("-O3",), False),)),
            ("137_guarded_sums.c", "sum", cross, "VPAIRSUM32", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-unroll-loops"), False))),
            ("137_guarded_sums.c", "dot", x64, "VMUL32", (
                (("-O3",), True),
                (("-O3", "-mno-sse"), False))),
            ("137_guarded_sums.c", "post", x64, "VMUL32", ((("-O3",), True),)),
            ("137_guarded_sums.c", "halves", cross, "VSXHI16", ((("-O3",), True),)),
            ("137_guarded_sums.c", "halves", x64, "VDOT16", ((("-O3",), True),)),
            ("132_parallel_reductions.c", "signed_terms", x64, "VDOT16", ((("-O3",), False),)),
            ("137_guarded_sums.c", "dependent", x64, "v128", ((("-O3",), False),)),
            ("137_guarded_sums.c", "ordered", cross, "v128", ((("-O3",), False),)),
            ("138_overlap_segments.c", "accumulate", x64, "VZXHI16", ((("-O3",), True),)),
            ("138_overlap_segments.c", "fixed", cross, "VPAIRSUM32", ((("-O3",), True),)),
            ("147_sum_intervals.c", "interval", x64, "VMUL32", (
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False))),
            ("147_sum_intervals.c", "post_interval", cross, "VPAIRSUM32", ((("-O3",), True),)),
            ("147_sum_intervals.c", "local_interval", x64, "VMUL32", ((("-O3",), True),)),
            ("147_sum_intervals.c", "preceding", cross, "VPAIRSUM32", ((("-O3",), True),)),
            ("147_sum_intervals.c", "wide_interval", cross, "SIMD-ON2 v128 #6ea08000", ((("-O3",), True),)),
            ("139_dependent_rows.c", "fresh", x64, "v128", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-unroll-loops"), False))),
            ("139_dependent_rows.c", "update", cross, "v128", ((("-O3",), True),)),
            ("139_dependent_rows.c", "local", x64, "v128", ((("-O3",), True),)),
            ("139_dependent_rows.c", "bytes", cross, "v128", ((("-O3",), True),)),
            ("140_local_products.c", "dot", x64, "VDOT16", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-mno-sse"), False))),
            ("140_local_products.c", "squares", cross, "SIMD-ON2 v128 #4e608000", ((("-O3",), True),)),
            ("140_local_products.c", "positive", x64, "v128", ((("-O3",), True),)),
            ("132_parallel_reductions.c", "unsigned_terms", x64, "v128", ((("-O3",), True),)),
            ("140_local_products.c", "previous", x64, "VPAIRSUM32", ((("-O3",), True),)),
            ("140_local_products.c", "dependent", x64, "v128", ((("-O3",), False),)),
            ("141_byte_products.c", "dot", cross, "SIMD2 v128 #6e20c000", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False))),
            ("141_byte_products.c", "negative", x64, "VSXHI8", ((("-O3",), True),)),
            ("141_byte_products.c", "mixed", cross, "v128", ((("-O3",), True),)),
            ("141_byte_products.c", "total", cross, "v128", ((("-O3",), True),)),
            ("141_byte_products.c", "balance", x64, "v128", ((("-O3",), True),)),
            ("141_byte_products.c", "contrast", x64, "v128", (
                (("-O3",), True),
                (("-O3", "-mno-sse"), False),
                (("-O3", "-fno-unroll-loops"), False))),
            ("141_byte_products.c", "inverted", x64, "VSAD8", ((("-O3",), False),)),
            ("141_byte_products.c", "accumulate", x64, "VDOT16", ((("-O3",), True),)),
            ("142_wide_products.c", "wide", cross, "SIMD-ON2 v128 #6ea08000", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-unroll-loops"), False))),
            ("142_wide_products.c", "narrow", cross, "SIMD-ON2 v128 #6ea08000", ((("-O3",), False),)),
            ("142_wide_products.c", "previous", x64, "VDOTU32", ((("-O3",), True),)),
            ("142_wide_products.c", "signed_word", x64, "VDOTU32", ((("-O3",), False),)),
            ("142_wide_products.c", "signed_word", x64, "VDOTI32", (
                (("-O3",), True),
                (("-O3", "-mno-sse"), False))),
            ("142_wide_products.c", "signed_sum", cross, "v128", ((("-O3",), True),)),
            ("142_wide_products.c", "mixed", cross, "v128", ((("-O3",), False),)),
            ("142_wide_products.c", "extend", cross, "v128", ((("-O3",), True),)),
            ("142_wide_products.c", "total", x64, "VADD64", ((("-O3",), True),)),
            ("142_wide_products.c", "accumulate", x64, "VDOTU32", ((("-O3",), True),)),
            ("142_wide_products.c", "inplace", cross, "VADD64", ((("-O3",), True),)),
            ("93_reductions.c", "indexed", cross, "v128", (
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-tree-vectorize", "-fvectorize"), True),
                (("-O3", "-fno-slp-vectorize"), True))),
            ("105_saturation.c", "positions", cross, "v128", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-slp-vectorize"), True))),
            ("105_saturation.c", "pixels", x64, "VQSUB8", (
                (("-O3",), True),
                (("-O3", "-mno-sse"), False))),
            ("105_saturation.c", "stride", x64, "v128", ((("-O3",), False),)),
            ("105_saturation.c", "ordered", cross, "v128", ((("-O3",), False),)),
            ("154_sliding_windows.c", "residual", cross, "v128", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-slp-vectorize"), True))),
            ("154_sliding_windows.c", "predict", x64, "v128", (
                (("-O3",), True),
                (("-O3", "-mno-sse"), False))),
            ("154_sliding_windows.c", "constant_shift", cross, "v128", ((("-O3",), True),)),
            ("154_sliding_windows.c", "residual", x64, "v128", (
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False))),
            ("154_sliding_windows.c", "sparse", x64, "v128", ((("-O3",), True),)),
            ("154_sliding_windows.c", "sparse", cross, "VMUL32", ((("-O3",), True),)),
            ("154_sliding_windows.c", "high_bits", x64, "SIMD2 v128 #1f4", ((("-O3",), True),)),
            ("154_sliding_windows.c", "strided", x64, "v128", ((("-O3",), True),)),
            ("154_sliding_windows.c", "observed", cross, "v128", ((("-O3",), False),)),
            ("155_lag_sums.c", "row8", cross, "v128", (
                (("-O2",), True),
                (("-O3", "-ffp-contract=off"), True),
                (("-O3", "-fno-vectorize"), True),
                (("-O3", "-fno-vectorize", "-fno-slp-vectorize"), False))),
            ("155_lag_sums.c", "row4", x64, "v128", ((("-O3",), True),)),
            ("155_lag_sums.c", "row12", cross, "v128", ((("-O3",), True),)),
            ("155_lag_sums.c", "row16", x64, "v128", ((("-O3",), True),)),
            ("155_lag_sums.c", "mixed", cross, "v128", ((("-O3",), True),)),
            ("155_lag_sums.c", "observed", x64, "v128", ((("-O3",), False),)),
            ("155_lag_sums.c", "ordered", cross, "v128", ((("-O3",), True),)),
            ("156_window_sums.c", "differences", cross, "v128", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-slp-vectorize"), True))),
            ("156_window_sums.c", "combined", x64, "VABS32", (
                (("-O3",), True),
                (("-O3", "-mno-sse"), False))),
            ("156_window_sums.c", "wide", cross, "v128", ((("-O3",), True),)),
            ("156_window_sums.c", "narrow", x64, "v128", ((("-O3",), True),)),
            ("156_window_sums.c", "ordered", cross, "v128", ((("-O3",), False),)),
            ("156_window_sums.c", "wrong_sign", x64, "v128", ((("-O3",), True),)),
            ("156_window_sums.c", "strided", cross, "v128", ((("-O3",), True),)),
            ("157_weighted_samples.c", "weight", cross, "v128", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-vectorize"), False),
                (("-O3", "-fno-slp-vectorize"), True))),
            ("157_weighted_samples.c", "offset", x64, "v128", ((("-O3",), True),)),
            ("157_weighted_samples.c", "two_indices", cross, "v128", ((("-O3",), True),)),
            ("157_weighted_samples.c", "observed", x64, "v128", ((("-O3",), False),)),
            ("157_weighted_samples.c", "strided", cross, "v128", ((("-O3",), True),)),
            ("96_packed_steps.c", "steps", cross, "VFSUB64", (
                (("-O2",), True),
                (("-O3",), True),
                (("-O3", "-fno-slp-vectorize"), False),
                (("-O3", "-fno-tree-slp-vectorize", "-fslp-vectorize"), True),
                (("-O3", "-fno-tree-vectorize", "-ftree-loop-vectorize"), False),
                (("-O3", "-fno-vectorize"), True))),
            ("97_return_paths.c", "forward", (), "TAILCALL", (
                (("-O2",), False),
                (("-O3",), True),
                (("-O3", "-fno-optimize-sibling-calls"), False))),
            ("98_short_loops.c", "suffix", cross, "LOOP", (
                (("-O2",), False),
                (("-O3",), False),
                (("-O3", "-fno-unroll-loops"), True))),
            ("207_recursive.c", "history", (), "CALL", (
                (("-O1",), True),
                (("-O2",), False),
                (("-O2", "-fno-inline"), True),
                (("-O2", "-fno-optimize-sibling-calls"), True),
                (("-O3",), False))),
            ("88_recurrence.c", "two", (), "CALL", (
                (("-O2",), True),
                (("-O3",), False),
                (("-O3", "-fno-optimize-sibling-calls"), True))),
            # A restrict promise allows forwarding through a write based on
            # another pointer. Check both argument orders and ABI mappings.
            *(("188_restrict_parameters.c", name, target, "LOAD", ((("-O2",), retained),))
              for target in (cross, x64)
              for name, retained in (("first", False), ("second", False), ("hidden", False),
                                     ("plain", True), ("unrelated", True), ("qualified", True),
                                     ("escaped", True))),
            ("187_integer_widths.c", "accumulate8", (), "LOOP", ((("-O2",), False),)),
            ("187_integer_widths.c", "accumulate16", (), "LOOP", ((("-O2",), False),)),
            ("187_integer_widths.c", "accumulate32", (), "LOOP", ((("-O2",), False),)),
            ("171_reading_calls.c", "once", (), "LOOP", ((("-O2",), False),)),
            ("171_reading_calls.c", "each", (), "LOOP", ((("-O2",), True),)),
            *vectors,
        ):
            for flags, expected in settings:
                cmd = [STOGIR_CC, *target, *flags, "-c", os.path.join(TESTS_DIR, src), "-o", obj]
                result = subprocess.run(cmd, env=dict(ENV, DECLARATIVE_SHOW=name),
                                        capture_output=True, text=True, timeout=30)
                graph = (result.stdout + result.stderr).partition(f"; {name} as compiled")[2]
                if result.returncode or not graph or (f" {op} " in graph) != expected:
                    wrong.append((f"FAIL {src} {flags} expected {op}={expected} in {name}",
                                  (graph or result.stderr)[:2000]))
    if wrong:
        # All of them, and how the first came out.
        return False, "\n".join([row for row, _ in wrong] + [wrong[0][1]])
    return True, "PASS O3 loop, SLP, load combining and recursive call controls"


def test_common():
    """Tentative definitions of several units are one object with -fcommon, as Clang's are."""
    units = ("""#include <stdio.h>
extern int tent; double big[100]; int unused; struct { char c; long l; } s;
void g(void); int tent; static int priv; int zero = 0; __attribute__((weak)) int w;
int main(void) { tent = 5; big[99] = 2.5; g(); printf("%d %g %d %ld\\n", tent, big[99], priv + zero + w, s.l); return 0; }
""", """int tent; double big[100]; struct { char c; long l; } s;
void g(void) { tent += big[99] * 4; s.l = tent * 3L; big[99]++; }
""")
    with tempfile.TemporaryDirectory() as tmp:
        src = [os.path.join(tmp, f"{i}.c") for i in range(2)]
        for path, text in zip(src, units):
            with open(path, "w") as f:
                f.write(text)
        for level in LEVELS:
            for first, second in ((STOGIR_CC, STOGIR_CC), (STOGIR_CC, CLANG), (CLANG, STOGIR_CC)):
                objs = [path + ".o" for path in src]
                for cc, path, obj in zip((first, second), src, objs):
                    r = run_cmd([cc, level, "-fcommon", "-c", path, "-o", obj])
                    if r.returncode:
                        return False, f"FAIL -fcommon does not compile\n{r.stderr}"
                exe = os.path.join(tmp, "x")
                r = run_cmd([CLANG, *objs, "-o", exe])
                if r.returncode or run_cmd([exe]).stdout != "15 3.5 0 45\n":
                    return False, f"FAIL tentative definitions with {level} -fcommon\n{r.stderr}"
            r = run_cmd([STOGIR_CC, level, *src, "-o", os.path.join(tmp, "y")])
            if r.returncode == 0:
                return False, "FAIL tentative definitions joined without -fcommon"
    return True, "PASS -fcommon"


def test_function_storage():
    """Reusing one builder and adopting a worker's body must preserve the same value numbers."""
    source = os.path.join(TESTS_DIR, "144_loop_arguments.c")
    with tempfile.TemporaryDirectory() as tmp:
        obj = os.path.join(tmp, "loops.o")
        for options in (["-O2", "-g"], ["-O3"]):
            bodies = []
            for threads in ("1", "4"):
                env = dict(ENV, DECLARATIVE_THREADS=threads)
                r = subprocess.run([STOGIR_CC, *options, "-c", source, "-o", obj],
                                   env=env, capture_output=True, text=True, timeout=30)
                if r.returncode:
                    return False, f"FAIL function storage {options}, {threads} threads\n{r.stderr}"
                with open(obj, "rb") as stream:
                    bodies.append(stream.read())
            if bodies[0] != bodies[1]:
                return False, f"FAIL function storage {options}: different objects with 1 and 4 threads"
    return True, "PASS identical serial and threaded objects with loop arguments"


def test_shared_modes():
    """Only proven call sites may share a private loop specialized for a literal."""
    source = os.path.join(TESTS_DIR, "213_shared_modes.c")
    with tempfile.TemporaryDirectory() as tmp:
        obj = os.path.join(tmp, "modes.o")
        cases = [["-O3"], ["-O3", "-DDIRECT"], ["-O3", "-DCHANGE_MODE"], ["-O3", "-DKEEP_MIX"],
                 ["-O3", "-DCOLLIDE"], ["-O2"], ["-Os"], ["-O3", "-fno-inline"]]
        if sys.platform == "linux":
            cases.append(["-O3", "-g"])
        for options in cases:
            expected = options in (["-O3"], ["-O3", "-DDIRECT"])
            bodies = []
            for threads in ("1", "4"):
                env = dict(ENV, DECLARATIVE_THREADS=threads, DECLARATIVE_CALLS="1")
                r = subprocess.run([STOGIR_CC, *options, "-c", source, "-o", obj],
                                   env=env, capture_output=True, text=True, timeout=30)
                if r.returncode:
                    return False, f"FAIL shared modes {options}, {threads} threads\n{r.stderr}"
                sites = set(re.findall(r"([asr][01]) calls mix\.constprop\.(\d+):", r.stderr))
                wanted = {(name + n, str(i)) for i, name in enumerate("asr") for n in "01"} if expected else set()
                if sites != wanted:
                    return False, f"FAIL shared modes {options} got {sites}, expected {wanted}\n{r.stderr}"
                with open(obj, "rb") as stream:
                    bodies.append(stream.read())
            if bodies[0] != bodies[1]:
                return False, f"FAIL shared modes {options} differ between one and four threads"
    for flag in ("-DCHANGE_MODE", "-DCOLLIDE", "-DDIRECT"):
        ok, detail = test_single(source, ["-O3"], [flag])
        if not ok:
            return False, f"FAIL {flag} {detail}"
    return True, "PASS shared loop modes, literal and dynamic wrappers, symbol identity and threaded builds"


def test_vector_targets():
    try:
        check_vector_targets.check(STOGIR_CC, CLANG, ENV)
    except (ValueError, subprocess.SubprocessError) as exc:
        return False, f"FAIL vector target switches\n{exc}"
    return True, "PASS vector target switches, disassembly and tail results"


def test_table_crc():
    try:
        check_crc.check(STOGIR_CC, CLANG, ENV)
    except (ValueError, subprocess.SubprocessError) as exc:
        return False, f"FAIL CRC table recognition\n{exc}"
    return True, "PASS CRC table contents, CPU features, slices and seeded updates"


def test_immediates():
    """Call generated functions from a separately compiled Clang driver.

    Sweep both signs, sixteen significands and eight exponents of the
    scalar AArch64 FMOV immediate. Also exercise sparse constants with
    both zero and all-one halves, including values above UINT32_MAX.
    """
    import itertools
    decls, library, checks = [], [], []

    def check(kind, literal):
        name = f"value{len(decls)}"
        decls.append(f"{kind} {name}(void);")
        library.append(f"{kind} {name}(void) {{ return {literal}; }}")
        checks.append(f'if ({name}() != {literal}) {{ puts("{name} != {literal}"); return 1; }}')

    for kind in ("float", "double"):
        for sign, m, exp in itertools.product((1, -1), range(16, 32), range(-3, 5)):
            check(kind, (sign * m / 16 * 2.0**exp).hex())
    for parts in itertools.product((0, 0xffff, 0x8000, 0x3579), repeat=4):
        word = sum(x << (16 * i) for i, x in enumerate(parts))
        check("unsigned long long", f"0x{word:016x}ULL")

    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "values.c")
        driver = os.path.join(td, "driver.c")
        obj = os.path.join(td, "values.o")
        exe = os.path.join(td, "immediates")
        with open(src, "w") as f:
            print(*library, sep="\n", file=f)
        with open(driver, "w") as f:
            print("#include <stdio.h>", *decls, "int main(void) {", *checks, "return 0; }",
                  sep="\n", file=f)
        for cmd in ([STOGIR_CC, "-O3", "-c", src, "-o", obj],
                    [CLANG, "-O0", driver, obj, "-o", exe], [exe]):
            result = run_cmd(cmd)
            if result.returncode:
                return False, f"FAIL constant materialization {cmd}\n{result.stdout}{result.stderr}"
    return True, "PASS floating-point and sparse integer constants"


def test_power_errno():
    """Exceptional inputs use libm. Without observable errno the fast paths stand alone."""
    src = os.path.join(TESTS_DIR, "fp", "power_errno.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "power")
        for level in ("-O0", "-O1", "-O2", "-O3", "-Os", "-Oz"):
            cmd = [STOGIR_CC, level, "-fmath-errno", src, "-lm", "-o", exe]
            r = run_cmd(cmd)
            if r.returncode:
                return False, f"FAIL math errno {level}\n{r.stderr}"
            r = run_cmd([exe])
            if r.returncode:
                return False, f"FAIL math errno {level} exit {r.returncode}\n{r.stderr}"
        symbols = {"sqrt", "sqrtf", "pow", "powf"}
        for flags, expected in [(["-fmath-errno"], symbols), (["-fno-math-errno"], set()),
                                (["-fno-math-errno", "-fno-builtin"], symbols)]:
            obj = exe + ".o"
            r = run_cmd([STOGIR_CC, "-O2", *flags, "-DOPERATIONS_ONLY", "-c", src, "-o", obj])
            if r.returncode:
                return False, f"FAIL simple powers {flags}\n{r.stderr}"
            r = run_cmd(["nm", "-u", obj])
            found = {line.split()[-1].lstrip("_") for line in r.stdout.splitlines() if line.strip()}
            if r.returncode or found & symbols != expected:
                return False, f"FAIL simple powers {flags} expected {expected}, got {found}"
    return True, "PASS square roots and powers, signed zeros, exceptional inputs and errno"


def test_sincos():
    """Check the target's combined libm ABI, both output orders and opt-outs."""
    src = os.path.join(TESTS_DIR, "fp", "sincos.c")
    darwin = sys.platform == "darwin"
    paired = {"___sincos_stret", "___sincosf_stret"} if darwin else {"sincos", "sincosf"}
    singles = {("_" if darwin else "") + op for op in ("sin", "cos", "sinf", "cosf")}
    options = [([], paired), (["-fmath-errno"], singles), (["-fno-builtin"], singles),
               (["-ffp-model=strict"], singles)]
    if not darwin:
        options.extend([(["-DLOCAL_PAIR"], singles),
                        (["-fno-builtin-sincos"], {"sin", "cos", "sincosf"})])
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "sincos")
        for flags, expected in options:
            compile_cmd = [STOGIR_CC, "-O2", "-fno-math-errno", *flags, src]
            obj = exe + ".o"
            r = run_cmd([*compile_cmd, "-DPAIRS_ONLY", "-c", "-o", obj])
            if r.returncode:
                return False, f"FAIL sincos {flags}\n{r.stderr}"
            r = run_cmd(["nm", "-u", obj])
            found = {line.split()[-1] for line in r.stdout.splitlines() if line.strip()}
            if r.returncode or found & (paired | singles) != expected:
                return False, f"FAIL sincos symbols {flags}: expected {expected}, got {found}\n{r.stderr}"
            r = run_cmd([*compile_cmd, "-lm", "-o", exe])
            if r.returncode:
                return False, f"FAIL sincos link {flags}\n{r.stderr}"
            r = run_cmd([exe])
            if r.returncode:
                return False, f"FAIL sincos {flags} exit {r.returncode}\n{r.stderr}"
    return True, "PASS libm paired results and floating-point options"


def test_fp_contract():
    """Check packed operations, the scalar remainder and a single expression."""
    src = os.path.join(TESTS_DIR, "fp", "contract.c")
    modes = (["-ffp-contract=on", "-DEXPECT_FUSED"], ["-ffp-contract=off"],
             ["-ffp-model=strict"])
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "contract")
        for mode in modes:
            r = run_cmd([STOGIR_CC, "-O3", *mode, src, "-lm", "-o", exe])
            if r.returncode:
                return False, f"FAIL fp/contract.c {mode}\n{r.stderr}"
            r = run_cmd([exe])
            if r.returncode:
                return False, f"FAIL fp/contract.c {mode} exit {r.returncode}\n{r.stderr}"
    # An x86-64 fuses only where it is said to be able to.
    if sys.platform == "linux" and platform.machine() == "x86_64" and " fma " in open("/proc/cpuinfo").read():
        # Clang's rules, whatever `cc` is: with those of what each expression is, no other digits.
        src = os.path.join(TESTS_DIR, "190_fused_in_one_expression.c")
        with tempfile.TemporaryDirectory() as td:
            def printed(cc, *flags):
                exe = os.path.join(td, "fused")
                r = run_cmd([cc, "-w", *flags, src, "-lm", "-o", exe])
                return run_cmd([exe]).stdout if not r.returncode else r.stderr
            apart = printed(CLANG, "-O0", "-ffp-contract=off")
            fused = printed(CLANG, "-O0", "-mfma", "-ffp-contract=on")
            if apart == fused:
                return False, "FAIL 190_fused_in_one_expression.c does not show what is fused"
            for level in LEVELS:
                for flags, want in ((("-mfma",), fused), (("-march=haswell",), fused), (("-mfma", "-mno-avx"), apart),
                                    (("-march=haswell", "-mno-fma"), apart), ((), apart)):
                    if printed(STOGIR_CC, level, *flags) != want:
                        return False, f"FAIL 190_fused_in_one_expression.c {level} {' '.join(flags)}"
    return True, "PASS scalar and vector FP contraction controls"


def test_function_targets():
    """Each function of x86-64 fuses where its own target says it can, and nowhere else."""
    src = os.path.join(TESTS_DIR, "fp", "targets.c")
    own = {"asked_one", "haswell_one", "last_one", "inner_one", "small_one", "both_one", "both_turned_one", "off_on_one",
           "replaced_one", "kept_one", "over_other_one", "pragma_attribute_one", "over_asked_one",
           "processor_and_one", "better_processor_one", "not_taken_back_one"}
    with tempfile.TemporaryDirectory() as td:
        obj, exe = os.path.join(td, "targets.o"), os.path.join(td, "targets")
        for level in LEVELS:
            for flags in ((), ("-mfma",), ("-march=haswell",), ("-mfma", "-ffp-contract=off"), ("-mfma", "-ffp-contract=fast")):
                what = f"fp/targets.c {level} {' '.join(flags)}"
                r = run_cmd([STOGIR_CC, "--target=x86_64-unknown-linux-gnu", level, *flags, "-c", src, "-o", obj])
                if r.returncode:
                    return False, f"FAIL {what}\n{r.stderr}"
                found = {}
                for line in run_cmd(["objdump", "-d", obj]).stdout.splitlines():
                    if m := re.match(r"[0-9a-f]+ <(\w+)>:$", line):
                        found[name := m[1]] = 0
                    elif found and re.search(r"\tvfn?m(add|sub)", line):
                        found[name] += 1
                if len(found) < 20 or not own < set(found):
                    return False, f"FAIL {what}: cannot read the functions, {sorted(found)}"
                for name, asked in (("asks_for_it", 1), ("asks_for_float", 1), ("asks_in_vain", 0)):
                    if found.pop(name) != (asked if level != "-O0" else 0):
                        return False, f"FAIL {what}: {name} asks for fma"
                for name, count in found.items():
                    fuses = name.endswith("_one") and "-ffp-contract=off" not in flags and (bool(flags) or name in own)
                    if count != fuses:
                        return False, f"FAIL {what}: {name} has {count} fused instructions"
        if sys.platform == "linux" and platform.machine() == "x86_64" and " fma " in open("/proc/cpuinfo").read():
            for level in LEVELS:
                for flags in ((), ("-mfma", "-DFUSED")):
                    r = run_cmd([STOGIR_CC, level, *flags, "-DRUN", src, "-lm", "-o", exe])
                    r = r if r.returncode else run_cmd([exe])
                    if r.returncode:
                        return False, f"FAIL fp/targets.c run {level} {' '.join(flags)}: {r.stdout}{r.stderr}"
    return True, "PASS fused instructions by each function's own target"


def test_fp_comparisons(flags=()):
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "compare")
        for name, modes in (("compare", ["-ftrapping-math"]), ("signaling", ["-fsignaling-nans"]),
                            ("magnitude", [])):
            src = os.path.join(TESTS_DIR, "fp", name + ".c")
            for opt in LEVELS:
                r = run_cmd([STOGIR_CC, *flags, opt, *modes, src, "-lm", "-o", exe])
                if r.returncode:
                    return False, f"FAIL fp/{name}.c {opt}\n{r.stderr}"
                r = run_cmd([exe])
                if r.returncode:
                    return False, f"FAIL fp/{name}.c {opt} exit {r.returncode}\n{r.stderr}"
    return True, "PASS quiet and signaling comparisons"


def debugged_registers(gdb, flags, exe):
    """Locals that -O0 keeps in registers, read in a loop and in the frames of its callers."""
    src = os.path.join(TESTS_DIR, "debug", "registers.c")
    with open(src) as source:
        line = next(i for i, text in enumerate(source, 1) if "/* inspect */" in text)
    built = run_cmd([STOGIR_CC, *flags, "-O0", "-g", src, "-o", exe])
    if built.returncode or run_cmd([exe]).returncode:
        return False, f"DWARF registers build or execution failed\n{built.stderr}"
    steps = ["info locals"] + ["up", "info locals"] * 5
    result = run_cmd([gdb, "-nx", "-q", "-batch", "-ex", f"break registers.c:{line} if i == 2", "-ex", "run",
                      *(arg for step in steps for arg in ("-ex", step)), exe])
    expected = ["total = 12", "tiny = 253 ", "sum = 9.5", "big = -7000000000", "i = 2", "twice = 6"]
    for depth in range(4):
        expected += [f"kept = {11 * depth}", f"other = {100 + depth}", f"wide = {5000000000 + depth}"]
    expected.append("answer = 42")
    at = 0
    for word in expected:
        at = result.stdout.find(word, at)
        if at < 0:
            return False, f"DWARF registers: no {word}\n{result.stdout}{result.stderr}"
    return True, ""


def test_debug_info(flags=()):
    """Resolve optimized code labels and recover a caller with a large frame."""
    import shutil
    if not sys.platform.startswith("linux") or platform.machine() not in ("x86_64", "aarch64"):
        return None, "SKIP DWARF (requires Linux x86-64 or AArch64)"
    src = os.path.join(TESTS_DIR, "debug", "frames.c")
    with open(src) as source:
        line = next(i for i, text in enumerate(source, 1) if "/* inspect */" in text)
    gdb = shutil.which("gdb")
    types = {
        "raw_node": "struct Node", "head": "Node *",
        "before_redeclaration": "Entry *", "first": "const Entry *",
        "entries": "Link [2]", "aligned_node": "Aligned",
        "current": "NodePtr", "parent": "Parent",
        "raw_payload": "union Payload", "payload": "Data",
        "raw_color": "enum Color", "color": "Color",
    }
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "frames")
        for opt in LEVELS:
            result = run_cmd([STOGIR_CC, *flags, opt, "-g", src, "-o", exe])
            if result.returncode or run_cmd([exe]).returncode:
                return False, f"DWARF {opt} build or execution failed\n{result.stderr}"
            info = run_cmd(["readelf", "--debug-dump=decodedline", exe])
            if info.returncode or "frames.c" not in info.stdout:
                return False, f"DWARF {opt} missing line numbers\n{info.stderr}"
            if gdb:
                queries = [arg for name in types for arg in ("-ex", f"whatis {name}")]
                result = run_cmd([gdb, "-nx", "-q", "-batch", *queries, exe])
                actual = [line for line in result.stdout.splitlines() if line.startswith("type = ")]
                if result.returncode or actual != [f"type = {ty}" for ty in types.values()]:
                    return False, f"DWARF {opt} typedef names\n{result.stdout}{result.stderr}"
                result = run_cmd([gdb, "-nx", "-q", "-batch",
                                  "-ex", f"break frames.c:{line}", "-ex", "run",
                                  "-ex", "info args", "-ex", "info locals",
                                  "-ex", "print *node", "-ex", "print total",
                                  "-ex", "backtrace", "-ex", "up", "-ex", "info args", exe])
                if "ptrace: Operation not permitted" in result.stderr:
                    gdb = None
                    continue
                expected = ["x = 4", "flags = 30", "bits = -20", "kind = NEG",
                            "$2 = 5", " in outer (", " in main (", "value = 4"]
                if opt == "-O0":
                    expected.append("y = 8")
                if result.returncode or not all(word in result.stdout for word in expected):
                    return False, f"DWARF {opt} debugger output\n{result.stdout}{result.stderr}"
        if gdb:
            ok, message = debugged_registers(gdb, flags, exe)
            if not ok:
                return False, message
        for level, enabled in [("-g0", False), ("-g1", True)]:
            result = run_cmd([STOGIR_CC, *flags, "-O2", "-g", level, "-c", src, "-o", exe])
            sections = run_cmd(["readelf", "-SW", exe])
            if result.returncode or sections.returncode or (".debug_line " in sections.stdout) != enabled:
                return False, f"DWARF {level} section selection\n{result.stderr}{sections.stderr}"
        # Describing each pointer used to walk all of its children again.
        # Cap the subprocess so a regression cannot exhaust the test host.
        limit = shutil.which("prlimit")
        if limit and not flags:
            deep = os.path.join(td, "deep.c")
            depth = 10000
            with open(deep, "w") as source:
                source.write("int " + "*" * depth + "deep = 0;\n")
            result = run_cmd([limit, "--as=1073741824", "--", STOGIR_CC,
                              "-O2", "-g", "-c", deep, "-o", exe])
            if result.returncode:
                return False, f"DWARF deep pointer build failed\n{result.stderr}"
            info = run_cmd(["readelf", "--debug-dump=info", exe])
            if info.returncode or info.stdout.count("DW_TAG_pointer_type") != depth:
                return False, f"DWARF incomplete pointer chain\n{info.stderr}"
    if gdb:
        return True, "PASS DWARF line tables, arguments, locals, types and stack walk"
    return True, "PASS DWARF line tables (GDB unavailable)"


def test_fenv():
    if not (sys.platform.startswith("linux") and platform.machine() == "x86_64"):
        return None, "SKIP x86-64 floating point environment"
    src = os.path.join(TESTS_DIR, "fp", "rounding.c")
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "rounding")
        fused = " fma " in open("/proc/cpuinfo").read()
        for opt in LEVELS:
            for flags in ((), ("-mfma",)) if fused else ((),):
                what = " ".join((opt, *flags))
                r = run_cmd([STOGIR_CC, opt, "-frounding-math", *flags, src, "-lm", "-o", exe])
                if r.returncode:
                    return False, f"FAIL fenv {what}\n{r.stderr}"
                r = run_cmd([exe])
                if r.returncode:
                    return False, f"FAIL fenv {what} exit {r.returncode}\n{r.stderr}"
    ok, msg = test_fp_comparisons()
    if not ok:
        return False, msg
    return True, "PASS rounding modes, quiet and signaling comparisons and exception flags"


def test_rules():
    try:
        check_rules.check()
    except (AssertionError, OSError, subprocess.TimeoutExpired) as error:
        return False, f"FAIL application rules\n{error}"
    return True, "PASS application rules"


def main():
    files = sorted(glob.glob(os.path.join(TESTS_DIR, "*.c")))
    if len(sys.argv) > 1:
        filt = sys.argv[1:]
        files = [f for f in files if any(x in os.path.basename(f) for x in filt)]
    if not files:
        sys.exit("no matching C tests")
    passed = skipped = failed = 0

    def report(result):
        nonlocal passed, skipped, failed
        ok, msg = result
        print(msg)
        # A platform or toolchain prerequisite was absent.
        if ok is None:
            skipped += 1
        elif ok:
            passed += 1
        else:
            failed += 1

    def done(name, test):
        """What `test` says; one that waits too long for a program has failed, and the others go on."""
        try:
            return test()
        except subprocess.TimeoutExpired as late:
            command = late.cmd if isinstance(late.cmd, str) else " ".join(map(str, late.cmd))
            return False, f"FAIL {name}: not done after {late.timeout} seconds: {command}"

    # Each works in a directory of its own.
    with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        for result in pool.map(lambda f: done(os.path.basename(f), lambda: test_single(f)), files):
            report(result)
    if len(sys.argv) <= 1:
        for extra in (
            test_abi_crosslink, test_array_abi, test_half_abi, test_vector_abi, test_members_abi, test_multi_tu, test_cmdline_macros, test_arch, test_dialects,
            test_target_aliases,
            test_conditional_directives, test_preprocessor_diagnostics, test_builtin_flags, test_kept_calls, test_literal_append, test_integer_format, test_own_memory, test_copy_loops, test_record_registers,
            test_macro_dumps, test_header_macros, test_physical_lines,
            test_large_macros, test_translation_limits,
            test_source_locations, test_asm_preprocessor, test_assembly, test_arm_bit_branches, test_inline_assembly, test_temporary_files,
            test_link_order, test_visibility, test_weak_references, test_own_sections, test_inline_attributes, test_inline_choices, test_private_addresses, test_few_bytes,
            test_x64_elf_cross, test_ifunc, test_elf_tls, test_segments, test_qualified_members, test_inlining, test_opt_levels, test_float_macros, test_loop_flags, test_rules,
            test_gnu_functions, test_i386, test_i386_hosted,
            test_sse, test_object_limits, test_zero_storage, test_flexible_sizes, test_unsigned_streams,
            test_unsigned_division, test_integer_widths, test_member_access, test_narrow_arithmetic, test_rotates, test_membership,
            test_x64_switches, test_function_storage, test_shared_modes, test_vector_targets, test_x86_kernel_flags, test_kernel_masks, test_kernel_index, test_kernel_branches,
            test_trace_pc, test_fortify, test_stdin_deps, test_make_deps, test_debug_info, test_fenv, test_last_calls, test_power_errno, test_sincos, test_fp_contract, test_function_targets, test_immediates, test_o3_controls,
            test_table_crc, test_common, test_external_names, test_constexpr, test_errors,
        ):
            report(done(extra.__name__, extra))
    print(f"\nSummary: {passed} passed, {skipped} skipped, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
