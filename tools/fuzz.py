#!/usr/bin/env python3
"""
UB-free ISO C11/C17 differential fuzzer for stogir-cc.

Generates diverse random C11 programs exercising:
  - Mixed integer/float/bool types, promotions, casts, rotates, FMA, compound ops
  - Structs (small, HFA, large sret, packed, nested), unions, signed/unsigned bitfields
  - Designated & brace-elided initializers, compound literals, global/static/const data
  - Counted/variable-step for loops, while, do-while, switch, break/continue, goto
  - Small static/inline functions, 9-12 arg ABI calls, variadics, fn pointers, recursion
  - Address-taken locals, pointer arithmetic, 2D arrays, _Generic, preprocessor macros

Differential oracle:
  1. Apple Clang -O1 -fsanitize=undefined -fno-sanitize-recover=all (verifies 0 UB!)
  2. stogir-cc at -O0, -O1, -O2, -O3, -Os and -Oz
Compares exit codes and 64-bit FNV-1a checksums across all seven runs.
"""

import argparse
import concurrent.futures
import functools
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STOGIR = os.getenv("STOGIR_CC", os.path.join(ROOT, "out", "bin", "stogir-cc"))
CLANG = os.environ.get("CLANG", "clang")

ENV = os.environ.copy()
if sys.platform == "darwin":
    ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")
    ENV.setdefault("SDKROOT", "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk")

INT_TYPES = [
    ("int8_t", True, 8),
    ("uint8_t", False, 8),
    ("int16_t", True, 16),
    ("uint16_t", False, 16),
    ("int32_t", True, 32),
    ("uint32_t", False, 32),
    ("int64_t", True, 64),
    ("uint64_t", False, 64),
]

SCALAR_TYPES = INT_TYPES + [
    ("float", True, 32),
    ("double", True, 64),
]


