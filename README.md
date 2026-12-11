# stogir-c

A standalone, standards-compliant ISO C11/C17 (+ pragmatic GNU extensions) C compiler built with a declarative metaprogram architecture, targeting [`coil-stogir-declarative`](../coil-stogir-declarative) (`native-backend`, supporting both `-O0/-O1` direct CIR lowering and `-O2/-O3` optimizing Sea-of-Nodes codegen, Mach-O arm64 macOS & ELF64 x86-64 Linux).

## Architecture

All C compiler logic lives in declarative sources under `src/` (zero `.coil` files in `src/`):

- **`src/spec/c11.cspec` (`.cspec`)**: Declarative C11/C17 + GNU keyword role tables, binary operator precedence/opcode table, LP64 target models, and predefined macros (`arm64-apple-darwin`, `x86_64-unknown-linux-gnu`).
- **`src/pp/lex.loom` & `src/pp/pp.loom`**: Translation phases 1–4 — trigraphs, CRLF, backslash-newline splicing, comments, pp-numbers, wide/UTF-8 string/char literals, digraphs, object/function/variadic macros, Prosser hide-set recursion prevention, `#` stringification, `##` pasting, `#include`/`#include_next` (+ macOS `.framework/Headers`), `#pragma once`/`#pragma pack`, `_Pragma`, `#if`/`#elif` 64-bit signed/unsigned constant evaluator (`defined`, `__has_include*`, `__has_builtin`, `__has_attribute`, `__has_feature`).
- **`src/check/types.loom`**: C11 type system, qualifiers, tag table (`struct`/`union`/`enum`).
- **`src/check/conv.logic` (`.logic`)**: Declarative relations for C11 integer conversion ranks, integer promotions, usual arithmetic conversions, array/function decay, and type compatibility.
- **`src/check/abi.logic` (`.logic`)**: Declarative Apple AAPCS64 (HFA, Word, Pair, Indirect, Wide) & System V AMD64 (eightbyte INTEGER/SSE merging, Memory/byval) ABI classification.
- **`src/check/layout.loom` & `src/check/const.loom`**: Struct/union/bitfield layout (`#pragma pack`, `packed`, `aligned`, `_Alignas`, anonymous structs/unions, flexible array members) and compile-time integer/floating/address constant evaluator.
- **`src/parse/ast.loom` & `src/parse/parse.loom`**: Typedef-aware C11/C17 + GNU parser & semantic analyzer (nested & K&R declarators, designated & brace-elided initializers, compound literals, `_Generic`, `_Static_assert`, `_Alignof`/`_Alignas`, `_Atomic`, `_Thread_local`/`__thread`, VLAs, GNU `&&label`/`goto *`, `typeof`, statement expressions, `__attribute__`, `__asm__` symbol labels, C11/GNU/legacy atomics & builtins).
- **`src/lower/cir.loom`**: Lowering to `native.cir` + `native.asm` (scalars, IEEE-754 floats, `__int128`, bitfields, structs/unions, C ABI calls/returns/variadics, `switch`, computed gotos, thread-local storage, atomics, builtins, static data & relocations).
- **`src/driver/driver.loom`**: Autoconf/Makefile-compatible CLI driver (`-c`, `-E`, `-o`, `-O0..-O3`, `-I`, `-isystem`, `-isysroot`, `-D`, `-U`, `-include`, `-target`, `-fvisibility=`, `-MD`/`-MF`/`-MT`/`-MP`, `-bundle`, `-dynamiclib`, `-framework`, `-Wl,`, etc.).

Under `compiler/`:
- `compiler/dsls/`: Self-contained declarative DSL readers (`langkit`, `expr`, `loom`, `logic`, `cspec`).
- `compiler/boot/main.coil`: 3-line Coil entry point delegating to `c.driver::run`.
- `compiler/bridge/backend.coil` & `compiler/bridge/obj.coil`: Thin FFI bridge to `coil-stogir-declarative` plus Mach-O arm64 and ELF64 x86-64 object file emitters.

Under `include/`:
- Freestanding C11/C17 headers (`stddef.h`, `stdbool.h`, `stdarg.h`, `stdint.h`, `limits.h`, `float.h`, `stdalign.h`, `stdnoreturn.h`, `iso646.h`, `stdatomic.h`).

## Build & Usage

It builds and runs on macOS (AArch64) and on Linux (x86-64), with
`../coil-stogir-declarative` checked out beside it. With no `-target`, it
compiles for the machine it runs on and uses that system's headers and
linker. On Debian or Ubuntu that includes `/usr/include/x86_64-linux-gnu`.

```bash
# Build optimized compiler binary -> out/bin/stogir-cc
# (on Linux: COIL=/path/to/coil ./tools/build.sh)
./tools/build.sh --release

# Compile & link a C program
./out/bin/stogir-cc -O2 hello.c -o hello

# Preprocess only
./out/bin/stogir-cc -E hello.c

# Cross-emit an x86-64 Linux ELF64 object file from macOS, with a copy of the
# target's headers under SYSROOT/usr/include
./out/bin/stogir-cc -O2 -target x86_64-unknown-linux-gnu -isysroot SYSROOT -c hello.c -o hello.o
```

