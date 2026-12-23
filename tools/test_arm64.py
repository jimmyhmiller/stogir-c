#!/usr/bin/env python3
"""Run Linux AArch64 ABI, SIMD and function entry checks under QEMU."""

import argparse
import ctypes.util
import itertools
import os
import re
from pathlib import Path
import shutil
import subprocess
import tempfile

import check_interposition
import check_rules
import check_sibling_calls


ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"
ARM = TESTS / "arm64"


def run(*cmd):
    return subprocess.run(cmd, check=True, timeout=60, text=True, stdout=subprocess.PIPE).stdout


def test_calls(cc, ref, runner, src):
    # Include same-compiler calls so each mixed failure has a control.
    variants = {"gcc": [*ref, "-O2"], "O0": [*cc, "-O0"], "O2": [*cc, "-O2"]}
    for name, compiler in variants.items():
        run(*compiler, "-c", src, "-o", f"caller-{name}.o")
        run(*compiler, "-c", "-DCALLEE", src, "-o", f"callee-{name}.o")
    for caller, callee in itertools.product(variants, repeat=2):
        exe = f"calls-{caller}-{callee}"
        run(*ref, f"caller-{caller}.o", f"callee-{callee}.o", "-o", exe)
        run(*runner, f"./{exe}")
    print(f"PASS {src.name} all nine AAPCS64 caller/callee pairs")


def test_records(cc, ref, runner):
    src = TESTS / "cmdline" / "misaligned_fields.c"
    for opt in ("-O0", "-O2"):
        for made, caller in ((cc, cc), (cc, ref), (ref, cc)):
            for who, compiler in enumerate((made, caller), 1):
                run(*compiler, opt, "-w", f"-DWHO={who}", "-c", src, "-o", f"records{who}.o")
            run(*ref, "records1.o", "records2.o", "-o", "records")
            run(*runner, "./records")
    print(f"PASS {src.name} records of every alignment between compilers")


def test_tls(cc, ref, runner):
    src = TESTS / "abi_cross" / "tls.c"
    for opt in ("-O0", "-O2"):
        for shared in (False, True):
            obj = Path.cwd() / ("provider.so" if shared else "provider.o")
            flags = ["-shared", "-fPIC"] if shared else ["-c"]
            for provider, caller in ((cc, ref), (ref, cc)):
                run(*provider, opt, *flags, "-DPROVIDER", src, "-o", obj)
                run(*caller, opt, src, obj, "-pthread", "-o", "tls")
                run(*runner, "./tls")
    print("PASS mixed ELF TLS in objects and shared libraries")


def test_page_offsets(cc, ref, runner, opt):
    src = ARM / "page-offsets.c"
    run(*cc, opt, "-c", src, "-o", "direct.o")
    run(*cc, opt, "-S", src, "-o", "rendered.s")
    run(*ref, "-c", "rendered.s", "-o", "rendered.o")
    for obj in ("direct.o", "rendered.o"):
        run(*ref, obj, "-o", "page-offsets")
        run(*runner, "./page-offsets")
        if opt == "-O2":
            relocs = run("aarch64-linux-gnu-readelf", "-Wr", obj)
            for size in (8, 16, 32, 64):
                if f"R_AARCH64_LDST{size}_ABS_LO12_NC" not in relocs:
                    raise RuntimeError(f"{obj} missing scaled {size}-bit page relocation\n{relocs}")
    print(f"PASS {opt} AArch64 page offsets in direct and assembled objects")


