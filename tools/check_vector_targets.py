"""Exercise target switches on vectorized C loops, including per-function overrides."""
from itertools import permutations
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
typedef unsigned char B;
typedef unsigned short H;
TARGET void ror(H *restrict d, const H *a, const H *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++)
        d[i] = (a[i] >> (b[i] & 15)) | ((U)a[i] << ((0u - b[i]) & 15));
}
TARGET void rol(H *restrict d, const H *a, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = ((U)a[i] << 13) | (a[i] >> 3);
}
TARGET void expand(float *restrict d, const signed char *a, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = a[i];
}
TARGET void clip(int *restrict d, const long *a, unsigned long n) {
    for (unsigned long i = 0; i < n; i++)
        d[i] = a[i] > 2147483647 ? 2147483647 : a[i] < -2147483648L ? -2147483648L : a[i];
}
TARGET unsigned long distance(const B *a, const B *b, unsigned long n) {
    unsigned long s = 0;
    for (unsigned long i = 0; i < n; i++) s += a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
    return s;
}
TARGET void count8(B *restrict d, const B *a, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = __builtin_popcount(a[i]);
}
TARGET void count32(U *restrict d, const U *a, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = __builtin_popcount(a[i]);
}
TARGET U dot(const B *a, const signed char *b, unsigned long n) {
    U s = 0;
    for (unsigned long i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}
TARGET void channels(B *restrict d, const B *a, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = a[2*i] + a[2*i+1];
}
TARGET void shift(U *restrict d, const U *a, const U *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = a[i] << (b[i] & 31);
}
TARGET void add(U *restrict d, const U *a, const U *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) d[i] = a[i] + b[i];
}
"""
WORD_DRIVER = """
typedef unsigned U;
typedef unsigned char B;
typedef unsigned short H;
void ror(H *, const H *, const H *, unsigned long);
void rol(H *, const H *, unsigned long);
void expand(float *, const signed char *, unsigned long);
void clip(int *, const long *, unsigned long);
unsigned long distance(const B *, const B *, unsigned long);
void count8(B *, const B *, unsigned long);
void count32(U *, const U *, unsigned long);
U dot(const B *, const signed char *, unsigned long);
void channels(B *, const B *, unsigned long);
void shift(U *, const U *, const U *, unsigned long);
void add(U *, const U *, const U *, unsigned long);
int main(void) {
    U a[513], b[513], d[513];
    H x[513], y[513], z[513];
    for (unsigned i = 0; i < 513; i++) { x[i] = 43093u * i; y[i] = 1777u * i; }
    float converted[513];
    int clamped[513];
    long wide[513];
    for (unsigned i = 0; i < 513; ++i) wide[i] = ((long)i - 257) * 11000000L;
    for (unsigned i = 0; i < 513; i++) { a[i] = 333333333u * i; b[i] = 7 * i + 11; }
    for (unsigned n = 0; n < 512; ++n) {
        z[n] = 17;
        ror(z, x, y, n);
        for (unsigned i = 0; i < n; ++i)
            if (z[i] != (H)((x[i] >> (y[i] & 15)) | ((U)x[i] << ((0u - y[i]) & 15)))) return 14;
        if (z[n] != 17) return 15;
        rol(z, x, n);
        for (unsigned i = 0; i < n; ++i)
            if (z[i] != (H)(((U)x[i] << 13) | (x[i] >> 3))) return 16;
        if (z[n] != 17) return 17;
        d[n] = 123;
        shift(d, a, b, n);
        for (unsigned i = 0; i < n; i++) if (d[i] != (a[i] << (b[i] & 31))) return 1;
        if (d[n] != 123) return 2;
        add(d, a, b, n);
        for (unsigned i = 0; i < n; i++) if (d[i] != a[i] + b[i]) return 3;
        if (d[n] != 123) return 4;
        count32(d, a, n);
        for (unsigned i = 0; i < n; i++) if (d[i] != __builtin_popcount(a[i])) return 5;
        if (d[n] != 123) return 6;
        B *bytes = (B *)a;
        signed char *coeff = (signed char *)b;
        ((B *)d)[n] = 33;
        count8((B *)d, bytes, n);
        U s = 0;
        for (unsigned i = 0; i < n; i++) {
            if (((B *)d)[i] != __builtin_popcount(bytes[i])) return 7;
            s += bytes[i] * coeff[i];
        }
        if (((B *)d)[n] != 33 || dot(bytes, coeff, n) != s) return 8;
        channels((B *)d, bytes, n);
        for (unsigned i = 0; i < n; i++)
            if (((B *)d)[i] != (B)(bytes[2*i] + bytes[2*i+1])) return 9;
        if (((B *)d)[n] != 33) return 10;
        converted[n] = 1000;
        clamped[n] = -1;
        expand(converted, coeff, n);
        clip(clamped, wide, n);
        unsigned long total = 0;
        for (unsigned i = 0; i < n; i++) {
            if (converted[i] != (float)coeff[i]) return 11;
            long x = wide[i];
            if (clamped[i] != (x > 2147483647 ? 2147483647 : x < -2147483648L ? -2147483648L : x)) return 12;
            int gap = bytes[i] - ((B *)coeff)[i];
            total += gap < 0 ? -gap : gap;
        }
        if (converted[n] != 1000 || clamped[n] != -1 || distance(bytes, (B *)coeff, n) != total) return 13;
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


def xmm_pressure(count):
    # These offsets leave gaps between loads so none can be joined
    # into a wider register. Two sums keep the inputs alive together.
    loads = "\n".join(f"    v4 x{j} = a[7*{j} + k] + {j}u;" for j in range(count))
    total = " + ".join(f"x{j}" for j in range(count))
    pairs = " + ".join(f"x{j} * x{(j + 1) % count}" for j in range(count))
    common = "typedef unsigned v4 __attribute__((vector_size(16)));\n"
    return common + f"""
void dot(v4 *restrict d, const v4 *restrict a, unsigned long k) {{
{loads}
    d[0] = {total};
    d[k + 1] = {pairs};
}}
""", common + f"#define STREAMS {count}\n" + """
void dot(v4 *, const v4 *, unsigned long);
int main(void) {
    v4 a[7*STREAMS], d[8];
    for (unsigned i = 0; i < 7*STREAMS; ++i)
        for (unsigned l = 0; l < 4; ++l) a[i][l] = (4*i+l)*234567891u + 103;
    for (unsigned k = 0; k < 7; ++k) {
        dot(d, a, k);
        for (unsigned l = 0; l < 4; ++l) {
            unsigned sum = 0, pairs = 0;
            for (unsigned j = 0; j < STREAMS; ++j) {
                unsigned next = (j + 1) % STREAMS;
                unsigned x = a[j*7 + k][l] + j;
                sum += x;
                pairs += x * (a[next*7 + k][l] + next);
            }
            if (sum != d[0][l] || pairs != d[k + 1][l]) return 1;
        }
    }
    return 0;
}
"""


def pressure_test(count, *, coupled=True):
    # A byte stream keeps the group at 16 elements. When products
    # depend on the completed sum, the scheduler has to keep all the
    # inputs live across it. Otherwise it can interleave the two recurrences.
    streams = range(count)
    loads = "\n".join(f"        unsigned x{j} = a[{j} * 1056 + i] + {j};" for j in streams)
    total = " + ".join(f"x{j}" for j in streams)
    operands = [f"(x{j} ^ total)" if coupled else f"x{j}" for j in streams]
    pairs = " + ".join(f"{operands[j]} * x{(j + 1) % count}" for j in streams)
    return f"""
void pressured(unsigned *restrict d, const unsigned *restrict a, unsigned long n) {{
    for (unsigned long i = 0; i < n; i++) {{
{loads}
        unsigned total = {total};
        d[i] = ((const unsigned char *)a)[i] ^ total ^ ({pairs});
    }}
}}
""", f"#define STREAMS {count}\n#define COUPLED {int(coupled)}\n" + """
void pressured(unsigned *, const unsigned *, unsigned long);
int main(void) {
    unsigned a[1056 * STREAMS], d[1056];
    for (unsigned i = 0; i < 1056 * STREAMS; ++i) a[i] = i * 234567891u + 103;
    for (unsigned n = 1024; n < 1056; ++n) {
        d[n] = 37;
        pressured(d, a, n);
        if (d[n] != 37) return 1;
        for (unsigned i = 0; i < n; ++i) {
            unsigned sum = 0, pairs = 0;
            for (unsigned j = 0; j < STREAMS; ++j) {
                sum += a[j * 1056 + i] + j;
            }
            for (unsigned j = 0; j < STREAMS; ++j) {
                unsigned next = (j + 1) % STREAMS;
                unsigned x = a[j * 1056 + i] + j;
                pairs += (x ^ (COUPLED ? sum : 0)) * (a[next * 1056 + i] + next);
            }
            if (d[i] != (sum ^ pairs ^ ((unsigned char *)a)[i])) return 2;
        }
    }
    return 0;
}
"""


def byte_operations():
    # Every byte value, both fixed shift directions, signed fill,
    # and counts, including the first and last bits.
    cases = [("turn", "(x << 3) | (x >> 5)"), ("down", "(signed char)x >> 2"),
             ("up", "x << 4"), ("remainder", "(signed char)x % 8"),
             ("quotient", "(signed char)x / 16"), ("ctz", "__builtin_ctz(x | 128u)"),
             ("clz", "__builtin_clz(x | 1u)")]
    source = driver = ""
    calls = ""
    for i, (name, expr) in enumerate(cases, 1):
        args = "(unsigned char *restrict d, const unsigned char *restrict a, unsigned n)"
        source += f"""TARGET void {name}{args} {{
    for (unsigned i = 0; i < n; i++) {{
        unsigned x = a[i];
        d[i] = {expr};
    }}
}}
"""
        driver += f"void {name}{args};\n"
        calls += f"""
        d[n] = 23;
        {name}(d, a, n);
        if (d[n] != 23) return 6;
        for (unsigned i = 0; i < n; i++) {{
            unsigned x = a[i];
            if (d[i] != (unsigned char)({expr})) return {i};
        }}"""
    return source, driver + """
int main(void) {
    unsigned char a[321], d[321];
    for (unsigned i = 0; i < 321; i++) a[i] = i;
    for (unsigned n = 256; n <= 320; n++) {""" + calls + """
    }
    return 0;
}
"""


def broadcast_test():
    source = ""
    driver = "int main(void) {\n"
    for bits, t in [(8, "unsigned char"), (16, "unsigned short"), (32, "unsigned"), (64, "unsigned long")]:
        decl = f"void fill{bits}({t} *restrict d, const {t} *restrict a, unsigned long n, {t} k)"
        source += decl + " { for (unsigned long i = 0; i < n; ++i) d[i] = a[i] ^ k; }\n"
        driver += f"""
    {{
        {decl};
        {t} a[521], d[521], k = ({t})0xf18c9aabbc1278e3UL;
        for (int i = 0; i < 521; ++i) a[i] = 83 * i + 19;
        for (int n = 0; n < 520; ++n) {{
            d[n] = 42;
            fill{bits}(d, a, n, k);
            if (d[n] != 42) return 1;
            for (int i = 0; i < n; ++i)
                if (d[i] != (a[i] ^ k)) return {bits};
        }}
    }}
"""
    # Here the multiplicand is wider than a byte. Repeating its low
    # byte would lose carries from the other bits.
    source += """
void scaled(unsigned long *restrict d, unsigned long n, unsigned long k) {
    for (unsigned long i = 0; i < n; ++i) d[i] = k * 0x0101010101010101UL;
}
"""
    driver += """
    void scaled(unsigned long *, unsigned long, unsigned long);
    unsigned long d[257], k = 0x47abUL;
    scaled(d, 257, k);
    for (int i = 0; i < 257; ++i)
        if (d[i] != k * 0x0101010101010101UL) return 2;
    return 0;
}
"""
    return source, driver


def check_compare_stores(run, compiler, td):
    # Either input can be the value being stored. The other read can
    # take place in the comparison, before the first conditional write.
    source = []
    for tag, t in (("byte", "unsigned char"), ("word", "int")):
        for src in ("a", "b"):
            source.append(f"""
void keep_{tag}_{src}({t} *restrict d, const {t} *a, const {t} *b, unsigned long n) {{
    for (unsigned long i = 0; i < n; ++i)
        if (a[i] < b[i]) d[i] = {src}[i];
}}
""")
    Path(td, "compare-store.c").write_text("".join(source))
    run(compiler, "-O3", "-march=x86-64-v4", "-c", "compare-store.c", "-o", "compare-store.o")
    for tag in ("byte", "word"):
        for src in ("a", "b"):
            name = f"keep_{tag}_{src}"
            code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "compare-store.o")
            reads = re.findall(r"vpcmp\w+\s+.*\([^)]*\),%zmm\d+,(%k[1-7])", code)
            writes = re.findall(r"vmovdqu\w+\s+%zmm\d+,.*\{(%k[1-7])\}", code)
            if len(set(reads) & set(writes)) < 2:
                raise ValueError(f"expected independent comparisons with memory operands in {name}\n{code}")


def check_neon_immediates(compiler, td, env):
    for expression in (
        "vshrn_n_u16(a, 0)", "vshrn_n_u16(a, 9)", "vshrn_n_u32(b, 17)",
        "vshrn_n_u64(c, 33)", "vshrn_n_u16(a, n)", "vshrn_n_u16(a, 1.5)",
        "vshrn_n_u16(a, ((__int128)1 << 64) + 1)",
        "vsli_n_u8(d, d, -1)", "vsli_n_u8(d, d, 8)",
        "vsriq_n_u8(e, e, 0)", "vsriq_n_u8(e, e, 9)",
    ):
        Path(td, "invalid-shift.c").write_text(
            "#include <arm_neon.h>\n"
            "void f(uint16x8_t a, uint32x4_t b, uint64x2_t c, uint8x8_t d, uint8x16_t e, int n) {\n"
            f"  (void){expression};\n"
            "}\n")
        result = subprocess.run([compiler, "-c", "invalid-shift.c"], cwd=td, env=env, capture_output=True,
                                text=True, timeout=30)
        if result.returncode <= 0 or "NEON shift requires an integer constant" not in result.stderr:
            raise ValueError(f"missing immediate diagnostic for {expression}\n{result.stderr}")


def check_mask_fields(run, compiler, clang, td, macros):
    # Four equally sized fields have 24 orders and five binary tree shapes.
    def trees(fields):
        if len(fields) == 1:
            yield fields[0]
        for i in range(1, len(fields)):
            for left in trees(fields[:i]):
                for right in trees(fields[i:]):
                    yield f"({left} | {right})"

    forms = [expr for order in permutations(range(4))
             for expr in trees([f"B({n})" for n in order])]
    assert len(set(forms)) == len(forms) == 120
    names = [f"field{i}" for i in range(len(forms))]
    Path(td, "fields.inc").write_text(
        "".join(f"FIELD({name}, {expr})\n" for name, expr in zip(names, forms))
        + "Word (*fields[])(const Byte *, Byte) = {" + ", ".join(names) + "};\n")
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/mask_fields.c")
    run(clang, "-O0", "-DDRIVER", f"-DFORMS={len(forms)}", "-c", source, "-o", "fields-ref.o")
    wide = all(f"__AVX512{part}__" in macros for part in ("F", "BW", "CD", "DQ", "VL"))
    for arch, reg, count, execute in [
        ("x86-64", "xmm", 4, True),
        ("x86-64-v3", "ymm", 2, "__AVX2__" in macros),
        ("x86-64-v4", "zmm", 1, wide),
    ]:
        run(compiler, "-O3", "-march=" + arch, "-I.", "-c", source, "-o", "fields.o")
        code = run("objdump", "-d", "--no-show-raw-insn", "fields.o")
        functions = dict(re.findall(r"(?ms)^[0-9a-f]+ <(\w+)>:\n(.*?)(?=^[0-9a-f]+ <|\Z)", code))
        for name, expr in zip(names, forms):
            body = functions.get(name, "")
            comparisons = [line for line in body.splitlines() if re.search(r"\bv?pcmpeqb\b", line)]
            if (len(comparisons) != count or any("%" + reg not in line for line in comparisons)
                    or (reg == "zmm" and "(" not in comparisons[0])):
                raise ValueError(f"{arch} expected {count} {reg} comparisons in {name}, {expr}\n{body}")
        if reg != "xmm":
            for name, src in (("walk32", r"(?:e\w+|r\d+d)"), ("walk64", r"r(?:[a-z]+|\d+)")):
                body = functions[name]
                if not re.search(rf"\bblsr\s+%{src},%\w+\s*\n\s*\w+:\s+j(?:ne|e)\b", body):
                    raise ValueError(f"{arch} expected a mask update and direct branch in {name}\n{body}")
            for name, suffix in (("signed_byte", "b"), ("unsigned_half", "w")):
                body = functions[name]
                if f"vpbroadcast{suffix}" not in body or re.search(r"\bmov[sz]", body):
                    raise ValueError(f"{arch} expected a broadcast without extension in {name}\n{body}")
        rotated = functions["rotated_mask"]
        # SSE2 may need to zero-extend the byte used for the broadcast.
        # Only the value produced by the mask already has zero upper bits.
        tail = rotated.partition("pmovmskb")[2]
        if not re.search(r"\brorw?\s+%cl,", tail) or "movz" in tail:
            raise ValueError(f"{arch} expected a direct mask rotate with clear upper bits\n{rotated}")
        if execute:
            run(clang, "fields.o", "fields-ref.o", "-o", "fields")
            run("./fields")


def check_mask_rotates(run, compiler, clang, arm, td):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/mask_rotates.c")
    run(clang, "-O0", "-DDRIVER", "-c", source, "-o", "rot-driver.o")
    flags = ["-mcpu=native"] if arm else ["-march=x86-64", "-march=native"]
    if not arm:
        Path(td, "no-sse2.c").write_text(
            "#if __has_builtin(__builtin_ia32_pmovmskb128)\n#error SSE2 disabled\n#endif\n")
        run(compiler, "-mno-sse2", "-E", "no-sse2.c")
    for flag in flags:
        for level in ("-O2", "-O3"):
            run(compiler, level, flag, "-c", source, "-o", "rot.o")
            run(clang, "rot-driver.o", "rot.o", "-o", "rot")
            run("./rot")
        if arm:
            assembly = run("otool", "-tvV", "rot.o")
            for symbol in ("turn64", "left64", "right64", "match_rows", "match_pairs", "match_quads"):
                code = assembly.partition(f"_{symbol}:\n")[2].split("\n_", 1)[0]
                if len(re.findall(r"\brorv?\s+x\d+,\s*x\d+,\s*x\d+", code)) != 1:
                    raise ValueError(f"expected a 64-bit rotate in {symbol}\n{code}")
                if symbol in ("turn64", "right64") and re.search(r"\b(?:neg|sub)\s", code):
                    raise ValueError(f"unexpected complementary count in {symbol}\n{code}")
                if symbol.startswith("match_"):
                    count = {"match_rows": 1, "match_pairs": 2, "match_quads": 4}[symbol]
                    if (code.count("cmeq.16b") != count or code.count("dup.16b") != 1
                            or code.count("shrn.8b") != (2 if count == 2 else 1) or "mov.16b" in code):
                        raise ValueError(f"expected a packed match mask without vector copies in {symbol}\n{code}")
                    if count == 2 and ("ld2.8h" not in code or code.count("sli.8b") != 1):
                        raise ValueError(f"expected two-way deinterleave and shift-insert\n{code}")
                    if count == 4 and ("ld4.16b" not in code or code.count("sri.16b") != 4):
                        raise ValueError(f"expected four-way deinterleave and shift-inserts\n{code}")
            continue

        def instructions(symbol):
            return run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={symbol}", "rot.o")

        mask = instructions("byte_mask")
        if not re.search(r"\bv?pmovmskb\b", mask) or re.search(r"\b(?:j\w+|call\w*)\b|%rsp", mask):
            raise ValueError(f"expected a straight-line byte mask in registers\n{mask}")
        for symbol, op in (("turn16", "ror"), ("turn8", "rol")):
            code = instructions(symbol)
            if not re.search(rf"\b{op}[bw]?\s+%cl,", code):
                raise ValueError(f"expected a single narrow rotate in {symbol}\n{code}")
        for symbol, op in (("turn64", "ror"), ("left64", "rol"), ("right64", "ror")):
            code = instructions(symbol)
            if not re.search(rf"\b{op}q?\s+%cl,", code):
                raise ValueError(f"expected a full-width rotate with a narrow count in {symbol}\n{code}")
        for symbol in ("top_bit32", "top_bit64"):
            code = instructions(symbol)
            if len(re.findall(r"\bbsr[lq]?\b", code)) != 1 or re.search(r"\b(?:lzcnt|sub)[lq]?\b", code):
                raise ValueError(f"expected one high-bit scan in {symbol}\n{code}")
        code = instructions("select_hint")
        if code.count("prefetcht0") != 1:
            raise ValueError(f"expected one prefetch of the chosen address\n{code}")
        code = instructions("scan")
        if not re.search(r"\bxor\s+(%\w+),\1\s*\n\s*\w+:\s+(?:bsf|tzcnt)\s+%\w+,\1\b", code):
            raise ValueError(f"expected an independent bit scan in a loop\n{code}")


def check_conditional_loops(run, compiler, clang, arm):
    directory = Path(__file__).resolve().parents[1] / "tests/cmdline"
    variants = [("-mcpu=native", True)]
    if not arm:
        macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
        variants = [("-march=x86-64", True), ("-mavx2", "__AVX2__" in macros), ("-march=native", True)]
    for name, defines in (("float_choice", ()), ("float_induction", ()),
                          ("branch_memory", ()), ("branch_memory", ("-DNARROW_INDEX",))):
        source = str(directory / f"{name}.c")
        run(clang, "-O0", "-ffp-contract=off", "-DDRIVER", *defines, "-c", source, "-o", "loops-driver.o")
        for flag, supported in variants:
            for level in ("-O2", "-O3"):
                run(compiler, level, flag, "-ffp-contract=off", *defines, "-c", source, "-o", "loops.o")
                if supported:
                    run(clang, "loops-driver.o", "loops.o", "-lm", "-o", "loops-check")
                    run("./loops-check")
            if flag == "-mavx2":
                if name == "float_choice":
                    kernels = (("pick_double_float_eq", "vblendvps"), ("pick_float_double_le", "vblendvpd"),
                               ("magnitude_f", "vmaxss"), ("magnitude_d", "vmaxsd"))
                elif name == "branch_memory":
                    kernels = (("advance_float", "vpalignr"), ("advance_double", "vpalignr"),
                               ("advance_double", "vptest"), ("advance_float", "vptest"),
                               ("other_double", "vpmaskmovq"), ("join_float", "vpmaskmovd"))
                else:
                    kernels = (("two_f", "vcvtdq2ps"), ("two_d", "vcvtdq2pd"),
                               ("exact_f", "vcvtdq2ps"), ("exact_d", "vcvtdq2pd"))
                for kernel, instruction in kernels:
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "loops.o")
                    if instruction not in code:
                        raise ValueError(f"expected {instruction} in {kernel}\n{code}")


