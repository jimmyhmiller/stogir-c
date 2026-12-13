# Locating runtime differences

These experiments separate three questions. Which C function bodies
cost cycles? Which transformations matter inside one of those functions?
How fast is the compiler itself when built with each backend?

The first runs used Linux x86-64 on an AMD Ryzen AI Max+ 395, Clang
20.1.8, SQLite 3.47.2 and the same in-memory `speedtest1` driver. Every
database execution had to produce the same verification hash. The scripts
use Python 3.10+, GNU binutils and Clang. Detailed profiling needs
Valgrind. Hardware counters need permission to run `perf stat`.
Pin to an available core and keep its SMT sibling idle. Use a new path
for each build directory. Keep the JSON even if the builds are temporary.

For context, 23 repetitions of the seven programs in `tools/compare.py`
at C revision `c17caab` gave a geometric mean compile speedup of 6.92×
and a runtime ratio of 1.004×. Individual runtime ratios ranged from
0.957× to 1.070×. The SQLite result below is a separate workload.

## Which functions matter in SQLite?

First measure the original programs. Callgrind supplies **exclusive**
execution counts for instructions in the executable. The JSON includes
executed instruction classes per function and, for each `--focus` name,
rows containing the execution count, address, mnemonic and operands.
The disassembler restarts at any executed PC missed by a linear scan
through inline data. Check `classes.unmatched` before interpreting a profile.

On revision `c17caab`, median compile CPU time over three builds was
0.971 s for Stogir and 12.134 s for Clang, a **12.5× compile speedup**.
Median runtime over 29 verified runs was 102.33 ms versus 95.08 ms,
**7.6% slower**. Disabling Clang vectorization or unrolling individually
changed its median by less than 0.2 ms. The profile accounted for all
executed PCs in both executables.

```sh
mkdir -p out/experiments
sql=/path/to/sqlite-amalgamation-3470200/sqlite3.c
driver=/path/to/sqlite-src-3470200/test/speedtest1.c
taskset -c 3 python3 tools/compare_sqlite.py --clang clang-20 \
  --sqlite "$sql" --speedtest "$driver" --perf --builds 3 --repeat 25 \
  --focus sqlite3VdbeExec --focus vdbeRecordCompareString \
  --json out/experiments/profile.json
```

Then exchange the out-of-line bodies in both directions. The following
command reproduces the function selections in the table. `--cover` takes
the union of the hottest functions needed to reach that share of the
matched SQLite instructions in each original profile. `--top N` instead
creates N individual groups. The coverage denominator excludes driver
code and functions that cannot be matched to source definitions.

```sh
nine=sqlite3VdbeExec,sqlite3BtreeInsert,balance,balance_nonroot,sqlite3BtreeIndexMoveto
nine=$nine,patternCompare,vdbeRecordCompareString,vdbeRecordCompareInt,sqlite3_str_vappendf
python3 tools/compare_hybrid.py --clang clang-20 --cpu 3 \
  --sqlite "$sql" --speedtest "$driver" --perf --audit --repeat 23 \
  --profile out/experiments/profile.json --top 0 \
  --cover 50 --cover 75 --cover 90 --cover 99 --cover 100 --all-functions \
  --group vm=sqlite3VdbeExec --group strings=vdbeRecordCompareString \
  --group largest="$nine" --json out/experiments/swaps.json
```

Measured with C revision `c17caab` and backend `a655bb2`, using the
original hot-function ranking collected just before the array alignment
fix. Across 86 executables, each of 23 rounds ran in shuffled order after
a warmup. For each placement, take the median paired difference within
rounds. The table shows the median of four such estimates. Positive
values favor Clang in both directions.

