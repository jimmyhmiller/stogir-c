"""Check CRC table recognition, instruction selection and numerical results."""
from pathlib import Path
import platform
import subprocess
import tempfile


def tables(poly, storage="static const", corrupt=False):
    row = list(range(256))
    result = [f"{storage} unsigned table[8][256] = {{"]
    for i in range(8):
        for _ in range(8):
            row = [(x >> 1) ^ (poly if x & 1 else 0) for x in row]
        if i == 7 and corrupt:
            row[255] ^= 1
        result.append("{" + ",".join(hex(x) for x in row) + "},")
    return "\n".join([*result, "};"])


def expression(n):
    return " ^ ".join(f"table[{i}][(x >> {8 * (n - i - 1)}) & 255]" for i in range(n))


def functions():
    yield "typedef unsigned long long U;"
    for n in (1, 2, 4, 8):
        yield f"unsigned slice{n}(U x) {{ return {expression(n)}; }}"
    yield f"unsigned wide(U a, U b) {{ U x = a ^ b; return {expression(8)}; }}"
    yield f"unsigned update8(unsigned state, U b) {{ U x = state ^ b; return {expression(8)}; }}"
    yield """
        unsigned update1(unsigned c, const unsigned char *data, unsigned n) {
            while (n--) c = table[0][(c ^ *data++) & 255] ^ (c >> 8);
            return c;
        }
        U high(U c, U x) { return table[0][(c ^ x) & 255] ^ (c >> 8); }
        unsigned duplicate(U x) { return table[1][x & 255] ^ table[0][x & 255]; }
        unsigned swapped(U x) { return table[0][x & 255] ^ table[1][(x >> 8) & 255]; }
        unsigned other(U x, U y) { return table[0][(x >> 8) & 255] ^ table[1][y & 255]; }
    """


# Compile the independent bit-at-a-time reference and caller with Clang.
DRIVER = """
typedef unsigned long long U;
unsigned slice1(U), slice2(U), slice4(U), slice8(U), wide(U, U), update8(unsigned, U);
unsigned update1(unsigned, const unsigned char *, unsigned);
unsigned duplicate(U), swapped(U), other(U, U);
U high(U, U);
static unsigned crc(U x, int n) {
    for (int i = 0; i < n * 8; ++i)
        x = (x >> 1) ^ ((x & 1) ? POLY : 0);
    return (unsigned)x;
}
int main(void) {
    U x = 0x123456789abcdef0ULL;
    unsigned char data[256];
    for (int i = 0; i < 256; ++i) data[i] = (unsigned char)i;
    unsigned state = 0x938fea71;
    for (int i = 0; i < 4096; ++i) {
        U a = x;
        x = x * 6364136223846793005ULL + 1;
        if (slice1(x) != crc(x & 255, 1) || slice2(x) != crc(x & 65535, 2) ||
            slice4(x) != crc((unsigned)x, 4) || slice8(x) != crc(x, 8)) return 1;
        if (wide(a, x) != crc(a ^ x, 8) || update8(state, x) != crc(state ^ x, 8)) return 2;
        if (high(a, x) != (crc((a ^ x) & 255, 1) ^ (a >> 8))) return 3;
        if (duplicate(x) != crc((x & 255) * 257, 2) ||
            swapped(x) != crc(((x & 255) << 8) | ((x >> 8) & 255), 2) ||
            other(x, a) != crc((x & 0xff00) | (a & 255), 2)) return 4;
        if (i <= 256 && update1(0x938fea71, data, i) != state) return 5;
        state = crc(state ^ data[i & 255], 1);
    }
    return 0;
}
"""


def check(cc, clang, env):
    arm = ("--target=aarch64-linux-gnu", "-ffreestanding")
    enabled = (*arm, "-march=armv8-a+crc", "-O3")
    with tempfile.TemporaryDirectory() as td:
        src, obj, driver, exe = (Path(td) / name for name in ("crc.c", "crc.o", "driver.c", "check"))
        driver.write_text(DRIVER)

        def compile_graph(function, flags, expected):
            result = subprocess.run([cc, *flags, "-c", src, "-o", obj], timeout=30, text=True,
                                    env=dict(env, DECLARATIVE_SHOW=function), capture_output=True)
            graph = (result.stdout + result.stderr).partition(f"; {function} as compiled")[2]
            if result.returncode or not graph or (" CRC32 " in graph) != expected:
                raise ValueError(f"{function} {flags} expected CRC32={expected}\n{(graph or result.stderr)[:1800]}")

        for poly in (0xedb88320, 0x82f63b78):
            src.write_text("\n".join([tables(poly), *functions()]))
            for name in ("slice1", "slice2", "slice4", "slice8", "update1", "update8", "wide"):
                compile_graph(name, enabled, True)
            for flags in ((*arm, "-O3"), (*arm, "-march=armv8-a+crc+nocrc", "-O3"),
                          ("--target=x86_64-linux-gnu", "-ffreestanding", "-O3")):
                compile_graph("slice8", flags, False)
            compile_graph("slice8", (*arm, "-march=armv8-a+crc", "-O2"), True)
            compile_graph("slice8", ("-O3",), platform.system() == "Darwin" and platform.machine() == "arm64")
            subprocess.run([clang, "-O0", f"-DPOLY={poly}u", driver, obj, "-o", exe],
                           env=env, timeout=30, check=True)
            subprocess.run([exe], env=env, timeout=30, check=True)

        # Alter only the last entry. Matching polynomial constants and
        # all earlier rows must never be sufficient to fold the lookup.
        for table in (tables(poly, corrupt=True), tables(poly, "static const volatile"), tables(poly, "")):
            src.write_text("\n".join([table, *functions()]))
            compile_graph("slice8", enabled, False)