def test_inlining(cc, ref, runner, opt):
    src = TESTS / "gnu/inline-policy.c"
    modes = [((), opt == "-O0")]
    if opt == "-O2":
        modes.extend([(("-fno-inline", "-DTEST_OUT_OF_LINE"), True),
                      (("-fno-inline-functions-called-once",), True)])
    for flags, kept_once in modes:
        run(*cc, opt, *flags, "-fno-pie", "-c", src, "-o", "inline.o")
        run(*ref, "-no-pie", "-DDRIVER", src, "inline.o", "-o", "inline")
        run(*runner, "./inline")
        expected = {"run": 3, "force_call": 0, "once_call": int(kept_once),
                    "nested_calls": 2, "repeated_calls": 2, "nested_once": int(kept_once),
                    "big_wrapper": 0, "repeated": 0}
        if opt == "-O2":
            # Inlining lookup introduces branches inside the wrapper.
            # Check for the private definition instead of counting jumps.
            symbols = run("aarch64-linux-gnu-nm", "inline.o")
            if ("lookup" in symbols.split()) != ("-fno-inline" in flags):
                raise RuntimeError(f"unexpected lookup inlining with {opt} {flags}")
            expected.update(many_calls=6, taken_call=1,
                            shared_calls=2, alias_call=1, used_call=1)
        for name, count in expected.items():
            code = run("aarch64-linux-gnu-objdump", "-d", "--no-show-raw-insn",
                       f"--disassemble={name}", "inline.o")
            if f"<{name}>:" not in code or len(re.findall(r"\sbl?\s", code)) != count:
                raise RuntimeError(f"expected {count} calls in {name} with {opt} {flags}\n{code}")
    if opt == "-O2":
        run(*cc, "-Os", "-fno-inline-functions-called-once", "-c",
            TESTS / "coverage/kernel_bounds.c", "-o", "bounds.o")
        symbols = run("aarch64-linux-gnu-nm", "bounds.o")
        names = set(symbols.split())
        if "invalid" in names or not {"allocate", "fault", "alternative", "after_store", "escaped"} <= names:
            raise RuntimeError(f"wrong out-of-line kernel checks\n{symbols}")
        check = [*cc, opt, "-c", TESTS / "gnu/error-attribute.c", "-o", "check.o"]
        for opts, invalid in (((), "-DINVALID"), (("-fno-inline-functions-called-once",), "-DINVALID_COPY")):
            run(*check, *opts)
            bad = subprocess.run([*check, *opts, invalid], text=True, capture_output=True, timeout=60)
            if bad.returncode <= 0 or "error: call to 'bad_width'" not in bad.stderr or "invalid width" not in bad.stderr:
                raise RuntimeError(f"missing error attribute diagnostic {invalid}\n{bad.stderr}")
    print(f"PASS {opt} inline attributes, strong override and code size policy")


def test_half_conversion(cc, runner, opt):
    run(*cc, opt, "-c", ARM / "half-convert.c", "-o", "half-convert.o")
    code = run("aarch64-linux-gnu-objdump", "-dr", "half-convert.o").lower()
    for dst, src in ("hs", "hd", "sh", "dh"):
        if not re.search(rf"\bfcvt\s+{dst}\d+,\s*{src}\d+", code):
            raise RuntimeError(f"Missing fcvt from {src} to {dst} at {opt}")
    if re.search(r"__(trunc|extend|float)\w+2", code):
        raise RuntimeError(f"Unexpected floating-point helper at {opt}")
    run(*cc, "half-convert.o", "-o", "half-convert")
    run(*runner, "./half-convert")
    print(f"PASS {opt} direct AArch64 binary16 conversions and rounding")


def test_large_frame(cc, runner, opt):
    # GDB's prologue scan needs a frame chain before the first probe.
    # Also exercise signing and authentication at the caller's original SP.
    run(*cc, opt, "-g", "-mbranch-protection=standard",
        TESTS / "debug/frames.c", "-o", "frames")
    run(*runner, "./frames")
    code = run("aarch64-linux-gnu-objdump", "-d", "--disassemble=outer", "frames")
    save = re.search(r"\bstp\s+x29,\s*x30,\s*\[sp", code)
    frame = re.search(r"\bmov\s+x29,\s*sp\b", code)
    probe = re.search(r"\bstr\s+xzr,\s*\[sp", code)
    if not (save and frame and probe and save.start() < frame.start() < probe.start()):
        raise RuntimeError(f"Expected a frame record before the stack probes at {opt}\n{code}")
    print(f"PASS {opt} large frame with a signed return address")


