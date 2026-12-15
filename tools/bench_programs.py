"""Inputs and correctness checks for the full programs in compare_o3.py."""

import bz2
from dataclasses import dataclass
from pathlib import Path
import random
import re
import subprocess
from typing import Optional

DRIVERS = Path(__file__).resolve().parents[1] / "benchmarks" / "programs"
NAMES = ("lua", "quickjs", "sqlite", "bzip2.compress", "bzip2.decompress", "zlib", "coremark")


@dataclass
class Benchmark:
    name: str
    sources: list
    flags: list
    driver: Optional[list] = None
    args: tuple = ()
    inputs: tuple = ()

    def check_reference(self, output):
        if self.name == "bzip2.compress" and bz2.decompress(output) != self.inputs[0].read_bytes():
            raise ValueError("bzip2 roundtrip failed")
        if self.name == "bzip2.decompress" and output != self.inputs[1].read_bytes():
            raise ValueError("bzip2 decompression failed")

    def checked_output(self, raw):
        """Drop timing and compiler identification only after validation."""
        if self.name == "coremark":
            lines = [line for line in raw.splitlines() if b"crc" in line]
            if b"Correct operation validated" not in raw or b"ERROR!" in raw or len(lines) != 5:
                raise ValueError(f"CoreMark failed validation: {raw[-1024:]!r}")
            return b"\n".join(lines)
        if self.name == "sqlite":
            rows = re.findall(rb"^Verification Hash: +\d+ [0-9a-f]+$", raw, re.MULTILINE)
            if len(rows) != 1:
                raise ValueError(f"speedtest1 failed verification: {raw[-512:]!r}")
            return rows[0]
        return raw


def files(root, stems):
    return [root / f"{name}.c" for name in stems.split()]


def quickjs(clang, root, work):
    # All three compilers get exactly the same generated REPL bytecode.
    # Building its generator is a preparation step outside the timed builds.
    version = (root / "VERSION").read_text().strip()
    flags = ["-D_GNU_SOURCE", f'-DCONFIG_VERSION="{version}"', f"-I{root}"]
    lib = files(root, "quickjs dtoa libregexp libunicode cutils quickjs-libc")
    tool = work / "qjsc"
    repl = work / "qjs-repl.c"
    subprocess.run([clang, "-O1", "-w", *flags, root / "qjsc.c", *lib, "-lm", "-o", tool],
                   check=True)
    subprocess.run([tool, "-s", "-c", "-o", repl, "-m", "repl.js"], cwd=root, check=True)
    script = DRIVERS / "work.js"
    return Benchmark("quickjs", [*lib, root / "qjs.c", repl], flags, args=(script,), inputs=(script,))


def corpus(work):
    """Generate mixed text in bounded chunks, using a fixed sequence of words."""
    src = work / "corpus.txt"
    words = b"the quick brown fox jumps over lazy dog and runs away from a big cat while it sleeps 42 lorem ipsum".split()
    rng = random.Random(508137)
    remaining = 16 << 20
    with src.open("wb") as out:
        while remaining:
            block = b"\n".join(b" ".join(rng.choices(words, k=12)) for _ in range(1024)) + b"\n"
            remaining -= out.write(block[:remaining])
    archive = work / "corpus.txt.bz2"
    archive.write_bytes(bz2.compress(src.read_bytes(), compresslevel=9))
    return src, archive


def programs(clang, root, work, selected):
    names = set(selected or NAMES)
    if "lua" in names:
        src = root / "lua" / "src"
        inputs = sorted(p for p in src.glob("*.c") if p.name != "luac.c")
        if src / "lua.c" not in inputs:
            raise FileNotFoundError(src / "lua.c")
        script = DRIVERS / "work.lua"
        yield Benchmark("lua", inputs, ["-DLUA_USE_POSIX", f"-I{src}"], args=(script,), inputs=(script,))
    if "quickjs" in names:
        yield quickjs(clang, root / "quickjs", work)
    if "sqlite" in names:
        src = root / "sqlite"
        yield Benchmark("sqlite", files(src, "sqlite3 speedtest1"),
                        ["-DSQLITE_THREADSAFE=0", "-DSQLITE_OMIT_LOAD_EXTENSION", f"-I{src}"],
                        args=("--size", "100", "--memdb", "--verify"))
    if names.intersection(("bzip2.compress", "bzip2.decompress")):
        src = root / "bzip2"
        inputs = files(src, "bzip2 blocksort huffman crctable randtable compress decompress bzlib")
        flags = ["-D_FILE_OFFSET_BITS=64", f"-I{src}"]
        text, archive = corpus(work)
        if "bzip2.compress" in names:
            yield Benchmark("bzip2.compress", inputs, flags, args=("-9", "-c", text), inputs=(text,))
        if "bzip2.decompress" in names:
            yield Benchmark("bzip2.decompress", inputs, flags, args=("-d", "-c", archive), inputs=(archive, text))
    if "zlib" in names:
        src = root / "zlib"
        inputs = files(src, "adler32 compress crc32 deflate inflate inftrees inffast trees zutil uncompr")
        yield Benchmark("zlib", [*inputs, DRIVERS / "zbench.c"], [f"-I{src}"])
    if "coremark" in names:
        src = root / "coremark"
        inputs = files(src, "core_list_join core_main core_matrix core_state core_util posix/core_portme")
        # Allow ample time to pass CoreMark's ten-second minimum.
        yield Benchmark("coremark", inputs, [f"-I{src}", f"-I{src / 'posix'}", "-DPERFORMANCE_RUN=1"],
                        args=("0", "0", "0x66", "600000"))