def check_byte_products(run, compiler, clang, arm):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/byte_products.c")
    run(clang, "-O0", "-DDRIVER", "-c", source, "-o", "byte-driver.o")
    variants = [("-mcpu=native", True)]
    if not arm:
        macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
        variants = [("-march=x86-64", True), ("-msse4.1", "__SSE4_1__" in macros),
                    ("-mavx2", "__AVX2__" in macros), ("-march=znver4", False), ("-march=native", True)]
    for flag, supported in variants:
        run(compiler, "-O3", flag, "-c", source, "-o", "byte-products.o")
        if supported:
            run(clang, "byte-driver.o", "byte-products.o", "-o", "byte-products")
            run("./byte-products")
        if flag == "-march=znver4":
            def body(name):
                return run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "byte-products.o")
            pairs, reduction = body("products"), body("product")
            scaled = body("scaled")
            if not re.search(r"\bvpmulhuw\s+.*%zmm", scaled) or "vpshufb" not in scaled:
                raise ValueError(f"expected normalized byte products in memory order\n{scaled}")
            if "vpmaddubsw" not in pairs or not re.search(r"\bvperm[ti]2b\b", pairs):
                raise ValueError(f"expected packed odd and even products\n{pairs}")
            if not re.search(r"\bvpmullw\s+.*%zmm", reduction) or re.search(r"\bvperm[ti]2b\b", reduction):
                raise ValueError(f"expected halfword accumulators\n{reduction}")


