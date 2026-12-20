#!/usr/bin/env python3
"""Train a C program, round-trip its CIR and run every output path.

Run after tools/build.sh --release. Set CIR to a matching cir executable
or build it with 'coil build adapter/cir-cli.coil --release -O1 -o out/cir'
in the sibling backend. Needs Clang, opt, llc, wasm-ld, wasm-tools and Node 24.
"""

import os
from pathlib import Path
import platform
import random
import re
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests" / "outputs"
CC = Path(os.environ.get("STOGIR_CC", ROOT / "out/bin/stogir-cc")).resolve()
CIR = Path(os.environ.get("CIR", ROOT.parent / "coil-stogir-declarative/out/cir")).resolve()
CLANG = os.environ.get("CLANG", "clang")
HOSTS = {("Darwin", "arm64"): "arm64-apple-macosx11.0.0",
         ("Linux", "x86_64"): "x86_64-unknown-linux-gnu"}
ENV = dict(os.environ, DECLARATIVE_CHECK="1")
ENV.pop("DECLARATIVE_SHOW", None)
ENV.pop("STOGIR_PROFILE_FILE", None)
if platform.system() == "Darwin":
    ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")


def inputs():
    for a in (0, 1, 2, 3, 4, 8, 16, 31, 0x7fff, 0x8000, 1 << 31, 0xffffffff, 1 << 63, 2**64 - 1):
        for b in (0, 1, 7, 13, 0xffffffff, 2**64 - 2, 2**64 - 1):
            for n in range(16):
                yield struct.pack("<QQQ", a, b, n)
    rng = random.Random(1212130)
    yield rng.randbytes(65536 * 24)


def check(work, host):
    def run(*args, data=b"", env=ENV, route=None):
        p = subprocess.run(args, cwd=work, input=data, capture_output=True, timeout=120, env=env)
        if p.returncode:
            raise AssertionError(f"{args} exited {p.returncode}\n{p.stderr.decode(errors='replace')}")
        if route and f"backend={route} ".encode() not in p.stderr:
            raise AssertionError(f"{args} expected {route}, received {p.stderr!r}")
        return p.stdout

    cases = b"".join(inputs())
    (work / "cases.bin").write_bytes(cases)
    count = len(cases) // 24
    caller, program = TESTS / "caller.c", TESTS / "portable.c"
    run(CLANG, "-O0", caller, program, "-o", "reference")
    expected = run("./reference", data=cases)
    if len(expected) != 32 * count:
        raise AssertionError("wrong number of reference results")
    (work / "expected.bin").write_bytes(expected)

    def compare(name):
        got = run(f"./{name}", data=cases)
        if len(got) != len(expected):
            raise AssertionError(f"{name} returned {len(got)} bytes, expected {len(expected)}")
        if got != expected:
            i = next(i for i, (x, y) in enumerate(zip(got, expected)) if x != y) // 32
            args = struct.unpack_from("<3Q", cases, i * 24)
            actual = struct.unpack_from("<4Q", got, i * 32)
            wanted = struct.unpack_from("<4Q", expected, i * 32)
            raise AssertionError(f"{name} case {i} {args} returned {actual}, expected {wanted}")
        print(f"PASS {name} ({count} inputs)", flush=True)

    run(CLANG, "-O3", "-fsanitize=undefined", "-fsanitize-trap=undefined", caller, program, "-o", "checked")
    compare("checked")
    run(CLANG, "-O2", "-c", caller, "-o", "caller.o")
    train = [CC, "-O2", "-fprofile-generate=training.profile"]
    run(*train, "-c", program, "-o", "training.o")
    run(*train, "training.o", "caller.o", "-o", "train")
    compare("train")

    # Use the producer's actual profile and both text writers. Functions
    # may be emitted in a different order by parallel compilation.
    profiles = []
    for syntax, other in (("cir", "scir"), ("scir", "cir")):
        original, converted = f"source.{syntax}", f"translated.{other}"
        text = run(CC, "-O2", "-fprofile-use=training.profile", "-c", program, "-o", "profiled.o",
                   env=dict(ENV, DECLARATIVE_SHOW=syntax + ":*"))
        (work / original).write_bytes(text)
        run(CIR, "--check", original)
        run(CIR, original, "--to", other, "-o", converted)
        canonical = run(CIR, original, "--to", "scir")
        if canonical != run(CIR, converted, "--to", "scir"):
            raise AssertionError(f"unstable {syntax} round trip")
        weights = sorted(re.findall(rb":profile \[([^\]]+)\]", canonical))
        if not weights:
            raise AssertionError(f"profile missing after {syntax} round trip")
        profiles.append(weights)
    if profiles[0] != profiles[1]:
        raise AssertionError("branch profiles disagree between CIR syntaxes")
    run(CLANG, "profiled.o", "caller.o", "-o", "profiled")
    compare("profiled")

    for level in range(4):
        source = "translated.cir" if level % 2 else "translated.scir"

        def emit(target, backend, dest, kind="object"):
            route = backend
            if backend == "auto":
                route = "native" if target == host else "wasm"
            run(CIR, source, "--target", target, "--backend", backend, "--print-backend",
                f"-O{level}", "--to", kind, "-o", dest, route=route)

        for backend in ("auto", "llvm"):
            name = f"{host}-{backend}-O{level}"
            emit(host, backend, name + ".o")
            run(CLANG, "caller.o", name + ".o", "-o", name)
            compare(name)
        for arch in ("wasm32", "wasm64"):
            name = f"{arch}-O{level}"
            modules = [name + ".wasm"]
            emit(arch, "auto", modules[0], "wasm")
            for backend in ("wasm", "llvm"):
                obj = f"{name}-{backend}.o"
                emit(arch, backend, obj)
                modules.append(f"{name}-{backend}.wasm")
                run("wasm-ld", "-m" + arch, "--no-entry", "--export=run_steps", "--export=write_pair",
                    "--export-memory", "--export=__stack_pointer", obj, "-o", modules[-1])
            for path in modules:
                run("wasm-tools", "validate", path)
            print(run("node", TESTS / "caller.mjs", arch, *modules).decode(), end="", flush=True)


if __name__ == "__main__":
    host = HOSTS.get((platform.system(), platform.machine()))
    if not host:
        raise SystemExit("run on Apple silicon or Linux x86-64")
    with tempfile.TemporaryDirectory(prefix="stogir-outputs-") as tmp:
        check(Path(tmp), host)
