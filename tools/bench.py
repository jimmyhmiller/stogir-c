#!/usr/bin/env python3
"""Performance & compile-time benchmarks: stogir-cc vs GCC 15.2 vs Apple Clang."""
import os
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STOGIR_CC = os.path.join(ROOT, "out", "bin", "stogir-cc")
GCC = "/opt/homebrew/bin/gcc-15"
CLANG = "/usr/bin/clang"
ENV = dict(os.environ)
ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")

BENCHMARKS = {
    "fib_rec": r"""
#include <stdio.h>
#include <stdint.h>
static int64_t fib(int64_t n) {
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}
int main(void) {
    volatile int64_t n = 38;
    int64_t r = fib(n);
    printf("%lld\n", (long long)r);
    return 0;
}
""",
    "sieve": r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
int main(void) {
    const int N = 10000000;
    uint8_t *is_comp = (uint8_t *)calloc((size_t)N + 1, 1);
    for (int i = 2; (int64_t)i * i <= N; i++) {
        if (!is_comp[i]) {
            for (int j = i * i; j <= N; j += i) {
                is_comp[j] = 1;
            }
        }
    }
    int count = 0;
    for (int i = 2; i <= N; i++) {
        if (!is_comp[i]) count++;
    }
    printf("%d\n", count);
    free(is_comp);
    return 0;
}
""",
    "matmul": r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
int main(void) {
    const int N = 320;
    double *A = (double *)malloc((size_t)N * N * sizeof(double));
    double *B = (double *)malloc((size_t)N * N * sizeof(double));
    double *C = (double *)calloc((size_t)N * N, sizeof(double));
    for (int i = 0; i < N * N; i++) {
        A[i] = (double)((i * 131 + 17) % 97) * 0.01;
        B[i] = (double)((i * 73 + 29) % 89) * 0.01;
    }
    for (int i = 0; i < N; i++) {
        for (int k = 0; k < N; k++) {
            double aik = A[i * N + k];
            double *ci = C + i * N;
            double *bk = B + k * N;
            for (int j = 0; j < N; j++) {
                ci[j] += aik * bk[j];
            }
        }
    }
    double sum = 0.0;
    for (int i = 0; i < N * N; i++) sum += C[i];
    printf("%.4f\n", sum);
    free(A); free(B); free(C);
    return 0;
}
""",
    "nbody": r"""
#include <stdio.h>
#include <math.h>
#define PI 3.141592653589793
#define SOLAR_MASS (4 * PI * PI)
#define DAYS_PER_YEAR 365.24

struct body {
    double x, y, z;
    double vx, vy, vz;
    double mass;
};

static void advance(int nb, struct body *b, double dt) {
    for (int i = 0; i < nb; i++) {
        struct body *bi = &b[i];
        for (int j = i + 1; j < nb; j++) {
            struct body *bj = &b[j];
            double dx = bi->x - bj->x;
            double dy = bi->y - bj->y;
            double dz = bi->z - bj->z;
            double d2 = dx * dx + dy * dy + dz * dz;
            double dist = sqrt(d2);
            double mag = dt / (d2 * dist);
            bi->vx -= dx * bj->mass * mag;
            bi->vy -= dy * bj->mass * mag;
            bi->vz -= dz * bj->mass * mag;
            bj->vx += dx * bi->mass * mag;
            bj->vy += dy * bi->mass * mag;
            bj->vz += dz * bi->mass * mag;
        }
    }
    for (int i = 0; i < nb; i++) {
        b[i].x += dt * b[i].vx;
        b[i].y += dt * b[i].vy;
        b[i].z += dt * b[i].vz;
    }
}

static double energy(int nb, struct body *b) {
    double e = 0.0;
    for (int i = 0; i < nb; i++) {
        e += 0.5 * b[i].mass * (b[i].vx * b[i].vx + b[i].vy * b[i].vy + b[i].vz * b[i].vz);
        for (int j = i + 1; j < nb; j++) {
            double dx = b[i].x - b[j].x;
            double dy = b[i].y - b[j].y;
            double dz = b[i].z - b[j].z;
            e -= (b[i].mass * b[j].mass) / sqrt(dx * dx + dy * dy + dz * dz);
        }
    }
    return e;
}

int main(void) {
    struct body bodies[5] = {
        { 0, 0, 0, 0, 0, 0, SOLAR_MASS },
        { 4.84143144246472090e+00, -1.16032004402742839e+00, -1.03622044471123109e-01,
          1.66007664274403694e-03 * DAYS_PER_YEAR, 7.69901118419740425e-03 * DAYS_PER_YEAR, -6.90460016972063023e-05 * DAYS_PER_YEAR,
          9.54791938424326609e-04 * SOLAR_MASS },
        { 8.34336671824457987e+00, 4.12479856412430479e+00, -4.03523417114321381e-01,
         -2.76742510726862411e-03 * DAYS_PER_YEAR, 4.99852801234917238e-03 * DAYS_PER_YEAR, 2.30417297573763929e-05 * DAYS_PER_YEAR,
          2.85885980666130812e-04 * SOLAR_MASS },
        { 1.28943695621391310e+01, -1.51111514016986312e+01, -2.23307578892655734e-01,
          2.96460137564761618e-03 * DAYS_PER_YEAR, 2.37847173959480950e-03 * DAYS_PER_YEAR, -2.96589568540237556e-05 * DAYS_PER_YEAR,
          4.36624404335156298e-05 * SOLAR_MASS },
        { 1.53796971148509165e+01, -2.59193146099879641e+01, 1.79258772950371181e-01,
          2.68067772490389322e-03 * DAYS_PER_YEAR, 1.62824170038242295e-03 * DAYS_PER_YEAR, -9.51592254519715870e-05 * DAYS_PER_YEAR,
          5.15138902046611451e-05 * SOLAR_MASS }
    };
    double px = 0, py = 0, pz = 0;
    for (int i = 0; i < 5; i++) {
        px += bodies[i].vx * bodies[i].mass;
        py += bodies[i].vy * bodies[i].mass;
        pz += bodies[i].vz * bodies[i].mass;
    }
    bodies[0].vx = -px / SOLAR_MASS;
    bodies[0].vy = -py / SOLAR_MASS;
    bodies[0].vz = -pz / SOLAR_MASS;
    for (int i = 0; i < 3000000; i++) advance(5, bodies, 0.01);
    printf("%.9f\n", energy(5, bodies));
    return 0;
}
""",
    "qsort_int": r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static void qsort_i64(int64_t *a, int lo, int hi) {
    while (lo < hi) {
        int64_t pivot = a[lo + ((hi - lo) >> 1)];
        int i = lo, j = hi;
        while (i <= j) {
            while (a[i] < pivot) i++;
            while (a[j] > pivot) j--;
            if (i <= j) {
                int64_t tmp = a[i]; a[i] = a[j]; a[j] = tmp;
                i++; j--;
            }
        }
        if (j - lo < hi - i) {
            if (lo < j) qsort_i64(a, lo, j);
            lo = i;
        } else {
            if (i < hi) qsort_i64(a, i, hi);
            hi = j;
        }
    }
}

int main(void) {
    const int N = 1000000;
    int64_t *a = (int64_t *)malloc((size_t)N * sizeof(int64_t));
    uint64_t s = 0x9e3779b97f4a7c15ULL;
    for (int i = 0; i < N; i++) {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        a[i] = (int64_t)(s * 0x2545F4914F6CDD1DULL);
    }
    qsort_i64(a, 0, N - 1);
    int ok = 1;
    for (int i = 1; i < N; i++) if (a[i - 1] > a[i]) { ok = 0; break; }
    printf("%d %lld %lld\n", ok, (long long)a[0], (long long)a[N - 1]);
    free(a);
    return 0;
}
""",
    "sha256": r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha256_block(uint32_t h[8], const uint8_t *blk) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)blk[i*4] << 24) | ((uint32_t)blk[i*4+1] << 16)
             | ((uint32_t)blk[i*4+2] << 8) | (uint32_t)blk[i*4+3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
        uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = hh + S1 + ch + K[i] + w[i];
        uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

int main(void) {
    const size_t N = 16 * 1024 * 1024;
    uint8_t *buf = (uint8_t *)malloc(N);
    for (size_t i = 0; i < N; i++) buf[i] = (uint8_t)((i * 31 + 7) & 0xff);
    uint32_t h[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };
    for (size_t off = 0; off < N; off += 64) {
        sha256_block(h, buf + off);
    }
    printf("%08x%08x\n", h[0], h[7]);
    free(buf);
    return 0;
}
""",
    "bintree": r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef struct Node {
    struct Node *left;
    struct Node *right;
    int64_t val;
} Node;

static Node *make_tree(int depth, int64_t v) {
    Node *n = (Node *)malloc(sizeof(Node));
    n->val = v;
    if (depth > 0) {
        n->left = make_tree(depth - 1, v * 2 - 1);
        n->right = make_tree(depth - 1, v * 2 + 1);
    } else {
        n->left = NULL;
        n->right = NULL;
    }
    return n;
}

static int64_t check_tree(Node *n) {
    if (!n->left) return n->val;
    return n->val + check_tree(n->left) - check_tree(n->right);
}

static void free_tree(Node *n) {
    if (n->left) { free_tree(n->left); free_tree(n->right); }
    free(n);
}

int main(void) {
    int64_t total = 0;
    for (int iter = 0; iter < 8; iter++) {
        Node *root = make_tree(16, iter + 1);
        total += check_tree(root);
        free_tree(root);
    }
    printf("%lld\n", (long long)total);
    return 0;
}
""",
}

COMPILERS = [
    ("stogir -O0", [STOGIR_CC, "-O0"]),
    ("stogir -O2", [STOGIR_CC, "-O2"]),
    ("gcc15 -O0",  [GCC, "-std=c11", "-O0"]),
    ("gcc15 -O2",  [GCC, "-std=c11", "-O2"]),
    ("clang -O2",  [CLANG, "-std=c11", "-O2"]),
]


def bench_runtime():
    print("=== RUNTIME BENCHMARKS (median of 5 runs, milliseconds) ===")
    header = f"{'Benchmark':<11} | " + " | ".join(f"{name:>10}" for name, _ in COMPILERS) + " | stogir-O2/gcc-O2 | stogir-O0/gcc-O0"
    print(header)
    print("-" * len(header))
    ratios_o2 = []
    ratios_o0 = []
    with tempfile.TemporaryDirectory() as td:
        for bname, src in BENCHMARKS.items():
            cpath = os.path.join(td, f"{bname}.c")
            with open(cpath, "w") as f:
                f.write(src)
            times = {}
            ref_out = None
            for cname, cmd in COMPILERS:
                exe = os.path.join(td, f"{bname}_{cname.replace(' ', '_')}")
                r = subprocess.run(cmd + [cpath, "-lm", "-o", exe], env=ENV, capture_output=True, text=True)
                if r.returncode != 0:
                    print(f"COMPILE FAILED {bname} / {cname}: {r.stderr}")
                    times[cname] = None
                    continue
                # Warmup + 5 timed runs
                out = subprocess.run([exe], env=ENV, capture_output=True, text=True, check=True).stdout.strip()
                if ref_out is None:
                    ref_out = out
                elif out != ref_out:
                    print(f"OUTPUT MISMATCH {bname} / {cname}: got {out!r}, expected {ref_out!r}")
                samples = []
                for _ in range(5):
                    t0 = time.perf_counter()
                    subprocess.run([exe], env=ENV, capture_output=True, check=True)
                    samples.append((time.perf_counter() - t0) * 1000.0)
                times[cname] = statistics.median(samples)

            row = f"{bname:<11} | " + " | ".join(
                f"{times[cname]:>8.1f}ms" if times[cname] is not None else f"{'FAIL':>10}"
                for cname, _ in COMPILERS
            )
            r2 = times["stogir -O2"] / times["gcc15 -O2"] if times["stogir -O2"] and times["gcc15 -O2"] else 0
            r0 = times["stogir -O0"] / times["gcc15 -O0"] if times["stogir -O0"] and times["gcc15 -O0"] else 0
            if r2: ratios_o2.append(r2)
            if r0: ratios_o0.append(r0)
            row += f" | {r2:>15.2f}x | {r0:>15.2f}x"
            print(row)

    gmean_o2 = 1.0
    for x in ratios_o2: gmean_o2 *= x
    gmean_o2 **= (1.0 / len(ratios_o2))
    gmean_o0 = 1.0
    for x in ratios_o0: gmean_o0 *= x
    gmean_o0 **= (1.0 / len(ratios_o0))
    print("-" * len(header))
    print(f"Geomean slowdown vs GCC 15.2:  stogir -O2 = {gmean_o2:.2f}x   |   stogir -O0 = {gmean_o0:.2f}x\n")


def bench_compile_time():
    cpy_root = "/tmp/cpython"
    cpy_build = "/tmp/cpython-build"
    if not (os.path.isdir(cpy_root) and os.path.isdir(cpy_build)):
        return
    files = [
        ("Objects/dictobject.c", f"{cpy_root}/Objects/dictobject.c"),
        ("Objects/typeobject.c", f"{cpy_root}/Objects/typeobject.c"),
        ("Objects/unicodeobject.c", f"{cpy_root}/Objects/unicodeobject.c"),
        ("Python/ceval.c", f"{cpy_root}/Python/ceval.c"),
    ]
    inc_flags = [
        "-DPy_BUILD_CORE",
        f"-I{cpy_root}/Include/internal",
        f"-I{cpy_root}/Objects",
        f"-I{cpy_root}/Include",
        f"-I{cpy_root}/Python",
        f"-I{cpy_build}",
    ]
    print("=== COMPILE-TIME BENCHMARKS ON REAL CPYTHON FILES (median of 3 runs, milliseconds) ===")
    header = f"{'File':<25} | " + " | ".join(f"{name:>10}" for name, _ in COMPILERS) + " | stogir-O0/gcc-O0 | stogir-O2/gcc-O2"
    print(header)
    print("-" * len(header))
    with tempfile.TemporaryDirectory() as td:
        for label, fpath in files:
            times = {}
            for cname, cmd in COMPILERS:
                obj = os.path.join(td, f"out_{cname.replace(' ', '_')}.o")
                samples = []
                ok = True
                for _ in range(3):
                    t0 = time.perf_counter()
                    r = subprocess.run(cmd + ["-c"] + inc_flags + [fpath, "-o", obj], env=ENV, capture_output=True, text=True)
                    dt = (time.perf_counter() - t0) * 1000.0
                    if r.returncode != 0:
                        ok = False
                        break
                    samples.append(dt)
                times[cname] = statistics.median(samples) if ok else None
            row = f"{label:<25} | " + " | ".join(
                f"{times[cname]:>8.1f}ms" if times[cname] is not None else f"{'FAIL':>10}"
                for cname, _ in COMPILERS
            )
            r0 = times["stogir -O0"] / times["gcc15 -O0"] if times["stogir -O0"] and times["gcc15 -O0"] else 0
            r2 = times["stogir -O2"] / times["gcc15 -O2"] if times["stogir -O2"] and times["gcc15 -O2"] else 0
            row += f" | {r0:>15.2f}x | {r2:>15.2f}x"
            print(row)


if __name__ == "__main__":
    bench_runtime()
    bench_compile_time()