class CGen:
    def __init__(self, seed: int):
        self.rng = random.Random(seed)
        self.seed = seed
        self.lines = []
        self.structs = []
        self.globals = []
        self.funcs = []
        self.uid = 0

    def fresh(self, prefix="v"):
        self.uid += 1
        return f"{prefix}_{self.uid}"

    def rand_int_lit(self, ty: str) -> str:
        r = self.rng
        if ty == "int8_t":
            return f"((int8_t){r.choice([-128, -127, -1, 0, 1, 7, 42, 127, r.randint(-120, 120)])})"
        if ty == "uint8_t":
            return f"((uint8_t){r.choice([0, 1, 7, 127, 128, 255, r.randint(0, 255)])}u)"
        if ty == "int16_t":
            return f"((int16_t){r.choice([-32768, -1000, -1, 0, 1, 255, 32767, r.randint(-30000, 30000)])})"
        if ty == "uint16_t":
            return f"((uint16_t){r.choice([0, 1, 255, 32768, 65535, r.randint(0, 65535)])}u)"
        if ty == "int32_t":
            return f"((int32_t){r.choice([-100000, -1, 0, 1, 42, 65535, 100000, r.randint(-50000, 50000)])})"
        if ty == "uint32_t":
            return f"((uint32_t){r.choice([0, 1, 0x7fffffff, 0x80000000, 0xffffffff, r.randint(0, 0xffffffff)])}u)"
        if ty == "int64_t":
            return f"((int64_t){r.choice([-1000000000, -1, 0, 1, 42, 1000000000, r.randint(-1000000, 1000000)])}LL)"
        if ty == "uint64_t":
            return f"((uint64_t){r.choice([0, 1, 0x123456789abcdef, 0xffffffffffffffff, r.randint(0, (1<<63)-1)])}ULL)"
        if ty == "float":
            return f"((float){r.choice([-12.5, -1.25, -0.5, 0.0, 0.25, 1.5, 3.75, 17.0, round(r.uniform(-50, 50), 2)])}f)"
        if ty == "double":
            return f"((double){r.choice([-100.5, -3.125, -0.5, 0.0, 0.5, 1.25, 7.5, 42.0, round(r.uniform(-200, 200), 3)])})"
        return "0"

    def safe_u64_expr(self, vars_list, depth=0) -> str:
        """Generate an arbitrary UB-free uint64_t expression."""
        r = self.rng
        if depth >= 3 or (depth >= 1 and r.random() < 0.45):
            if vars_list and r.random() < 0.75:
                v, ty = r.choice(vars_list)
                if ty in ("float", "double"):
                    return f"((uint64_t)(int64_t)clamp_f((double){v}))"
                return f"((uint64_t){v})"
            return f"((uint64_t){self.rand_int_lit(r.choice(['uint8_t', 'uint16_t', 'uint32_t', 'uint64_t']))})"

        kind = r.randint(0, 11)
        if kind <= 4:
            op = r.choice(["+", "-", "*", "^", "&", "|"])
            a = self.safe_u64_expr(vars_list, depth + 1)
            b = self.safe_u64_expr(vars_list, depth + 1)
            return f"({a} {op} {b})"
        if kind == 5:
            # Safe division/modulo (uint64_t or uint32_t)
            op = r.choice(["/", "%"])
            a = self.safe_u64_expr(vars_list, depth + 1)
            b = self.safe_u64_expr(vars_list, depth + 1)
            if r.random() < 0.5:
                return f"((uint64_t)((uint32_t)({a}) {op} (((uint32_t)({b}) & 0xFFFFu) | 1u)))"
            return f"({a} {op} (({b} & 0xFFFFULL) | 1ULL))"
        if kind == 6:
            # Safe signed division/modulo on small range (no INT_MIN / -1, no / 0)
            op = r.choice(["/", "%"])
            a = self.safe_u64_expr(vars_list, depth + 1)
            b = self.safe_u64_expr(vars_list, depth + 1)
            return f"((uint64_t)(int64_t)(sbound32({a}) {op} sdiv_nz32({b})))"
        if kind == 7:
            # Safe shift (32-bit or 64-bit)
            a = self.safe_u64_expr(vars_list, depth + 1)
            b = self.safe_u64_expr(vars_list, depth + 1)
            op = r.choice(["<<", ">>"])
            if r.random() < 0.5:
                return f"((uint64_t)((uint32_t)({a}) {op} ((uint32_t)({b}) & 31u)))"
            return f"(((uint64_t)({a})) {op} (((uint64_t)({b})) & 63ULL))"
        if kind == 8:
            # 32-bit or 64-bit rotate idiom (tests rotate detection + extr lowering!)
            a = self.safe_u64_expr(vars_list, depth + 1)
            sh = r.randint(1, 31)
            if r.random() < 0.5:
                return f"((uint64_t)rotl32((uint32_t)({a}), {sh}))"
            return f"((uint64_t)rotr32((uint32_t)({a}), {sh}))"
        if kind == 9:
            # Ternary + comparisons (signed & unsigned, narrow & wide)
            a = self.safe_u64_expr(vars_list, depth + 1)
            b = self.safe_u64_expr(vars_list, depth + 1)
            c = self.safe_u64_expr(vars_list, depth + 1)
            d = self.safe_u64_expr(vars_list, depth + 1)
            cmp_op = r.choice(["<", "<=", ">", ">=", "==", "!="])
            cast_ty = r.choice(["int8_t", "uint8_t", "int16_t", "uint16_t", "int32_t", "uint32_t", "int64_t", "uint64_t"])
            return f"((({cast_ty})({a}) {cmp_op} ({cast_ty})({b})) ? ({c}) : ({d}))"
        if kind == 10:
            # Narrow signed arithmetic with guaranteed-safe range + sign extension
            a = self.safe_u64_expr(vars_list, depth + 1)
            b = self.safe_u64_expr(vars_list, depth + 1)
            op = r.choice(["+", "-", "*"])
            return f"((uint64_t)(int64_t)(sbound16({a}) {op} sbound16({b})))"
        # kind == 11: Logical && / || / ! / ~ / unary -
        a = self.safe_u64_expr(vars_list, depth + 1)
        b = self.safe_u64_expr(vars_list, depth + 1)
        sub = r.randint(0, 3)
        if sub == 0:
            return f"(~({a}))"
        if sub == 1:
            return f"((uint64_t)(!({a}) || (({b}) & 1ULL)))"
        if sub == 2:
            return f"((uint64_t)((({a}) & 3ULL) && (({b}) & 5ULL)))"
        return f"((uint64_t)(int64_t)(-sbound32({a})))"

    def safe_fp_expr(self, vars_list, ty="double", depth=0) -> str:
        """Generate a finite, deterministic FP expression (no NaN/Inf/UB)."""
        r = self.rng
        if depth >= 2 or (depth >= 1 and r.random() < 0.45):
            fp_vars = [v for v, t in vars_list if t in ("float", "double")]
            if fp_vars and r.random() < 0.7:
                return f"(({ty}){r.choice(fp_vars)})"
            return self.rand_int_lit(ty)
        kind = r.randint(0, 4)
        a = self.safe_fp_expr(vars_list, ty, depth + 1)
        b = self.safe_fp_expr(vars_list, ty, depth + 1)
        if kind == 0:
            return f"((({ty})clamp_f((double)({a}))) + (({ty})clamp_f((double)({b}))))"
        if kind == 1:
            return f"((({ty})clamp_f((double)({a}))) - (({ty})clamp_f((double)({b}))))"
        if kind == 2:
            # FMA pattern: a * b +/- c
            c = self.safe_fp_expr(vars_list, ty, depth + 1)
            op = r.choice(["+", "-"])
            return f"((({ty})clamp_small((double)({a}))) * (({ty})clamp_small((double)({b}))) {op} (({ty})clamp_small((double)({c}))))"
        if kind == 3:
            # Safe division with denominator >= 1.0
            return f"((({ty})clamp_f((double)({a}))) / (({ty})(fabs(clamp_small((double)({b}))) + 1.0)))"
        # sqrt / fabs
        if ty == "float":
            return f"sqrtf(fabsf((float)clamp_small((double)({a}))) + 1.0f)"
        return f"sqrt(fabs(clamp_small((double)({a}))) + 1.0)"

    def expr_of_type(self, ty: str, vars_list) -> str:
        if ty in ("float", "double"):
            return self.safe_fp_expr(vars_list, ty)
        if ty == "_Bool":
            return f"((_Bool)(({self.safe_u64_expr(vars_list)}) & 1ULL))"
        return f"(({ty})({self.safe_u64_expr(vars_list)}))"

    def gen_hardcore_funcs(self, out, chosen):
        r = self.rng
        calls = []

        if 0 in chosen:
            # 0. Heavy register spill + large stack frame (>4095 bytes on arm64!)
            n_iv = 20
            n_fv = 12
            k = r.randint(1, 99)
            out.append("static uint64_t spill_helper(uint64_t a, double b) { return (a ^ 0xabcdef123456ULL) + (uint64_t)(int64_t)(clamp_small(b) * 4.0); }")
            out.append("static void torture_regspill(uint64_t seed) {")
            out.append("  uint8_t big_frame[6000];")
            out.append(f"  big_frame[0] = (uint8_t)(seed ^ {k});")
            out.append(f"  big_frame[4095] = (uint8_t)((seed >> 8) ^ {k + 1});")
            out.append(f"  big_frame[5999] = (uint8_t)((seed >> 16) ^ {k + 2});")
            for i in range(n_iv):
                out.append(f"  uint64_t v{i} = seed * {i * 2 + 3}ULL + {i * 17 + k}ULL;")
            for i in range(n_fv):
                out.append(f"  double f{i} = (double)({i} - 5) * 1.25 + (double)(seed & 7ULL) * 0.5;")
            out.append("  for (int it = 0; it < 4; it++) {")
            out.append("    uint64_t h = spill_helper(v0 ^ v10 ^ v19, f0 + f6 + f11);")
            for i in range(n_iv):
                out.append(f"    v{i} = (v{i} ^ h) + v{(i + 7) % n_iv} + (uint64_t)it;")
            for i in range(n_fv):
                out.append(f"    f{i} = clamp_small(f{i} + f{(i + 3) % n_fv} * 0.25 - 0.125);")
            out.append("  }")
            out.append("  uint64_t acc = (uint64_t)big_frame[0] + ((uint64_t)big_frame[4095] << 8) + ((uint64_t)big_frame[5999] << 16);")
            for i in range(n_iv):
                out.append(f"  acc = (acc * 131ULL) ^ v{i};")
            for i in range(n_fv):
                out.append(f"  hash_f64(f{i});")
            out.append("  hash_u64(acc);")
            out.append("}")
            calls.append(f"torture_regspill({r.randint(1, 1000000)}ULL);")

        if 1 in chosen:
            # 1. Odd-sized structs (3, 5, 7, 12, 17, 24 bytes), 4-float HFA, 5-float non-HFA, nested HFA, ptr diff
            out.append("struct S3 { uint8_t a, b, c; };")
            out.append("struct S5 { uint32_t a; uint8_t b; };")
            out.append("struct S7 { uint8_t d[7]; };")
            out.append("struct S12 { int32_t a, b, c; };")
            out.append("struct S17 { uint64_t a, b; uint8_t c; };")
            out.append("struct HfaF4 { float a, b, c, d; };")
            out.append("struct NonHfaF5 { float a, b, c, d, e; };")
            out.append("struct NestHfa { struct { float x, y; } p; float z, w; };")
            out.append("static struct S3 ret_s3(struct S3 s) { s.a ^= s.b; s.c += 7; return s; }")
            out.append("static struct S5 ret_s5(struct S5 s) { s.a += s.b; s.b ^= 0x55; return s; }")
            out.append("static struct S7 ret_s7(struct S7 s) { for (int i=0;i<7;i++) s.d[i] ^= (uint8_t)(i*11); return s; }")
            out.append("static struct S12 ret_s12(struct S12 s) { s.a += s.b; s.c ^= s.a; return s; }")
            out.append("static struct S17 ret_s17(struct S17 s) { s.a ^= s.b; s.c += 3; return s; }")
            out.append("static struct HfaF4 ret_hfa4(struct HfaF4 h, float k) { h.a += k; h.b -= k; h.c *= 0.5f; h.d += 1.0f; return h; }")
            out.append("static struct NonHfaF5 ret_f5(struct NonHfaF5 h, float k) { h.a += k; h.e -= k; return h; }")
            out.append("static struct NestHfa ret_nhfa(struct NestHfa h) { h.p.x += h.z; h.p.y -= h.w; return h; }")
            out.append("static void torture_odd_structs(int flag) {")
            out.append("  struct S3 s3 = ret_s3((struct S3){ 11, 22, 33 });")
            out.append("  struct S5 s5 = ret_s5((struct S5){ 0x12345678u, 99 });")
            out.append("  struct S7 s7 = ret_s7((struct S7){ { 1, 2, 3, 4, 5, 6, 7 } });")
            out.append("  struct S12 s12a = { 10, -20, 30 }, s12b = { -40, 50, -60 };")
            out.append("  struct S12 s12 = ret_s12(flag ? s12a : s12b);")
            out.append("  struct S17 s17 = ret_s17((struct S17){ 0x1122334455667788ULL, 0x99aabbccddeeff00ULL, 42 });")
            out.append("  struct HfaF4 h4 = ret_hfa4((struct HfaF4){ 1.0f, 2.5f, -3.0f, 4.25f }, 0.5f);")
            out.append("  struct NonHfaF5 f5 = ret_f5((struct NonHfaF5){ 1.0f, 2.0f, 3.0f, 4.0f, 5.0f }, 1.5f);")
            out.append("  struct NestHfa nh = ret_nhfa((struct NestHfa){ { 1.5f, -2.5f }, 3.0f, 0.5f });")
            out.append("  struct S12 arr12[7]; struct S17 arr17[5];")
            out.append("  ptrdiff_t d12 = &arr12[6] - &arr12[1];")
            out.append("  ptrdiff_t d17 = &arr17[4] - &arr17[1];")
            out.append("  ptrdiff_t dneg = &arr12[1] - &arr12[5];")
            out.append("  hash_u64((uint64_t)s3.a ^ ((uint64_t)s3.b<<8) ^ ((uint64_t)s3.c<<16));")
            out.append("  hash_u64((uint64_t)s5.a ^ s5.b);")
            out.append("  for (int i=0;i<7;i++) hash_u64(s7.d[i]);")
            out.append("  hash_u64((uint64_t)(int64_t)s12.a ^ (uint64_t)(int64_t)s12.b ^ (uint64_t)(int64_t)s12.c);")
            out.append("  hash_u64(s17.a ^ s17.b ^ s17.c);")
            out.append("  hash_f64(h4.a); hash_f64(h4.b); hash_f64(h4.c); hash_f64(h4.d);")
            out.append("  hash_f64(f5.a); hash_f64(f5.c); hash_f64(f5.e);")
            out.append("  hash_f64(nh.p.x); hash_f64(nh.p.y); hash_f64(nh.z); hash_f64(nh.w);")
            out.append("  hash_u64((uint64_t)(int64_t)d12); hash_u64((uint64_t)(int64_t)d17); hash_u64((uint64_t)(int64_t)dneg);")
            out.append("}")
            calls.append(f"torture_odd_structs({r.randint(0, 1)});")

        if 2 in chosen:
            # 2. _Bool edge cases (256 -> 1, 0.25 -> 1, -0.0 -> 0, b++), uint64 > 2^63 <-> double/float casts
            out.append("static void torture_bool_and_casts(int v256, double frac, uint64_t bigu) {")
            out.append("  _Bool b1 = v256;")
            out.append("  _Bool b2 = frac;")
            out.append("  _Bool b3 = -0.0;")
            out.append("  _Bool b4 = 0;")
            out.append("  b4++;")
            out.append("  _Bool b5 = b4++;")
            out.append("  struct { _Bool f1 : 1; _Bool f2 : 1; } bf = { v256, frac != 0.0 };")
            out.append("  double d_big = (double)bigu;")
            out.append("  float f_big = (float)bigu;")
            out.append("  uint64_t u_back = (uint64_t)d_big;")
            out.append("  int64_t s_neg = (int64_t)(-123456.75);")
            out.append("  uint32_t u32_from_f = (uint32_t)(double)3000000000.0;")
            out.append("  int8_t i8_from_d = (int8_t)(-99.9);")
            out.append("  uint8_t u8_from_d = (uint8_t)(200.9);")
            out.append("  double d_nan = 0.0 / 0.0;")
            out.append("  int nan_cmp = (d_nan == d_nan) * 1 + (d_nan != d_nan) * 2 + (d_nan < 0.0) * 4 + (d_nan > 0.0) * 8 + (d_nan <= 0.0) * 16 + (d_nan >= 0.0) * 32;")
            out.append("  hash_u64((uint64_t)(b1 + b2*2 + b3*4 + b4*8 + b5*16 + bf.f1*32 + bf.f2*64));")
            out.append("  hash_u64(u_back >> 16);")
            out.append("  hash_u64((uint64_t)(int64_t)(f_big > 1e18f));")
            out.append("  hash_u64((uint64_t)s_neg ^ u32_from_f ^ (uint64_t)(int64_t)i8_from_d ^ u8_from_d ^ (uint64_t)nan_cmp);")
            out.append("}")
            bigu = r.choice(["0x9000000000000000ULL", "0xf000000000000000ULL", "0x8000000000001000ULL"])
            calls.append(f"torture_bool_and_casts({r.choice([256, 512, 65536])}, {r.choice([0.25, -0.125, 0.5])}, {bigu});")

        if 3 in chosen:
            # 3. Signed/unsigned div/mod edge cases (neg / pow2, INT_MIN / 2, UINT64_MAX / k), shift by 0, rotr64/rotl64
            k = r.choice([2, 3, 4, 7, 8, 13, 16, 17])
            out.append("static void torture_div_shift_rot(int32_t s32, int64_t s64, uint64_t u64, unsigned sh) {")
            out.append(f"  int32_t d1 = s32 / {k}; int32_t m1 = s32 % {k};")
            out.append(f"  int32_t d2 = s32 / -{k}; int32_t m2 = s32 % -{k};")
            out.append(f"  int64_t d3 = s64 / {k}; int64_t m3 = s64 % {k};")
            out.append(f"  int64_t d4 = s64 / -{k}; int64_t m4 = s64 % -{k};")
            out.append(f"  uint64_t ud = u64 / {k}ULL; uint64_t um = u64 % {k}ULL;")
            out.append("  int32_t imin_d = INT32_MIN / 2; int64_t lmin_d = INT64_MIN / 2;")
            out.append("  uint64_t sh0 = (u64 << 0) ^ (u64 >> 0);")
            out.append("  int64_t asr = s64 >> (sh & 15u);")
            out.append("  uint64_t r64 = rotl64(u64, sh & 63u) ^ rotr64(u64, (sh + 19u) & 63u);")
            out.append("  hash_u64((uint64_t)(int64_t)d1 ^ (uint64_t)(int64_t)m1 ^ (uint64_t)(int64_t)d2 ^ (uint64_t)(int64_t)m2);")
            out.append("  hash_u64((uint64_t)d3 ^ (uint64_t)m3 ^ (uint64_t)d4 ^ (uint64_t)m4 ^ ud ^ um);")
            out.append("  hash_u64((uint64_t)(int64_t)imin_d ^ (uint64_t)lmin_d ^ sh0 ^ (uint64_t)asr ^ r64);")
            out.append("}")
            calls.append(f"torture_div_shift_rot({r.choice([-1, -5, -7, -100, -99999])}, {r.choice([-1, -5, -10000000003, -999999999999])}LL, {r.choice(['0xffffffffffffffffULL', '0x8000000000000001ULL', '0xfedcba9876543210ULL'])}, {r.randint(0, 63)}u);")

        if 4 in chosen:
            # 4. Wide 64-bit bitfields crossing 32/64-bit word boundaries
            out.append("struct WideBF { uint64_t a : 17; int64_t b : 29; uint64_t c : 25; int64_t d : 35; uint64_t e : 13; };")
            out.append("static void torture_wide_bf(uint64_t x) {")
            out.append("  struct WideBF w = { .a = x & 0x1ffffULL, .b = -1234567, .c = (x >> 7) & 0x1ffffffULL, .d = -10000000000LL, .e = 0x1555ULL };")
            out.append("  w.a += 19; w.c++; w.e ^= 0x333;")
            out.append("  hash_u64(w.a); hash_u64((uint64_t)w.b); hash_u64(w.c); hash_u64((uint64_t)w.d); hash_u64(w.e);")
            out.append("  hash_u64((uint64_t)sizeof(struct WideBF));")
            out.append("}")
            calls.append(f"torture_wide_bf({r.randint(1, (1<<40)-1)}ULL);")

        if 5 in chosen:
            # 5. Dense 20-case switch, huge 64-bit sparse switch, uint8_t switch, GNU case range
            out.append("static uint64_t torture_switches(int64_t x, uint8_t u8) {")
            out.append("  uint64_t acc = 0;")
            out.append("  switch ((int)(x & 31)) {")
            for c in range(20):
                out.append(f"    case {c}: acc += {(c + 1) * 97}ULL; break;")
            out.append("    case 20 ... 25: acc ^= 0x55aa55ULL; break;")
            out.append("    default: acc += 13ULL; break;")
            out.append("  }")
            out.append("  switch (x) {")
            out.append("    case INT64_MIN: acc ^= 0x111ULL; break;")
            out.append("    case -10000000000LL: acc ^= 0x222ULL; break;")
            out.append("    case 0x100000001LL: acc ^= 0x333ULL; break;")
            out.append("    case 0x7fffffffffffffffLL: acc ^= 0x444ULL; break;")
            out.append("    default: acc ^= 0x555ULL; break;")
            out.append("  }")
            out.append("  switch (u8) {")
            out.append("    case 0: acc += 1; break; case 127: acc += 2; break; case 128: acc += 3; break; case 255: acc += 4; break; default: acc += u8; break;")
            out.append("  }")
            out.append("  return acc;")
            out.append("}")
            sw_x = r.choice(["INT64_MIN", "-10000000000LL", "0x100000001LL", "0x7fffffffffffffffLL", f"{r.randint(0, 31)}LL"])
            calls.append(f"hash_u64(torture_switches({sw_x}, {r.choice([0, 127, 128, 255, r.randint(1, 254)])}u));")

        if 6 in chosen:
            # 6. Tricky loops trying to break -O2 wide-local, overflow-free IV, unrolling, strength reduction!
            out.append("static void torture_loops_opt(int n0, int step) {")
            out.append("  uint64_t acc = 0;")
            # Loop modifying its own bound!
            out.append("  int n = n0;")
            out.append("  for (int i = 0; i < n; i++) {")
            out.append("    acc = acc * 13ULL + (uint64_t)i;")
            out.append("    if (i == 2 && n < 10) n = 10;")
            out.append("  }")
            # Loop with address-taken IV!
            out.append("  for (int i = 0; i < 12; i++) {")
            out.append("    int *pi = &i;")
            out.append("    acc ^= (uint64_t)(*pi) * 31ULL;")
            out.append("    if (*pi == 3) *pi += 2;")
            out.append("  }")
            # Loop with negative start and <= bound!
            out.append("  for (int i = -7; i <= 5; i++) acc = (acc << 1) ^ (uint64_t)(int64_t)i;")
            # Descending loop!
            out.append("  for (int i = n0; i >= 0; i--) acc += (uint64_t)i * 7ULL;")
            # Variable-step loop where body modifies step!
            out.append("  int st = step;")
            out.append("  for (int j = 0; j < 20; j += st) { acc ^= (uint64_t)j; if (j == 0) st += 1; }")
            # Narrow uint8_t induction variable wrapping near 255 (tests narrow loop IV soundness!)
            out.append("  for (uint8_t k = 250; k < 255; k++) acc += k;")
            out.append("  hash_u64(acc);")
            out.append("}")
            calls.append(f"torture_loops_opt({r.randint(3, 9)}, {r.randint(1, 4)});")

        if 7 in chosen:
            # 7. Inline with side-effecting args + early return + mutual recursion + non-associative subtraction recursion
            out.append("static inline int64_t inl_side(int64_t a, int64_t b) {")
            out.append("  if (a > b) return a * 3 + b;")
            out.append("  return b * 5 - a;")
            out.append("}")
            out.append("static int64_t mut_b(int64_t n);")
            out.append("static int64_t mut_a(int64_t n) { return n <= 0 ? 1 : mut_b(n - 1) + n * 2; }")
            out.append("static int64_t mut_b(int64_t n) { return n <= 0 ? 2 : mut_a(n - 1) + n * 3; }")
            out.append("static int64_t rec_nonassoc(int64_t n) { return n <= 1 ? 10 : n - rec_nonassoc(n - 1); }")
            out.append("static void torture_inline_rec(int64_t x, int64_t y) {")
            out.append("  int64_t r1 = inl_side(x++, ++y);")
            out.append("  int64_t r2 = inl_side(++x, y--);")
            out.append("  hash_u64((uint64_t)r1 ^ (uint64_t)r2 ^ (uint64_t)x ^ (uint64_t)y);")
            out.append("  hash_u64((uint64_t)mut_a(9) ^ (uint64_t)rec_nonassoc(11));")
            out.append("}")
            calls.append(f"torture_inline_rec({r.randint(-20, 20)}LL, {r.randint(-20, 20)}LL);")

        if 8 in chosen:
            # 8. setjmp / longjmp
            out.append("static jmp_buf g_jb;")
            out.append("static void do_jump(int v) { if (v > 0) longjmp(g_jb, v); }")
            out.append("static void torture_setjmp(int code) {")
            out.append("  volatile int state = 10;")
            out.append("  int r = setjmp(g_jb);")
            out.append("  if (r == 0) { state = 20; do_jump(code); state = 30; }")
            out.append("  else { state += r * 7; }")
            out.append("  hash_u64((uint64_t)(int64_t)state ^ (uint64_t)(int64_t)r);")
            out.append("}")
            calls.append(f"torture_setjmp({r.randint(1, 9)});")

        if 9 in chosen:
            # 9. Preprocessor torture (self-referential macro, ,##__VA_ARGS__ 0 and N args) + string escapes + FAM
            out.append("#define VA_CALL(fn, fmt, ...) fn(fmt, ##__VA_ARGS__)")
            out.append("static int va_helper(int base, ...) { return base; }")
            out.append("struct FamS { uint32_t len; uint8_t data[]; };")
            out.append("static struct FamS g_fam = { 4, { 0x11, 0x22, 0x33, 0x44 } };")
            out.append("static void torture_pp_strings(void) {")
            out.append("  int SELF_M = 10;")
            out.append("#define SELF_M (SELF_M + 3)")
            out.append("  int v = SELF_M;")
            out.append("#undef SELF_M")
            out.append("  int a0 = VA_CALL(va_helper, 42);")
            out.append("  int a2 = VA_CALL(va_helper, 99, 1, 2);")
            out.append('  const char esc[] = "\\x41\\0\\x7f\\377" "XY";')
            out.append('  const uint16_t u16s[] = u"AB";')
            out.append('  const uint32_t u32s[] = U"CD";')
            out.append("  hash_u64((uint64_t)(int64_t)(v + a0 + a2));")
            out.append("  hash_u64((uint64_t)sizeof(esc) ^ (uint64_t)(unsigned char)esc[0] ^ (uint64_t)(unsigned char)esc[2] ^ (uint64_t)(unsigned char)esc[3] ^ (uint64_t)(unsigned char)esc[4]);")
            out.append("  hash_u64((uint64_t)u16s[0] ^ ((uint64_t)u16s[1]<<16) ^ u32s[0] ^ ((uint64_t)u32s[1]<<16));")
            out.append("  hash_u64(g_fam.len ^ g_fam.data[0] ^ g_fam.data[3]);")
            out.append("}")
            calls.append("torture_pp_strings();")

        out.append("")
        return calls

    def gen_program(self) -> str:
        r = self.rng
        out = []
        out.append(f"/* Auto-generated UB-free C11 fuzz test, seed={self.seed} */")
        out.append("#include <stdint.h>")
        out.append("#include <stdbool.h>")
        out.append("#include <stdarg.h>")
        out.append("#include <stddef.h>")
        out.append("#include <stdio.h>")
        out.append("#include <string.h>")
        out.append("#include <math.h>")
        out.append("#include <setjmp.h>")
        out.append("#include <limits.h>")
        out.append("")

        # Preprocessor macros to exercise pp.loom (token pasting, stringification, #if, nested macros)
        m_val = r.randint(1, 255)
        out.append(f"#define FUZZ_CAT2(a, b) a##b")
        out.append(f"#define FUZZ_CAT(a, b) FUZZ_CAT2(a, b)")
        out.append(f"#define FUZZ_STR2(x) #x")
        out.append(f"#define FUZZ_STR(x) FUZZ_STR2(x)")
        out.append(f"#define FUZZ_SEED_K {m_val}")
        out.append(f"#if (FUZZ_SEED_K & 1) == {m_val & 1}")
        out.append(f"#define FUZZ_TAG (FUZZ_SEED_K + 17)")
        out.append(f"#else")
        out.append(f"#define FUZZ_TAG 999")
        out.append(f"#endif")
        out.append("")

        # Helpers guaranteeing zero UB (and deterministic checksum)
        out.append("static uint64_t g_crc = 0xcbf29ce484222325ULL;")
        out.append("static inline void hash_u64(uint64_t v) {")
        out.append("  g_crc ^= v;")
        out.append("  g_crc *= 0x100000001b3ULL;")
        out.append("}")
        out.append("static inline void hash_f64(double d) {")
        out.append("  // Quantize to integer buckets so minor FP rounding differences (e.g. FMA) don't false-positive")
        out.append("  // while still catching any real FP miscompilation!")
        out.append("  if (d != d) { hash_u64(0xdeadbeefULL); return; }")
        out.append("  if (d > 1e6) d = 1e6; else if (d < -1e6) d = -1e6;")
        out.append("  int64_t q = (int64_t)(d * 16.0);")
        out.append("  hash_u64((uint64_t)q);")
        out.append("}")
        out.append("static inline int32_t sbound32(uint64_t x) { return (int32_t)(x & 0x3FFFULL) - 0x1FFF; }")
        out.append("static inline int32_t sbound16(uint64_t x) { return (int32_t)(x & 0xFFULL) - 0x7F; }")
        out.append("static inline int32_t sdiv_nz32(uint64_t x) {")
        out.append("  int32_t v = (int32_t)(x & 0xFFULL) - 0x7F;")
        out.append("  return v == 0 ? 1 : v;")
        out.append("}")
        out.append("static inline double clamp_f(double d) {")
        out.append("  if (d > 1000.0) return 1000.0;")
        out.append("  if (d < -1000.0) return -1000.0;")
        out.append("  return d;")
        out.append("}")
        out.append("static inline double clamp_small(double d) {")
        out.append("  if (d > 32.0) return 32.0;")
        out.append("  if (d < -32.0) return -32.0;")
        out.append("  return d;")
        out.append("}")
        out.append("static inline uint32_t rotl32(uint32_t x, unsigned n) { return (x << n) | (x >> (32u - n)); }")
        out.append("static inline uint32_t rotr32(uint32_t x, unsigned n) { return (x >> n) | (x << (32u - n)); }")
        out.append("static inline uint64_t rotl64(uint64_t x, unsigned n) { return n == 0 ? x : (x << n) | (x >> (64u - n)); }")
        out.append("static inline uint64_t rotr64(uint64_t x, unsigned n) { return n == 0 ? x : (x >> n) | (x << (64u - n)); }")
        out.append("")

        # Define diverse structs, packed structs, bitfield structs, HFAs, large structs, unions, anon members
        out.append("struct SmallS { int16_t a; uint8_t b; int32_t c; };")
        out.append("struct HfaF3 { float x; float y; float z; };")
        out.append("struct HfaD2 { double u; double v; };")
        out.append("struct BigS { int64_t a; int32_t b; uint16_t c; int64_t d; double e; };")
        out.append("struct AnonS { int32_t tag; union { struct { uint16_t lo; uint16_t hi; }; uint32_t all; }; };")
        out.append("struct BitsS {")
        bf1 = r.randint(1, 5)
        bf2 = r.randint(1, 7)
        bf3 = r.randint(2, 9)
        bf4 = r.randint(1, 6)
        out.append(f"  unsigned u1 : {bf1};")
        out.append(f"  signed   s1 : {bf2};")
        out.append(f"  unsigned u2 : {bf3};")
        out.append(f"  int      s2 : {bf4};")
        out.append("  int16_t  tail;")
        out.append("};")
        out.append("#pragma pack(push, 1)")
        out.append("struct PackedS { uint8_t tag; int64_t val; uint16_t flags; };")
        out.append("#pragma pack(pop)")
        out.append("union MixU { uint64_t u; int32_t i; uint8_t b[8]; };")
        out.append("")

        # Globals: scalars, arrays, structs with designated initializers, const table
        g_vars = []
        n_gscalars = r.randint(4, 8)
        for i in range(n_gscalars):
            ty, _, _ = r.choice(SCALAR_TYPES)
            name = f"g_{i}"
            qual = "static " if r.random() < 0.5 else ""
            out.append(f"{qual}{ty} {name} = {self.rand_int_lit(ty)};")
            g_vars.append((name, ty))

        arr_len = r.randint(8, 24)
        arr_ty, _, _ = r.choice(INT_TYPES)
        # Designated initializer with occasional out-of-order designators
        init_parts = []
        for idx in range(arr_len):
            if r.random() < 0.65:
                init_parts.append(f"[{idx}] = {self.rand_int_lit(arr_ty)}")
        if r.random() < 0.5:
            # Override an earlier index! (C11 6.7.9p19)
            ov = r.randint(0, arr_len - 1)
            init_parts.append(f"[{ov}] = {self.rand_int_lit(arr_ty)}")
        out.append(f"static {arr_ty} g_arr[{arr_len}] = {{ {', '.join(init_parts) if init_parts else '0'} }};")

        # 2D byte/int array for inner-loop unrolling & strength reduction tests
        rows, cols = r.randint(4, 8), r.randint(8, 16)
        out.append(f"static uint8_t g_mat[{rows}][{cols}];")
        out.append(f"static double g_farr[{arr_len}];")

        # Global struct instances
        out.append(f"static struct SmallS g_small = {{ .c = {r.randint(-500, 500)}, .a = {r.randint(-100, 100)}, .b = {r.randint(0, 255)} }};")
        out.append(f"static struct BitsS g_bits = {{ .u1 = {r.randint(0, (1<<bf1)-1)}, .s1 = {r.randint(-(1<<(bf2-1)), (1<<(bf2-1))-1) if bf2 > 1 else 0}, .u2 = {r.randint(0, (1<<bf3)-1)}, .s2 = {r.randint(-(1<<(bf4-1)), (1<<(bf4-1))-1) if bf4 > 1 else 0}, .tail = {r.randint(-1000, 1000)} }};")
        out.append(f"static struct PackedS g_packed = {{ {r.randint(0, 255)}, {r.randint(-100000, 100000)}LL, {r.randint(0, 65535)}u }};")
        out.append(f"static struct BigS g_big = {{ {r.randint(-1000, 1000)}LL, {r.randint(-1000, 1000)}, {r.randint(0, 65535)}u, {r.randint(-1000, 1000)}LL, {round(r.uniform(-10, 10), 2)} }};")
        out.append(f"static union MixU g_u = {{ .u = {r.randint(0, (1<<60)-1)}ULL }};")
        out.append(f"static struct AnonS g_anon = {{ .tag = {r.randint(-50, 50)}, .all = {r.randint(0, 0xffffffff)}u }};")
        out.append(f"static _Thread_local uint64_t g_tls = {r.randint(1, 100000)}ULL;")
        out.append(f"static uint64_t g_atom = {r.randint(1, 100000)}ULL;")
        out.append("")

        # Generate small static/inline helper functions (stress-tests inliner & ABI!)
        out.append("static inline struct SmallS make_small(int16_t a, uint8_t b, int32_t c) {")
        out.append("  struct SmallS s = { a, b, c };")
        out.append("  return s;")
        out.append("}")
        out.append("static struct HfaF3 add_hfa3(struct HfaF3 p, struct HfaF3 q) {")
        out.append("  struct HfaF3 r = { p.x + q.x, p.y - q.y, p.z + q.z * 0.5f };")
        out.append("  return r;")
        out.append("}")
        out.append("static struct BigS transform_big(struct BigS s, int64_t k) {")
        out.append("  s.a = (int64_t)((uint64_t)s.a ^ (uint64_t)k);")
        out.append("  s.b = (int32_t)((uint32_t)s.b + (uint32_t)s.c);")
        out.append("  s.d = (int64_t)((uint64_t)s.d + (uint64_t)k * 3ULL);")
        out.append("  s.e = clamp_small(s.e) + 1.25;")
        out.append("  return s;")
        out.append("}")

        # 11-argument mixed int/float/double ABI function (spills onto stack on AAPCS64!)
        out.append("static int64_t many_args(int8_t a1, int16_t a2, int32_t a3, int64_t a4,")
        out.append("                         uint8_t a5, uint16_t a6, uint32_t a7, uint64_t a8,")
        out.append("                         int32_t a9, int64_t a10, double f1, float f2,")
        out.append("                         double f3, double f4, double f5, double f6,")
        out.append("                         double f7, double f8, double f9, int32_t a11) {")
        out.append("  uint64_t acc = (uint64_t)(int64_t)a1 + (uint64_t)(int64_t)a2 * 3ULL")
        out.append("               + (uint64_t)(int64_t)a3 * 5ULL + (uint64_t)a4 * 7ULL")
        out.append("               + (uint64_t)a5 * 11ULL + (uint64_t)a6 * 13ULL")
        out.append("               + (uint64_t)a7 * 17ULL + a8 * 19ULL")
        out.append("               + (uint64_t)(int64_t)a9 * 23ULL + (uint64_t)a10 * 29ULL")
        out.append("               + (uint64_t)(int64_t)a11 * 31ULL;")
        out.append("  double fd = clamp_small(f1) + clamp_small(f2) + clamp_small(f3) + clamp_small(f4)")
        out.append("            + clamp_small(f5) + clamp_small(f6) + clamp_small(f7) + clamp_small(f8) + clamp_small(f9);")
        out.append("  acc ^= (uint64_t)(int64_t)(fd * 4.0);")
        out.append("  return (int64_t)acc;")
        out.append("}")

        # Variadic function
        out.append("static uint64_t var_sum(int n, ...) {")
        out.append("  va_list ap;")
        out.append("  va_start(ap, n);")
        out.append("  uint64_t acc = 0;")
        out.append("  for (int i = 0; i < n; i++) {")
        out.append("    if ((i & 1) == 0) { acc += (uint64_t)va_arg(ap, int64_t); }")
        out.append("    else { double d = va_arg(ap, double); acc ^= (uint64_t)(int64_t)(clamp_small(d) * 8.0); }")
        out.append("  }")
        out.append("  va_end(ap);")
        out.append("  return acc;")
        out.append("}")

        # Associative tail-recursive function (tests tail-accumulator transform!)
        rec_op = r.choice(["+", "*"])
        rec_base = 1 if rec_op == "*" else r.randint(0, 7)
        out.append(f"static int64_t rec_acc(int64_t n) {{")
        out.append(f"  if (n <= 1) return {rec_base};")
        if rec_op == "+":
            out.append(f"  return (n * 3 + 1) + rec_acc(n - 1);")
        else:
            out.append(f"  return ((n & 3) + 1) * rec_acc(n - 1);")
        out.append("}")

        # Function pointer targets
        for fi in range(3):
            op = ["+", "-", "^"][fi]
            out.append(f"static uint64_t fp_op_{fi}(uint64_t x, uint64_t y) {{ return (x {op} y) ^ {(fi + 1) * 0x55aa}ULL; }}")
        out.append("typedef uint64_t (*fp_bin_t)(uint64_t, uint64_t);")
        out.append("static fp_bin_t g_fps[3] = { fp_op_0, fp_op_1, fp_op_2 };")
        out.append("")

        # Generate 3-5 random worker functions with rich control flow, loops, switches, pointers
        n_funcs = r.randint(3, 5)
        func_sigs = []
        for fi in range(n_funcs):
            fname = f"func_{fi}"
            ret_ty, _, _ = r.choice(INT_TYPES)
            n_params = r.randint(2, 5)
            params = []
            for pi in range(n_params):
                pty, _, _ = r.choice(SCALAR_TYPES)
                params.append((f"p_{pi}", pty))
            is_inline = (fi == 0 and r.random() < 0.7)
            qual = "static inline " if is_inline else "static "
            sig = f"{qual}{ret_ty} {fname}({', '.join(f'{t} {n}' for n, t in params)})"
            func_sigs.append((fname, ret_ty, params))
            out.append(sig + " {")

            # Local variables (some address-taken, some narrow non-address-taken for wide-local opt!)
            lvars = list(params) + list(g_vars)
            n_locals = r.randint(4, 8)
            local_only = []
            for li in range(n_locals):
                lty, _, _ = r.choice(SCALAR_TYPES)
                lname = f"l_{li}"
                out.append(f"  {lty} {lname} = {self.expr_of_type(lty, lvars)};")
                lvars.append((lname, lty))
                local_only.append((lname, lty))

            # Pick 1 local to take address of (tests partial addr-taken vs wide-local promotion!)
            addr_idx = r.randint(0, len(local_only) - 1)
            aname, aty = local_only[addr_idx]
            out.append(f"  {aty} *p_addr = &{aname};")

            # Generate 6-12 random statements
            n_stmts = r.randint(6, 12)
            for si in range(n_stmts):
                sk = r.randint(0, 9)
                if sk <= 2:
                    # Assignment or compound assignment
                    tname, tty = r.choice(local_only)
                    if tty in ("float", "double"):
                        out.append(f"  {tname} = {self.safe_fp_expr(lvars, tty)};")
                    else:
                        if r.random() < 0.45 and tty in ("uint32_t", "uint64_t"):
                            cop = r.choice(["+=", "-=", "*=", "^=", "|=", "&="])
                            out.append(f"  {tname} {cop} {self.expr_of_type(tty, lvars)};")
                        elif r.random() < 0.3 and tty in ("uint8_t", "uint16_t"):
                            cop = r.choice(["+=", "-=", "^=", "|=", "&="])
                            out.append(f"  {tname} {cop} {self.expr_of_type(tty, lvars)};")
                        else:
                            out.append(f"  {tname} = {self.expr_of_type(tty, lvars)};")
                elif sk == 3:
                    # Mutate through pointer
                    out.append(f"  *p_addr = {self.expr_of_type(aty, lvars)};")
                elif sk == 4:
                    # Counted for loop (unit step, variable step, <= bound, 0..15 trip counts)
                    iv = self.fresh("i")
                    bound = r.choice([0, 1, 2, 3, 4, 5, 7, 8, 9, arr_len - 1, arr_len])
                    bound = min(bound, arr_len)
                    step = r.choice([1, 1, 1, 2, 3, 5])
                    iv_ty = r.choice(["int", "unsigned int", "int32_t", "int64_t"])
                    use_le = (bound > 0 and bound < arr_len and r.random() < 0.3)
                    cmp_op = "<=" if use_le else "<"
                    if step == 1:
                        out.append(f"  for ({iv_ty} {iv} = 0; {iv} {cmp_op} {bound}; {iv}++) {{")
                    else:
                        sv = self.fresh("st")
                        out.append(f"  {iv_ty} {sv} = {step};")
                        out.append(f"  for ({iv_ty} {iv} = 0; {iv} {cmp_op} {bound}; {iv} += {sv}) {{")
                    tname, tty = r.choice(local_only)
                    if tty in ("float", "double"):
                        out.append(f"    g_farr[{iv}] = clamp_small(g_farr[{iv}]) + (double){iv} * 0.25;")
                    else:
                        out.append(f"    g_arr[{iv}] = ({arr_ty})((uint64_t)g_arr[{iv}] ^ ((uint64_t){iv} + {self.safe_u64_expr(lvars, 2)}));")
                        out.append(f"    {tname} = ({tty})((uint64_t){tname} + (uint64_t)g_arr[{iv}]);")
                    out.append("  }")
                elif sk == 5:
                    # If / else branch with nested mutation
                    cond = f"(({self.safe_u64_expr(lvars, 2)}) & 3ULL) {r.choice(['==', '!=', '<', '>='])} {r.randint(0, 3)}ULL"
                    t1, ty1 = r.choice(local_only)
                    t2, ty2 = r.choice(local_only)
                    out.append(f"  if ({cond}) {{")
                    out.append(f"    {t1} = {self.expr_of_type(ty1, lvars)};")
                    out.append("  } else {")
                    out.append(f"    {t2} = {self.expr_of_type(ty2, lvars)};")
                    out.append("  }")
                elif sk == 6:
                    # Switch statement (with fallthrough + negative case + default)
                    sw_e = f"((int32_t)(({self.safe_u64_expr(lvars, 2)}) & 7ULL) - 2)"
                    t1, ty1 = r.choice(local_only)
                    out.append(f"  switch ({sw_e}) {{")
                    out.append(f"    case -2: case -1: {t1} = {self.expr_of_type(ty1, lvars)}; break;")
                    out.append(f"    case 0: g_small.c = (int32_t)((uint32_t)g_small.c + 13u); /* fallthrough */")
                    out.append(f"    case 1: case 2: {t1} = {self.expr_of_type(ty1, lvars)}; break;")
                    out.append(f"    case 4: g_bits.u1 = (unsigned)((g_bits.u1 + 1u) & {(1<<bf1)-1}u); break;")
                    out.append(f"    default: g_packed.flags = (uint16_t)(g_packed.flags ^ 0x1357u); break;")
                    out.append("  }")
                elif sk == 7:
                    # While / do-while with break & continue
                    wv = self.fresh("w")
                    lim = r.randint(3, 9)
                    out.append(f"  int {wv} = 0;")
                    if r.random() < 0.5:
                        out.append(f"  while ({wv} < {lim}) {{")
                        out.append(f"    {wv}++;")
                        out.append(f"    if (({wv} & 1) == 0) continue;")
                        out.append(f"    g_u.u ^= (uint64_t){wv} * 0x9e3779b9ULL;")
                        out.append(f"    if ({wv} == {lim - 1}) break;")
                        out.append("  }")
                    else:
                        out.append("  do {")
                        out.append(f"    g_mat[{wv} % {rows}][{wv} % {cols}] ^= (uint8_t)({wv} * 17 + 3);")
                        out.append(f"    {wv}++;")
                        out.append(f"  }} while ({wv} < {lim});")
                elif sk == 8:
                    # Struct/bitfield/packed/union/fnptr/compound-literal/Generic/VLA/builtin/int128/atomic/computed-goto
                    sub = r.randint(0, 9)
                    if sub == 0:
                        out.append(f"  g_small = make_small((int16_t)({self.safe_u64_expr(lvars, 2)}), (uint8_t)({self.safe_u64_expr(lvars, 2)}), (int32_t)({self.safe_u64_expr(lvars, 2)}));")
                    elif sub == 1:
                        out.append(f"  g_big = transform_big(g_big, (int64_t)({self.safe_u64_expr(lvars, 2)}));")
                    elif sub == 2:
                        out.append(f"  g_bits.u2 = (unsigned)(({self.safe_u64_expr(lvars, 2)}) & {(1<<bf3)-1}ULL);")
                        if bf2 > 1:
                            half = (1 << (bf2 - 1)) - 1
                            out.append(f"  g_bits.s1 = (signed)((int)(({self.safe_u64_expr(lvars, 2)}) & {half}ULL) - {half // 2});")
                    elif sub == 3:
                        idx_e = f"(({self.safe_u64_expr(lvars, 2)}) % 3ULL)"
                        out.append(f"  g_u.u = g_fps[{idx_e}](g_u.u, {self.safe_u64_expr(lvars, 2)});")
                    elif sub == 4:
                        # Compound literal + _Generic + sizeof/_Alignof
                        clv = self.fresh("cl")
                        out.append(f"  struct SmallS {clv} = (struct SmallS){{ .a = (int16_t)_Generic((int32_t)0, int32_t: 11, default: 22), .b = (uint8_t)sizeof(struct PackedS), .c = (int32_t)_Alignof(struct BigS) }};")
                        out.append(f"  g_small.a = (int16_t)((uint16_t)g_small.a + (uint16_t){clv}.a + (uint16_t){clv}.b + (uint16_t){clv}.c);")
                    elif sub == 5:
                        # Builtin bitops (clz, ctz, popcount, bswap) + __int128
                        bv = self.fresh("bv")
                        out.append(f"  uint64_t {bv} = ({self.safe_u64_expr(lvars, 2)}) | 1ULL;")
                        out.append(f"  uint32_t {bv}_32 = (uint32_t){bv} | 1u;")
                        out.append("#ifdef __SIZEOF_INT128__")
                        out.append(f"  unsigned __int128 {bv}_128 = ((unsigned __int128){bv} * 0x123456789abcdef1ULL) + (unsigned __int128)__builtin_bswap64({bv});")
                        out.append(f"  g_tls ^= (uint64_t)({bv}_128 >> 64) ^ (uint64_t){bv}_128;")
                        out.append("#else")
                        out.append(f"  g_tls ^= {bv} * 0x123456789abcdef1ULL + __builtin_bswap64({bv});")
                        out.append("#endif")
                        out.append(f"  g_tls ^= (uint64_t)__builtin_clz({bv}_32) ^ (uint64_t)__builtin_ctzll({bv}) ^ (uint64_t)__builtin_popcountll({bv}) ^ (uint64_t)__builtin_bswap32({bv}_32) ^ (uint64_t)__builtin_bswap16((uint16_t){bv});")
                    elif sub == 6:
                        # VLA + pointer arithmetic + pre/post ++/--
                        vn = self.fresh("vn")
                        va = self.fresh("va")
                        vp = self.fresh("vp")
                        vi = self.fresh("vi")
                        # Scope the VLA so that indirect goto targets elsewhere
                        # in the function are outside its lifetime.
                        out.append("  {")
                        out.append(f"  int {vn} = 2 + (int)(({self.safe_u64_expr(lvars, 2)}) % 7ULL);")
                        out.append(f"  uint32_t {va}[{vn}];")
                        out.append(f"  for (int {vi} = 0; {vi} < {vn}; {vi}++) {va}[{vi}] = (uint32_t)({vi} * 37 + {vn});")
                        out.append(f"  uint32_t *{vp} = {va};")
                        out.append(f"  uint64_t {va}_s = 0;")
                        out.append(f"  while ({vp} < {va} + {vn}) {{ {va}_s += (uint64_t)(*{vp}++); }}")
                        out.append(f"  g_tls += {va}_s;")
                        out.append("  }")
                    elif sub == 7:
                        # Anonymous struct/union + C11/GNU atomics
                        av = self.fresh("av")
                        out.append(f"  g_anon.lo = (uint16_t)(g_anon.lo + 7u);")
                        out.append(f"  g_anon.hi = (uint16_t)(g_anon.hi ^ 0x123u);")
                        out.append(f"  uint64_t {av} = __atomic_fetch_add(&g_atom, 13ULL, __ATOMIC_SEQ_CST);")
                        out.append(f"  uint64_t {av}_exp = g_atom;")
                        out.append(f"  __atomic_compare_exchange_n(&g_atom, &{av}_exp, {av}_exp ^ 0x5a5aULL, false, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);")
                        out.append(f"  g_tls ^= {av} ^ g_anon.all;")
                    elif sub == 8:
                        # Statement expression + comma operator + short-circuit side effects
                        se = self.fresh("se")
                        out.append(f"  uint64_t {se} = ({{ uint64_t _x = ({self.safe_u64_expr(lvars, 2)}); uint64_t _y = 0; ((_x & 1ULL) && (_y = _x + 5ULL)); (_y += 3ULL, _x ^ _y); }});")
                        out.append(f"  g_tls ^= {se};")
                    else:
                        # Computed goto jump table
                        l0, l1, l2, le = self.fresh("cg0"), self.fresh("cg1"), self.fresh("cg2"), self.fresh("cge")
                        jt = self.fresh("jt")
                        out.append(f"  void *{jt}[3] = {{ &&{l0}, &&{l1}, &&{l2} }};")
                        out.append(f"  goto *{jt}[({self.safe_u64_expr(lvars, 2)}) % 3ULL];")
                        out.append(f"  {l0}: g_tls ^= 0x1111ULL; goto {le};")
                        out.append(f"  {l1}: g_tls ^= 0x2222ULL; goto {le};")
                        out.append(f"  {l2}: g_tls ^= 0x3333ULL;")
                        out.append(f"  {le}: ;")
                else:
                    # Call an earlier worker function if available, or goto forward
                    if fi > 0 and r.random() < 0.7:
                        cf, cret, cparams = r.choice(func_sigs[:-1])
                        cargs = ", ".join(self.expr_of_type(pt, lvars) for _, pt in cparams)
                        # A worker can itself change g_u. Sequence that call
                        # before reading g_u for the compound assignment.
                        out.append(f"  {{ uint64_t called = (uint64_t){cf}({cargs}); g_u.u ^= called; }}")
                    else:
                        lbl = self.fresh("lbl")
                        out.append(f"  if ((({self.safe_u64_expr(lvars, 2)}) & 1ULL) != 0ULL) goto {lbl};")
                        out.append(f"  g_packed.val = (int64_t)((uint64_t)g_packed.val ^ 0x12345ULL);")
                        out.append(f"  {lbl}: ;")

            # Hash locals into g_crc and return combined value
            out.append("  uint64_t ret_acc = 0;")
            for lname, lty in local_only:
                if lty in ("float", "double"):
                    out.append(f"  hash_f64((double){lname});")
                else:
                    out.append(f"  ret_acc = (ret_acc * 31ULL) ^ (uint64_t){lname};")
            out.append(f"  hash_u64(ret_acc);")
            out.append(f"  return ({ret_ty})ret_acc;")
            out.append("}")
            out.append("")

        # Hardcore edge-case torture functions (randomly pick 4 per seed so every dark corner gets hammered!)
        chosen_hardcore = r.sample(range(10), 4)
        hardcore_calls = self.gen_hardcore_funcs(out, chosen_hardcore)

        # main(): initialize matrices, call all functions, HFA, many_args, var_sum, rec_acc, hash all globals
        out.append("int main(void) {")
        out.append(f"  for (int r = 0; r < {rows}; r++)")
        out.append(f"    for (int c = 0; c < {cols}; c++)")
        out.append(f"      g_mat[r][c] = (uint8_t)((r * 19 + c * 7 + FUZZ_TAG) & 0xFF);")
        out.append(f"  for (int i = 0; i < {arr_len}; i++) g_farr[i] = (double)(i - 5) * 0.75;")
        out.append("")

        # Call each worker function
        for fname, ret_ty, params in func_sigs:
            args = ", ".join(self.expr_of_type(pt, g_vars) for _, pt in params)
            out.append(f"  hash_u64((uint64_t){fname}({args}));")

        # Exercise HFA struct passing/return
        out.append("  struct HfaF3 h1 = { 1.5f, -2.25f, 4.0f };")
        out.append("  struct HfaF3 h2 = { 0.5f, 3.75f, -2.0f };")
        out.append("  struct HfaF3 h3 = add_hfa3(h1, h2);")
        out.append("  hash_f64(h3.x); hash_f64(h3.y); hash_f64(h3.z);")

        # Exercise 20-arg stack ABI + variadic + associative tail recursion + macro stringification
        out.append(f"  hash_u64((uint64_t)many_args(-3, 1200, -50000, 900000LL, 200u, 40000u, 3000000000u, 123456789ULL, -77, 8888LL, 1.5, -2.5f, 3.0, -4.0, 5.5, -6.5, 7.25, -8.25, 9.5, 42));")
        out.append("  hash_u64(var_sum(6, 11LL, 2.5, -33LL, -4.25, 55LL, 6.75));")
        out.append(f"  hash_u64((uint64_t)rec_acc({r.randint(6, 14)}));")
        out.append("  const char *s = FUZZ_STR(FUZZ_CAT(seed_, FUZZ_SEED_K));")
        out.append("  for (size_t k = 0; s[k]; k++) hash_u64((uint64_t)(unsigned char)s[k]);")
        for hc in hardcore_calls:
            out.append(f"  {hc}")
        out.append("")

        # Hash all globals
        for gname, gty in g_vars:
            if gty in ("float", "double"):
                out.append(f"  hash_f64((double){gname});")
            else:
                out.append(f"  hash_u64((uint64_t){gname});")
        out.append(f"  for (int i = 0; i < {arr_len}; i++) {{ hash_u64((uint64_t)g_arr[i]); hash_f64(g_farr[i]); }}")
        out.append(f"  for (int r = 0; r < {rows}; r++) for (int c = 0; c < {cols}; c++) hash_u64(g_mat[r][c]);")
        out.append("  hash_u64((uint64_t)(int64_t)g_small.a); hash_u64(g_small.b); hash_u64((uint64_t)(int64_t)g_small.c);")
        out.append("  hash_u64(g_bits.u1); hash_u64((uint64_t)(int64_t)g_bits.s1); hash_u64(g_bits.u2); hash_u64((uint64_t)(int64_t)g_bits.s2); hash_u64((uint64_t)(int64_t)g_bits.tail);")
        out.append("  hash_u64(g_packed.tag); hash_u64((uint64_t)g_packed.val); hash_u64(g_packed.flags);")
        out.append("  hash_u64((uint64_t)g_big.a); hash_u64((uint64_t)(int64_t)g_big.b); hash_u64(g_big.c); hash_u64((uint64_t)g_big.d); hash_f64(g_big.e);")
        out.append("  hash_u64(g_u.u);")
        out.append("  hash_u64((uint64_t)(int64_t)g_anon.tag); hash_u64(g_anon.all);")
        out.append("  hash_u64(g_tls); hash_u64(g_atom);")
        out.append('  printf("%016llx\\n", (unsigned long long)g_crc);')
        out.append("  return 0;")
        out.append("}")
        return "\n".join(out) + "\n"


