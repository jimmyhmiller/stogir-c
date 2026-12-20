# stogir-c

A standalone C11/C17 compiler with GNU extensions, targeting [`coil-stogir-declarative`](../coil-stogir-declarative) (`-O0/-O1` direct CIR lowering and `-O2/-O3` optimizing Sea-of-Nodes codegen on arm64 macOS, arm64 Linux and x86-64 Linux). Linux x86 also has an ILP32 emitter for `-m32` and `-m16`.

See [Building and testing Linux](LINUX.md) for kernel configurations, QEMU smoke tests, limitations, and reproducible comparisons with Clang.

On Linux x86, GNU `__seg_fs` and `__seg_gs` pointers hold offsets relative
to the specified segment. The compiler applies the segment to reads, writes
and inline assembly memory operands. Pointer arithmetic operates on offsets.
Implicit conversions between address spaces are diagnosed. Atomic accesses
and builtins requiring a generic pointer need ordinary addresses.
The [performance evaluation](EVALUATION.md) separates compilation speed,
generated C performance and the cost of running a Stogir-built compiler.
Start with the [small C cases](EXPERIMENTS.md#small-c-cases) to compare
local returns, indexed loads, shifts, comparisons, byte decoding, sums
and dispatch without building an interpreter.
The [performance experiments](EXPERIMENTS.md) also include a replayable loop
corpus, SQLite function swaps, CPython object swaps, per-function pass
controls and host profiles.

## Architecture

All C compiler logic lives in declarative sources under `src/` (zero `.coil` files in `src/`):

- **`src/spec/c11.cspec` (`.cspec`)**: Declarative C11/C17 + GNU keyword role tables, binary operator precedence/opcode table, LP64 target models, and predefined macros (`arm64-apple-darwin`, `aarch64-unknown-linux-gnu`, `x86_64-unknown-linux-gnu`).
- **`src/pp/lex.loom` & `src/pp/pp.loom`**: Translation phases 1–4 — trigraphs, CRLF, backslash-newline splicing, comments, pp-numbers, wide/UTF-8 string/char literals, digraphs, object/function/variadic macros, Prosser hide-set recursion prevention, `#` stringification, `##` pasting, `#include`/`#include_next` (+ macOS `.framework/Headers`), `#pragma once`/`#pragma pack`, `_Pragma`, `#if`/`#elif` 64-bit signed/unsigned constant evaluator (`defined`, `__has_include*`, `__has_builtin`, `__has_attribute`, `__has_feature`).
- **`src/check/types.loom`**: C11 type system, qualifiers, tag table (`struct`/`union`/`enum`).
- **`src/check/conv.logic` (`.logic`)**: Declarative relations for C11 integer conversion ranks, integer promotions, usual arithmetic conversions, array/function decay, and type compatibility.
- **`src/check/abi.logic` (`.logic`)**: Declarative Apple AAPCS64 (HFA, Word, Pair, Indirect, Wide) & System V AMD64 (eightbyte INTEGER/SSE merging, Memory/byval) ABI classification.
- **`src/check/layout.loom` & `src/check/const.loom`**: Struct/union/bitfield layout (`#pragma pack`, `packed`, `aligned`, `_Alignas`, anonymous structs/unions, flexible array members) and compile-time integer/floating/address constant evaluator.
- **`src/parse/ast.loom` & `src/parse/parse.loom`**: Typedef-aware C11/C17 + GNU parser & semantic analyzer (nested & K&R declarators, designated & brace-elided initializers, compound literals, `_Generic`, `_Static_assert`, `_Alignof`/`_Alignas`, `_Atomic`, `_Thread_local`/`__thread`, VLAs, GNU `&&label`/`goto *`, `typeof`, statement expressions, `__attribute__`, `__asm__` symbol labels, C11/GNU/legacy atomics & builtins).
- **`src/lower/cir.loom`**: Lowering to `native.cir` + `native.asm` (scalars, IEEE-754 floats, `__int128`, bitfields, structs/unions, C ABI calls/returns/variadics, `switch`, computed gotos, thread-local storage, atomics, builtins, static data & relocations).
- **`src/lower/gas.loom` & `src/lower/ia32.loom`** handle GNU assembly, including inline assembly, symbolic relocations, i386, and the real-mode boot code. The compiler selects instructions and the system assembler resolves assembly syntax and layout.
- **`src/driver/driver.loom`**: Autoconf/Makefile-compatible CLI driver (`-c`, `-E`, `-o`, `-O0..-O3`, `-I`, `-isystem`, `-isysroot`, `-D`, `-U`, `-include`, `-target`, `-fvisibility=`, `-MD`/`-MF`/`-MT`/`-MP`, `-bundle`, `-dynamiclib`, `-framework`, `-Wl,`, etc.).

Under `compiler/`:
- `compiler/dsls/`: Self-contained declarative DSL readers (`langkit`, `expr`, `loom`, `logic`, `cspec`).
- `compiler/boot/main.coil`: 3-line Coil entry point delegating to `c.driver::run`.
- `compiler/bridge/backend.coil` & `compiler/bridge/obj.coil`: Thin FFI bridge to `coil-stogir-declarative` plus Mach-O arm64 and ELF64 arm64 and x86-64 object file emitters.

Under `include/`:
- Freestanding C11/C17 headers (`stddef.h`, `stdbool.h`, `stdarg.h`, `stdint.h`, `limits.h`, `float.h`, `stdalign.h`, `stdnoreturn.h`, `iso646.h`, `stdatomic.h`).

## Build & Usage

It builds and runs on macOS (AArch64) and on Linux (x86-64), with
`../coil-stogir-declarative` checked out beside it. With no `-target`, it
compiles for the machine it runs on and uses that system's headers and
linker. On Debian or Ubuntu that includes `/usr/include/x86_64-linux-gnu`.

For constant expressions involving math builtins such as
`__builtin_sqrtf128(2)`, the compiler can load the host's MPFR 4 library
(`libmpfr.so.6` on Linux or `libmpfr.6.dylib` on macOS). If it is unavailable,
calls can still run at runtime, but initializers requiring that evaluation
are rejected. Target programs do not depend on MPFR. Link with `-lm` when
using library math functions. On x86-64 and Linux AArch64, the compiler
implements binary16 arithmetic via binary32 and many binary16 library
functions via binary64. These conversions can affect rounding and exception
flags compared with native half-precision operations.

```bash
# Build optimized compiler binary -> out/bin/stogir-cc
# (on Linux: COIL=/path/to/coil ./tools/build.sh)
./tools/build.sh --release

# Compile & link a C program
./out/bin/stogir-cc -O2 hello.c -o hello

# Preprocess only
./out/bin/stogir-cc -E hello.c

# Print Make prerequisites for the source and its user headers
./out/bin/stogir-cc -MM hello.c

# Compile and write hello.d with a phony target for each included user header
./out/bin/stogir-cc -O2 -c -MMD -MP hello.c -o hello.o

# Cross-emit an x86-64 Linux ELF64 object file from macOS, with a copy of the
# target's headers under SYSROOT/usr/include
./out/bin/stogir-cc -O2 -target x86_64-unknown-linux-gnu -isysroot SYSROOT -c hello.c -o hello.o
```

Use `-M` or `-MD` to include system headers in the dependencies.
`-MF` selects the dependency file. `-MT` supplies a literal Make target
expression and `-MQ` quotes a filename for Make. With `-M` or `-MM`,
`-MG` treats missing includes as generated headers.

The compiler finds its own headers in `include/` from where its executable
really is (`out/bin/stogir-cc`, symlinks followed), so it can be run from
`PATH`; without them it stops with an error.

On 64-bit targets the backend gets the whole translation unit and
inlines in it once it has simplified each function. `-O1` inlines only
functions declared `inline`. `-Os`, `-O2` and `-O3` inline
functions of up to 15, 25 and 60 of its instructions, as counted for the
call. The front end still expands what the backend cannot:
`always_inline` calls, argument packs, and functions whose meaning can
depend on the call, through an asm operand, `__builtin_constant_p`,
`__builtin_object_size` or a call with the GNU `error` attribute. A
function with a stack guard keeps its own frame. For i386 the front end
does all of it, by its own estimates.

A private single-use function can be inlined beyond the usual size
limit. Use `-fno-inline-functions-called-once` to apply
the usual limit to those calls too. Linux requests this when checking
for section mismatches. Both `-fno-inline` and `-fno-inline-functions`
disable discretionary inlining. Eligible `always_inline` calls still
expand. `-O0` and `-fno-inline` also define `__NO_INLINE__`. See the
[inlining experiments](EXPERIMENTS.md#does-the-c-inliner-duplicate-large-bodies)
for the cost model, exclusions and measurements.

With strict aliasing enabled, ordinary scalar member accesses can carry
an exact [record and field certificate](src/lower/access.loom) into CIR.
The forwarding pass uses this only to decide which writes can supply a
particular load. It retains the conservative behavior for byte access,
uncertain casts, unions with overlapping fields, `may_alias`, atomics
and volatile accesses. Use `-fno-strict-aliasing` to disable typed
access assumptions. The separate `restrict` guarantee applies to eligible
parameters of a definition for the duration of that invocation. The
optimizer checks whether a derived pointer could have escaped.

Use `-fno-optimize-sibling-calls` to keep calls in return position and
disable conversion of tail recursion to loops. This is useful for stack
traces. To override an earlier setting use `-foptimize-sibling-calls`.
At `-O2` on x86-64 and Arm64, a void wrapper may jump directly to a
callee that returns a scalar, provided the caller's frame can be released.

Use `-fno-unroll-loops` to turn off the C front end's scalar loop
unrolling. `-fno-vectorize`, `-fno-tree-vectorize` and
`-fno-tree-loop-vectorize` turn off its loop vectorizer. At `-Os` and
`-Oz` both optimizations default to off and the preprocessor defines
`__OPTIMIZE_SIZE__`. Use `-funroll-loops` or `-fvectorize` to enable
them individually. Explicit loop flags take precedence in either order.
Explicit vector operations remain available.

At `-O3` on x86-64 and Arm64, a small loop that still
tests an unchanged integer parameter can move that decision outside
the loop and optimize each arm separately. Use `-fno-unswitch-loops`
to disable this transformation or `-funswitch-loops` to request it at
`-O2`. The loop keeps its original form when moving the test could
introduce a load or a trapping operation on a zero-trip path.

The same targets at `-O3` can keep a repeated update such as
`*out += a[i] * b[i]` in registers. The optimizer checks whether
stores can affect later reads. It can split a sum around an overlap
and use SIMD on either side. A short loop can still use ordered
scalar updates. In matrix products, separate columns can run in
parallel while each floating-point sum retains its evaluation order.
See the [O3 benchmarks](benchmarks/programs/README.md) for comparisons
against a previous compiler, including overlapping inputs and short
intervals.

Atomic objects of 1, 2, 4 or 8 bytes are done inline. Other sizes (`long
double` on x86-64, `__int128`, most records) go through the generic `__atomic_*`
routines: macOS has them in libSystem, and on Linux they are in libatomic, so
link with `-latomic`, as GCC needs.

Object files, archives, `-l` and `-Wl,` reach the linker in the order given,
as GCC passes them (`-Wl,--whole-archive x.a -Wl,--no-whole-archive` works). On Linux,
Stogir preprocesses `.S` inputs and invokes GNU as for both `.s` and `.S`.
For Linux arm64 cross-compilation use `--target=aarch64-linux-gnu` and
the `aarch64-linux-gnu-` binutils. Hosted linking uses aarch64-linux-gnu-gcc
as the linker driver. The [Linux guide](LINUX.md) covers kernel builds,
QEMU boots and `python3 tools/test_arm64.py`.
Symbol visibility follows GCC: `-fvisibility=`, `__attribute__((visibility))`
on any declaration of a symbol (its first one counts), and `#pragma GCC
visibility push/pop`.

On ELF targets ordinary public functions remain callable across shared
library boundaries. For `-fPIC`, the optimizer allows an executable to
override a default-visible definition. Use `-fno-semantic-interposition`
to let it inline small calls to strong definitions in the same file.
`-fPIE` and `-fno-pic` also permit this optimization by default, and so
does a macOS target, where a strong definition binds within its image.
`-fsemantic-interposition` keeps these public calls replaceable. The
last explicit interposition flag wins. Weak calls remain replaceable
in every mode. See the [inlining measurements](EXPERIMENTS.md#does-the-c-inliner-duplicate-large-bodies).

On x86-64, i386 and arm64 Linux, `-g` and `-gdwarf-4` emit DWARF 4.
`-g1` and `-gline-tables-only` request line information. Full debug
information includes types, functions, non-TLS globals and variables with
known locations. Optimized locations and source lines can be incomplete.
Inline call stacks, lexical scopes, macro information and DWARF 5 remain
unsupported. `-g3` currently gives the same information as `-g`.

`tools/test.py` and `tools/fuzz.py` compare against `clang` from `PATH`, or
whatever `CLANG` names. The fuzzer needs a clang with the UBSan runtime. A
test Clang gets wrong carries a `// clang-wrong:` line saying why, and is
compared with the `.expected` file beside it instead; `// link-linux:` names the
libraries a test needs on Linux.

To check the C producer against Stogir's other output targets, build the
release compiler and the sibling CIR command, then run

```sh
./tools/build.sh --release
(cd ../coil-stogir-declarative && mkdir -p out && coil build adapter/cir-cli.coil --release -O1 -o out/cir)
python3 tools/check_outputs.py
```

The test trains a C program, round-trips its measured branch counts
through both CIR syntaxes and checks return values and memory writes at
O0 through O3. It runs native and LLVM objects on the host, then runs
standalone and linked Wasm32 and Wasm64 modules in Node. The example
uses fixed-width words for addresses and requires no target C library in
Wasm. Use Clang, matching LLVM 21 or newer `opt` and `llc`, `wasm-ld`,
`wasm-tools` and Node 24 or newer. Set `STOGIR_CC` and `CIR` to test
specific compiler and CIR command paths.

On x86-64 Linux, run `python3 tools/check_memory.py` with Valgrind installed
to check the compiler for invalid memory accesses and definite leaks during
preprocessing, code generation and multi-file builds. Set `STOGIR_CC` to
check a different build.

## Verification

On x86-64 Linux the current release build passed **120/120** checks in
`tools/test.py`, including hosted i386 tests, packed loop code generation,
kernel relocations and the DWARF/GDB checks. `tools/test_arm64.py` also
passed under QEMU. The [Linux guide](LINUX.md) lists builds completed at
different points in development. The older results below are specific to
their stated systems and revisions.

- **Differential C11/C17 test suite** (`python3 tools/test.py`, diffed against Clang at `-O0` and `-O2`): **29/29 passing** on macOS and on x86-64 Linux, including bidirectional Clang↔`stogir-cc` C ABI cross-linking, multi-TU linking, real macOS SDK headers, and x86-64 ELF64 object verification.
- **UB-free differential C11 fuzzer** (`python3 tools/fuzz.py`, diffed against Apple Clang 21 + UBSan at `-O0` and `-O2`): **3,000/3,000 seeds passing** (9,000 compiles + executions, 0 compiler failures, 0 UBSan issues), covering register spills, 6 KB stack frames, odd-sized/HFA structs, 64-bit word-crossing bitfields, `_Bool`/FP casts, 64-bit switches, VLAs, `__int128`, atomics, `setjmp`/`longjmp`, computed gotos, statement expressions, and `-O2` loop/inlining edge cases.
- **Native C suite** (`../coil-c/tests/c/native/*.c`): **17/17 passing** at `-O0` and `-O2`.
- **Real-world C projects**:
  - **cJSON**: passes at `-O0` and `-O2`.
  - **LZ4** (8 MB round-trip compression): passes at `-O0` and `-O2`.
  - **QuickJS** (~70k LOC): compiles in ~3s at `-O0`, links, and runs JavaScript.
  - **CPython 3.12.8**: full `./configure && make -j8` succeeds end-to-end (**106/106 built modules — 31 built-in + 75 shared `.so` extensions, 0 failed on import**), passing **24/24** official CPython regression suites (**5,729 tests**, 0 failures) at `-O0`, and building cleanly at **`-O2`** (`make -j8 python.exe` in **4.74s** vs **6.70s** Apple Clang 21 / **12.40s** GCC 15.2; passing **16/16** core suites / **2,793 tests** in 15s).
  - **CPython 3.12.8 on x86-64 Linux** built with `-O2 -g` ran 42,143 tests. The GDB pretty-printer test passed. The remaining failing file was `test_socket`, with a VSOCK device error also observed with Clang.
- **Benchmarks** (`python3 tools/bench.py` & `python3 tools/bench_cpython.py` vs GNU GCC 15.2.0 & Apple Clang 21 on arm64):
  - C microbenchmark runtime geomean: **1.28×** of GCC 15.2 `-O2` (**1.19×** of Apple Clang 21 `-O2` — beating Clang on `fib_rec` at 114 ms vs 116 ms, 1.04× on `qsort_int`, 1.06× on `sha256`, 1.08× on `bintree`, 1.14× on `nbody`, 1.31× scalar vs NEON SIMD on `matmul`, 1.44× on `sieve`).
  - CPython 3.12.8 runtime geomean (9 workloads, apples-to-apples `-O2`, no PGO/LTO): **1.15×** of Apple Clang 21 `-O2` (**1.24×** of GCC 15.2 `-O2`, beating Clang 1.9× on `bigint_arith`).
  - Full CPython 3.12.8 compile time (all 256 common C translation units, `-j8`): **2.65s** wall / **20.67s** CPU at `-O2` (**2.32s** / **18.08s** at `-O0`) — **2.12× faster than Apple Clang 21 `-O2`** (5.63s / 44.55s), **faster at `-O2` than Clang 21 at `-O0`** (2.73s / 21.35s), and **5.10× faster than GNU GCC 15.2 `-O2`** (13.51s / 106.23s).