| Exchanged bodies | Count | M cycles saved on Stogir host | M cycles added on Clang host | M instructions saved / added |
| --- | ---: | ---: | ---: | ---: |
| VM interpreter | 1 | 6.64 | 5.38 | 14.25 / 17.04 |
| String record comparison | 1 | 4.76 | 1.97 | −0.23 / −0.23 |
| Nine named above | 9 | 14.99 | 12.23 | 25.11 / 35.36 |
| 50% coverage | 6 | 7.33 | 7.96 | 15.50 / 26.91 |
| 75% | 23 | 10.72 | 9.50 | 30.90 / 40.71 |
| 90% | 55 | 17.23 | 20.04 | 62.90 / 70.13 |
| 99% | 126 | 25.61 | 26.81 | 79.11 / 89.74 |
| 100% of observed work | 704 | 24.85 | 28.59 | 80.28 / 91.93 |
| All definitions | 2,537 | 30.57 | 29.91 | 91.95 / 91.95 |

The interpreter and nine-function group favored Clang at all four
placements in both directions. The string comparison changed sign on
one reverse swap. Treat it as sensitive to placement. The nine functions
explain a substantial part of the difference, with meaningful cost spread
across the remaining bodies. These effects overlap and cannot be added.

### Controls and limits

* Both compilers see the complete preprocessed source. The harness gives
  private functions externally resolvable names after code generation,
  preserves the linker order of both copies and selects each definition
  by weak binding. The host supplies shared data. Inlined instructions
  travel with their caller. The 74 functions with private static storage
  are kept out of line so each owns its state.
* The harness checks every selected and unchanged function and data
  symbol against the appropriate control. It checks sizes and the
  alignments requested by both assemblies. `--audit` checks execution
  against the discarded address ranges at placement zero. All 20 audited
  runs passed. Inspect `entries` to see whether a chosen body actually ran.
* The original, preprocessed, exposed and dual-copy controls quantify
  the changes made by the experiment. Clang's interpreter shrank from
  49,799 to 39,183 bytes after exposure. Original programs differed by
  97.08 million retired instructions, dual-copy controls by 91.95 million.
  Inlining and layout therefore limit extrapolation to the original gap.
* A full exchange originally crashed on a Clang aligned load of a
  Stogir-defined array. The SysV storage alignment fix removed all 29
  underaligned shared definitions in each Stogir placement. The regression
  is in [arrays.c](tests/abi_cross/arrays.c).

## Which optimization matters inside a function?

```sh
python3 tools/ablate_sqlite.py --clang clang-20 --cpu 3 -j 4 \
  --sqlite "$sql" --speedtest "$driver" --function sqlite3VdbeExec \
  --perf --repeat 13 --json out/experiments/passes.json
python3 tools/ablate_sqlite.py --clang clang-20 --cpu 3 \
  --sqlite "$sql" --speedtest "$driver" --function vdbeRecordCompareString \
  --move-only --layouts 64 --perf --repeat 15 --json out/experiments/layout.json
```

The first command disables each [numbered backend option](../coil-stogir-declarative/backend/cfg.pass)
in the selected function. For a shorter run use `--off 15 --off 11,32`
to try bit 15 separately and bits 11 and 32 together. It deduplicates
identical objects, reserves a fixed slot for the function, verifies every
linked function address, and compares the remaining text bytes before
relocation. Changed relocations and data references can still contribute.
The reported difference is baseline minus disabled. A negative value means
the optimization helped.

In the initial interpreter trial, 64 builds produced 46 distinct objects.
No removal saved cycles at every placement. Disabling promotion added
47.4 million cycles, disabling jump tables added 26.8 million and disabling
coalescing added 15.8 million. This tests existing optimizations. It
cannot identify improvements that the compiler does not implement.

The second command moves just the selected function within a reserved slot.
With the same assembly for the string comparison, process branch misses
ranged from 2.889 to 3.205 million and cycles from 475.1 to 485.6 million.
Retired instructions varied by fewer than 100. The branch-miss spread is
large enough to account for the string comparison's observed difference
in the hybrid. A single favorable placement would be weak evidence.