@functools.cache
def ubsan_stops(m32):
    """How Clang's checks stop a program: saying what was wrong, or, where Clang has not
    the library that says it, with a trap."""
    says = ["-fno-sanitize-recover=all"]
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, "none.c")
        with open(src, "w") as f:
            f.write("int main(int n, char **v) { return n + 1 == 0; }\n")
        r = subprocess.run([CLANG, *(["-m32"] if m32 else []), "-fsanitize=undefined", *says, src, "-o", src + ".bin"],
                           env=ENV, capture_output=True)
    return says if r.returncode == 0 else ["-fsanitize-trap=undefined"]


def test_seed(seed: int, fail_dir: str, use_ubsan: bool, compile_timeout=30, m32=False):
    arch = ["-m32"] if m32 else []
    src = CGen(seed).gen_program()
    with tempfile.TemporaryDirectory(prefix=f"fuzz_{seed}_") as tmp:
        cpath = os.path.join(tmp, f"fuzz_{seed}.c")
        with open(cpath, "w") as f:
            f.write(src)

        cl_bin = os.path.join(tmp, "cl")

        # 1. Compile & run Clang reference (strict -ffp-contract=off + optional UBSan checks)
        cl_cmd = [CLANG, "-O1", *arch, "-ffp-contract=off", "-std=c11", cpath, "-lm", "-o", cl_bin]
        if use_ubsan:
            cl_cmd[2:2] = ["-fsanitize=undefined", *ubsan_stops(m32)]
        try:
            r = subprocess.run(cl_cmd, env=ENV, capture_output=True, text=True, timeout=compile_timeout)
        except subprocess.TimeoutExpired:
            return (seed, "GEN_CLANG_TIMEOUT", "reference compilation timed out", src)
        if r.returncode != 0:
            wrong = [line for line in r.stderr.splitlines() if "error" in line or "cannot find" in line]
            return (seed, "GEN_CLANG_FAIL", "\n".join(wrong or [r.stderr])[:400], src)

        try:
            r_cl = subprocess.run([cl_bin], env=ENV, capture_output=True, text=True, timeout=5)
        except subprocess.TimeoutExpired:
            return (seed, "GEN_TIMEOUT", "clang bin timed out", src)
        if r_cl.returncode != 0:
            return (seed, "GEN_UBSAN_FAIL", r_cl.stderr[:400], src)
        ref_out = r_cl.stdout.strip()
        ref_fma = None

        # 2. Check every stogir-c build against the same reference.
        for opt in ("-O0", "-O1", "-O2", "-O3", "-Os", "-Oz"):
            out_bin = os.path.join(tmp, opt[1:])
            try:
                r_cc = subprocess.run(
                    [STOGIR, opt, *arch, cpath, "-lm", "-o", out_bin],
                    env=ENV, capture_output=True, text=True, timeout=compile_timeout,
                )
            except subprocess.TimeoutExpired:
                if fail_dir:
                    os.makedirs(fail_dir, exist_ok=True)
                    shutil.copyfile(cpath, os.path.join(fail_dir, f"fail_{seed}_{opt[1:]}.c"))
                return (seed, f"STOGIR_{opt}_COMPILE_TIMEOUT", "compilation timed out", src)
            if r_cc.returncode != 0:
                if fail_dir:
                    os.makedirs(fail_dir, exist_ok=True)
                    shutil.copyfile(cpath, os.path.join(fail_dir, f"fail_{seed}_{opt[1:]}.c"))
                return (seed, f"STOGIR_{opt}_COMPILE_FAIL", f"rc={r_cc.returncode} {r_cc.stderr[:400]}", src)

            try:
                r_run = subprocess.run([out_bin], env=ENV, capture_output=True, text=True, timeout=5)
            except subprocess.TimeoutExpired:
                if fail_dir:
                    os.makedirs(fail_dir, exist_ok=True)
                    shutil.copyfile(cpath, os.path.join(fail_dir, f"fail_{seed}_{opt[1:]}.c"))
                return (seed, f"STOGIR_{opt}_TIMEOUT", "execution timed out", src)

            if r_run.returncode != 0:
                if fail_dir:
                    os.makedirs(fail_dir, exist_ok=True)
                    shutil.copyfile(cpath, os.path.join(fail_dir, f"fail_{seed}_{opt[1:]}.c"))
                return (seed, f"STOGIR_{opt}_CRASH", f"rc={r_run.returncode} {r_run.stderr[:300]}", src)

            got = r_run.stdout.strip()
            if got != ref_out:
                # At optimized levels, C11 §6.5p8 allows FMA contraction (fmadd/fmsub); check against clang -ffp-contract=on.
                if opt != "-O0":
                    if ref_fma is None:
                        cl_fma = os.path.join(tmp, "cl_fma")
                        try:
                            subprocess.run([CLANG, "-O2", *arch, "-ffp-contract=on", "-std=c11", cpath, "-lm", "-o", cl_fma],
                                           env=ENV, capture_output=True, text=True, timeout=compile_timeout, check=True)
                            ref_fma = subprocess.run([cl_fma], env=ENV, capture_output=True, text=True,
                                                     timeout=5, check=True).stdout.strip()
                        except (subprocess.TimeoutExpired, subprocess.CalledProcessError):
                            # Keep the original mismatch if the second reference failed.
                            ref_fma = None
                    if got == ref_fma:
                        continue
                if fail_dir:
                    os.makedirs(fail_dir, exist_ok=True)
                    shutil.copyfile(cpath, os.path.join(fail_dir, f"fail_{seed}_{opt[1:]}.c"))
                return (seed, f"STOGIR_{opt}_MISMATCH", f"clang={ref_out} stogir({opt})={got}", src)

    return (seed, "PASS", ref_out, None)


