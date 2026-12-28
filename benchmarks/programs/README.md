# Comparing O3 on complete C programs

For Stogir at `-O2` against FTLC at `-O3`, see the [paired workloads and profiles](ftlc.md).

The [final-build report](../final-o3-2026-12-16.md) covers all 276
workload and target pairs, including the two full Clang comparisons
for the 109-case suite. See the [per-case medians](../final-o3-2026-12-16.csv)
and the [raw samples and logs](../final-o3-2026-12-16-samples.tar.gz).

The [compression results](../compression-2026-12-16.md) include GNU
gzip, FLAC and an updated run of the six application cases.

See the [16 December 2026 measurements](../results-2026-12-16.md) for
application timings against Clang O3, Stogir O2 and the previous O3 on
both targets, including the separate CoreMark object swaps.

Run these commands from the stogir-c root with a release build of
`out/bin/stogir-cc`. Use Python 3.10 or later, Clang, curl and tar with
xz support. The preparation step verifies SHA-256 hashes before unpacking
the upstream archives into a new directory. Reuse that directory across
runs. The comparison itself works offline.

```sh
python3 benchmarks/programs/fetch.py out/o3-sources
python3 tools/compare_o3.py --suite programs --sources out/o3-sources \
    --clang-opt 2 --builds 3 --repeat 5 --json out/o3-results/programs.json
```

Use `--cc` and `--clang` to choose specific binaries. The default Clang
level is `-O3`. The command above compares both Stogir levels with Clang
`-O2`. On macOS add `--counters` to report cycles and save retired
instruction counts from `/usr/bin/time -l`. On Linux pin the process to
one available core with `taskset -c` and keep its SMT sibling idle.
Use a different JSON path for each experiment.

To isolate optimizer changes, save the previous release compiler and
pass its path with `--previous-o3 path/to/old-stogir-cc`. This replaces
the Stogir O2 comparison with that compiler at O3. The O3/prior columns
divide the current compiler's median by the earlier compiler's median,
so lower is better. The JSON records both compiler hashes, stores
the earlier measurements under `previous`, and keeps the Clang
comparison and output checks in the same rotation.

## Workloads

Use `--case quickjs` to run a single workload. Repeat `--case` for a subset.

| Case | Sources and input | Output compared |
| --- | --- | --- |
| `lua` | Lua 5.4.7 running [work.lua](work.lua) | All printed results |
| `quickjs` | QuickJS 2025-04-26 running [work.js](work.js) | All printed results |
| `sqlite` | SQLite 3.47.2 amalgamation and matching speedtest1, in memory at size 100 | Verification length and hash |
| `bzip2.compress` | bzip2 1.0.8 at level 9 on 16 MiB of seeded text | Entire stream, with an independent round trip of the reference |
| `bzip2.decompress` | bzip2 1.0.8 on the same text compressed by Python's bz2 module | Entire original input |
| `zlib` | zlib 1.3.1 and [zbench.c](zbench.c) at levels 1, 6 and 9 | Sizes and checksums after each round trip |
| `coremark` | CoreMark 96a71e47, POSIX port, 600,000 iterations | Five CRC lines and successful built-in validation on every run |

The QuickJS preparation step uses Clang to build qjsc and generates
the REPL source once for all three builds. Input generation and source
preparation take place outside the timers. CoreMark must run for at
least ten seconds to validate. A failed validation stops the comparison.

## Reading results

Each case starts with a warmup in reference order. Measured trials
rotate the order of the three compilers and then the three executables.
Compilation counts the sum of individual C-to-object times, including
driver startup. Clang links all executables outside that timer. Execution
includes process startup and writing output. The default clock for both
phases is child CPU time. `--wall` selects elapsed time. With `--counters`
the runtime ratio uses cycles and the extra timing process contributes
to the saved CPU and wall times.

Compile speedup divides Clang time by Stogir O3 time. Runtime ratios
divide Stogir O3 time by the indicated baseline. Smaller runtime ratios
are better. The summary gives each case equal weight in a geometric
mean of ratios of medians. Both bzip2 rows build the same sources.
Check individual rows for outliers and repeat small differences on an
idle host. This harness does not control function address alignment.

The JSON records tool versions, options, sample times, object sizes,
and hashes of the compiler, sources, inputs, objects, executables and
checked outputs. A changed object between builds of one mode or a
different program result aborts the run. Finished cases are saved as
the comparison progresses.

## GNU gzip

The separate gzip comparison requires a POSIX shell, make and ar. Use
a fresh source directory to include GNU gzip 1.15 in the download.

```sh
python3 benchmarks/programs/fetch.py --with-gzip out/o3-with-gzip
python3 tools/compare_gzip.py --sources out/o3-with-gzip \
    --builds 3 --repeat 6 --json out/o3-results/gzip.json
```

All modes use one Clang-configured build tree, the gnulib fallback headers
for stdckdint.h and stdcountof.h, and portable C CRC code with the optional
x86 PCLMUL implementation disabled. Each compiler rebuilds every C object
in the executable and its two archives under the same configuration.
Preparation, archiving and linking are outside the compile timer.

