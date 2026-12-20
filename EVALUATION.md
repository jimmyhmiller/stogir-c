# Where Stogir falls short

Measured on 13 December 2026 on an AMD Ryzen AI Max+ 395 running x86-64
Linux. The release compiler was built with Coil's LLVM backend. It uses
Stogir to generate the C programs below. The direct backend experiments
build the same Coil source with each backend.

This is the initial evaluation at `7819863`. The [follow-up experiments](EXPERIMENTS.md)
measure function swaps in both directions, isolate backend steps and reduce
slow loops. Their results use later revisions.
The [14 December timed run](benchmarks/results-2026-12-14.md) records
the latest compile and runtime results.

**The compiler has a substantial speed advantage on the measured builds.
Runtime parity depends on the workload.** The seven C benchmarks in
`tools/compare.py` averaged 6.10× faster compilation and 1.005× Clang's
runtime over 17 alternating runs. That suite missed large differences in
independent loops and in running the compiler itself.

Compile speedup divides reference time by Stogir time. Runtime ratios divide
Stogir time by reference time. Measurements use medians after warmup unless
specified. CPU affinity reduces noise. Other jobs ran on the machine, and
clock speed, code placement and concurrent load still affect results.

## What the loop experiments established

The entries are CPU milliseconds for 30,000 calls over 4,099 elements.
All variants were interleaved on one CPU for 25 measured repetitions with
the same Clang-built driver. Every checksum matched a separate unoptimized
reference. Both compilers used `-O2`. The last column disables both loop and
SLP vectorization in Clang 20.1.8 while leaving unrolling enabled.

| Workload | Before | Current | Clang | Current / Clang | Clang without SIMD optimization |
| --- | ---: | ---: | ---: | ---: | ---: |
| Unsigned word sum | 26.298 | 5.859 | 5.854 | 1.001× | 24.662 |
| Count words below a constant | 37.804 | 6.497 | 6.309 | 1.030× | 14.920 |
| Shift and XOR words | 43.839 | 44.717 | 12.731 | 3.512× | 37.518 |
| Float update with `size_t` | 25.508 | 7.891 | 7.523 | 1.049× | 25.358 |
| Same update with `int` | 7.350 | 7.985 | 7.495 | 1.065× | 25.362 |
| Dependent hash | 98.782 | 98.798 | 98.572 | 1.002× | 98.447 |

* The C loop recognizer required a widened signed `int`. Changing only the
  float loop's index and bound types made the original compiler use
  `mulps` and `addps`. The new path accepts full-width unsigned unit steps
  with an exclusive bound. It checks the ordering before trusting the
  unsigned difference and preserves the overlap check and scalar tail.
* The existing backend could add and compare packed words. The C frontend
  had no way to recognize these reductions. It now groups unsigned
  additions modulo 2³² into independent lanes. For unsigned comparisons
  it flips the sign bit on both operands, compares signed lanes and
  subtracts the resulting masks. Retired instructions for the count fell
  from 1,230 million to 179 million. In the original scalar loop Stogir
  needed ten instructions per element versus five for Clang with both
  unrolling and vectorization disabled. Other scalar loops can still pay
  this cost.
* The shift and XOR loop still executes scalar shifts. Clang uses packed
  `pslld`, `psrld` and `pxor`. The Stogir vector expression recognizer and
  packed instruction set lack the corresponding shift path. The hashed
  recurrence has to wait for its previous multiply. It takes about 489
  million cycles in both builds despite 984 million retired instructions
  in Stogir versus 339 million in Clang.
* **Placement matters.** Relinking the same objects with 0, 16, 32 and
  48 bytes of padding moved the signed float loop between 36.1 and 39.6
  million cycles with 178.7 million instructions throughout. Both revisions
  took 39.1 million cycles at address 0 modulo 64 and 36.1 million at
  address 16 modulo 64. This accounts for the apparent signed-loop
  regression. For shift and XOR the ranges were 215–248 million cycles
  for Stogir and 45–63 million for Clang. Placement cannot close that gap.

The implementation was in the front end (`src/lower/vector.loom`) and has since
given way to the backend's `vectors.pass`. The [regression test](tests/68_unsigned_streams.c)
covers partial overlaps in both directions, unaligned inputs, tails,
zero-trip loops near the unsigned maximum, accumulator wraparound and
thresholds across the sign bit. It ran on x86-64, i386 and emulated arm64.

## SQLite exercises different code