The compiler finds its own headers in `include/` from where its executable
really is (`out/bin/stogir-cc`, symlinks followed), so it can be run from
`PATH`; without them it stops with an error.

Atomic objects of 1, 2, 4 or 8 bytes are done inline. Other sizes (`long
double` on x86-64, `__int128`, most records) go through the generic `__atomic_*`
routines: macOS has them in libSystem, and on Linux they are in libatomic, so
link with `-latomic`, as GCC needs.

Object files, archives, `-l` and `-Wl,` reach the linker in the order given,
as GCC passes them (`-Wl,--whole-archive x.a -Wl,--no-whole-archive` works). A
`.s` or `.S` input goes to the system's assembler through its `cc`, with the
preprocessor flags; that works only for the machine the compiler runs on.
Symbol visibility follows GCC: `-fvisibility=`, `__attribute__((visibility))`
on any declaration of a symbol (its first one counts), and `#pragma GCC
visibility push/pop`. There is no debug information: `-g` is accepted and does
nothing, so a debugger sees functions and globals but no lines or locals.

`tools/test.py` and `tools/fuzz.py` compare against `clang` from `PATH`, or
whatever `CLANG` names. The fuzzer needs a clang with the UBSan runtime. A
test Clang gets wrong carries a `// clang-wrong:` line saying why, and is
compared with the `.expected` file beside it instead; `// link-linux:` names the
libraries a test needs on Linux.

## Verification

- **Differential C11/C17 test suite** (`python3 tools/test.py`, diffed against Clang at `-O0` and `-O2`): **29/29 passing** on macOS and on x86-64 Linux, including bidirectional Clang↔`stogir-cc` C ABI cross-linking, multi-TU linking, real macOS SDK headers, and x86-64 ELF64 object verification.
- **UB-free differential C11 fuzzer** (`python3 tools/fuzz.py`, diffed against Apple Clang 21 + UBSan at `-O0` and `-O2`): **3,000/3,000 seeds passing** (9,000 compiles + executions, 0 compiler failures, 0 UBSan issues), covering register spills, 6 KB stack frames, odd-sized/HFA structs, 64-bit word-crossing bitfields, `_Bool`/FP casts, 64-bit switches, VLAs, `__int128`, atomics, `setjmp`/`longjmp`, computed gotos, statement expressions, and `-O2` loop/inlining edge cases.
- **Native C suite** (`../coil-c/tests/c/native/*.c`): **17/17 passing** at `-O0` and `-O2`.
- **Real-world C projects**:
  - **cJSON**: passes at `-O0` and `-O2`.
  - **LZ4** (8 MB round-trip compression): passes at `-O0` and `-O2`.
  - **QuickJS** (~70k LOC): compiles in ~3s at `-O0`, links, and runs JavaScript.
  - **CPython 3.12.8**: full `./configure && make -j8` succeeds end-to-end (**106/106 built modules — 31 built-in + 75 shared `.so` extensions, 0 failed on import**), passing **24/24** official CPython regression suites (**5,729 tests**, 0 failures) at `-O0`, and building cleanly at **`-O2`** (`make -j8 python.exe` in **4.74s** vs **6.70s** Apple Clang 21 / **12.40s** GCC 15.2; passing **16/16** core suites / **2,793 tests** in 15s).
  - **CPython 3.12.8 on x86-64 Linux** (native, `-O2`): builds the same 76 extension modules as GCC 13 and exports the same API; the full regression suite runs the same 41,907 tests with the same failures as the GCC build on that host (environment: multiprocessing, signals, sockets, threads), plus `test_gdb.test_pretty_print`, which needs debug information.
- **Benchmarks** (`python3 tools/bench.py` & `python3 tools/bench_cpython.py` vs GNU GCC 15.2.0 & Apple Clang 21 on arm64):
  - C microbenchmark runtime geomean: **1.28×** of GCC 15.2 `-O2` (**1.19×** of Apple Clang 21 `-O2` — beating Clang on `fib_rec` at 114 ms vs 116 ms, 1.04× on `qsort_int`, 1.06× on `sha256`, 1.08× on `bintree`, 1.14× on `nbody`, 1.31× scalar vs NEON SIMD on `matmul`, 1.44× on `sieve`).
  - CPython 3.12.8 runtime geomean (9 workloads, apples-to-apples `-O2`, no PGO/LTO): **1.15×** of Apple Clang 21 `-O2` (**1.24×** of GCC 15.2 `-O2`, beating Clang 1.9× on `bigint_arith`).
  - Full CPython 3.12.8 compile time (all 256 common C translation units, `-j8`): **2.65s** wall / **20.67s** CPU at `-O2` (**2.32s** / **18.08s** at `-O0`) — **2.12× faster than Apple Clang 21 `-O2`** (5.63s / 44.55s), **faster at `-O2` than Clang 21 at `-O0`** (2.73s / 21.35s), and **5.10× faster than GNU GCC 15.2 `-O2`** (13.51s / 106.23s).