def test_entry(cc, runner, opt):
    obj = "entry.o"
    # Also check the kernel's privileged system register without trying
    # to read it in user mode.
    flags = ["-fpatchable-function-entry=4,2", "-fstack-protector-all"]
    for reg in ("", "tpidr_el0", "sp_el0"):
        guard = [] if not reg else ["-mstack-protector-guard=sysreg",
                                    f"-mstack-protector-guard-reg={reg}",
                                    "-mstack-protector-guard-offset=16"]
        mode = "pac-ret+leaf+b-key+bti" if reg else "standard"
        run(*cc, opt, *flags, *guard, f"-mbranch-protection={mode}",
            "-c", ARM / "entry.c", "-o", obj)
        code = run("aarch64-linux-gnu-objdump", "-dr", obj).lower()
        props = run("aarch64-linux-gnu-readelf", "-n", obj)
        if "BTI" not in props or "PAC" not in props:
            raise RuntimeError(f"Missing GNU feature bits in {props}")
        sign = ("pacibsp", "autibsp") if reg else ("paciasp", "autiasp")
        for mnemonic in (*sign, "xpaclri", "__stack_chk_fail", reg or "__stack_chk_guard"):
            if mnemonic not in code:
                raise RuntimeError(f"Missing {mnemonic} at {opt}")
        if reg != "sp_el0":
            run(*cc, obj, "-o", "entry")
            run(*runner, "./entry")
    print(f"PASS {opt} stack guards, signed returns and patchable entries")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.environ.get("STOGIR_CC", ROOT / "out/bin/stogir-cc"))
    parser.add_argument("--sysroot", type=Path)
    args = parser.parse_args()
    for program in (args.cc, "qemu-aarch64", "aarch64-linux-gnu-gcc", "aarch64-linux-gnu-as",
                    "aarch64-linux-gnu-objdump", "aarch64-linux-gnu-readelf"):
        if not shutil.which(program):
            parser.error(f"missing executable {program}")

    root = args.sysroot.resolve() if args.sysroot else Path("/")
    multiarch = root / "usr/aarch64-linux-gnu"
    common = [f"--sysroot={root}"] if args.sysroot else []
    cc = [Path(shutil.which(args.cc)).resolve(), "--target=aarch64-linux-gnu", *common]
    ref = ["aarch64-linux-gnu-gcc", *common]
    runner = ["qemu-aarch64", "-cpu", "max", "-L", multiarch if multiarch.is_dir() else root]
    os.environ.setdefault("DECLARATIVE_CHECK", "1")
    with tempfile.TemporaryDirectory() as work:
        old = Path.cwd()
        try:
            os.chdir(work)
            test_calls(cc, ref, runner, ARM / "calls.c")
            test_calls(cc, ref, runner, TESTS / "abi_cross/half.c")
            test_records(cc, ref, runner)
            test_tls(cc, ref, runner)
            check_rules.policy_equivalence(Path(work), cc, ref, runner)
            print("PASS AArch64 profile training, policy reload and rollback at O2, O3, Os and Oz")
            check_interposition.check_literal(cc, ref, "R_AARCH64_ABS64", runner)
            check_interposition.check(cc, ref, runner, "aarch64-linux-gnu-objdump")
            check_sibling_calls.check(cc, ref, runner, "aarch64-linux-gnu-objdump")
            fold = ["-DFOLD"] if ctypes.util.find_library("mpfr") == "libmpfr.so.6" else []
            for opt in ("-O0", "-O2"):
                test_inlining(cc, ref, runner, opt)
                test_page_offsets(cc, ref, runner, opt)
                for src in (ARM / "simd.c", ARM / "bit-branches.c", TESTS / "gnu/apply.c", TESTS / "gnu/literal.c",
                            TESTS / "gnu/vla-bounds.c", TESTS / "gnu/powi.c", TESTS / "gnu/dead-branches.c",
                            TESTS / "gnu/prefetch.c", TESTS / "fortify/dynamic.c",
                            TESTS / "68_unsigned_streams.c", TESTS / "69_word_vectors.c",
                            TESTS / "70_unsigned_division.c", TESTS / "71_narrow_arithmetic.c",
                            TESTS / "72_membership.c", TESTS / "73_counted_loops.c",
                            TESTS / "74_word_factors.c", TESTS / "76_word_masks.c",
                            TESTS / "77_inline_loops.c", TESTS / "78_byte_loads.c",
                            TESTS / "79_byte_updates.c"):
                    run(*cc, opt, src, "-o", src.stem)
                    run(*runner, f"./{src.stem}")
                    print(f"PASS {opt} {src.name}")
                if opt == "-O2":
                    for flags in ([], ["-mgeneral-regs-only"], ["-fno-vectorize"]):
                        run(*cc, opt, *flags, "-c", TESTS / "78_byte_loads.c", "-o", "bytes.o")
                        code = run("aarch64-linux-gnu-objdump", "--disassemble=sum", "bytes.o")
                        # Widen adjacent unsigned words while accumulating,
                        # then reduce the two 64-bit lanes to a scalar.
                        if flags:
                            if re.search(r"\b(?:v\d+\.|q\d+\b)", code):
                                raise RuntimeError(f"vectorized word sum with {flags}\n{code}")
                        elif (not re.search(r"\buadalp\s+v\d+\.2d,\s*v\d+\.4s", code)
                              or not re.search(r"\baddp\s+d\d+,\s*v\d+\.2d", code)):
                            raise RuntimeError(f"missing unsigned widening reduction\n{code}")
                    run(*cc, opt, TESTS / "gnu/disabled.c", "-o", "disabled")
                    run(*runner, "./disabled")
                    for name in ("add32", "sub32", "mul32"):
                        code = run("aarch64-linux-gnu-objdump", "-d", f"--disassemble={name}",
                                   "71_narrow_arithmetic")
                        if not re.search(rf"\b{name[:-2]}\s+w\d+,", code):
                            raise RuntimeError(f"Expected word arithmetic in {name}")
                    shifts = run("aarch64-linux-gnu-objdump", "-d", "--disassemble=mix", "69_word_vectors")
                    for op in ("shl", "ushr"):
                        if not re.search(rf"\b{op}\s+v\d+\.4s", shifts):
                            raise RuntimeError(f"Missing packed {op} in mix")
                    product = run("aarch64-linux-gnu-objdump", "-d", "--disassemble=product", "69_word_vectors")
                    if not re.search(r"\bmul\s+v\d+\.4s", product):
                        raise RuntimeError("Missing packed mul in product")
                    for name in ("decimal64", "sevenths64"):
                        code = run("aarch64-linux-gnu-objdump", "-d", f"--disassemble={name}",
                                   "70_unsigned_division")
                        if "udiv" in code.split() or code.split().count("umulh") != 1:
                            raise RuntimeError(f"{name} should share one high product")
                code = run("aarch64-linux-gnu-objdump", "-d", "--disassemble=hints", "prefetch")
                for kind in ("pld", "pst"):
                    for policy in ("l1strm", "l3keep", "l2keep", "l1keep"):
                        if not re.search(rf"\bprfm\s+{kind}{policy},", code):
                            raise RuntimeError(f"Missing {kind}{policy} at {opt}")
                run(*cc, opt, *fold, TESTS / "gnu/half-math.c", "-lm", "-o", "half-math")
                run(*runner, "./half-math")
                print(f"PASS {opt} binary16 math builtins")
                run(*cc, opt, TESTS / "gnu/tgmath.c", "-lm", "-o", "tgmath")
                run(*runner, "./tgmath")
                print(f"PASS {opt} type-generic math")
                for name, modes in (("compare", ["-ftrapping-math"]), ("signaling", ["-fsignaling-nans"]),
                                    ("magnitude", [])):
                    run(*cc, opt, *modes, TESTS / f"fp/{name}.c", "-lm", "-o", name)
                    run(*runner, f"./{name}")
                print(f"PASS {opt} quiet and signaling comparisons")
                test_half_conversion(cc, runner, opt)
                test_entry(cc, runner, opt)
                test_large_frame(cc, runner, opt)
        finally:
            os.chdir(old)


if __name__ == "__main__":
    main()
