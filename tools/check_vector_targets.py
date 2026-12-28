"""Exercise target switches on vectorized C loops, including per-function overrides."""
from pathlib import Path
import platform
import re
import subprocess
import tempfile


DOTS = """
#if defined(__ARM_FEATURE_DOTPROD) != DOT || defined(__ARM_FEATURE_MATMUL_INT8) != I8MM
#error unexpected feature macros
#endif
typedef unsigned char U;
typedef signed char S;
#define DOT_PRODUCT(name, A, B) \\
unsigned name(const A *a, const B *b, unsigned long n, unsigned seed) { \\
    for (unsigned long i = 0; i < n; ++i) seed += a[i] * b[i]; \\
    return seed; \\
}
DOT_PRODUCT(uu, U, U)
DOT_PRODUCT(ss, S, S)
DOT_PRODUCT(us, U, S)
DOT_PRODUCT(su, S, U)
"""
DOT_DRIVER = """
typedef unsigned char U;
typedef signed char S;
unsigned uu(const U *, const U *, unsigned long, unsigned);
unsigned ss(const S *, const S *, unsigned long, unsigned);
unsigned us(const U *, const S *, unsigned long, unsigned);
unsigned su(const S *, const U *, unsigned long, unsigned);

int main(void) {
    U a[517];
    S b[517];
    for (unsigned i = 0; i < 517; i++) {
        a[i] = 181 * i + 19;
        b[i] = (int)((97 * i + 31) % 256) - 128;
    }
    unsigned x = -71u, y = -71u, z = -71u;
    for (unsigned n = 0; n < 514; ++n) {
        if (uu(a + 1, a + 3, n, -71u) != x || ss(b + 1, b + 3, n, -71u) != y ||
            us(a + 1, b + 3, n, -71u) != z || su(b + 3, a + 1, n, -71u) != z) return 1;
        x += a[n + 1] * a[n + 3];
        y += b[n + 1] * b[n + 3];
        z += a[n + 1] * b[n + 3];
    }
    return 0;
}
"""
WORDS = """
typedef unsigned U;
TARGET void shift(U *restrict d, const U *a, const U *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = a[i] << (b[i] & 31);
}
TARGET void add(U *restrict d, const U *a, const U *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = a[i] + b[i];
}
"""
WORD_DRIVER = """
typedef unsigned U;
void shift(U *, const U *, const U *, unsigned long);
void add(U *, const U *, const U *, unsigned long);
int main(void) {
    U a[513], b[513], d[513];
    for (unsigned i = 0; i < 513; i++) { a[i] = 333333333u * i; b[i] = 7 * i + 11; }
    for (unsigned n = 0; n < 512; ++n) {
        d[n] = 123;
        shift(d, a, b, n);
        for (unsigned i = 0; i < n; i++) if (d[i] != (a[i] << (b[i] & 31))) return 1;
        if (d[n] != 123) return 2;
        add(d, a, b, n);
        for (unsigned i = 0; i < n; i++) if (d[i] != a[i] + b[i]) return 3;
        if (d[n] != 123) return 4;
    }
    return 0;
}
"""


def arm_tests(run):
    def supported(feature):
        return run("sysctl", "-in", "hw.optional.arm.FEAT_" + feature).strip() == "1"

    dot, mixed = supported("DotProd"), supported("I8MM")
    for option, d, m in [
        ("-mcpu=native", dot, mixed),
        ("-mcpu=apple-m1", True, False),
        ("-mcpu=apple-m2", True, True),
        ("-mcpu=native+nodotprod+noi8mm", False, False),
        ("-march=armv8-a+i8mm", False, True),
        ("-march=armv8.2-a+dotprod", True, False),
        ("-march=armv8.6-a", True, True),
        ("-march=armv8.6-a+noi8mm+nodotprod+dotprod", True, False),
    ]:
        yield DOTS, DOT_DRIVER, [option, f"-DDOT={int(d)}", f"-DI8MM={int(m)}"], (d, m), (not d or dot) and (not m or mixed)


def x64_tests(run, clang):
    macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
    native = 2 if "__AVX2__" in macros else int("__AVX__" in macros)
    for flags, override, level in [
        ("-march=native", "", native), ("-march=x86-64", "", 0),
        ("-march=sandybridge", "", 1), ("-march=bdver3", "", 1), ("-march=haswell", "", 2),
        ("-march=x86-64-v3 -mno-avx2", "", 1), ("-march=haswell -mno-avx", "", 0),
        ("-mavx2 -mno-avx2", "", 0), ("-mavx2 -mno-sse4.2", "", 0), ("-mno-avx -mavx2", "", 2),
        ("-march=x86-64", "avx2", 2), ("-mavx2", "no-avx2", 1),
        ("-march=haswell", "arch=x86-64", 0),
    ]:
        attr = f'__attribute__((target("{override}")))' if override else ""
        yield WORDS.replace("TARGET", attr), WORD_DRIVER, flags.split(), level, level <= native


def check(compiler, clang, env):
    arm = platform.machine() == "arm64"
    with tempfile.TemporaryDirectory() as td:
        def run(*cmd):
            result = subprocess.run(cmd, cwd=td, env=env, capture_output=True, text=True, timeout=30)
            if result.returncode:
                raise ValueError(f"{cmd} returned {result.returncode}\n{result.stderr}")
            return result.stdout

        tests = arm_tests(run) if arm else x64_tests(run, clang)
        for source, driver, flags, want, execute in tests:
            Path(td, "kernels.c").write_text(source)
            run(compiler, "-O3", *flags, "-c", "kernels.c", "-o", "kernels.o")
            if arm:
                code = run("otool", "-tvV", "kernels.o")
                got = tuple(bool(re.search(r"\b" + op + r"\b", code)) for op in ("sdot", "udot", "usdot"))
                want = (want[0], want[0], want[1])
            else:
                code = run("objdump", "-d", "kernels.o")
                got = ("vpaddd" in code, "vpsllvd" in code, "%ymm" in code, "vzeroupper" in code)
                want = (want >= 1, want == 2, want == 2, want == 2)
            if got != want:
                raise ValueError(f"{flags} expected {want}, saw {got}\n{source}\n{code}")
            if execute:
                Path(td, "driver.c").write_text(driver)
                run(clang, "-O0", "driver.c", "kernels.o", "-o", "test")
                run("./test")