def main():
    ap = argparse.ArgumentParser(description="UB-free C11 differential fuzzer for stogir-cc")
    ap.add_argument("-n", "--count", type=int, default=200, help="number of random C programs")
    ap.add_argument("-s", "--start-seed", type=int, default=1, help="starting seed")
    ap.add_argument("-j", "--jobs", type=int, default=8, help="parallel workers")
    ap.add_argument("--m32", action="store_true", help="build and run both compilers for i386")
    ap.add_argument("--no-ubsan", action="store_true", help="disable Clang UBSan check")
    ap.add_argument("--fail-dir", default="/tmp/stogir-fuzz-fails", help="directory to save failing .c files")
    ap.add_argument("--compile-timeout", type=int, default=30, help="seconds per compiler invocation")
    ap.add_argument("--progress", type=int, default=0, help="report progress every N completed cases")
    args = ap.parse_args()
    if args.compile_timeout < 1 or args.progress < 0 or args.jobs < 1 or args.count < 1:
        ap.error("expected positive count, jobs and timeout, and nonnegative progress interval")

    t0 = time.perf_counter()
    passed = 0
    gen_errs = 0
    fails = []

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futs = [
            ex.submit(test_seed, args.start_seed + i, args.fail_dir, not args.no_ubsan, args.compile_timeout, args.m32)
            for i in range(args.count)
        ]
        for done, fut in enumerate(concurrent.futures.as_completed(futs), 1):
            seed, status, detail, _ = fut.result()
            if status == "PASS":
                passed += 1
            elif status.startswith("GEN_"):
                gen_errs += 1
                print(f"[GEN-ERR] seed={seed} {status}: {detail}", flush=True)
            else:
                fails.append((seed, status, detail))
                print(f"[FAIL]    seed={seed} {status}: {detail}", flush=True)

            if args.progress and done % args.progress == 0:
                print(f"{done}/{args.count} complete, {passed} passed, {len(fails)} failures, "
                      f"{gen_errs} reference errors", flush=True)

    dt = time.perf_counter() - t0
    rate = args.count / dt if dt > 0 else 0
    print(f"\nFuzz summary: {passed}/{args.count} passed, {len(fails)} compiler failures, {gen_errs} generator/UBSan issues in {dt:.2f}s ({rate:.1f} programs/s)")
    if fails:
        print(f"Failing reproducers saved under: {args.fail_dir}")
        sys.exit(1)
    if gen_errs:
        if passed * 10 < args.count:
            print(f"FAIL: next to nothing was tested: Clang gave no answer to {gen_errs} of {args.count} programs")
        sys.exit(2)


if __name__ == "__main__":
    main()