def check_extrema(run, compiler, clang, arm):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/extrema.c")
    run(clang, "-O2", "-DDRIVER", "-c", source, "-o", "extrema-driver.o")
    variants = [("-mcpu=native", True)]
    if not arm:
        macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
        variants = [("-march=x86-64", True), ("-mavx2", "__AVX2__" in macros),
                    ("-march=native", True)]
    for flag, supported in variants:
        run(compiler, "-O3", flag, "-ffp-contract=off", "-fno-math-errno", "-c", source, "-o", "extrema.o")
        if supported:
            run(clang, "extrema-driver.o", "extrema.o", "-lm", "-o", "extrema")
            run("./extrema")
        if flag == "-mavx2":
            for kernel, op in (("least32", "vminps"), ("most32", "vmaxps"),
                               ("least64", "vminpd"), ("most64", "vmaxpd")):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "extrema.o")
                if not re.search(rf"\b{op}\s+.*%ymm", code):
                    raise ValueError(f"expected AVX2 {op} in {kernel}\n{code}")


def check_averages(run, compiler, clang, arm):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/averages.c")
    run(clang, "-O0", "-DDRIVER", "-c", source, "-o", "averages-driver.o")
    variants = [("-mcpu=native", True)]
    if not arm:
        macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
        variants = [("-march=x86-64", True), ("-msse4.1", "__SSE4_1__" in macros),
                    ("-mavx2", "__AVX2__" in macros), ("-march=native", True)]
    for flag, supported in variants:
        run(compiler, "-O3", flag, "-c", source, "-o", "averages.o")
        if supported:
            run(clang, "averages-driver.o", "averages.o", "-o", "averages")
            run("./averages")
        if flag == "-mavx2":
            for name, op in (("quarter_B2", "vpavgb"), ("quarter_H3", "vpavgw"),
                             ("add_S", "vpmaddwd"), ("subtract_H", "vpmaddwd"), ("reverse_S", "vpmaddwd"),
                             ("together_H", "vpmaddwd"), ("difference_H", "vpmaddwd"),
                             ("together_W", "vpaddd"), ("difference_W", "vpsubd")):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "averages.o")
                if not re.search(rf"\b{op}\s+.*%ymm", code):
                    raise ValueError(f"expected packed AVX2 arithmetic in {name}\n{code}")


