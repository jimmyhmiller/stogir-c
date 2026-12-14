#!/usr/bin/env python3
"""Check the Linux compiler process under Valgrind, including multiple inputs."""
import os
from pathlib import Path
import subprocess
import tempfile


def check():
    default = Path(__file__).resolve().parents[1] / "out/bin/stogir-cc"
    cc = Path(os.environ.get("STOGIR_CC", default)).resolve()
    command = [
        "valgrind", "--quiet", "--leak-check=full", "--error-exitcode=97",
        "--show-leak-kinds=definite", "--errors-for-leak-kinds=definite", cc,
    ]
    source = """\
static int count = 1;
const char *name(void) { return "compiled"; }
int add(int x) { return x + count++; }
"""
    # Repeatedly create a function, compile it and release its CIR. The object
    # writer still needs each function's symbol after the last one is done.
    source += "".join(f"int f{i}(int x) {{ return x + {i}; }}\n" for i in range(64))
    with tempfile.TemporaryDirectory(prefix="stogir memory ") as work:
        root = Path(work)
        (root / "add.c").write_text(source)
        (root / "use.c").write_text("""\
const char *name(void);
int add(int), f0(int), f63(int);
int main(void) {
    return name()[0] != 'c' || f0(add(5)) != 6 || f63(add(1)) != 66;
}
""")
        for args in (
            ["-E", "add.c"],
            ["-O0", "-c", "add.c"],
            ["-O2", "-fPIC", "-c", "add.c"],
            ["-O2", "-g", "-c", "add.c", "use.c"],
            ["-O2", "-S", "add.c"],
            ["-O2", "-c", "-x", "c", "-", "-o", "stdin.o"],
            ["-O2", "-m32", "-c", "add.c", "-o", "i386.o"],
            ["-O2", "--target=aarch64-linux-gnu", "-c", "add.c", "-o", "arm64.o"],
            ["-O2", "use.c", "add.c", "-o", "linked"],
        ):
            subprocess.run([*command, *args], cwd=root, input=source.encode(),
                           stdout=subprocess.DEVNULL, check=True)
            print("PASS", *args, flush=True)
        subprocess.run([root / "linked"], check=True)

        # Grow the input and expansion buffers past the point where retiring
        # a buffer can release pages. Check every token across each boundary.
        tokens = [str(i) for i in range(12000)]
        text = "#define MANY(x) x x x x\n" + "\n".join(f"MANY({x})" for x in tokens)
        result = subprocess.run([*command, "-E", "-P", "-x", "c", "-"], cwd=root,
                                input=text + "\n", text=True, stdout=subprocess.PIPE, check=True)
        if result.stdout.split() != [x for x in tokens for _ in range(4)]:
            raise AssertionError("wrong token sequence after expanding a large input")
        print("PASS large preprocessed input")


if __name__ == "__main__":
    check()
