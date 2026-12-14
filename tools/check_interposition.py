"""Exercise public C inlining with a real ELF symbol override."""
import os
from pathlib import Path
import re
import subprocess
import tempfile


def check_literal(cc, ref, absolute, runner=()):
    """Require storage for a private string pointer only if its address escapes."""
    src = Path(__file__).resolve().parents[1] / "tests/visibility/literal-pointer.c"
    with tempfile.TemporaryDirectory() as work:
        obj = Path(work) / "literal.o"
        exe = Path(work) / "literal"
        for flags in ([], ["-DEXPOSE"]):
            subprocess.run([*cc, "-O2", "-fPIE", *flags, "-c", src, "-o", obj],
                           check=True, timeout=60)
            relocs = subprocess.check_output(["readelf", "-Wr", obj], text=True, timeout=60)
            if relocs.split().count(absolute) != int(bool(flags)):
                raise RuntimeError(f"literal pointer relocations {flags}\n{relocs}")
            subprocess.run([*ref, "-pie", obj, "-o", exe], check=True, timeout=60)
            subprocess.run([*runner, exe], check=True, timeout=60)


def check(cc, ref, runner=(), objdump="objdump"):
    src = Path(__file__).resolve().parents[1] / "tests/visibility/inline-api.c"
    env = dict(os.environ)
    env.setdefault("DECLARATIVE_CHECK", "1")

    def run(*cmd):
        return subprocess.check_output(cmd, text=True, env=env, timeout=60)

    with tempfile.TemporaryDirectory() as work:
        obj = Path(work) / "api.o"
        lib = Path(work) / "api.so"
        exe = Path(work) / "api"
        allow = "-fno-semantic-interposition"
        require = "-fsemantic-interposition"
        hidden = "-fvisibility=hidden"
        for flags, local in (((), 0), ((hidden,), 0), ((allow,), 1),
                             ((allow, require), 0), ((require, allow), 1)):
            run(*cc, "-O2", "-fPIC", *flags, "-c", src, "-o", obj)
            run(*ref, "-shared", obj, "-o", lib)
            run(*ref, "-DDRIVER", f"-DLOCAL={local}", f"-DHIDDEN={int(hidden in flags)}",
                "-Wl,-E", src, lib, "-o", exe)
            run(*runner, exe)
        # Keep the weak call and the explicitly noinline call. If the
        # executable requests interposition only the hidden body can fold.
        mandatory = {"replacement", "separate"}
        interposable = mandatory | {"api", "ordinary"}
        all_calls = interposable | {"internal"}
        for flags, expected in (
            (("-fno-PIE",), mandatory), (("-fno-PIE", require), interposable),
            (("-fno-PIE", "-fno-inline"), all_calls), (("-fPIE",), mandatory),
            (("-fPIE", "-fPIC"), interposable), (("-fPIC", "-fPIE"), mandatory),
        ):
            run(*cc, "-O2", *flags, "-c", src, "-o", obj)
            # i386 PIC also has a local call to get the program counter.
            asm = run(objdump, "-dr", "--disassemble=total", obj).partition("<total>:")[2]
            calls = set(re.findall(r"\b\w+\b", asm)) & all_calls
            if calls != expected:
                raise RuntimeError(f"{flags} expected calls to {expected} in total\n{asm}")
            for caller, callee in (("check_stop", "stop"), ("check_large", "large_api")):
                asm = run(objdump, "-dr", f"--disassemble={caller}", obj)
                if not re.search(rf"\b{callee}\b", asm):
                    raise RuntimeError(f"{flags} lost call to {callee}\n{asm}")