def check_lane_shifts(run, compiler, clang, arm):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/lane_shifts.c")
    run(clang, "-O0", "-DDRIVER", "-c", source, "-o", "shift-driver.o")
    variants = [("-mcpu=native", True)]
    if not arm:
        macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
        variants = [("-march=x86-64", True), ("-msse4.1", "__SSE4_1__" in macros),
                    ("-mavx2", "__AVX2__" in macros), ("-march=native", True)]
    for flag, supported in variants:
        run(compiler, "-O3", flag, "-c", source, "-o", "shifts.o")
        if supported:
            run(clang, "shift-driver.o", "shifts.o", "-o", "shifts")
            run("./shifts")
        if flag == "-mavx2":
            for kernel, op in (("right_byte", "vpshufb"), ("left_half", "vpsrlvd"),
                               ("signed_half", "vpsravd"), ("signed_wide", "vpsrlvq")):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "shifts.o")
                if not re.search(rf"\b{op}\s+.*%ymm", code):
                    raise ValueError(f"expected packed AVX2 shifts in {kernel}\n{code}")
    if not arm:
        # Byte multiply needs the corresponding power (or inverse)
        # and a mask for the bits that would cross the lane boundary.
        # Exercise every input byte and count in the same driver.
        wide = all(f"__AVX512{f}__" in macros for f in ("F", "BW", "VL", "DQ", "CD"))
        for option, vector, available in (("-msse4.1", "xmm", "__SSE4_1__" in macros),
                                          ("-mavx2", "ymm", "__AVX2__" in macros),
                                          ("-march=x86-64-v4", "zmm", wide)):
            run(compiler, "-O3", option, "-mgfni", "-c", source, "-o", "bytes.o")
            if available and "__GFNI__" in macros:
                run(clang, "shift-driver.o", "bytes.o", "-o", "bytes")
                run("./bytes")
            for kernel in ("up_byte", "down_byte", "signed_byte"):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "bytes.o")
                if not re.search(rf"\bv?gf2p8mulb\s+.*%{vector}", code):
                    raise ValueError(f"expected byte multiplication in {kernel}\n{code}")
                if vector != "xmm" and re.search(r"\bgf2p8mulb\s", code):
                    raise ValueError(f"legacy SSE byte multiplication in {kernel}\n{code}")
        run(compiler, "-O3", "-march=znver4", "-mno-gfni", "-c", source, "-o", "bytes.o")
        for kernel in ("up_byte", "left_byte", "right_byte"):
            code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "bytes.o")
            if "gf2p8" in code or not re.search(r"\bvperm[ti]2b\s+.*%zmm", code):
                raise ValueError(f"expected VBMI byte selection in {kernel}\n{code}")
        run(compiler, "-O3", "-march=x86-64-v4", "-c", source, "-o", "shifts.o")
        for direction, op in (("right", "vprorvq"), ("left", "vprolvq")):
            code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={direction}_wide", "shifts.o")
            if not re.search(rf"\b{op}\s+.*%zmm", code):
                raise ValueError(f"expected {op} in {direction}_wide\n{code}")


def check_word_rows(run, obj, register):
    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=sum_four", obj)
    for op in ("vpaddd", "vshufps", "vpermd"):
        if not re.search(rf"\b{op}\s+.*%{register}", code):
            raise ValueError(f"expected {register} row reduction using {op}\n{code}")


def check_avx2_arithmetic(run, compiler, directory):
    # Guard the cost decision as well as the instruction. All operations
    # in the expanded products and bit counts must reach the full width.
    kernels = (
        ("plus", "int", "long x = (long)a[i]+b[i]; d[i] = x < -2147483648L ? -2147483648L : x > 2147483647 ? 2147483647 : x;",
         ("vpaddd", "vpcmpgtd", "vblendvps")),
        ("minus", "int", "long x = (long)a[i]-b[i]; d[i] = x < -2147483648L ? -2147483648L : x > 2147483647 ? 2147483647 : x;",
         ("vpsubd", "vpcmpgtd", "vblendvps")),
        ("add_sat", "unsigned", "unsigned x = a[i]+b[i]; d[i] = x < a[i] ? ~0u : x;", ("vpminud", "vpaddd")),
        ("sub_sat", "unsigned", "d[i] = a[i] > b[i] ? a[i]-b[i] : 0;", ("vpmaxud", "vpsubd")),
        ("mul64", "unsigned long", "d[i] = a[i]*b[i];", ("vpmuludq", "vpaddq")),
        ("asr33", "long", "d[i] = a[i] >> 33;", ("vpshufd", "vpsravd")),
        ("div8", "long", "d[i] = a[i] / 8;", ("vpcmpgtq", "vpsrlq", "vpsrad", "vpblendd")),
        ("rem16", "unsigned short", "d[i] = a[i] % 49152u;", ("vpminuw",)),
        ("rem32", "unsigned", "d[i] = a[i] % 2147483651u;", ("vpminud",)),
        ("stride4", "unsigned", "d[i] = a[4*i];", ("vpunpckldq", "vpunpcklqdq", "vpermd")),
        ("ctz16", "unsigned short", "d[i] = __builtin_ctz(a[i] | (1u << 15));",
         ("vpmulhrsw", "vpshufb", "vpmaddubsw", "vpsubw")),
        ("ctz32", "unsigned", "d[i] = __builtin_ctz(a[i] | (1u << 31));",
         ("vpmulhrsw", "vpshufb", "vpmaddubsw", "vpmaddwd", "vpsubd")),
        ("ctz64", "unsigned long", "d[i] = __builtin_ctzll(a[i] | (1ull << 63));",
         ("vpmulhrsw", "vpshufb", "vpsadbw")),
        ("parity", "unsigned long", "d[i] = __builtin_popcountl(a[i]) & 1;", ("vpshufb", "vpsadbw")),
        ("roll", "unsigned short", "d[i] = ((unsigned)a[i] << (k & 15)) | (a[i] >> (-k & 15));", ("vpsllw", "vpsrlw")),
    )
    source = []
    for name, t, body, _ in kernels:
        source.append(f"""
void {name}({t} *restrict d, const {t} *restrict a, const {t} *restrict b, unsigned long n, unsigned k) {{
    for (unsigned long i = 0; i < n; i++) {{ {body} }}
}}
""")
    source.append("""
unsigned long outputs(unsigned long *restrict d, const unsigned long *restrict a, const unsigned long *restrict b) {
    unsigned long x0 = a[0]+b[0], x1 = a[1]+b[1], x2 = a[2]+b[2], x3 = a[3]+b[3];
    d[0] = x0+a[0]; d[4] = a[0];
    d[1] = x1+a[1]; d[5] = a[1];
    d[2] = x2+a[2]; d[6] = a[2];
    d[3] = x3+a[3]; d[7] = a[3];
    return 0;
}
void short_sum(unsigned long *restrict d, const unsigned long *restrict a, const unsigned long *restrict b) {
    for (int i=0; i<31; i++) d[i] = a[i] + b[i];
}
""")
    Path(directory, "arithmetic.c").write_text("".join(source))
    run(compiler, "-O3", "-march=x86-64-v3", "-c", "arithmetic.c", "-o", "arithmetic.o")
    # One wide load of a supplies both results. Store each output
    # stream together even though the original writes alternated.
    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=outputs", "arithmetic.o")
    if code.count("(%rsi)") != 1 or len(re.findall(r"%ymm\d+,\s*(?:0x20)?\(%rdi\)", code)) != 2:
        raise ValueError(f"expected shared input and two AVX2 stores in outputs\n{code}")
    # The final register covers elements 27..30. Only element 27 is
    # repeated, with no read outside the array or scalar cleanup.
    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=short_sum", "arithmetic.o")
    if re.search(r"\bj\w+\s", code) or len(re.findall(r"\bvpaddq\s+.*%ymm", code)) != 8 or "%xmm" in code:
        raise ValueError(f"expected eight straight-line AVX2 adds in short_sum\n{code}")
    for name, _, _, instructions in kernels:
        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "arithmetic.o")
        for instruction in instructions:
            if not re.search(rf"\b{instruction}\s+.*%ymm", code):
                raise ValueError(f"expected AVX2 {instruction} in {name}\n{code}")
        if name in ("plus", "minus") and "vpmovsxdq" in code:
            raise ValueError(f"unexpected widening in {name}\n{code}")