SQLite 3.47.2 used one common `speedtest1` driver, in-memory databases,
size 10, and verification on every run. Median compilation time over two
`-O2 -fPIC` builds was 1.070 CPU seconds for Stogir and 14.091 for Clang,
a **13.17×** speedup. The SQLite object was byte-identical before and after
the loop changes. All six variants returned the same verification hash.

| Build | CPU ms | User cycles, millions | Instructions, millions |
| --- | ---: | ---: | ---: |
| Stogir | 108.46 | 522.4 | 1,415.9 |
| Clang | 102.11 | 486.1 | 1,318.8 |
| Clang without vectorization | 100.60 | 481.5 | 1,317.0 |
| Clang without unrolling | 100.73 | 480.0 | 1,325.6 |
| Clang without either | 101.81 | 482.7 | 1,322.9 |
| Clang without function inlining | 110.15 | 527.3 | 1,411.8 |

The 19-run comparison puts Stogir 6.2% behind on CPU time. An earlier
19-run comparison under heavier load gave 6.1%. Disabling Clang inlining
closes the gap from the other direction. This alone cannot attribute
the full difference to Stogir's inliner.

In a separate diagnostic copy of SQLite, forcing inlining of eight
frequent helpers saved 11.4 million of the 97.1 million extra instructions.
These included the mutex entry and exit wrappers, two text-conversion
helpers, `out2Prerelease`, `pcacheManageDirtyList`, `sqlite3PagerWrite` and
`fillInCell`. The original source and published baseline were unchanged.

With disassembly restarted at executed addresses after inline data,
the follow-up profile counted 30.7 million extra register extensions, 25.8 million
extra register comparisons, 21.4 million extra stack loads, 13.4 million
extra stack stores and 9.8 million extra calls in the executable. These
counts can offset reductions elsewhere. For example, 29.3 million more
`lea` instructions came with 25.0 million fewer `add` instructions.
Inlining also shifts attribution between callers and callees. The
remaining cycle cost needs controlled tests of instruction selection,
register allocation and inlining separately.

## Linux builds

The [Linux guide](LINUX.md) lists the kernel revisions, configurations,
boot tests and diagnostic failures. An earlier Linux 7.3 x86-64
allmodconfig replay covered 26,013 common target C files. Stogir was
faster on all of them, with a 2.38× ratio of summed median CPU times.
The full replay used two timed pairs per file and ten pinned workers.
The two kernel configurations differed on 58 lines. These figures
exclude host tools, linking and module postprocessing.

Replaying the eight smallest margins exposed noise in the tail.
`tu102.c` initially measured 1.17×. Six new pairs gave 2.26× using
the archived compiler and 2.26× with the pre-loop-change compiler.
`pci-6602.c` consistently returned about 1.35×. Stage timing on the
eight files put a median 89% of Stogir's time in preprocessing and
parsing. For three Zstandard files with large speedups, that share was
22–23%. To widen the minimum margin, profile header processing and parsing.

A final 11-file replay between the two loop revisions and Clang gave
1.35× to 7.74× speedups. Summed Stogir CPU time increased 0.7% on this
small selected sample. The full 26,013-file comparison predates the last
changes. The final release did pass a fresh DWARF 4 defconfig build and
four-vCPU KVM boot. The restricted arm64 allyesconfig boot still fails
the strict diagnostic comparison. Other architectures and configurations
remain outside this evidence.

## Direct comparison with LLVM 21

Two distinct experiments give different answers about the quality of
Stogir-generated code.

1. **Build Coil and run its checker.** With the same Coil host, source
   and one code generation thread, two builds per backend took a median
   47.51 seconds with Stogir and 162.48 with LLVM. The code generation
   spans were 19.27 and 134.56 seconds. That is 3.42× overall and
   6.98× during code generation. The native compiler reproduced its own
   object byte for byte. Six alternating checks of the compiler source
   took 17.89 versus 17.74 seconds. Retired instructions were within 0.02%
   but Stogir executed 7.6% more branches. Its relocatable object was
   2.08× as large, including metadata.
2. **Build Stogir C and use it to compile C.** A single paired release
   build of the current C compiler took 20.85 seconds with Stogir and
   90.45 with LLVM. The linked text sizes were 6.64 and 5.01 MB.
   Running these two compilers on SQLite at `-O2` took 1.197 and 0.989
   CPU seconds over nine alternating pairs. The generated SQLite objects
   were identical. The native host retired 11.66 billion instructions
   against 8.14 billion and used **24.4% more cycles**. This is a cost
   of running the compiler, separate from the SQLite runtime gap above.