## Find and reduce slow loops

```sh
taskset -c 3 python3 tools/fuzz_perf.py --clang clang-20 --perf \
  --cases 96 --repeat 5 --confirm 7 --reduce 8 --out out/experiments/search
taskset -c 3 python3 tools/fuzz_perf.py --clang clang-20 --perf \
  --replay tools/perf_cases.json --reps 8000 --confirm 11 \
  --out out/experiments/replay
```

The generator uses unsigned 32-bit expressions, bounded shift counts,
maps and reductions. A common, separately compiled driver checks short
arrays and a 4,099-element array against a Clang `-O0` build with trapping
UBSan checks. Only the loop iterations are timed by the process CPU clock.
Optional perf counters cover the whole process.

A reducer removes subexpressions and requires the slowdown to survive at
all four verified kernel addresses. A fresh run adds Clang controls with
vectorization or unrolling disabled. The default threshold is 1.5× and
excludes essentially empty loops. The compiler process time on tiny inputs
includes startup. Use real translation units to measure build speed.

* Replay a prior search directory to verify and rerun the saved source,
  or use its `cases.json` to regenerate the reduced programs from seeds.
  The latter checks that each expression is a pruning of the original.
* Add `--baseline path/to/older-stogir-cc` to time an earlier compiler
  in the same rotation. Use `--fail-slow --ratio 1.5` on replay to return
  a failure if any case meets that threshold across all four layouts.
  The JSON is saved before the failure.
* Run `python3 tools/test_experiments.py` to test the harness without a
  SQLite download. Use `CLANG=clang-20` if needed.

The [small corpus](tools/perf_cases.json) preserves 15 reductions from
the first two searches. In a replay of the first eight cases, the
pre-vectorization compiler took 4.09–7.46× Clang's CPU time. With unsigned
word expressions and reductions, the median ratios across layouts ranged
from 0.91 to 1.10×. Individual placements still reached 1.39×. On a
separate `mix_words` probe, 23 repetitions gave 43.69 ms before, 8.95 ms
after, and 12.34 ms for Clang. The next search exposed products and a
comparison inside a mask as additional slow cases. These searches target
bad cases deliberately. Their ratios do not describe typical programs.

## How fast is the compiler itself?

Build two executables from the same source using the
[LLVM-enabled Coil host](EVALUATION.md#direct-comparison-with-llvm-21).
Use backend revision `04d86c6` or newer for step timing. Both executables
use Stogir to compile C. The choice of backend here concerns the machine
code of the compiler itself.

```sh
taskset -c 3 python3 tools/compare_host.py \
  --native out/bin/host-native --llvm out/bin/host-llvm \
  --repeat 9 --perf --steps --focus native-backend.x64.simplify.run-counting \
  --focus native-backend.x64.simplify.run --focus native-backend.x64.lower.select \
  --json out/experiments/host.json -- -O2 -fPIC -c "$sql"
```

Run one `-c` command after `--`. The tool supplies `-o` and requires a
byte-identical object on **every** run, including warmups, timed and
profiled compiles. It measures uninstrumented performance first. A second
series adds timers to individual backend steps. An optional Callgrind
run resolves numeric function entries using the ELF symbol table and
groups exclusive instructions by module. Timers, counters and instruction
profiles measure different quantities. Allocation and front-end costs,
cache effects and CPU frequency can change the relative rankings.

In the first nine pairs on SQLite, the native-built compiler spent an
extra 55.7 ms in simplification, 28.9 ms in instruction selection and
16.5 ms in register allocation, using medians of paired differences.
Callgrind attributed 3.57 billion more instructions to the native
compiler executable, 1.06 billion in the simplifier
alone. The native selector repeatedly called small helpers for graph
inputs and operation tags. LLVM inlined them. Use these measurements to
choose experiments and rerun the uninstrumented comparison after each
change. Check the host build time as well.