def check_indexed_packing(run, compiler, directory):
    # What is read by an index is packed where it is worked with; to copy
    # it is no dearer a word at a time.
    # The byte sum is promoted in scalar IR. A narrow store still
    # needs byte vectors and no four-byte widening loads.
    Path(directory, "indirect.c").write_text("""
typedef unsigned char B;
typedef unsigned short H;
typedef unsigned W;
typedef unsigned long N;
void stencil(B *restrict d, const B *restrict a, N n) {
    for (N i=0; i<n; i++) d[i] = a[i]+a[i+1]+a[i+2];
}
void gather(W *restrict d, const W *restrict a, const W *restrict b, N n) {
    for (N i=0; i<n; i++) d[i] = a[b[i]&255] * 3 + b[i];
}
void scatter(H *restrict d, const H *restrict a, const W *restrict b, N n) {
    for (N i=0; i<n; i++) d[b[i]&255] = a[i];
}
void backwards(W *restrict d, const W *restrict a, const W *restrict b, N n) {
    for (N i=0; i<n; i++) d[i] = a[n-i-1] + b[i];
}
""")
    run(compiler, "-O3", "-march=x86-64-v3", "-c", "indirect.c", "-o", "indirect.o")
    for kernel, instruction in (("gather", "vpinsrd"), ("scatter", "vpextrw"),
                                ("stencil", "vpaddb"), ("backwards", "vpermd")):
        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "indirect.o")
        if instruction not in code or (kernel == "stencil" and "%ymm" not in code):
            raise ValueError(f"expected AVX2 {instruction} in {kernel}\n{code}")


def check_lane_conversions(run, compiler, clang, arm):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/lane_conversions.c")
    run(clang, "-O0", "-DDRIVER", "-c", source, "-o", "cast-driver.o")
    targets = [("-mcpu=native", True)]
    if not arm:
        macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
        targets = [("-march=x86-64", True), ("-msse4.1", "__SSE4_1__" in macros),
                   ("-mavx2", "__AVX2__" in macros), ("-march=native", True)]
        targets.append(("-march=x86-64-v4", all("__AVX512" + name + "__" in macros
                                                for name in ("F", "CD", "BW", "DQ", "VL"))))
    for target, supported in targets:
        for mode in ([], ["-ftrapping-math"]):
            run(compiler, "-O3", target, *mode, "-c", source, "-o", "casts.o")
            if supported:
                run(clang, "cast-driver.o", "casts.o", "-lm", "-o", "casts")
                run("./casts", "all-rounding-modes")
            if target == "-mavx2" and not mode:
                for kernel, op in (("byte_wide", "vpmovzxbq"), ("sbyte_wide", "vpmovsxbq"),
                                   ("signed_top", "vshufps"), ("sat_byte", "vpackuswb"),
                                   ("sat_half", "vpackusdw"), ("sat_word", "vpcmpeqd"),
                                   ("word_float", "vcvtdq2ps"), ("wide_double", "vaddpd"),
                                   ("wide_float", "vcvtpd2ps"), ("float_word", "vcvttps2dq"),
                                   ("double_unsigned64", "vpsrlvq"), ("double_word", "vcvttpd2dq")):
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "casts.o")
                    if not re.search(rf"\b{op}\s+.*%ymm", code):
                        raise ValueError(f"expected AVX2 conversion in {kernel}\n{code}")
            if target == "-march=x86-64-v4" and not mode:
                for kernel, op in (("word_float", "vcvtusi2ssl"), ("word_double", "vcvtusi2sdl"),
                                   ("wide_float", "vcvtusi2ssq"), ("wide_double", "vcvtusi2sdq"),
                                   ("float_word", "vcvttss2usi"), ("double_word", "vcvttsd2usi"),
                                   ("float_unsigned64", "vcvttss2usi"), ("double_unsigned64", "vcvttsd2usi")):
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "casts.o")
                    if not re.search(rf"\b{op}\s+.*\(", code):
                        raise ValueError(f"expected unsigned conversion from memory in {kernel}\n{code}")
                    # Cost of the scalar tail must not limit the main loop to a single conversion.
                    if kernel == "wide_float" and len(re.findall(r"\bvcvtuqq2ps\s+.*%ymm", code)) < 4:
                        raise ValueError(f"expected independent full-width conversions in {kernel}\n{code}")


def check_division(run, compiler, clang, arm):
    source = str(Path(__file__).resolve().parents[1] / "tests/cmdline/lane_division.c")
    run(clang, "-O0", "-DDRIVER", "-c", source, "-o", "oracle.o")
    targets = ["-mcpu=native"] if arm else ["-march=x86-64", "-march=native"]
    if not arm and "__AVX2__" in run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null"):
        targets.append("-mavx2")
    for flag in targets:
        run(compiler, "-O3", flag, "-c", source, "-o", "division.o")
        run(clang, "oracle.o", "division.o", "-lm", "-o", "division")
        run("./division")
    if arm:
        return

    def disassembly(name):
        return run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "division.o")

    run(compiler, "-O3", "-march=x86-64-v4", "-c", source, "-o", "division.o")
    for operation in ("quot", "rem"):
        for kernel, divide, convert in (("byte", "ps", "ps2dq"), ("shalf", "ps", "ps2dq"),
                                         ("limit", "ps", "ps2dq"), ("above", "pd", "pd2udq"),
                                         ("word", "pd", "pd2udq"), ("sword", "pd", "pd2dq")):
            code = disassembly(f"{operation}_{kernel}")
            if (not re.search(rf"vdiv{divide}\s+\{{rz-sae\}}", code) or
                    not re.search(rf"vcvtt{convert}\s+\{{sae\}}", code)):
                raise ValueError(f"expected packed division with suppressed exceptions in {kernel}\n{code}")
    for name, product in (("quot_fixed", "vpmuludq"), ("quot_sfixed", "vpmuldq"),
                          ("quot_long7", "vpmuludq"), ("quot_slong7", "vpmuludq")):
        code = disassembly(name)
        if not re.search(rf"{product}\s+.*%zmm", code):
            raise ValueError(f"expected packed high products in {name}\n{code}")
        if name.endswith("fixed") and not re.search(r"vperm[ti]2d\s+.*%zmm", code):
            raise ValueError(f"expected one full-width permutation of high words in {name}\n{code}")
    for kernel in ("unguarded", "overflow"):
        code = disassembly(kernel)
        if "vdivp" in code or not re.search(r"\bi?div[lq]?\s", code):
            raise ValueError(f"expected ordered division in {kernel}\n{code}")

    run(compiler, "-O3", "-march=haswell", "-c", source, "-o", "division.o")
    code = disassembly("rem_long255")
    if (not re.search(r"vpmuludq\s+.*%ymm", code) or not re.search(r"vpsllq\s+\$0x8,.*%ymm", code)
            or "vpmulld" in code):
        raise ValueError(f"expected high products and a shift for the remainder by 255\n{code}")
    # The upper half of one product is the quotient for
    # bounded numerators. Signed inputs need only a sign fix.
    for kernel in ("quot_seven", "quot_seventeen", "quot_sseven"):
        code = disassembly(kernel)
        product = "vpmulhw" if kernel == "quot_sseven" else "vpmulhuw"
        if product not in code or "vpsrlw" in code or re.search(r"vpsraw\s+\$(?!0xf,)", code):
            raise ValueError(f"expected an unshifted high product in {kernel}\n{code}")
    for name, size in (("byte", "b"), ("half", "w")):
        for operation in ("quot", "rem"):
            code = disassembly(f"{operation}_{name}")
            # GNU objdump may omit the suffix on register operands.
            operand = r"(?:[abcd]l|[sd]il|[bs]pl|r[0-9]+b)" if size == "b" else r"(?:[abcd]x|[sd]i|[bs]p|r[0-9]+w)"
            if not re.search(rf"\bdiv{size}?\s+%{operand}\b", code):
                raise ValueError(f"expected {size}-sized division in {name}\n{code}")
    for kernel in ("quot_shared", "rem_sshared"):
        code = disassembly(kernel)
        if "vpmuludq" not in code or "vdivp" in code:
            raise ValueError(f"expected invariant integer reciprocal in {kernel}\n{code}")