The second comparison produced byte-identical objects for all six inputs.
All rows measure the x86-64 host processes, including the cross-compiles.
The final column divides Stogir's user cycles by LLVM's.

| Compiler input | Native CPU ms | LLVM CPU ms | Cycle ratio |
| --- | ---: | ---: | ---: |
| SQLite, `-O2` | 1,196.68 | 988.60 | 1.244× |
| SQLite, `-O0` | 299.15 | 267.70 | 1.135× |
| CPython `ceval.c` | 182.20 | 153.20 | 1.225× |
| Linux `mm/filemap.c`, x86-64 | 218.34 | 193.16 | 1.148× |
| Linux `mm/filemap.c`, arm64 | 317.26 | 282.38 | 1.140× |
| Linux `mm/filemap.c`, i386 | 224.54 | 205.98 | 1.097× |

A Callgrind profile of the final compiler assigned 1.126 billion
of 3.578 billion additional instructions to the x86-64 simplifier, about
31% of the difference. Register allocation added another 349 million.
Grouping by module helps when LLVM moves code across function boundaries.
It cannot attribute exact cycle savings to any proposed change.
Callgrind and hardware counters count instructions differently. Valgrind
reported a heap growth limit during profiling. Both runs completed and
their emitted objects matched the uninstrumented results.
Attempts to shorten the simplifier's dispatch reduced instruction counts
without a consistent elapsed-time win, so those changes were dropped.

## Confidence and remaining work

The loop changes passed all 100 compiler checks, the arm64 QEMU suite
and 3,000 new differential fuzz cases. An earlier compiler completed
200,000 cases. The backend checks passed 12,000 graph and 12,000 CIR
programs on the revision used here. The pre-loop-change CPython 3.12.8
`-O2 -g` build ran 42,143 tests. The remaining failing test file was
`test_socket`. Replaying the VSOCK test on both interpreters produced
the same missing-device error.

The strongest evidence supports extending vector coverage and measuring
header processing separately. For general backend performance, the
compiler-host comparison exposes the largest repeatable gap here. A useful
next experiment would isolate simplification and register allocation on
the same saved graphs and compare cycles as well as instruction counts.
For SQLite, check the cost of spills and repeated integer extensions before
raising global inline limits. A faster result on any one suite would still
need validation on the others.

## How to repeat the checks

Use an available CPU in place of 3. Set `BASELINE` to the path of the
previous executable. Keep both binaries in the same directory so they
resolve the same resource headers. Omit `--baseline` when only one compiler is available. The
`--perf` flag needs Linux user-mode counters. The SQLite `--callgrind`
option needs Valgrind and x86-64 objdump.

```sh
./tools/build.sh --release
taskset -c 3 python3 tools/compare.py --clang clang-20 --repeat 17
taskset -c 3 python3 tools/compare_loops.py --clang clang-20 --repeat 25 \
    --baseline "$BASELINE" --perf --keep out/loop-objects \
    --json out/loops.json
objdump -d --disassemble=mix_words out/loop-objects/stogir.o
objdump -d --disassemble=mix_words out/loop-objects/clang.o
taskset -c 3 python3 tools/compare_sqlite.py --clang clang-20 \
    --sqlite /path/to/sqlite-amalgamation-3470200/sqlite3.c \
    --speedtest /path/to/sqlite-src-3470200/test/speedtest1.c \
    --size 10 --builds 2 --repeat 19 --controls --perf --callgrind \
    --json out/sqlite.json
```

The [backend guide](../coil-stogir-declarative/tools/README.md) describes
the Coil bootstrap. Set `--builds 2 --repeat 6` for the direct comparison.
With that same LLVM-enabled Coil host, build the two executables for the
second experiment from the root of this repository.

```sh
export DECLARATIVE_THREADS=1
for mode in native llvm
do
    taskset -c 3 "$COIL" build "$PWD" --meta-opt=2 --release --backend "$mode" \
        -o "out/bin/host-$mode"
done
for mode in native llvm
do
    taskset -c 3 perf stat -e cycles:u,instructions:u,branches:u,branch-misses:u \
        "out/bin/host-$mode" -O2 -fPIC -c "$SQLITE/sqlite3.c" -o "out/$mode.o"
done
cmp out/native.o out/llvm.o
```

Set `SQLITE` to the directory containing the amalgamation. For timing,
warm both hosts and alternate the second loop's order between pairs.
The local `out/evaluation/` directory contains the raw comparisons,
profiles, kernel logs and checksums. It is excluded from version control.