The inputs are SQLite's sqlite3.c, QuickJS's quickjs.c and the same 16 MiB
of seeded text used by bzip2. Each run reads a file and writes the result
to a pipe. Compression at levels 1, 6 and 9 must reproduce the Clang O3
stream byte for byte. Python independently decompresses that reference.
Decode uses the Clang level 9 stream and must reproduce the original file.
Use e.g. `--case sqlite.9 --case quickjs.decode` to select cases.
The `--counters` and `--previous-o3` options work as above.

## FLAC

[compare_flac.py](../../tools/compare_flac.py) takes an unpacked,
unconfigured FLAC 1.5.0 source tree and signed, little-endian stereo
PCM at 48 kHz and 16 bits per channel. The recorded run uses the
FLAC 1.5.0 release tarball and the RFC 8251 Opus test vectors.

| File | SHA-256 |
| --- | --- |
| `flac-1.5.0.tar.xz` | `f2c1c76592a82ffff8413ba3c4a1299b6c7ab06c734dee03fd88630485c2b920` |
| `opus_testvectors-rfc8251.tar.gz` | `6b26a22f9ba87b2b836906a9bb7afec5f8e54d49553b1200382520ee6fedfa55` |
| `all.pcm` | `708b5523c9f7ad056a7c898f82f5d5ba03f36a7d1ec9158531422db2a91f30f2` |

With those archives in `out/audio`, run the following from the project root.

```sh
tar -xf out/audio/flac-1.5.0.tar.xz -C out/audio
tar -xf out/audio/opus_testvectors-rfc8251.tar.gz -C out/audio
cat out/audio/opus_newvectors/testvector[01][0-9].dec > out/audio/all.pcm
python3 tools/compare_flac.py --flac out/audio/flac-1.5.0 --pcm out/audio/all.pcm \
    --builds 3 --repeat 6 --json out/o3-results/flac.json
```

Use `--previous-o3 PATH` to replace the Stogir O2 baseline with an
earlier compiler at O3. Use `--counters` for cycles on macOS or pin
the command with `taskset` on Linux. Pass `--level 8` to run just level 8.
The default measures levels 0, 5 and 8. All modes share one Clang
configuration with FLAC's assembly optimizations disabled. Each builds
the 51 C units for the CLI and libraries with `-ffp-contract=off`.
Clang links outside the timer. Each reference stream must decode to the
input, and every timed stream must match that level's reference hash.

## Smaller programs

The smaller suite combines seven microbenchmarks and 54 variants from
[benchmarks/small](../small). Each small variant shares a Clang-built
driver across all modes. It needs no external source downloads.

```sh
python3 tools/compare_o3.py --suite all --clang-opt 2 --builds 6 --repeat 9 \
    --json out/o3-results/all.json
```

## Focused reduction comparisons

These suites use the same separate Clang driver and output checks. They
need no external downloads and do not change the 61 cases in `all`.

```sh
for suite in reductions sums products calls intervals
do
    python3 tools/compare_o3.py --suite "$suite" --clang-opt 3 --builds 6 --repeat 9 \
        --json "out/o3-results/$suite.json"
done
```

- [reductions](../small/reductions.c) varies the input type, seed and
  overlap in a 47 × 67 output matrix with 53 terms per entry. The narrow
  case has five columns. The overlapping output starts one word into
  the second input.
- [sums](../small/sums.c) updates a caller-visible word on each iteration.
  The overlap case puts the word halfway through one of the inputs.
- [products](../small/products.c) returns a local accumulator, covering
  signed and unsigned products, absolute byte differences, widening sums
  and full-width carries. Both single-output suites use 1,021 terms and
  change one input between calls.
- [calls](../small/calls.c) computes the same dot product three ways.
  The first two wrappers supply a known callback or mode. The third
  receives its mode from the separate driver. A fourth case cycles
  through seven operations. The general definitions have hidden
  visibility so both compilers can bind to them on ELF.
- [intervals](../small/intervals.c) checks the cost of the short and long
  paths through a single dot product. The driver changes the lower bound
  on every call. It alone knows the length and whether the output overlaps
  the first stream. Compare each length separately, for example with
  `--suite intervals --case intervals.disjoint.8 --case intervals.overlap.8`.

Use separate summaries for these kernels and for the applications.
A reduction can dominate a kernel and occupy a small part of an application.

## Isolating the CoreMark matrix code

To measure how much of a change comes from `core_matrix.c`, keep the
other five objects fixed and swap just the matrix object. Use the same
source directory and release compilers as for `--previous-o3`.

```sh
python3 tools/matrix_swap.py --sources out/o3-sources \
    --cc out/bin/stogir-cc --previous-o3 path/to/old-stogir-cc \
    --repeat 4 --json out/o3-results/matrix.json
```

The tool links the matrix last with four amounts of padding. It uses
`nm` to check the addresses of the entry point, the list and state
benchmarks and the first matrix function in each pair. Both matrix
multiply functions must move by 16 bytes modulo 64 between placements.
If any other objects differ, the tool repeats the experiment with the
other set of fixed objects. Use `--check-layout` with a separate output
path to verify the link without timing.

Every timed executable must reproduce the five CRC lines from the
validated Clang build. After one warmup, run order alternates within
each pair. Pick an even repeat count. The ratio divides the median with
the new matrix object by the median with the old one. The tool uses
cycles on macOS and child CPU time on Linux.