def x64_tests(run, clang):
    macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
    native = 2 if "__AVX2__" in macros else int("__AVX__" in macros)
    if all("__AVX512" + name + "__" in macros for name in ("F", "CD", "BW", "DQ", "VL")):
        native = 3
    features = ("BITALG", "VPOPCNTDQ", "VNNI", "VBMI", "VBMI2")
    supported = {name for name in features if f"__AVX512{name}__" in macros}
    basic = [
        ("-march=native", "", native), ("-march=x86-64", "", 0),
        ("-march=sandybridge", "", 1), ("-march=bdver3", "", 1), ("-march=haswell", "", 2),
        ("-march=x86-64-v3 -mno-avx2", "", 1), ("-march=haswell -mno-avx", "", 0),
        ("-mavx2 -mno-avx2", "", 0), ("-mavx2 -mno-sse4.2", "", 0), ("-mno-avx -mavx2", "", 2),
        ("-march=x86-64", "avx2", 2), ("-mavx2", "no-avx2", 1),
        ("-march=haswell", "arch=x86-64", 0),
        ("-march=znver4 -mno-avx512f", "", 2), ("-march=znver5 -mno-avx512bw", "", 2),
        ("-march=x86-64-v4 -mno-avx512vl", "", 2), ("-march=znver4 -mno-fma", "", 2),
        ("-march=znver4 -mno-avx2", "", 1), ("-march=znver4", "no-avx512dq", 2),
    ]
    wide = [
        ("-march=x86-64-v4", "", ()), ("-march=skylake-avx512", "", ()),
        ("-march=cascadelake", "", ("VNNI",)), ("-march=znver4", "", features),
        ("-march=znver5 -mno-avx512vnni", "", ("BITALG", "VPOPCNTDQ", "VBMI", "VBMI2")),
        ("-march=cannonlake", "", ("VBMI",)),
        ("-march=znver4 -mno-avx512vbmi", "", ("BITALG", "VPOPCNTDQ", "VNNI", "VBMI2")),
        ("-march=znver4 -mno-avx512vbmi2", "", features[:-1]),
        ("-march=x86-64-v4 -mavx512vbmi2", "", ("VBMI2",)),
        ("-march=znver4", "no-avx512vbmi2", features[:-1]),
        ("-march=znver4 -mno-avx512bitalg", "", features[1:]),
        ("-march=znver4", "no-avx512vpopcntdq", ("BITALG", "VNNI", "VBMI", "VBMI2")),
        ("-march=x86-64-v4 -mavx512vpopcntdq", "", ("VPOPCNTDQ",)),
        ("-march=haswell", "arch=znver4", features),
        ("-mavx512f -mavx512bw -mavx512dq -mavx512cd -mavx512vl", "", ()),
    ]
    for flags, override, level, available in [
        *((flags, attr, level, supported if level == 3 else ()) for flags, attr, level in basic),
        *((flags, attr, 3, names) for flags, attr, names in wide),
    ]:
        attr = f'__attribute__((target("{override}")))' if override else ""
        want = (level >= 1, level >= 2, level >= 2, level == 3, *(name in available for name in features))
        execute = level <= native and supported.issuperset(available)
        yield WORDS.replace("TARGET", attr), WORD_DRIVER, flags.split(), want, execute
    source, driver = byte_operations()
    for flags, override, level, reg in (
        ("-march=x86-64 -mgfni", "", 0, "xmm"),
        ("-march=haswell -mgfni", "", 2, "ymm"),
        ("-march=alderlake", "", 2, "ymm"),
        ("-march=x86-64-v4", "", 3, ""),
        ("-march=x86-64-v4 -mgfni", "", 3, "zmm"),
        ("-march=znver4 -mno-gfni", "", 3, ""),
        ("-march=znver4", "no-gfni", 3, ""),
        ("-march=haswell", "gfni", 2, "ymm"),
        ("-march=native", "", native, ("zmm" if native == 3 else "ymm" if native == 2 else "xmm")
         if "__GFNI__" in macros else ""),
    ):
        attr = f'__attribute__((target("{override}")))' if override else ""
        execute = level <= native and (not reg or "__GFNI__" in macros)
        if flags.startswith("-march=znver4"):
            execute = execute and supported.issuperset(features)
        yield source.replace("TARGET", attr), driver, flags.split(), ("gfni", reg), execute
    yield *broadcast_test(), ["-march=haswell"], ("broadcast", "ymm", "bwd"), native >= 2
    yield *broadcast_test(), ["-march=x86-64-v4"], ("broadcast", "zmm", "bwdq"), native >= 3
    yield *xmm_pressure(19), ["-march=x86-64-v4", "-mno-avx512vl"], ("spill", "xmm"), native >= 2
    yield *xmm_pressure(19), ["-march=x86-64-v4"], ("upper", "xmm"), native >= 3
    yield *xmm_pressure(35), ["-march=x86-64-v4"], ("spill", "xmm"), native >= 3
    # Retain the independent product case too. Its two streams of
    # arithmetic can now fit in AVX2 registers with a shared index.
    yield *pressure_test(19, coupled=False), ["-march=haswell"], ("products", "ymm"), native >= 2
    # With 19 coupled streams AVX2 spills, while AVX-512 can use its upper bank.
    # Exceed even 32 registers to test full-width spill slots there.
    yield *pressure_test(19), ["-march=haswell"], ("spill", "ymm"), native >= 2
    yield *pressure_test(19), ["-march=x86-64-v4"], ("upper", "zmm"), native >= 3
    yield *pressure_test(35), ["-march=x86-64-v4"], ("spill", "zmm"), native >= 3


