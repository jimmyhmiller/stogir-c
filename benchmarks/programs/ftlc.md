# Comparing Stogir with FTLC

Run the commands from the stogir-c root with a release build of both
compilers. Use the same physical machine for each pair. The runner supports
Apple Silicon on macOS and x86-64 Linux with user access to perf. Use a
separate output directory for each machine and workload set.

## Measure full programs

Prepare the [program inputs](README.md#workloads) and point FTLC at the
local compiler. Select an available, otherwise idle core on Linux. Omit
`--cpu` on macOS.

```sh
python3 benchmarks/programs/fetch.py out/o3-sources
python3 tools/compare_ftlc.py --cc out/bin/stogir-cc --ftlc "$FTLC" \
    --sources out/o3-sources --cpu 13 --out out/apps --build 3 --runs 7
python3 tools/compare_ftlc.py --cc out/bin/stogir-cc --ftlc "$FTLC" \
    --suite "$LLVM_TEST_SUITE/SingleSource/Benchmarks" --cpu 13 \
    --out out/single --build 3 --runs 7
```

The first command that measures code covers Lua, QuickJS, SQLite, bzip2
compression and decompression, and zlib. The second uses the standalone C
files in the groups listed in `tools/compare_ftlc.py`. Append workload names
to restrict a run. Exact paths such as `Shootout/fib2` and stems such as
`fib2` both work for SingleSource.

Stogir uses `-O2` with one backend thread and FTLC uses `-O3 -j 1` with its
cache disabled. Both use `-march=haswell` on Linux. The build counters cover
the entire command, including parsing and linking. Each phase warms up once
on both sides, then alternates order. The console prints Stogir divided by
FTLC for the median cycles, instructions and elapsed nanoseconds for
execution, followed by the same three ratios for compilation. Lower is faster
for cycles and time. `results.json` preserves all timed samples, executable
sizes, flags, compiler and input identities, output hashes, errors, and
additional Linux branch counters. Linux collects user events and elapsed
duration through perf. macOS uses `/usr/bin/time -l` for hardware counters
and a monotonic clock around the invocation for elapsed time. Startup can
dominate very short commands.

## Check equivalence

Only compare successful pairs with matching checked output, exit status
and stderr, including warmups. Keep skipped cases and failures visible.
The harness verifies the bzip2 round trip, SQLite's verification hash, and
the FLOPS error column and iteration count. FLOPS includes clock-dependent
values in the other columns. For lpbench a separate instrumented build
checks all 2,000 elements of the solution against one with an absolute
tolerance of `1e-7`. The timed solver has no instrumentation.

The runner uses identical source and flags for both compilers. It spells
out omitted `int` types in six old C programs and disables contraction in
three tests that print rounded floating-point results. The macOS QuickJS
wrapper declares the SDK's `sig_t` type for the one source file requiring
it. Input files stay untouched. Source paths and digests identify the
actual translations.

Add `--controls` to the SingleSource run to isolate two library effects.
For six allocation-heavy programs both compilers receive the same arena
allocator. The hash test also allocates duplicated keys in that arena.
The Mac uses the default page policy. Linux runs once with
`MADV_NOHUGEPAGE` and separately with `MADV_HUGEPAGE`.
A separate untimed Linux run samples anonymous huge pages from
the process memory map. Check the recorded high-water marks before
drawing conclusions about page sizes. Advice alone cannot guarantee huge
pages. For misr both compilers receive the same 48-bit generator. The
controls must reproduce the regular programs' results and stay in their
own group in the JSON. They do not contribute to suite totals.

## Attribute compiler cycles on Linux

Use a trusted results file from the local run. The profiler repeats the
commands specified there. Supply a symbol-bearing ELF for exactly the
FTLC compiler measured. The compiler that runs is the one named in
`results.json`. The symbol image is used only during perf decoding.
The profiler checks the compiler and source digests, all ELF program
headers and every loaded byte except section-table metadata in the file
header. It stops on a mismatch, lost samples, or missing backend symbols.

```sh
python3 tools/profile_ftlc.py --results out/apps/results.json \
    --symbols "$FTLC_WITH_SYMBOLS" --out out/profile --runs 5 \
    sqlite zlib bzip2.compress lua
python3 tools/test_ftlc_comparison.py
```

The profiler sums user-mode cycle periods by defining symbol. Its
`profile.json` includes the raw per-symbol totals and sample counts for
each run. The reported backend total covers Stogir's `native-backend`
modules and FTLC's IR, backend and x64 routines. Stogir's shared graph,
control flow and translation helpers have their own category. Library
functions, unclassified symbols, driver, front-end and linker code stay
outside that total. Inlined code is charged to the containing symbol.
A small or empty category can reflect how a compiler combines work.
Use the full build measurements for end-to-end cost.