def check(compiler, clang, env):
    arm = platform.machine() == "arm64"
    with tempfile.TemporaryDirectory() as td:
        def run(*cmd):
            result = subprocess.run(cmd, cwd=td, env=env, capture_output=True, text=True, timeout=30)
            if result.returncode:
                raise ValueError(f"{cmd} returned {result.returncode}\n{result.stderr}")
            return result.stdout

        # Mac and ELF targets agree on optional Arm features, even
        # when preprocessing on a machine of a different architecture.
        Path(td, "macros.c").write_text("")
        for triple in ("arm64-apple-darwin", "aarch64-unknown-linux-gnu"):
            features = ("__ARM_NEON", "__ARM_FEATURE_DOTPROD", "__ARM_FEATURE_CRC32", "__ARM_FEATURE_SHA3")
            for options, expected in [
                (["-march=armv8-a"], (True, False, False, False)),
                (["-march=armv8-a+crc+dotprod+sha3"], (True, True, True, True)),
                (["-mcpu=apple-m2+nocrc+nosha3"], (True, True, False, False)),
                (["-mcpu=apple-m2+nosimd"], (False, False, True, False)),
                (["-march=armv8-a+nosimd+simd"], (True, False, False, False)),
                (["-march=armv8-a+crc", "-mgeneral-regs-only"], (False, False, True, False)),
            ]:
                text = run(compiler, "--target=" + triple, *options, "-dM", "-E", "macros.c")
                got = tuple(f"#define {key} 1" in text.splitlines() for key in features)
                if got != expected:
                    raise ValueError(f"{triple} {options} expected {expected} for {features}, got {got}")

        # Exhaust the 16-lane predicates, then place disabled accesses on a
        # guard page. Include ordinary reads surrounding multiple masked ones.
        guard = str(Path(__file__).resolve().parents[1] / "tests/cmdline/guarded_lanes.c")
        machine = "-mcpu=native" if arm else "-march=native"
        run(clang, "-O0", "-DDRIVER", "-c", guard, "-o", "guard-driver.o")
        for level in ("-O2", "-O3"):
            run(compiler, level, machine, "-c", guard, "-o", "guard.o")
            run(clang, "guard-driver.o", "guard.o", "-o", "guard", "-lm")
            run("./guard")
        if arm:
            code = run("otool", "-tvV", "guard.o")
            for kernel, size in (("merge_H", "h"), ("range_D", "d")):
                section = code.partition(f"_{kernel}:\n")[2].split("\n_", 1)[0]
                if "csel" not in section or not re.search(rf"\bldr\s+{size}\d+,", section):
                    raise ValueError(f"expected conditional lane addresses and single loads in {kernel}\n{section}")
        else:
            run(compiler, "-O3", "-march=x86-64-v4", "-c", guard, "-o", "wide.o")
            code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=range_B", "wide.o")
            reads = re.findall(r"vpaddb\s+[^,]*\(%\w+,%\w+[^)]*\),.*%zmm", code)
            masked = re.search(r"vmovdqu8\s+0x[1-9a-f]\w*\(.*%zmm.*\{%k\d+\}", code)
            if len(reads) < 2 or not masked:
                raise ValueError(f"expected indexed range operands and displaced masked reads\n{code}")

            for kind, suffix in (("float", "ps"), ("double", "pd")):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=divide_{kind}", "wide.o")
                divisions = re.findall(rf"\bvdiv{suffix}\s+.*%zmm", code)
                if len(divisions) < 2 or re.search(r"\bvpmov(m2|[dq]2m)", code):
                    raise ValueError(f"expected independent divides with direct comparison masks in divide_{kind}\n{code}")
            # The comparison and the guarded memory access have
            # independent addresses. Keep their masks all the way
            # to the blend, even if a later result reuses a register.
            for kind, blend, scale in (("B", "vpblendmb", 1), ("H", "vpblendmw", 2),
                                       ("W", "vblendmps", 4), ("D", "vblendmpd", 8)):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=merge_{kind}", "wide.o")
                reads = re.findall(r"vpcmp\w+\s+.*\([^)]*\),%zmm\d+,(%k[1-7])", code)
                picks = re.findall(rf"\b{blend}\s+[^(),]*\(%\w+,%\w+,{scale}\),%zmm\d+,%zmm\d+\{{(%k[1-7])\}}", code)
                if len(set(reads) & set(picks)) < 2:
                    raise ValueError(f"expected indexed masked reads with independent masks in merge_{kind}\n{code}")
            check_word_rows(run, "wide.o", "zmm")
            for kind, lane in (("H", "w"), ("W", "d"), ("D", "q"), ("float", "d"), ("double", "q")):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=rows_{kind}", "wide.o")
                if not re.search(rf"vperm[ti]2{lane}\s+.*%zmm", code) or "vshufi64x2" not in code:
                    raise ValueError(f"expected full-width field permutations in rows_{kind}\n{code}")
            run(compiler, "-O3", "-march=znver4", "-c", guard, "-o", "vbmi.o")
            code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=rows_B", "vbmi.o")
            if not re.search(r"vperm[ti]2b\s+.*%zmm", code) or "vshufi64x2" not in code:
                raise ValueError(f"expected full-width byte fields on VBMI targets\n{code}")

            for kind, size in (("B", 8), ("H", 16), ("W", 32), ("D", 64)):
                for step in (2, 3, 4):
                    kernel = f"gaps_{kind}{step}"
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "vbmi.o")
                    if not re.search(rf"vmovdqu{size}\s+%[zy]mm\d+,.*\{{%k\d+\}}", code):
                        raise ValueError(f"expected predicated strided writes in {kernel}\n{code}")

                # In an update with the same input and output strides,
                # keep all three fields in place. Only the stores need
                # a mask, with a different phase at each boundary.
                kernel = f"update_{kind}"
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "vbmi.o")
                adds = re.findall(r"\bvpadd[bwdq]\s+[^\n]*%zmm", code)
                stores = re.findall(rf"\bvmovdqu{size}\s+%zmm\d+,.*\{{%k\d+\}}", code)
                if len(adds) < 3 or len(stores) < 3 or re.search(r"vperm[^\n]*%zmm", code):
                    raise ValueError(f"expected contiguous adds and periodic stores in {kernel}\n{code}")

                kernel = f"every_other_{kind}"
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "vbmi.o")
                # Both 64-byte writes must see the same register mask
                # without an intervening reload or second comparison.
                stores = list(re.finditer(rf"vmovdqu{size}\s+%zmm\d+,.*\{{(%k\d+)\}}", code))
                if len(stores) < 2 or stores[0][1] != stores[1][1] or "kmov" in code[stores[0].end():stores[1].start()]:
                    raise ValueError(f"expected two stores sharing a mask in {kernel}\n{code}")

            # A sparse store must leave neighboring fields intact. For an
            # aligned input stream, no deinterleave is needed on AVX2.
            macros = run(clang, "-march=native", "-dM", "-E", "-x", "c", "/dev/null")
            for flag, feature in (("-msse4.1", "__SSE4_1__"), ("-mavx2", "__AVX2__")):
                run(compiler, "-O3", flag, "-c", guard, "-o", "lanes.o")
                prefix = "v" if flag == "-mavx2" else ""
                if flag == "-mavx2":
                    for suffix in ("W", "D", "float", "double"):
                        name = f"first_{suffix}"
                        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "lanes.o")
                        if "vptest" not in code or "%ymm" not in code:
                            raise ValueError(f"expected a packed AVX2 search test in {name}\n{code}")
                    for kernel, op in (("mixed_D", "vpaddq"), ("mixed_double", "vaddpd"),
                                       ("first_two_H", "vpblendw"), ("update_four", "vpermd")):
                        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "lanes.o")
                        if not re.search(rf"\b{op}\s+.*%ymm", code):
                            raise ValueError(f"expected AVX2 field operation in {kernel}\n{code}")
                    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=add_pairs_W", "lanes.o")
                    for op in ("vpmovzxdq", "vpaddd", "vpmaskmovd"):
                        if not re.search(rf"\b{op}\s+.*%ymm", code):
                            raise ValueError(f"expected sparse AVX2 update using {op}\n{code}")
                    check_word_rows(run, "lanes.o", "ymm")
                    # Integer sums reduce the row in place. The floating
                    # sums must transpose first to keep their additions ordered.
                    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=rows_D", "lanes.o")
                    for op in ("vpunpcklqdq", "vpunpckhqdq", "vpaddq"):
                        if not re.search(rf"\b{op}\s+.*%ymm", code):
                            raise ValueError(f"expected horizontal AVX2 sums in rows_D\n{code}")
                    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=rows_double", "lanes.o")
                    if not re.search(r"\bvinserti128\s+.*\(.*%ymm", code) or len(re.findall(r"\bvaddpd\s+.*%ymm", code)) < 7:
                        raise ValueError(f"expected folded loads and ordered AVX2 sums in rows_double\n{code}")
                    for kind, op, scale in (("W", "d", 4), ("D", "q", 8)):
                        addr = rf"0x20\(%\w+,%\w+,{scale}\)"
                        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=range_{kind}", "lanes.o")
                        if not (re.search(rf"\bvpcmpgt{op}\b", code) and re.search(rf"\bvpmaskmov{op}\s+{addr}", code)):
                            raise ValueError(f"expected signed interval and indexed AVX2 read in range_{kind}\n{code}")
                        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=copy_{kind}", "lanes.o")
                        if not re.search(rf"\bvpmaskmov{op}\s+%ymm\d+,%ymm\d+,{addr}", code):
                            raise ValueError(f"expected indexed AVX2 write in copy_{kind}\n{code}")
                    code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=alternating_D", "lanes.o")
                    if not re.search(r"\bvpcmpgtq\s+.*%ymm", code) or not re.search(r"\bvpmaskmovq\s+%ymm", code):
                        raise ValueError(f"expected full-width AVX2 comparison and strided stores\n{code}")
                    # Only the selected address may be read. Partial masks
                    # use a safe address per lane, even at a page boundary.
                    for kernel, op in (("range_B", "vpinsrb"), ("merge_H", "vpinsrw")):
                        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "lanes.o")
                        if not re.search(rf"\b{op}\s+.*\(", code) or "cmov" not in code:
                            raise ValueError(f"expected conditional lane loads in {kernel}\n{code}")
                    for kernel in ("flip_B", "flip_H", "flip_W", "flip_D", "triple_H", "triple_D",
                                   "first_two_W", "pack_four_W", "pack_four_D"):
                        code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "lanes.o")
                        if not re.search(r"\bv(?:perm|pshuf|punpck)\w*\s+.*%ymm", code) or "%zmm" in code:
                            raise ValueError(f"expected AVX2 field transfer in {kernel}\n{code}")
                for kind, op in (("B", "pextrb"), ("H", "pextrw"), ("W", "pextrd"), ("D", "movhps")):
                    kernel = f"gaps_{kind}3"
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={kernel}", "lanes.o")
                    if not re.search(rf"\b{prefix}{op}\s+.*%xmm\d+,.*\(", code):
                        raise ValueError(f"expected single-lane stores in {kernel}\n{code}")
                code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=update_B", "lanes.o")
                if "paddb" not in code or "pshufb" in code:
                    raise ValueError(f"expected addition in record order for {flag}\n{code}")
                if feature in macros:
                    run(clang, "guard-driver.o", "lanes.o", "-o", "lanes", "-lm")
                    run("./lanes")
                    run(compiler, "-O3", flag, "-ftrapping-math", "-c", guard, "-o", "strict.o")
                    run(clang, "guard-driver.o", "strict.o", "-o", "strict", "-lm")
                    run("./strict", "strict")

            # AVX2 and BMI2 can be enabled independently. Only the
            # packed path uses PEXT, and it also needs POPCNT.
            for extra in ((), ("-mno-bmi2",), ("-mno-popcnt",), ("-mno-avx2",)):
                run(compiler, "-O3", "-mavx2", "-mbmi2", "-mpopcnt", *extra, "-c", guard, "-o", "pack.o")
                for kind in ("B", "H", "W", "D"):
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=filter_{kind}", "pack.o")
                    if bool(re.search(r"\bpextq?\s+", code)) == bool(extra):
                        raise ValueError(f"unexpected filter for {extra} in filter_{kind}\n{code}")
                    if not extra and kind in ("W", "D") and "vpmaskmov" not in code:
                        raise ValueError(f"expected exact AVX2 filter stores in filter_{kind}\n{code}")
                for kind in ("B", "H"):
                    code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble=skip_{kind}", "pack.o")
                    spans = "-mno-bmi2" not in extra and "-mno-avx2" not in extra
                    if ("blsi" in code) != spans:
                        raise ValueError(f"unexpected run selection for {extra} in skip_{kind}\n{code}")
                if all(f"__{k}__" in macros for k in ("AVX2", "BMI2", "POPCNT")):
                    run(clang, "guard-driver.o", "pack.o", "-o", "pack", "-lm")
                    run("./pack")

            run(compiler, "-O3", "-march=x86-64-v4", "-c", guard, "-o", "masks.o")
            for suffix in ("W", "D", "float", "double"):
                name = f"first_{suffix}"
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "masks.o")
                if "kortest" not in code or "%zmm" not in code:
                    raise ValueError(f"expected a direct AVX-512 mask test in {name}\n{code}")
            code = run("objdump", "-d", "--no-show-raw-insn", "--disassemble=skip_W", "masks.o")
            if "kortest" not in code or "valignd" not in code:
                raise ValueError(f"expected AVX-512 mask test and prefix shift in skip_W\n{code}")

            for name in ("last_W", "last_D", "other_W", "other_D"):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "masks.o")
                reads = re.findall(r"\bvpcmpeq[dq]\s+(?:0x40)?\([^)]*\),%zmm\d+,%k\d+", code)
                if len(reads) < 2 or re.search(r"\b(pext|vpmovm2)", code):
                    raise ValueError(f"expected two direct comparison masks in {name}\n{code}")
            for name in ("skip_D", "prefix_double"):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "masks.o")
                if not re.search(r"\bkmov\w*\s+%k", code) or re.search(r"\b(pext|vpmovm2)", code):
                    raise ValueError(f"expected the eight original comparison bits in {name}\n{code}")
                if not re.search(r"\btest\w*\s+\$0x80,", code):
                    raise ValueError(f"expected a direct test of the last flag in {name}\n{code}")

            for name in ("shared_B", "shared_W"):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "masks.o")
                compared = re.findall(r"vpcmp\w+\s+%zmm\d+,%zmm\d+,(%k[1-7])", code)
                loaded = re.findall(r"vmovdqu\w+\s+.*\),%zmm\d+\{(%k[1-7])\}\{z\}", code)
                stored = re.findall(r"vmovdqu\w+\s+%zmm\d+,.*\{(%k[1-7])\}", code)
                if not any(k in loaded and stored.count(k) >= 2 for k in compared):
                    raise ValueError(f"expected one predicate for a read and both stores in {name}\n{code}")

            for name, suffix in (("column_W", "dps"), ("column_D", "qpd")):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "masks.o")
                if any(op + suffix not in code for op in ("vgather", "vscatter")):
                    raise ValueError(f"expected full-width strided reads and writes in {name}\n{code}")

            # Read one complete record per successful lookup. Short
            # pairs only prove eight accessible bytes on each arm.
            for name, load, rows, add, columns in (
                ("gather_pairs", "vmovsd", 4, "vaddps", 2),
                ("gather_points", "vmovups", 4, "vaddps", 4),
                ("gather_doubles", "vmovups", 2, "vaddpd", 2),
                ("gather_longs", "vmovups", 2, "vpaddq", 2),
                ("gather_words", "vmovups", 4, "vpaddd", 4),
            ):
                code = run("objdump", "-d", "--no-show-raw-insn", f"--disassemble={name}", "masks.o")
                loads = re.findall(rf"\b{load}\s+[^\n]*\(%\w+,%\w+[^)]*\),\s*%xmm", code)
                if len(loads) != rows or code.count(add) != columns:
                    raise ValueError(f"expected {rows} row reads and {columns} packed sums in {name}\n{code}")
            check_compare_stores(run, compiler, td)
            products = Path(guard).parents[1] / "208_widening_products.c"
            run(compiler, "-O3", "-march=haswell", "-c", str(products), "-o", "products.o")
            for kind, instruction in (("HH", "vpmovzxwq"), ("II", "vpmovsxwq"),
                                      ("DD", "vpmuludq"), ("JJ", "vpmuldq")):
                code = run("objdump", "-d", "--no-show-raw-insn",
                           f"--disassemble=product_{kind}", "products.o")
                operand = r"[^,]*\([^)]*\),\s*%ymm" if "mov" in instruction else r".*%ymm"
                if not re.search(rf"{instruction}\s+{operand}", code):
                    raise ValueError(f"expected {instruction} in product_{kind}\n{code}")

        if not arm:
            check_mask_fields(run, compiler, clang, td, macros)
            check_indexed_packing(run, compiler, td)
            check_avx2_arithmetic(run, compiler, td)
        check_division(run, compiler, clang, arm)
        check_byte_products(run, compiler, clang, arm)
        if arm:
            check_neon_immediates(compiler, td, env)
        check_mask_rotates(run, compiler, clang, arm, td)
        check_conditional_loops(run, compiler, clang, arm)
        check_averages(run, compiler, clang, arm)
        check_extrema(run, compiler, clang, arm)
        check_lane_shifts(run, compiler, clang, arm)
        check_lane_conversions(run, compiler, clang, arm)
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
                if want[0] == "gfni":
                    regs = re.findall(r"gf2p8affineqb[^\n]*?%([xyz]mm)", code)
                    got = ("gfni", max(regs, default=""))
                elif want[0] == "broadcast":
                    _, reg, lanes = want
                    src = r"%xmm\d+" if reg == "ymm" else r"%[er]\w+"
                    found = "".join(c for c in lanes if re.search(rf"vpbroadcast{c}\s+{src},\s*%{reg}", code))
                    got = ("broadcast", reg, found)
                elif want[0] == "products":
                    reg = want[1]
                    packed = all(re.search(rf"\b{op}\s+.*%{reg}", code) for op in ("vpaddd", "vpmulld"))
                    got = ("products", reg if packed else "")
                elif want[0] == "upper":
                    reg = want[1]
                    upper = re.search(rf"%{reg}(?:1[6-9]|2[0-9]|3[01])\b", code)
                    got = ("upper", reg if upper else "")
                elif want[0] == "spill":
                    reg = want[1]
                    written = re.search(rf"%{reg}\d+,.*\(%rsp\)", code)
                    read = re.search(rf"\(%rsp\),.*%{reg}\d+", code)
                    got = ("spill", reg if written and read else "")
                else:
                    if want[3]:
                        for op in ("vpmovsqd", "vpsadbw", "vpmovsxbd"):
                            if op not in code:
                                raise ValueError(f"{flags} missing {op}\n{code}")
                    if want[-1] and "vpshldw" not in code:
                        raise ValueError(f"{flags} missing vpshldw\n{code}")
                    if want[2]:
                        expansion = run("objdump", "--no-show-raw-insn", "--disassemble=expand", "kernels.o")
                        if re.search(r"%[yz]mm", expansion) and re.search(r"^\s*[a-f0-9]+:\s+[a-uw-z]\w+\s+.*%xmm", expansion, re.M):
                            raise ValueError(f"{flags} mixed SSE with wide AVX\n{expansion}")
                    got = tuple(op in code for op in ("vpaddd", "vpsllvd", "vzeroupper", "%zmm",
                                                       "vpopcntb", "vpopcntd", "vpdpbusd", "vpermt2b", "vpshrdvw"))
            if got != want:
                raise ValueError(f"{flags} expected {want}, saw {got}\n{source}\n{code}")
            if execute:
                Path(td, "driver.c").write_text(driver)
                run(clang, "-O0", "driver.c", "kernels.o", "-o", "test")
                run("./test")
