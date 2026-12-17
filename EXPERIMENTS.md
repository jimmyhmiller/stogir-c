# Locating runtime differences

For the O3 comparison on macOS or Linux, see the
[program workloads and smaller suites](benchmarks/programs/README.md)
and the [December 15 results and profiling notes](benchmarks/results-2026-12-15.md).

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

To record scheduling effects, keep both clocks from the same runs.

```sh
taskset -c 11 python3 tools/compare.py --clang clang-20 --repeat 53 \
  --cpu-time --json short.json
```

The default summary uses elapsed time. `--cpu-time` reports user and
system time consumed by the child processes, including the assembler.
The JSON retains both clocks for every timed sample, the program sources,
versions, CPU affinity where available and the SHA-256 of each executable.
Linking uses Clang for both objects and is outside the timings.
On C `599109f` and backend `06af7ec`, the mean compile speedup was
6.48× by CPU time and 6.22× by elapsed time. Both clocks gave 0.981×
Clang's runtime. These are geometric means of the seven per-program
ratios of median times. A prior 1.83× elapsed-time result for binary
trees did not recur. Both executables matched their earlier hashes.

## Small C cases

Each [source](benchmarks/small) contains a small function named `run`
and a separate driver selected by `-DDRIVER`. No interpreter, application
source or library download is needed. On Linux x86-64, run all cases
or select any combination of `--case return`, `--case lookup`, `--case shift`,
`--case compare`, `--case decode`, `--case sum`, `--case parse`, `--case parse-short`,
`--case parse-medium`, `--case parse-long`, `--case columns`, `--case heap`, `--case dispatch`
and `--case mixed`.

```sh
python3 tools/bench_small.py --clang clang-20 --cpu 3 --repeat 25 --builds 25 \
  --perf --keep small-build --json small.json
objdump -dr -Mintel --disassemble=run small-build/return-assigned-stogir.o
```

To check one source variant at every possible byte placement, run

```sh
python3 tools/bench_small.py --case compare --variant single --all-offsets \
  --clang clang-20 --cpu 7 --perf --repeat 11 --builds 19 --json offsets.json
```

The sweep lowers the alignment of a copy of each object's `.text`
section to one byte and verifies that its instruction bytes are
unchanged. It checks the linked addresses of the driver and function
at every placement. The table shows the minimum, median and maximum
of the 64 paired ratios. JSON keeps the individual samples. Offsets
refer to the entry of `run`. Add the displacement of the loop in the
disassembly to find the loop's offset modulo 64.

Omit `--perf` to use CPU time alone. Add `--before /path/to/previous/stogir-cc`
to compare a third compiler. For a quick comparison of the generated code
without the runner, compile just the function.

```sh
out/bin/stogir-cc -O2 -c benchmarks/small/return.c -o assigned.o
out/bin/stogir-cc -O2 -DDIRECT -c benchmarks/small/return.c -o direct.o
objdump -dr -Mintel assigned.o direct.o
```

The runner compiles one Clang driver per case. The build column is
median CPU time for a complete `-O2 -c` invocation on the function,
including process startup and excluding the driver and link. This
distinction matters for such small files. Each shuffled rebuild must
reproduce that compiler's warmup object. The bytes column includes
`.text`, `.rodata` and `.data.rel.ro` sections, including jump tables.
The JSON also records the size of `run` alone and wall times for builds.

Before measuring execution the runner checks that the entry
points match across builds at offsets 0, 16, 32 and 48 modulo 64. Every
warmup and timed run must print the same result as the first Clang
control. Each round shuffles compilers, source variants and offsets
together. Each ratio compares median CPU times at one offset. The
summary time is the median of those four medians. Inspect the individual
ratios before drawing conclusions about small functions.

### What changes without a computed goto?

* [return.c](benchmarks/small/return.c) compares an assignment, an
  initializer and a direct return of the same external call. The first
  two cost 43.45 ms each for 24 million calls with C `861846e` and
  backend `47cb0f9`. In C `9846719` they took 22.27 and 22.05 ms,
  against 22.01 and 22.00 ms for Clang 20.1.8. Each 16-byte sequence
  became the same five-byte jump as the direct control. The driver,
  callee and their locations stayed fixed.
* [lookup.c](benchmarks/small/lookup.c) chooses a pointer, then reads
  one word. `-DSPLIT` puts the read into each return path. The timed
  input uses negative indices after checking the other paths once.
  With C `f700bd0`, splitting the read saved 48 million instructions
  and changed the median from 32.03 to 29.34 ms. The change came mainly
  from one placement. Both versions were 20% slower than Clang at
  offset 48.
* [shift.c](benchmarks/small/shift.c) computes `x = (x << 22) + p[i]`
  with 32-bit unsigned arithmetic. A term shifted twice contributes
  nothing, so `-DLAST` skips to the last two elements. The driver
  checks every length from 0 through 1,024 against a running reference
  and then calls the function 1.8 million times with varying lengths.
  The backend now skips a loop whose only remaining state is the
  address of the final read. Stores, volatile reads, early exits and
  live accumulators prevent this transformation. The entry test still
  handles an empty range.
* [compare.c](benchmarks/small/compare.c) tests an unsigned word with
  `x != 0 && x < 2`. The two controls use `&` between the comparisons
  or just `x == 1`. All three write the same 4,096 words. The optimizer
  combines the two predicates into one packed equality. For short-circuit
  operators the second test must read only values already used by the
  first. The test suite includes a null pointer on an untaken path.
* [decode.c](benchmarks/small/decode.c) reads a little-endian word
  through four local variables and adds it to a 64-bit total. The
  `direct` control puts the four reads in a single expression. Both
  versions use the same unaligned inputs and vary the length to cover
  different scalar tails.
* [sum.c](benchmarks/small/sum.c) removes byte assembly altogether.
  The same unsigned words go into a 64-bit sum. Change the loop
  control from an index to a decreasing count or an end pointer.
* [index.c](benchmarks/small/index.c) copies a word and XORs it with
  its position. The only difference between the two loops is whether
  the counter has type `int` or `long`. Both take an `int` limit.
* [dispatch.c](benchmarks/small/dispatch.c) runs the same short stream
  with a `for (;;)` switch, a `while (1)` switch and computed goto.
  Changing how `continue` works in a loop with no step removed 97.5
  million instructions in the first version. The two switches then
  emitted identical text. On the Ryzen AI Max+ 395 all three variants
  still varied sharply by placement.

The following medians use 25 shuffled rounds at each of the four
placements. The baseline is C `59bf71b` with backend `f4eee31`.
The updated compiler uses backend `4a978a5` and the paired comparison
rules in the C vectorizer. All times are CPU milliseconds.

| Case | Baseline | Updated | Clang 20.1.8 | Updated instructions, millions |
| --- | ---: | ---: | ---: | ---: |
| Shift loop | 68.13 | 3.06 | 67.56 | 70.34 |
| Shift, final two elements by hand | 2.76 | 2.73 | 2.35 | 63.18 |
| Two comparisons with `&&` | 99.62 | 13.82 | 16.86 | 391.81 |
| Two comparisons with `&` | 215.99 | 13.80 | 17.11 | 391.81 |
| Single equality | 17.20 | 13.76 | 16.88 | 391.81 |

The shift loop won at all four placements. The logical comparison
took 1.344, 0.724, 0.720 and 0.940 times Clang's CPU time in offset
order. That first placement still loses. To check the comparison
rewrite independently, the two families below exhaust the configured
operator combinations and each runs 84 inputs per generated loop.

```sh
python3 tools/check_word_loops.py --family comparisons --seed 0 --cases 4320
python3 tools/check_word_loops.py --family bounds --seed 0 --cases 10368
```

The 64-placement sweep above used C `75c76a7` and backend `4a978a5`.
The single equality loop began 66 bytes into Stogir's `run` and 64
bytes into Clang's. When the loop itself began at offsets 0 through
11, Stogir took about 85 million cycles. It took about 62 million
elsewhere. Clang's slow range was 16 through 34. The instruction
counts varied by fewer than 50 across the 64 medians for each compiler.
This isolates code placement as a cause of the variation on this CPU.
The measurements alone do not identify which processor mechanism
causes it.

### How much of the decoder cost comes from the sum?

With the same compiler executable, disabling backend optimizations
37 and 55 made the decoder through locals take 25.73 ms. Enabling
55 alone combined the four reads into one ordinary load and took
12.45 ms. The direct control held steady at 12.38 and 12.45 ms.
At that point both still did one addition per word.
The two pointer loops in `sum.c` had the same problem even with a
typed input. Backend `8a6723a` loads four words at a time, widens
them into two pairs and accumulates both pairs independently. It
leaves one to four words for the original loop. The indexed loop
already ran four iterations together and kept identical machine code.

These CPU times in milliseconds use 25 shuffled rounds at offsets
0, 16, 32 and 48. The baseline compiler used C `75c76a7` with backend
`4a978a5`. The updated one used C `99f4129` with backend `8a6723a`.
The drivers each make 50,000 calls of lengths 993 to 1,024.

| Case | Baseline | Updated | Clang 20.1.8 | Updated instructions, millions |
| --- | ---: | ---: | ---: | ---: |
| Decoder through locals | 25.41 | 5.91 | 5.92 | 115.66 |
| Decoder in one expression | 12.48 | 5.98 | 5.89 | 115.66 |
| Sum by index | 5.31 | 5.29 | 5.89 | 140.72 |
| Sum by countdown | 12.07 | 5.90 | 5.80 | 115.67 |
| Sum to end pointer | 12.16 | 5.86 | 5.88 | 115.67 |

Across all 64 placements the median paired ratios for the decoder
through locals, countdown and end pointer were 0.997, 0.998 and
0.996 respectively. Individual ratios ranged from 0.846 to 1.188.
The decoder compiled in 1.73 ms against 30.11 ms for Clang, including
startup. Compiling the SQLite amalgamation with `-O2 -fPIC` took
1.226 seconds against 1.229 for the baseline Stogir compiler over
nine shuffled builds. The difference was smaller than the variation
between builds.

To repeat the first comparison, set `DECLARATIVE_OFF=36028934457917440`
and then `DECLARATIVE_OFF=137438953472` when compiling the function.
These are masks for the two passes, which also control related memory
optimizations. For just the scalar decoder, `-fno-vectorize` also
keeps byte combining enabled. The differential
test varies access order, shifts, masks, byte order and aliasing stores
and compares both results and final memory with a trapping Clang build.

```sh
python3 tools/bench_small.py --case decode --case sum --cpu 3 --perf \
  --clang clang-20 --repeat 25 --builds 25 --before /path/to/old/stogir-cc
python3 tools/check_byte_loads.py --clang clang-20 --cases 32768 --batch 192 \
  --i386 --arm64 /path/to/sysroot
```

### How much does the length of a digit string matter?

In [parse.c](benchmarks/small/parse.c), `checked` tests a byte before
advancing the pointer, `local` loads it once into a temporary and
`trusted` assumes a valid digit. The driver supplies only ASCII digits
and lengths from the table below. The unsigned accumulator wraps. Each
row uses its own call count, so compare compilers within a row.

For `trusted`, the loop updates `x = 10 * x + (*p++ - '0')`. Backend
`5138522` uses two x86-64 address calculations for the scaled sum.
C `30c6ee7` groups four updates when it can prove that the pointer
advances once per iteration. Backend `5749156` then combines two pairs
of digits in parallel. Only the product of the old value and 10,000
depends on the previous group. With fewer than four bytes, a nonempty
range goes straight to the scalar loop body.

The table shows CPU milliseconds for `trusted` on the Ryzen host with
23 shuffled rounds at offsets 0, 16, 32 and 48. The baseline is
C `3d56eb7` with backend `8a6723a`.

| Input length | Calls | Baseline | C `30c6ee7` and backend `5749156` | Clang 20 |
| --- | ---: | ---: | ---: | ---: |
| 0–4 | 5,500,000 | 7.97 | 7.64 | 8.02 |
| 1–17 | 2,400,000 | 9.14 | 5.95 | 6.00 |
| 33–64 | 343,750 | 9.76 | 3.46 | 5.33 |
| 993–1,024 | 21,484 | 18.75 | 5.23 | 10.91 |

The function grew from 37 to 117 bytes. Clang emitted 153 bytes.
The first entry layout made short strings slower. A separate run of
15 rounds at every byte offset measured a median of 8.95 ms for that
layout and 7.55 ms after changing the branches into the scalar loop.
The final Stogir to Clang CPU ratio for 0–4 digits ranged from 0.771
to 0.976 with a median of 0.942. The two versions that check each
digit still take one byte at a time.

```sh
python3 tools/bench_small.py --case parse-short --variant trusted --all-offsets \
  --cpu 6 --perf --repeat 15 --builds 13 --clang clang-20 --before "$before"
python3 tools/bench_small.py --case parse --case parse-short --case parse-medium \
  --case parse-long --cpu 6 --perf --repeat 23 --builds 13 --clang clang-20
python3 tools/check_byte_updates.py --clang clang-20 --seed 163840 --cases 24576 \
  --batch 96 --i386 --arm64 /path/to/sysroot
```

### What does a shared array index cost?

[columns.c](benchmarks/small/columns.c) reads a stream of indices into
four arrays of unsigned shorts. The driver arranges each row to sum to
four times the first column. Three quarters of the rows are zero.
`four` reads all four columns, `skip` skips the other three when the
first is zero, and `one` multiplies the first column by four. Each
variant visits 16,777,216 rows and prints `58135838720`. The driver and
the function are compiled separately.

Median CPU milliseconds over 25 shuffled rounds at each of four entry
offsets on the same Ryzen. The baseline uses C `30c6ee7` and backend
`5749156`. The updated build folds shared shifts into x86-64 addressing,
unrolls short unsigned countdowns and shares the shift of four addends.

| Variant | Baseline | Updated | Clang 20 | Stogir instructions, millions |
| --- | ---: | ---: | ---: | ---: |
| Four columns | 8.12 | 7.71 | 7.85 | 235.18 → 218.40 |
| Skip zero rows | 5.58 | 5.23 | 4.09 | 180.36 → 163.59 |
| One column | 5.03 | 2.71 | 2.92 | 134.49 → 67.39 |

For four columns, using a scale of two on each load saves one shift per
row. For one column, the cost also depends on the chain of additions.
In a separate 64-offset sweep, folding the address alone took 4.58 ms.
Unrolling four iterations cut it to 4.00 ms. Adding the four values in
pairs before one shift and one update of the running total cut it to
2.67 ms. Clang took 2.61 ms. The paired ratios ranged from 0.655 to
1.575 with a median of 1.019. The four-offset result alone overstates
the advantage in the last row.

Unrolling the version with `continue` twice increased its median from
4.75 to 5.11 ms across all offsets and grew the function from 75 to 180
bytes. It keeps the scalar loop. The countdown checker covers exits,
counter writes, changing shifts and the decrement on the last failed test.

```sh
python3 tools/bench_small.py --case columns --cpu 6 --perf --repeat 25 \
  --builds 25 --clang clang-20 --before "$before" --json columns.json
python3 tools/bench_small.py --case columns --variant one --all-offsets \
  --cpu 6 --perf --repeat 15 --builds 13 --clang clang-20
python3 tools/check_byte_updates.py --family countdowns --seed 147456 \
  --cases 32768 --batch 96 --i386 --arm64 /path/to/sysroot --clang clang-20
```

### Is a shorter heap loop faster?

[Heap removal](benchmarks/small/heap.c) compares two children and then
checks the smaller child against its parent. Stogir already had both
child values in registers. After choosing the index it loaded the child
again. That put the load between two comparisons on the critical path.
Backend revision `f309e97` selects the value too. It requires both reads
on the same path, with no intervening write, call or volatile access.

```sh
python3 tools/bench_small.py --case heap --cpu 11 --repeat 23 --perf \
  --clang clang-20 --before "$BEFORE" --json heap.json
```

The driver drains a 127-element heap 16,384 times. Both variants work
on identical data. One takes the base address directly, the other
chooses between two pointers. Each run interleaved the builds at four
offsets. The table gives median CPU milliseconds on x86-64.

| Base | Rounds per offset | Before | Select the value | Clang 20 |
| --- | ---: | ---: | ---: | ---: |
| Selected | 17 | 26.09 | 21.41 | 25.16 |
| Selected | 23 | 27.72 | 21.26 | 23.94 |
| Direct | 17 | 26.95 | 21.55 | 25.20 |
| Direct | 23 | 27.92 | 25.48 | 23.62 |

The same objects ran in both trials. The direct variant improved in
both, but its position relative to Clang changed. The selected variant
retired 334 million instructions after the change, up from 316 million.
A separate experiment that folded address calculations reduced that
count to 228 million and took slightly longer than the original.

SQLite's `checkTreePage` uses this pattern. Replacing only that
function at a fixed address saved 12.21 and 13.06 ms in two diagnostic
runs of `speedtest1` with the integrity check repeated 64 times at
size 5. Reversing the swap cost 11.59 and 6.52 ms respectively. Some
layouts regressed. A regular main run at size 10 did not establish a
repeatable improvement for the full workload.

### How much does dispatch depend on placement?

| Stogir CPU / Clang CPU, 25 rounds | 0 | 16 | 32 | 48 |
| --- | ---: | ---: | ---: | ---: |
| `for` switch before `f700bd0` (C `861846e`) | 1.734 | 1.729 | 1.739 | 2.161 |
| `for` switch in `f700bd0` | 1.014 | 0.995 | 1.746 | 1.757 |
| `while` switch | 1.005 | 1.010 | 1.732 | 1.743 |
| Computed goto | 1.000 | 1.016 | 1.752 | 1.764 |

The stream repeats 18 operations and a terminator. It exercises
predictable dispatch. For a less predictable input, `--case mixed`
changes only the driver. It generates a fixed sequence of 4,096
operations before entering the loop. The two drivers run different
numbers of operations, so compare the compilers within each case.

Backend `a46f96e` omits the range test when a mask proves that the
index is in the table. Holes still reach the default. Backend
`f4eee31` lets each handler end with its own fetch and indirect jump
on x86-64, sharing the table. On the same host with C `f700bd0`, 25
shuffled rounds gave these medians. CPU times are in milliseconds.

| Stream and source | Backend `47cb0f9` | Backend `f4eee31` | Clang 20 | New CPU / Clang, min–max across offsets |
| --- | ---: | ---: | ---: | ---: |
| Repeating switch | 32.48 | 23.77 | 23.77 | 0.995–1.006 |
| Repeating computed goto | 32.48 | 23.79 | 23.68 | 1.003–1.009 |
| Mixed switch | 27.86 | 24.70 | 25.67 | 0.946–0.991 |
| Mixed computed goto | 26.93 | 24.05 | 23.89 | 0.999–1.043 |

The switch grew from 125 to 278 bytes including its table, compared
with 286 for Clang. Computed goto grew from 211 to 316 bytes, compared
with 232 for Clang. Across 25 builds the switch took 1.43 ms of CPU
time with Stogir and 27.14 ms with Clang. Startup dominates at this
size. These results measure a short dispatch loop with tiny handlers.

As a cross-check, rebuild only Lua 5.4.7's `lvm.c` with
`-DLUA_USE_JUMPTABLE=0` or `=1`, or CPython 3.12.8's `Python/ceval.c`
with `-DUSE_COMPUTED_GOTOS=0` or `=1`, and relink. With C `861846e`,
backend `47cb0f9` and Clang 20, setting the flag to 1 reproduced all
four default objects byte for byte. Across 25 shuffled rounds, Lua's
integer loop took 0.883× Clang's CPU time with computed goto and
0.969× with a switch. The slow cases persisted. Lua parsing took
1.146× and 1.170× respectively. Sorting 280,000 Python integers took
1.124× and 1.123×. These comparisons include any layout changes
caused by recompiling the VM.

## What does the backend inline?

On 64-bit targets the C front end hands Stogir the whole translation unit.
Stogir simplifies each function, then decides at each call whether the
callee, counted as it would be after simplifying it for that call, is small
enough. A private function with one call and no other use may have up to
2,000 instructions. The front end expands only what has to be expanded
before the backend sees it: `always_inline` calls, argument packs, and
functions whose meaning can depend on the call. The estimates described in
the next section now decide for i386 only.

These are the limits, in the backend's instructions, and what each did to
`-O2` with the front end's inliner that came before. Run time is cycles on
an Apple M2 Max. Each figure is the geometric mean of Lua, QuickJS,
SQLite and bzip2 in both directions. The text column is SQLite.

| Limit | Used at | Run cycles | Compile instructions | SQLite text |
| ---: | --- | ---: | ---: | ---: |
| 15 | `-Os` | 0.881 | 1.147 | 0.868 |
| 25 | `-O2` | 0.872 | 1.222 | 1.023 |
| 60 | `-O3` | 0.882 | 1.340 | 1.325 |

At 60 these programs gain nothing over 25 and grow. CoreMark and zlib do
gain: CoreMark ran in 0.525 of the old `-O2` cycles at `-O3` against 0.571
at `-O2` (one run), and zlib in 0.864 against 1.004. That is why `-O3` keeps
the larger limit. `DECLARATIVE_SMALL=N` tries another one.

With the probe below, a helper called from two or more places stays
out of line from 12 steps on, where Clang 21 stops at 42. Adding `inline`
moves Clang's cutoff to 64 and does not move Stogir's, except at `-O1`,
which inlines only such functions.

## Does the C inliner duplicate large bodies?

The numbers in this section and the next were measured while the front end
made these decisions for every target. It still does for i386.

Run `python3 tools/probe_inlining.py --clang clang-20` on Linux x86-64.
The probe builds and executes 320 helpers and their callers at `-O2`.
It checks unsigned results computed independently in Python, then inspects
the object for private symbols. Each step multiplies by an odd constant
and XORs a different constant. Two source forms put the same operations
in separate assignments or one return expression.

The table gives the first **sampled** number of steps that left a separate
definition. A dash means none through 96. Both forms now give the same
answer. These are observations on this family of inputs. LLVM's cost
model also uses information unavailable at this stage of C lowering.

| Call sites | Previous sequence | Previous expression | New, either form | Clang 20, either form |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 96 | – | – | – |
| 2 | 20 | – | 42 | 42 |
| 5 or 12 | 8 | – | 16 | 42 |

Adding `inline` moves the multi-use cutoff to 64 in both compilers. Stogir
keeps a smaller budget for ordinary functions called from more than four
sites. In a separate SQLite sweep, increasing that budget from 32 to 40
grew the code by 17% without a consistent speedup across the three workloads.

There is a narrower exception for small decision trees such as Lua's
`index2value`. A function with at least three value returns can use the
`inline` budget if the estimated work averages at most 16 operations per
return. The analysis excludes loops, calls and nonlocal writes. It counts
the exits once per candidate. In SQLite 3.47.2 the exception affected
two helpers and added 2,848 bytes of text (0.32%). The straight-line
cutoffs in the table were unchanged.

The C inliner estimates work by walking expressions, statements and
initializers once per candidate. A local assignment can disappear while
the arithmetic in its right-hand side remains. A conditional call to a
function with the GNU `error` attribute is a compile-time check. Charging
the full expansion of such checks kept Linux helpers out of line, losing
the constant arguments needed to eliminate the checks. A surviving call
now reports the supplied diagnostic.

A private function with a single direct use can exceed the normal size
budget, including along a chain of single-use wrappers. Taking its address,
naming it in an alias or assembly, marking it `used`, or duplicating a
caller can require another copy. The checks for recursion, calling
conventions, dynamic allocation and frame growth still apply.

### What if a small wrapper hides a large body?

A direct `always_inline` call used to cost only its arguments. In Linux
7.3, `HUF_compress1X_usingCTable_internal` appeared nine times after
inlining its callers. The two internal variants each looked like a
one-operation wrapper, so each copy could bring in the whole forced
compression loop. Keeping `HUF_compress1X_usingCTable_internal` out of
line on the earlier compiler reduced the Kbuild
object's `.text` from 174,597 to 39,077 bytes.

The estimate now includes nested mandatory bodies. Small accessors and
constant checks often disappear into their arguments, so the outer
candidate can discount up to 32 operations per expansion and 64 total.
Inner forced calls share that allowance. A body larger than the largest
ordinary budget receives no discount. The decision applies to copying
the wrapper. The forced calls still expand inside it. A tiny leaf can
inline through several layers of wrappers, and a fixed argument can
expose a short counted loop. A separate range check handles a Linux
signedness assertion even when the containing helper stays out of line.

On a Ryzen AI Max+ 395, 21 shuffled rounds compiling
`lib/zstd/compress/huf_compress.o` with the respective x86-64
`allmodconfig` commands gave these medians. The machine was also
building kernels. Instruction counts help distinguish less compiler
work from shifts in CPU frequency.

| Compiler | CPU ms | Million instructions | Object `.text` bytes |
|---|---:|---:|---:|
| Stogir C `0a0e982`, backend `cb3ba04` | 411.71 | 1,859 | 174,597 |
| With the wrapper and loop changes | 68.24 | 489 | 38,050 |
| Clang 20 | 354.68 | 2,190 | 23,288 |

SQLite 3.47.2 at `-O2 -fPIC` went from 888,558 to 888,430 bytes of
`.text`. The large saving above is specific to a file where forced
expansion dominated. The direct-call cutoffs in the table above still
apply.

One exception matters for Linux compile-time checks. With i386
`allmodconfig`, `u64_stats_copy` tests whether the length is a multiple
of the counter size, then does a fortified copy. Counting the mandatory
expansion raised the cost from 75 to 136 against a limit of 100. Keeping
the helper out of line lost the constant lengths and triggered a false
`BUILD_BUG_ON` in the bridge, VXLAN and MACsec drivers. MACsec has three
call sites. This configuration also disables the single-use rule.

For an over-budget private inline helper with a conditional GNU `error`
call, the estimator retries with just the wrapper and its argument
expressions. The normal size and eligibility checks still apply. All
five calls now fold the check. In a sample of 96 other i386 Kbuild
objects, the generated files stayed byte-identical. The regression in
`tests/gnu/error-attribute.c` checks both accepted and rejected lengths.

### Does the smaller encoder run faster?

Use an x86-64 kernel output tree built with Stogir or GCC that contains
`lib/zstd/compress/huf_compress.o`. The replay needs GNU binutils, GCC,
Clang and the static Zstd library. Supply a second Stogir build with
`--candidate` to compare revisions in the same run.

```sh
python3 tools/replay_huf.py out/linux --clang clang-20 \
  --cc out/bin/stogir-cc --candidate out/bin/candidate --cpu 3 \
  --repeat 25 --perf --json out/huf.json --keep out/huf-build
```

GCC preprocesses the kernel source once using Kbuild's generated headers
and definitions. Every compiler gets the same `.i` file and user-space
benchmark flags. The driver, built once with Clang, calls the encoder
from the kernel object. The static library supplies dependencies. The
replay checks that each object defines the three measured entry points.
It hashes the tables, output lengths and encoded bytes before timing.
On a BMI2-capable Ryzen AI Max+ 395, all builds matched across
337,298,020 bytes, including all 128 input lengths used by the timed loop.

For each of five code-length limits the driver runs one- and four-stream
compression, with and without the BMI2 flag where supported. Each group
compresses 36 buffers close to 128 KiB. The timing is the sum of the
compression loops' process CPU times. Optional user counters include
setup. The JSON records each group and round. Each compiler runs at four
code placements, 16 bytes apart. The ratio is the median of the paired
times divided by Clang's for the same placement and round.

The first replay compared C `0a0e982` and backend `cb3ba04` to a build
with the wrapper, loop and addressing changes. In nine shuffled rounds
the earlier compiler's output took 251.29–253.76 ms (9.67–9.78× Clang).
The candidate took 27.26–27.42 ms (1.045–1.055×). Shrinking the wrapper
alone barely changed execution time. Three tiny calls per encoded symbol
remained in the inner loop. Removing those calls, exposing a constant
trip count and keeping the bitstream state in registers accounted for
most of the improvement.

In a separate 25-round run, C `ee1450b` and backend `cfeb25c` took
34.32–34.58 ms. Backend `478a9ea` eliminated redundant sign extensions of
guarded indices and `5ba0942` folded displacements into indexed loads.
Together they took
27.38–27.51 ms, still 4.2–5.4% behind Clang across these placements.
User instruction counts fell from 1,003 M to 816 M. Clang used 720 M.
This experiment covers only Huffman encoding with a prepared table.

### How does compilation scale with a single large helper?

Run `python3 tools/probe_inlining.py --clang clang-20 --large 512 4096 16384 --repeat 5`.
Each size gets a separate translation unit and an external caller with an
unknown argument. The probe times compilation, then links the last object
with a driver, checks the result and reports whether the helper remains.
The table gives median compiler CPU time in milliseconds on a Ryzen AI
Max+ 395 running Linux. Stogir used the same C frontend (`6097d44`) with
two versions of the backend.

| Assignments | Before (`4dfc241`) | After (`77885f2`) | After, single-use rule off | Clang 20 |
| ---: | ---: | ---: | ---: | ---: |
| 512 | 7.24 | 5.00 | 5.00 | 47.22 |
| 4,096 | 184.84 | 28.76 | 28.58 | 251.94 |
| 16,384 | 2,870.23 | 146.29 | 137.50 | 2,813.24 |

Both Stogir versions removed the helper at all three sizes. Disabling
the single-use rule retained all three. Clang removed only the smallest.
The old backend slowed down even with inlining disabled. It searched
every access to the same local for each load and repeatedly rewired dead
control edges. The backend now sorts the accesses by control position,
disconnects dead edges immediately and shortens chains of copies.
Its `tests/scale.coil` checks growth in compiler instructions directly
where hardware counters are available.

### Effect on SQLite

For a controlled comparison, compile the SQLite 3.47.2 amalgamation with
`-O2 -fPIC` and measure `.text` using `size -A` and the interpreter using
`nm -S`. The first two rows are experimental rebuilds of C `cdcd582` with
backend `6ff6a0e`. They restore the 40-unit statement threshold for all
ordinary calls, remove the single-use exception and vary only the
`noinline` check in `can_inline_func`. Weak binding, explicit inline
requests and the rest of the compiler stay fixed.

| Policy | .text bytes | sqlite3VdbeExec bytes |
| --- | ---: | ---: |
| Uniform statement threshold, ignoring noinline | 1,412,916 | 67,791 |
| Uniform statement threshold, respecting noinline | 1,255,428 | 61,143 |
| C cdcd582 with its original tiered statement limits | 868,871 | 49,512 |
| Expression costs and private single-use chains | 889,358 | 56,184 |
| Clang 20.1.8 | 945,944 | 49,799 |

The new policy removes 37.1% of the first row's code. The prior tiered
limits had already removed 38.5%. The change fixes missed and excessive
inlining in individual functions at a cost of 2.4% more text than
`cdcd582` on this input. All variants passed the same verification hashes
for `main`, `orm` and `fp`. Code size alone predicted little about runtime.

### Which public calls can disappear?

An ordinary public function still needs a definition for callers in
other files. Even with one visible call, it gets a cost limit of 16.
This applies when binding is local or the user requests
`-fno-semantic-interposition`. With `-fPIC` the default keeps ordinary
calls to default-visible definitions. The C tests link a shared object
against an executable that replaces those definitions on x86-64, i386
and arm64. They also inspect calls to a weak symbol, a `noinline`
definition and a public non-returning routine. Copying a kernel restart
routine into its caller lost the frame exemption attached to its name.

On SQLite 3.47.2 with backend `06af7ec`, `-O2 -fPIC` produced the same
object before and after adding this optimization. Allowing local binding
raised `.text` from 888,494 to 901,678 bytes. A trial limit of 32 raised it
to 913,566. In four 192-object Linux samples the smaller limit increased
code size by 0.55–0.78% versus 1.34–1.99% for the larger limit.
In 15 rounds across four placements, enabling local binding reduced the
median cycle count for `orm` from 202.1 to 196.7 million. The `main`
workload went from 527.3 to 528.5 million. These results compare two
sets of binding assumptions. Programs that rely on symbol replacement
need the interposable version.

Use `--semantic-interposition` or `--no-semantic-interposition` with
`compare_sqlite.py`, `compare_hybrid.py`, `ablate_sqlite.py` or
`compare_revisions.py` to pass the corresponding `-f` flag to both
compilers for the library. The driver stays fixed. Leaving both out
uses each compiler's default. Use the same setting when collecting a
profile and running a swap. The hybrid tool checks the flags in the
profile and treats older profiles as `-O2 -fPIC`.

In a second run at C `82636a2`, each row below uses matching flags for
Stogir and Clang 20.1.8. Values are median millions of cycles over 21
rounds at four placements with `--memdb --size 10 --verify`. The smaller
gap on `orm` persisted. Neither setting brought SQLite to runtime parity.

| Workload | Stogir, interposable | Clang, interposable | Stogir, local | Clang, local |
| --- | ---: | ---: | ---: | ---: |
| orm | 204.4 | 183.7 | 199.3 | 186.6 |
| main | 541.9 | 511.0 | 544.5 | 515.4 |
| fp | 1,334.3 | 1,260.7 | 1,329.9 | 1,251.2 |

## Which functions matter in SQLite?

First measure the original programs. Callgrind supplies **exclusive**
execution counts for instructions in the executable. The JSON includes
executed instruction classes per function and, for each `--focus` name,
rows containing the execution count, address, mnemonic and operands.
The disassembler restarts at any executed PC missed by a linear scan
through inline data. Check `classes.unmatched` before interpreting a profile.
For these unstripped executables, the profiler assigns each PC in
`.text` to its enclosing function using the sorted ELF entry addresses.
This matters when a tail jump into a function with a zero-size symbol
leaves the trace under its caller. When two entries coincide the larger
symbol takes precedence. Data accesses using `rbp` and `rsp` as bases
are counted separately. Either count can include more than spills, and
`rbp` can also hold an ordinary pointer.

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

A second run split the 55 functions covering 90% into 14 disjoint
groups. Across 174 executables and 27 shuffled rounds, three groups
favored Clang at all four placements in both directions. The interpreter
saved 5.45 M cycles on the Stogir host and added 4.08 M on Clang.
Formatting gave 3.36 / 1.35 M and B-tree writes 1.22 / 4.30 M. Exchanging
the **next 71** functions together gave 7.22 / 8.49 M. Optimizing the
interpreter alone would leave most of the gap.

A follow-up with 134 executables and 31 rounds tested the individual
functions in these groups and the record comparisons. Only the interpreter
kept the same sign at all eight placements (4.12 / 4.60 M). Several
individual swaps were smaller than the variation between placements.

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

Use `--off 63` to disable combining equality tests into a range,
bit test or switch. The tool converts this to the signed decimal mask
used by the backend. You can also try it on the membership regression
without the SQLite harness.

```sh
cc=out/bin/stogir-cc
"$cc" -O2 -c tests/72_membership.c -o out/member.o
DECLARATIVE_OFF=-9223372036854775808 DECLARATIVE_OFF_FOR=member \
  "$cc" -O2 -c tests/72_membership.c -o out/separate.o
objdump -d --disassemble=member out/member.o out/separate.o
```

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

### Which callers benefit from C inlining?

Trace a single decision or compare budgets in one emitted function.

```sh
DECLARATIVE_CALLS=1 out/bin/stogir-cc -O2 -fPIC -c "$sql" -o out/trace.o \
  2>&1 | grep '^sqlite3AtoF calls dekkerMul2'
python3 tools/ablate_sqlite.py --clang clang-20 --cpu 3 \
  --sqlite "$sql" --speedtest "$driver" --function sqlite3AtoF --testset fp \
  --inline dekkerMul2=85 --inline sqlite3IsNaN=0 --perf --repeat 21 \
  --json out/experiments/parse.json
python3 tools/ablate_sqlite.py --clang clang-20 --cpu 3 \
  --sqlite "$sql" --speedtest "$driver" --function sqlite3VdbeExec \
  --inline out2Prerelease=0 --inline sqlite3VdbeMemSetNull=0 --inline '*=0' \
  --testset main --perf --repeat 27 --json out/experiments/vm-inline.json
```

The trace has a line for each call the backend looks at: the function
being compiled, the callee, the callee's size, anything that rules it out
or makes the call unlikely, and last its price at that call and the limit.
A price above the limit leaves the call. These settings belong to the
backend, so they do nothing for i386.

`DECLARATIVE_SMALL` sets the limit. `DECLARATIVE_SMALL_IN` and
`DECLARATIVE_SMALL_OF` narrow it to one function being compiled and to
calls of one function; both are exact matches. For those calls it is the
only limit, and zero leaves them all, including the single-use exception.
The other calls keep the usual limits. A larger limit cannot override
recursion checks, calling conventions, stack guards, weak binding or
`noinline`. A smaller one cannot turn off `always_inline`.

Each `--inline` setting gets an independent build. If a helper disappears
in one build, the harness keeps its unused definition there too. It
matches pooled literals by content, restores baseline data order and
checks jump tables. After linking, it verifies **all function addresses
and every text byte outside the caller's reserved space**. The comparison
fails if another function changes or the shared data cannot be matched.
Results include a checksum of the remaining linked text for each layout.

The following was measured with the front end's inliner and its units. On
SQLite 3.47.2, four layouts and 21 rounds per layout, raising the
parser's budget for `dekkerMul2` to 85 removed 67.4 million instructions
from `fp` and **added** 7.9 million cycles in that run. In the formatter,
the same change removed 14.5 million instructions from `orm` with a
cycle difference of less than 0.1 million. In a separate 27-round run,
disabling all discretionary inlining inside `sqlite3VdbeExec` shrank it
from 56,184 to 32,007 bytes and cost 15.9 million cycles on `main`.
The latter comparison checked 1,542 function addresses. Keeping only
`out2Prerelease` out of line gave opposite signs across two builds.
Treat small effects as uncertain until they repeat.

### Which part of decimal parsing costs cycles?

Use the SQLite 3.47.2 amalgamation and matching speedtest1 source. The
capture runs the actual parser inside a Clang build and records the length,
encoding and bytes of each input. It saves the return code and all 64
result bits for every call, including early returns and signed zero.

```sh
python3 tools/replay_atof.py --clang clang-20 --cpu 3 --perf \
  --sqlite "$sql" --speedtest "$driver" --testset fp --size 10 \
  --cc "$before" --candidate "$after" --no-semantic-interposition \
  --repeat 13 --layouts 4 --json out/experiments/parser.json
```

The tool extracts the parser from the preprocessed source and rejects
unrecognized boundaries. Use `--keep` with a new directory to inspect the
corpus and all generated sources. `--whole-only` skips the artificial
call boundaries. With no `--candidate` the tool compares just Stogir and
Clang. All variants must reproduce the entire answer file before timing.
Every timed process verifies an aggregate checksum, with two passes over
the corpus by default. The timings include startup and reading the input
file. The JSON contains raw process measurements and per-pass medians.

On the Ryzen system, all 76 executables matched **525,128** return codes
and doubles (6,301,536 bytes) on `fp`. The table gives millions of cycles
per pass, taking the median over four placement medians. Each row uses a
separate split with its own same-compiler controls. The first letter
selects the parser up to the split, the second selects the remaining
calculation. S means Stogir with C `158b473` and backend `9b71913`.
C means Clang 20.1.8. The last row just exchanges the multiply helper.

| Split after | SS | SC | CS | CC |
| --- | ---: | ---: | ---: | ---: |
| Reading the digits and exponent | 408.07 | 373.58 | 378.36 | 311.86 |
| Normalizing powers of ten | 408.09 | 372.57 | 379.52 | 311.36 |
| Converting the significand to a pair of doubles | 407.53 | 385.18 | 350.60 | 311.10 |
| Everything except `dekkerMul2` | 406.72 | 407.15 | 342.41 | 335.52 |

Moving just the multiply helper to Clang removed 58.3 million instructions
with essentially no cycle savings in the Stogir body. The Clang control
also slowed down when forced to call the helper. Treat each split as a
comparison at a fixed boundary. The deltas cannot be added together.

The intact Stogir parser took 406.56 million cycles against Clang's 307.41.
Backend `73468a5` keeps masked floating-point values in SIMD registers on
x86-64. The new parser took 395.16 million cycles, executing **4.16 million
more** instructions per pass. Paired savings were 11.43 to 12.00 million
cycles over the four placements. A second intact run with default linking
and 17 rounds found 11.43 to 12.52 million cycles saved. This leaves a
substantial gap. The original workload also runs SQL, formatting and
verification code that the replay omits.

## Isolate a change between two Stogir builds

Build the same frontend with backend `810dcaa` and `8dd11a1`, saving the
compiler paths as `before` and `after`. The example uses SQLite's wide-row
ORM test. Its verification step converts many numbers to text.

```sh
python3 tools/compare_revisions.py --cpu 11 --cc "$before" --candidate "$after" \
  --clang clang-20 --sqlite "$sql" --speedtest "$driver" --testset orm \
  --group int=sqlite3Int64ToText --group fp=sqlite3FpDecode \
  --group both=sqlite3Int64ToText,sqlite3FpDecode --group vm=sqlite3VdbeExec \
  --repeat 27 --perf --json out/experiments/decimal.json
```

Both compilers emit assembly. For fixed layouts the tool uses the first
build's order of functions and data. It checks complete named data
definitions, including section, alignment and relocations, even when the
compiler discovers them in a different order. It also checks jump-table
ownership. It carries local jump targets with the selected body and
reserves enough space for either version of
every function. For each layout it verifies all function addresses and
the **complete linked text** against the corresponding byte ranges of
the two controls. The Clang executable supplies the expected verification hash.

If one build inlines the last call to a private helper, the fixed layouts
keep an unused copy of that helper so the following functions stay put.
The report lists these copies under `unused_helpers`. The tool rejects
helpers with shared jump tables, exported definitions or references to
an external symbol of the same name. The ordinary layouts keep the
actual code-size difference.

The `free` pair keeps the compilers' internal layouts. The `fixed` pair
uses the reserved slots. Each `add` row changes just the selected bodies
on the old build. Each `drop` row restores just those old bodies on the
new build. Positive numbers favor the new code in either direction.

For example, the public inlining change at `82636a2` changed 332 of 1,444
functions compiled with `--no-semantic-interposition`. On `orm`, 25 rounds
at four placements measured 4.35 million fewer instructions. Swapping only
`columnMem`, `sqlite3_column_text`, `sqlite3_column_type` and
`sqlite3_column_bytes` accounted for 3.86 million in both directions.
Adding those bodies saved 3.48 million cycles. Restoring the old ones
cost 1.37 million. The full change saved 5.46 million cycles with fixed
addresses and 3.77 million with ordinary layouts. A swap measures an
effect in a particular build. The separate effects need not add up.

Before the earlier decimal conversion change, Callgrind counted 4,748,805
unsigned hardware divides in Stogir's executable. Of those, 2,431,202 were in `sqlite3Int64ToText`
and 2,274,576 in `sqlite3FpDecode`. Clang's executable used 5,342 in
total. Decimal digit extraction requested both quotient and remainder by
ten. Using a shared reciprocal product removed every divide in these two
functions and left 38,008 in the executable.

| ORM change | M cycles saved by adding | M cycles lost by removing |
| --- | ---: | ---: |
| Integer to text | 12.09 | 12.61 |
| Floating-point decoder | 14.47 | 16.24 |
| Both | 27.19 | 27.56 |
| VM interpreter | 0.38 | −0.53 |

All 1,429 emitted functions were checked. Of the 16 changed bodies,
the two number conversions accounted for the observed gain. Changing
all functions saved 26.15 M cycles at fixed addresses and 25.27 M with
ordinary layouts. The interpreter results varied in sign.

In a separate 39-round comparison with four layouts, median ORM cycles
fell from 217.76 M to 190.21 M. Clang took 170.84 M. The gap fell from
27.5% to 11.3%. In 29-round runs, the same backend change saved 4.4%
on `fp` and 0.8% on `main`. A 3% regression on `cte` did not repeat.
Two fixed-address repeats changed sign with less than 1% median change
and identical rounded instruction counts. On SQLite 3.47.2 the stock
`trigger` driver creates `z1` and `z2` and tries inserting into `t1` and
`t2`. The Clang reference fails before the timing comparison.

### What do sibling calls save?

SQLite wraps several functions that return a status in functions returning
`void`. On x86-64 and AArch64, eligible wrappers can jump to the callee
and let it return directly to their caller. Compare against the preceding
backend with `--no-semantic-interposition` and
`--group mutex=pthreadMutexEnter,pthreadMutexLeave`. The change affected
15 of 1,444 SQLite functions on x86-64.

| Workload | M instructions saved | M cycles saved, fixed | M cycles saved, free |
| --- | ---: | ---: | ---: |
| `orm` | 5.67 | 3.67 | 3.78 |
| `main` | 3.34 | 5.62 | −0.43 |
| `fp` | 3.71 | −10.52 | 11.18 |

Across 31 rounds and four placements, only `orm` improved consistently
with both layouts. Changing just the two mutex wrappers saved 3.59 M
cycles. Putting the original pair back cost 4.27 M. The other two workloads
illustrate why an instruction count alone can't establish a speedup.

The caller must keep its frame if a local address escaped. Even a callee
with no arguments can read a local through a global pointer. The regression
in `tests/visibility/sibling-calls.c` publishes such a pointer and calls a
separately compiled function that uses its own stack before reading it.
It checks both returning and discarding the result.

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
UBSan checks. Before timing, it also checks equal inputs, individual
mismatches in the vector body and tail, unaligned starts and odd factors.
This catches errors hidden when a long product wraps to zero. Only the
loop iterations are timed by the process CPU clock.
Optional perf counters cover the whole process.

A reducer removes subexpressions and requires the slowdown to survive at
all four verified kernel addresses. A fresh run adds Clang controls with
vectorization or unrolling disabled. The default threshold is 1.5× and
excludes essentially empty loops. The compiler process time on tiny inputs
includes startup. Use real translation units to measure build speed.

* Replay a prior search directory to verify and rerun the saved source,
  or use its `cases.json` to regenerate the reduced programs from seeds.
  The latter checks that each expression is a pruning of the original.
  Add `--original` to replay the programs before reduction. A search
  directory preserves the exact original source and checks it against
  the first confirmation run. A JSON corpus uses the current generator.
* Use `--against-flag unroll-loops` or `--against-flag vectorize` to
  compare Stogir with itself after disabling one C optimization. Clang
  remains in the measurements. As with `--against-off`, identical
  objects cannot qualify as regressions.
* Add `--baseline path/to/older-stogir-cc` to time an earlier compiler
  in the same rotation. Use `--fail-slow --ratio 1.5` on replay to return
  a failure if any case meets that threshold across all four layouts.
  The JSON is saved before the failure.
* Run `python3 tools/test_experiments.py` to test the harness without a
  SQLite download. Use `CLANG=clang-20` if needed.

The [small corpus](tools/perf_cases.json) preserves 38 expression loops,
three register-pressure cases and five sums. In a replay of the first eight cases, the
pre-vectorization compiler took 4.09–7.46× Clang's CPU time. With unsigned
word expressions and reductions, the median ratios across layouts ranged
from 0.91 to 1.10×. Individual placements still reached 1.39×. On a
separate `mix_words` probe, 23 repetitions gave 43.69 ms before, 8.95 ms
after, and 12.34 ms for Clang. The next search exposed products and a
comparison inside a mask as additional slow cases.

A third search over seeds 1000 through 1383 found eight more reductions.
For example, seed 1291 tested whether an unsigned product by an odd
constant was nonzero. Odd multipliers are invertible modulo 2³², so only
the input needs testing. The same transformation is unsafe for an even
multiplier. With `c170954` and backend `8dd11a1`, that case took 0.49×
Clang's time. Across all 23 cases the median ratios ranged from 0.49 to
1.14× (11 repetitions at each of four placements). The slowest single
placement took 1.43×. These searches target bad cases deliberately.
Their ratios do not describe typical programs.

The fourth search screened 1,024 new loops starting at seed 4800. It
found 15 more reproducible slowdowns. At C `4dae9b8` with backend
`7af7ff6`, the median across the 38 per-case ratios was 0.92× and the
largest was 1.16×. Seed 5289 moved two invariant factors outside a sum
and took 0.49× Clang's time. Seed 4952 took 0.006× because multiplying
enough even factors forces the unsigned result to zero. The optimized
path can skip the entire loop in that case. Short inputs still execute
the original scalar operation.

### Which loops lose time to register pressure?

The pressure generator keeps several independent unsigned recurrences
live and makes a conditional call after the loop. The reducer removes
one recurrence or the conditional call at a time. With `--against-off`,
the denominator is the same compiler with the selected backend passes
disabled in `kernel` alone. Clang remains a measured comparison and its
unoptimized build with trapping UBSan supplies the reference checksum.
The JSON records the object hashes so identical builds cannot qualify.

```sh
taskset -c 3 python3 tools/fuzz_perf.py --cc "$BEFORE" --clang clang-20 \
  --family pressure --against-off 14 --seed 64000 --cases 54 --reps 550 \
  --ratio 1.15 --confirm 5 --reduce 3 --perf --out out/frame-search
taskset -c 3 python3 tools/fuzz_perf.py --clang clang-20 --baseline "$BEFORE" \
  --replay tools/perf_cases.json --reps 1800 --confirm 15 --perf \
  --out out/frame-replay
```

Three reductions retained seven recurrences and the conditional call.
Opening the stack frame late reserved the callee-saved registers throughout
the loop. Allocation then spilled enough values to invalidate the plan,
and moving the prologue back to the entry left the spills in place.
On seed 64016, the generated function had 18 references through `rsp`.
Checking the number of live values by register class after coalescing
removed all 18. Each of the three objects then matched the build with
bit 14 disabled byte for byte. Disabling the pass globally would also
affect functions whose early exits can avoid the prologue.

The remaining gap came from loading seven constant multipliers into
registers at every iteration. Selecting the x86 immediate multiply
directly for a masked low-word product removed those loads. These are
median millions of user cycles across four placements on the Ryzen
machine, using 1,800 kernel calls. The frame change was measured against
the original in 15 rounds. The multiply change was measured against the
frame change in 17 rounds. The Clang column comes from the latter run.

| Seed | Original | Frame change | Both changes | Clang 20 |
| ---: | ---: | ---: | ---: | ---: |
| 64016 | 58.20 | 50.01 | 40.89 | 41.58 |
| 64043 | 59.41 | 49.82 | 40.96 | 41.47 |
| 64048 | 57.38 | 49.84 | 40.60 | 41.47 |

These are deliberately reduced programs. On SQLite's `main` workload
the multiply change affected 14 functions and had no measurable effect
on instruction count. At fixed function addresses the difference was
under 0.1% over 27 rounds and four placements.

### Can independent reads shorten a loop's dependency chain?

The `sums` generator mixes one or two array reads with a recurrence
using shifts, multiplies and bit operations. It varies the accumulator
width, masks intermediate values and sometimes makes the final sum
feed two expressions. The reducer can remove a use or prune the expression
while preserving an array read and a dependence on the previous result.

```sh
taskset -c 3 python3 tools/fuzz_perf.py --clang clang-20 --family sums \
  --against-off 43 --seed 98000 --cases 180 --reps 925 --ratio 1.12 \
  --perf --out out/experiments/sums-off
taskset -c 3 python3 tools/fuzz_perf.py --clang clang-20 --family sums \
  --seed 98000 --cases 150 --reps 1150 --repeat 4 --ratio 1.25 \
  --reduce 5 --perf --out out/experiments/sums-clang
python3 tools/compare.py --clang clang-20 --repeat 53 --keep out/examples
```

On x86-64, bit 43 controls both signed-load ordering and the scheduling
of loop sums. Starting a sum with the available reads lets the processor
work on them while the previous result is still in flight. An intermediate
sum with another user must retain its value. A mask on an intermediate
sum can only be crossed here if the result has the same mask.

The SHA-256 program from `compare.py` processes 16 MiB. Over 23 interleaved
rounds at offsets 0, 16, 32 and 48 on the Ryzen machine, the median
millions of user cycles were 219.40 before, 208.44 with one read moved
ahead of the dependent term, 187.63 with both, and 201.11 with Clang 20.
Disabling bit 43 on backend `703b123` reproduced the original object
from `2e6a21a` byte for byte, both with C `36be231`. The last
two Stogir schedules retired the same 1,154 million instructions. Their
different runtimes show why counting instructions alone missed this gain.
Only one SQLite function changed and no consistent speedup was measurable
on `main`, `orm` or `fp`.

None of the 180 generated cases reproduced a 12% slowdown against bit 43
disabled in all four layouts. The Clang comparison found a different
issue. Three reductions, including seed 98023, boil down to
`acc = (acc << k) + x[i]` on 32-bit words with `k >= 16`. Two shifts
discard the entire incoming value. Clang unrolled the loop and computed
the required values for the final group after the loop. At that point
Stogir processed each word. The original seed also had a mask that discarded
all shifted bits. Check the original and reduced sources separately
when testing a fix.

### What changed after unrolling unsigned loops?

```sh
replay_loops() {
  name=$1
  shift
  taskset -c 3 python3 tools/fuzz_perf.py --clang clang-20 --perf \
    --replay tools/perf_cases.json --reps 1920 --confirm 9 \
    --baseline "$old_cc" --out "out/experiments/$name" "$@"
}
replay_loops reduced
replay_loops original --original
taskset -c 11 python3 tools/fuzz_perf.py --clang clang-20 --perf \
  --family sums --seed 98000 --cases 240 --reps 1200 --repeat 4 \
  --against-flag unroll-loops --ratio 1.09 --reduce 5 --confirm 7 \
  --out out/experiments/unroll
```

Set `old_cc` to a build of C `8267f6a` with backend `703b123`. The
comparison below used C `a323a2a` with backend `bcc4e19` for the new
compiler. Each entry is the median of four layout medians, in millions
of user cycles. Each layout used nine interleaved rounds on the same
core. The five selected sums all ran faster, but their reductions
did not always capture the same cause.

| Seed | Original before | After | Clang 20 | Reduced before | After | Clang 20 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 98023 | 33.32 | 7.70 | 7.75 | 17.69 | 4.01 | 3.96 |
| 98041 | 49.06 | 26.06 | 29.53 | 25.45 | 17.67 | 17.68 |
| 98044 | 57.59 | 33.32 | 33.36 | 10.07 | 5.92 | 6.86 |
| 98106 | 64.88 | 33.35 | 33.37 | 17.74 | 4.05 | 3.95 |
| 98123 | 80.64 | 17.61 | 17.63 | 17.67 | 4.05 | 3.94 |

Unrolling exposes adjacent shifts to the backend. It can remove shifted
bits discarded by every user, combine successive shifts, and distribute
a logical right shift across a private bitwise expression. On the
original 98041, an independent trial held the unroller fixed. It took
38.76 million cycles before the shift and scheduling changes, 31.84 with
the shift change alone, 31.38 with scheduling alone and 24.64 with both.
The combined version retired **more** instructions than the first.

Across all 46 cases the geometric mean of the four-layout median cycle
ratios to Clang was 0.91 for the reductions and 1.12 for the originals.
For instance, reducing 5289 discarded a loop-invariant comparison.
The second search also found five cases that ran faster with unrolling
disabled, including 98210. These searches select difficult cases.
They do not estimate whole-program performance.

### Can the compiler avoid work inside the loop?

A scan of 1,536 generated unsigned loops starting at seed 208000 found 24
distinct reductions that exceeded 1.35× Clang's runtime at all four
placements. To replay them, set `old_cc` to C `158b473` built with backend
`9b71913`. Set `new_cc` to the compiler with the word optimizations
built with backend `0564d04`.

```sh
for form in reduced original
do
    option=
    if [ "$form" = original ]; then option=--original; fi
    taskset -c 7 python3 tools/fuzz_perf.py --clang clang-20 --perf \
      --replay tools/word_cases.json $option --reps 1800 --confirm 9 \
      --cc "$new_cc" --baseline "$old_cc" --ratio 1.35 \
      --out "out/experiments/words-$form"
done
```

The table uses CPU time inside the common driver. For each layout, divide
the two median times. Take the median of those four ratios per loop, then
the median across loops. The final two columns count loops whose median
ratio was at least 1.35. The separate slow-case filter in `fuzz_perf.py`
requires a slowdown at **every** placement and excludes trivial reference
times. New timings can change how many of the original cases qualify.

| Corpus | Before / Clang | After / Clang | Slow before | Slow after |
| --- | ---: | ---: | ---: | ---: |
| 24 original programs | 2.020× | 0.980× | 24 | 3 |
| 24 reductions | 1.613× | 0.941× | 23 | 2 |
| 128 unseen programs | 1.009× | 0.994× | 3 | 3 |

The unseen programs were the consecutive expression seeds 421000 through
421127, with five rounds of 1,900 calls per placement. Their median was
already close to parity. The 24 selected cases measure specific losses.
They do not estimate an average program's speedup. The final compiler
reproduced the measured object hash for all 176 programs.

For example, an unsigned bitwise AND of two words cannot exceed either
one. A comparison whose result must be zero can disappear, and an
invariant sum can often be computed once. The vectorizer now propagates
both required and possible bits through unsigned arithmetic and combines
comparisons of the same operands. It bounds the depth of each query.
On x86-64 a product shifted left by at least 16 only needs the low
halfword of each 32-bit product. The backend uses `pmullw` when no other
use needs the full product. Run `z3 tools/word_facts.smt2` for thirty-five
bit-vector checks. All should print `unsat`. The cross-target checker
below tests generated code, including the scalar tails and whole arrays.

In 31 shuffled pairs on a 1,024-loop translation unit, compiler
instructions fell 1.65% and the object shrank from 432,800 to 420,664
bytes. Compiling SQLite at `-O2 -fPIC` over 23 shuffled rounds changed
compiler instructions by +0.02% and paired median cycles by +0.19%
(bootstrap 95% interval −1.60% to +1.04%). The SQLite object matched the
one produced with just the floating-point change in backend `73468a5`.

### When does a predicate need to become zero or one?

The vector comparison instructions produce all ones in a true lane.
Combining predicates with AND, OR and XOR can use those bits directly.
Multiplication of two predicates is AND. Multiplication of a predicate
by an arbitrary word selects that word or zero. A sum can subtract the
mask. A store of a comparison result still needs C's zero or one.

The first attempt made seed 953015 slower. Shifting a product of two
comparison results right by five always gives zero. Tracking the bits
that a zero-or-one multiplier can set exposes a constant fill. A hosted
build may use `memset` when the four bytes match. Freestanding builds,
disabled builtins and translation units defining `memset` keep the loop.
Separate cases benefit from multiplying two invariant factors once.

Repeat the preceding commands with `tools/mask_cases.json` and
`--reps 5200`. This second search screened 4,096 expressions starting
at 771000. It retained 32 slow cases. The last row uses 192 consecutive
seeds starting at 953000. Seed 953015 from that group guided the fix,
so the last row includes a known regression. All rows use nine rounds
and four layouts, with the same CPU-time aggregation as above.

| Corpus | Before / Clang | After / Clang | Slow before | Slow after |
| --- | ---: | ---: | ---: | ---: |
| 32 original programs | 2.257× | 1.899× | 32 | 24 |
| 32 reductions | 1.922× | 1.496× | 32 | 22 |
| 192 consecutive programs | 1.013× | 0.998× | 6 | 5 |

The objects changed for 17 original programs and 19 reductions. Every
changed case in those two groups got faster in the replay. The original
case at 953015 went from 3.094× to 0.995×. On 65,536 expression loops,
32,768 pressure loops and 32,768 sums, all 84 inputs per loop matched
the reference on x86-64, i386 and Arm64.

### Which operands still affect a comparison?

The reductions in `tools/mask_cases.json` include these examples. All
operands are unsigned 32-bit words. Each comparison gives zero or one.

* In seed 772941, `x * (y < x) == y` cannot be true when `y < x`.
  Otherwise it needs `y == 0` and `x <= y`. A single test of
  `(x | y) == 0` covers both conditions.
* In seed 773552, `(y >> 31) < (y < 3863205502u)` requires a clear top
  bit. Every such word already satisfies the second comparison.
* In seed 772969, `(x == k) & (seed == x)` can compare the invariant
  `seed` against `k` once. When `x != k`, that result is irrelevant.
* In seed 772213, `((x >> 6) << 30) >> 26` moves the surviving bits
  right by two. Only input bits six and seven reach the result.

Separately, changing the order of loads and stores matters even when
the instruction count stays the same. Once the overlap checks succeed,
the vector loop can store each result before loading the next pair of
vectors. In 13 rounds at four offsets with 13,500 repetitions, this
changed 772941 from 3.88 to 3.29 ms, against Clang's 3.21 ms. On all 32
reductions, the median CPU ratio changed from 0.996 to 0.985. Nine
cases at or above 1.18× fell to seven. On the separate 24 reductions
in `tools/word_cases.json`, the ratio changed from 0.924 to 0.926 with
two above the threshold in both builds. These are selected slow cases.
They do not estimate how often an application will benefit.

### Does the loop need a multiply or an add?

Two unsigned reductions from `tools/word_cases.json` isolate different
reasons for doing too much work. At seed 208810, `(y & 1317710646u) >> 30`
can only be zero or one. Multiplying by this value selects either zero
or the entire other factor. Negating the bit makes a vector mask.
At seed 208723, `x + seed < x` detects carry. Testing `x > ~seed` moves
the complement outside the loop and saves the addition. The corresponding
borrow test `x < x - seed` reduces to `x < seed`.

These are median CPU milliseconds from 21 shuffled rounds at each of
four code offsets on x86-64. The baseline used C `a54dfdb` and backend
`3efddac`. The two changes were enabled separately in sequence.

| Seed | Baseline | With one-bit selectors | Also simplify carry and borrow | Clang 20 |
| --- | ---: | ---: | ---: | ---: |
| 208810 | 12.22 | 7.99 | 7.97 | 7.48 |
| 208723 | 6.72 | 6.70 | 4.64 | 4.71 |

### When does a comparison need the whole word?

For an unsigned comparison `v < k`, a boundary divisible by four makes
the low two bits of `v` irrelevant. In seed 772453 the loop compares
`y ^ (x & (seed == k))` with `k = 3613540140u`. The second term can
only flip bit zero. Removing it saves the entire load of `x`. For
`v <= k`, use the boundary `k + 1` in 33 bits. Equality can observe
every bit, and an addition can carry into the bits being compared.

Seed 771199 adds `(y == x) < (x == k)` to a running count. This needs
`x == k` and `y != k`. Full vector masks are zero or minus one, so a
signed comparison can combine two masks when one is inverted. Reusing
the guard's constant in both equalities also lets them run independently.

| Change to seed 771199 | Median CPU ms | Million retired instructions |
| --- | ---: | ---: |
| Before | 6.88 | 190.93 |
| Compare masks | 5.70 | 168.87 |
| Also substitute the constant | 5.12 | 152.36 |
| Clang 20 | 5.10 | 168.22 |

These runs used 21,500 calls, 23 shuffled rounds at four offsets and
the same driver. In the same experiment, 772453 took 7.57 ms before
and 4.89 ms after, against 5.04 ms for Clang. In a separate 15-round
replay of 32 saved reductions with 15,000 calls, only these two objects
changed. The worst median went from 1.508× to 1.144× Clang and the
median across all 32 moved from 0.954× to 0.960×. Individual offsets
can still be slower. Use `--original` to check the complete inputs
separately. For example, the original 772539 still took 3.41× Clang's
time even though its reduction took 0.80×.

The generator exercises all comparison orders and both sides of
power-of-two boundaries, including pairs that use different inputs.
It also includes two-bit factors and comparisons against unrelated
values where the selector and carry rewrites would give a wrong answer.
The overlap test in `tests/68_unsigned_streams.c` also checks two sources
that can each read a previous store.

```sh
python3 tools/check_word_loops.py --family fixed --cases 7680 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family gated --cases 1728 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family shift-tests --cases 10416 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family shift-runs --cases 32768 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family selectors --seed 49152 --cases 32768 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family wrap --seed 0 --cases 7776 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family thresholds --seed 0 --cases 13824 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family prefixes --seed 0 --cases 17856 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family masks --seed 1632768 --cases 65536 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family carry --seed 0 --cases 4536 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family partitions --seed 0 --cases 5184 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family shift-pairs --seed 0 --cases 4960 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --family bit-folds --seed 0 --cases 10368 --i386 --arm64 "$SYSROOT"
```

### What did reducing the loop remove?

A reduced case can preserve one slow operation and lose another. Replay
the complete inputs as well. Start with a compiler built from C revision
`1b2ddd9` and backend revision `4d74484` in `$BEFORE`.

```sh
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 15750 --confirm 17 --ratio 1.18 --perf \
  --original --replay tools/mask_cases.json --out out/mask-originals
```

Repeat without `--original` in a second output directory. The table
shows the median over four layouts of each loop's ratio to Clang 20.
The last column counts loops whose median was at least 1.18×.

| Inputs | Compiler | Median across loops | Worst median | Slower by at least 18% |
| --- | --- | ---: | ---: | ---: |
| Original | Before | 1.064× | 3.614× | 13/32 |
| Original | After | 0.963× | 1.151× | 0/32 |
| Reduced | Before | 0.942× | 1.093× | 0/32 |
| Reduced | After | 0.945× | 1.097× | 0/32 |

Fifteen original objects changed, compared with three reductions.
The collection was selected for earlier slowdowns. Its median says
little about how often these cases occur in an application.

* In 772539, `0u - y == 1555601639u` fixes `y` to a value greater
  than one. The other test, `(unsigned)(x < seed) < y`, must then
  succeed. Removing the load of `x` moved the original from 3.383×
  to 0.837×.
* In 772941, a masked `y == x` is multiplied by `y < x`. The product
  is always zero. Comparing it with `y` only needs a test of `y == 0`.
  The original went from 3.614× to 0.825×.
* In 772701, the guard `x == 830325455u` makes the other comparison
  `y + x < (x ^ y)`. The left side wraps exactly when the comparison
  succeeds because `2 * (x & y)` fits in 32 bits. With the high bit set
  in both operands, that reasoning fails. The original went from
  1.746× to 0.755×. The carry tests include that counterexample.

### Can a faster loop still do unnecessary work?

A separate replay of 256 consecutive expressions caught a regression
in an intermediate build. Generate the inputs without a timing screen
so that exceptionally fast reference cases stay in the set.

```sh
mkdir -p out
PYTHONPATH=tools python3 - <<'PY' > out/extra-words.json
import json
from fuzz_perf import generate
print(json.dumps({n: generate(n).record() for n in range(1598000, 1598256)}))
PY
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 10400 --confirm 9 --ratio 1.18 --perf \
  --replay out/extra-words.json --out out/extra-words
```

Seed 1598214 multiplies a per-element comparison by a comparison
that stays fixed throughout the loop. Folding multiplication to AND
added an unnecessary `& 1` to the invariant. That hid the opportunity
to skip the scan when the comparison is false. In 21 interleaved rounds
with 27,000 calls, restoring the guard cut retired instructions from
107.73 million to 2.59 million. Separately, the comparison itself is
`(seed ^ k) == (seed & k)` for a nonzero constant. The two words have
no common set bit, so equality requires `(seed | k) == 0`. Eliminating
the scan left 2.16 million instructions including the driver, the same
as Clang. Both function bodies consisted of a move and a return. Ratios
of such short timings are particularly sensitive to noise.

### Which operations can leave a bitwise reduction?

Every vector prefix contains an even number of elements. A fixed
XOR cancels in an XOR reduction and each bit forced by OR cancels to
zero. Shifts and fixed AND masks can also be applied after reducing
the words. Zero the upper 32 bits before each logical right shift,
then combine the seed and process the scalar tail as written. In a
subtraction, adding the all-ones comparison mask directly avoids
converting it to a C integer first.

These are selected cases from the preceding 256 inputs. The baseline
used C `4b57ec8` and both compilers used backend `4d77bb8`. The times
are medians in milliseconds for 17,800 calls over 15 shuffled rounds
at each of four code offsets, with identical checksums.

| Seed | Operation | Before | After | Clang 20 |
| --- | --- | ---: | ---: | ---: |
| 1598043 | XOR of shifted and masked equalities | 6.76 | 4.18 | 4.64 |
| 1598197 | XOR of shifted equalities | 5.57 | 4.17 | 4.28 |
| 1598165 | Subtract a comparison before XOR | 5.23 | 4.20 | 4.20 |
| 1598245 | Product gated by a seed bit | 16.46 | 16.45 | 13.02 |

The last loop writes an array. Clang branches on the seed bit before
the loop, avoiding the multiply on one path. Stogir computes the
product and masks it. The reduction change leaves that gap open.

### How wide does each vector product need to be?

In the original loop for seed 209426 the two factors are shifted
left by 9 and 13 before multiplication. Only ten bits of the product
survive. On baseline x86-64, SSE2 needs two unsigned multiplies and
several shuffles to multiply four full words. A single `pmullw` gives
the right low 16 bits in each word. The final shift discards the rest.
The backend can follow this through single-use sums, differences,
products and bitwise operations. It stops at right shifts and shared
values. Arm64 already has a four-word vector multiply.

With 24,500 calls and 23 interleaved rounds at each of four offsets,
the x86-64 loop fell from 23.18 to 11.32 ms of CPU time. Clang 20
took 19.51 ms. The Stogir function shrank from 561 to 377 bytes.
The reduced case leaves out one multiply and the final mask. Use
`--original` to keep both.

```sh
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --perf --reps 24500 --confirm 23 --original \
  --replay tools/word_cases.json --out out/word-originals
python3 tools/check_word_loops.py --family low-products --seed 0 --cases 7680 \
  --i386 --arm64 "$SYSROOT"
```

### When can a store loop skip a product?

In seed 1598245 the low bit of `seed` multiplies a product of two
changing factors. The vector loop used to compute both multiplies
on every iteration. Testing the bit once makes the product disappear
when it is zero. With the bit set, the loop needs just the product.
Each version handles two vectors at a time, sharing the original
overlap check and scalar tail. A factor such as `seed & 3u` or
`y[i] >> 31` cannot serve as that fixed flag.

At 20,300 calls and 23 rounds per layout, the loop fell from 16.82
to 10.82 ms on x86-64. Clang 20 took 12.17 ms. The new Stogir code
ranged from 0.71 to 1.04 times Clang's time by offset. A separate
run with 4,099 elements held the bit fixed throughout the process.
The change saved 0.63 ms with the bit set and 9.05 ms with it clear.

```sh
mkdir -p out
PYTHONPATH=tools python3 - <<'PY' > out/store-gate.json
import json
from fuzz_perf import generate
print(json.dumps({1598245: generate(1598245).record()}))
PY
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 20300 --confirm 23 --perf \
  --replay out/store-gate.json --out out/store-gate
python3 tools/check_word_loops.py --family store-gates --seed 0 --cases 4704 \
  --i386 --arm64 "$SYSROOT"
```

### When the index is also part of the stored value

The inner loop in [index.c](benchmarks/small/index.c) is a
`do ... while` with one assignment and one increment. The compiler
used to handle packed stores only in `for` loops with an invariant
or stream-based right-hand side. The wider version also has an
implicit conversion from `int` to `long` in the exit test.

The first implementation started each group with four vectors containing consecutive
indices. Each vector advances by 16. A short range or a dependence on
an earlier store in the same group takes the scalar path. A post-test
loop used to reserve at least one scalar iteration, including when its initial
counter is already past the end. A signed 64-bit range needs an order
check because a negative length can wrap to a positive number.

On x86-64 Linux, 27 rounds at each of four code placements gave the
following CPU times in ms. The driver makes 32,768 calls and varies the
length from 2,017 to 2,048 words. The baseline is C `8e05346`. Both
Stogir builds used backend `f309e97`.

| Counter | Before | Packed | Clang 20 | Stogir instructions before / after |
| --- | ---: | ---: | ---: | ---: |
| `int` | 29.82 | 3.38 | 5.52 | 467.13 M / 82.58 M |
| `long` | 15.62 | 3.38 | 5.46 | 400.53 M / 82.46 M |

The extra paths grew the functions from 29 and 26 bytes to 328 and
342 bytes. Clang used 307 bytes for each. The timing covers long,
separate arrays. The correctness check also compares empty ranges,
negative starting indices, short tails and overlaps in both directions
against an unoptimized Clang build with trapping undefined behavior
checks. It compares the final index and every array word.

```sh
python3 tools/bench_small.py --case index --clang clang-20 --before "$BEFORE" \
  --cpu 3 --repeat 27 --builds 15 --perf
python3 tools/check_indices.py --clang clang-20 --cases 840 --batch 56 \
  --i386 --arm64 "$SYSROOT"
```

### Short indexed stores and exact multiples

For 32 words the original post-test loop ran one group of 16 and
then 16 scalar iterations. Now the second group finishes the loop.
With eight to fifteen words left, two of the four index vectors
already contain the next eight indices. Reusing them leaves at most
seven scalar iterations. Ranges shorter than eight skip the alias
checks. A failed guard still executes the first scalar iteration of
`do ... while`, even if the starting index is already past the end.

These are median CPU milliseconds on x86-64 across four placements
and 27 rounds. Each row gives the times for `int` and `long` counters
respectively. The baseline uses C `18b2652` with backend `b7cb858`.
The new build includes backend `ebcb4ff`, including the change to
loop rotation. Compare columns within each row since the driver
adjusts the call count for each range.

| Words per call | Before | After | Clang 20 |
| --- | ---: | ---: | ---: |
| 1–16 | 6.37 / 4.86 | 2.71 / 2.69 | 2.98 / 2.98 |
| 17–48 | 3.66 / 3.71 | 2.71 / 2.66 | 2.83 / 2.83 |
| 32 | 7.08 / 6.16 | 2.71 / 2.67 | 3.02 / 2.98 |
| 2,017–2,048 | 3.58 / 3.54 | 3.58 / 3.54 | 5.77 / 5.77 |

The functions grew from 290 and 300 bytes to 327 and 324 bytes.
For 32 words with an `int` counter, instructions fell from 179.48
million to 87.20 million for the same 1,048,576 calls.

```sh
python3 tools/bench_small.py --case index-tiny --case index-short \
  --case index-exact --case index --clang clang-20 --before "$BEFORE" \
  --cpu 11 --repeat 27 --builds 11 --perf
```

### When both loads cancel

Seed 1598092 from the word-loop generator reduces to this expression.

```c
uint32_t acc = seed;
for (size_t i = 0; i < n; ++i)
    acc += ((uint32_t)((x[i] - x[i]) < seed) << 25) == (x[i] - x[i]);
```

Both subtractions produce zero. The loop adds one per iteration
exactly when the seed is zero. Stogir had already eliminated the
loads and loop, but the remaining code branched on the length
and multiplied by a zero-extended comparison. In separate trials,
eliminating just the branch barely changed the timing. Replacing
the multiply by a conditional move accounted for most of the gain.

For an arbitrary starting index, select the larger of the starting
index and the exclusive bound, then subtract the starting index.
This gives both the final index and a count of zero for an empty
range. Addition uses the count and XOR uses its low bit. This
applies only after the remaining operand is known to be invariant
and safe to evaluate on empty input.

With 630,000 calls per process, 23 rounds and four placements on
x86-64, the median CPU time relative to Clang 20 went from 1.55
to 0.924. Instructions dropped from 21.65 million to 19.76 million
and branches from 2.72 million to 2.09 million. The comparison
starts at C `a374e99` and backend `ebcb4ff`. The second build uses
backend `094f926`. [The regression test](tests/84_invariant_counts.c)
also checks negative starts, empty inputs with null pointers and
the index after the loop.

```sh
PYTHONPATH=tools python3 - <<'PY' > out/invariant.json
from fuzz_perf import generate
import json
print(json.dumps({1598092: generate(1598092).record()}))
PY
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 630000 --confirm 23 --perf \
  --replay out/invariant.json --out out/invariant
```

### Fixed work inside packed comparisons

Two small stores from the generator initially took about 1.21 times
as long as Clang 20. The first compared unsigned words after an XOR
with a constant. The packed comparison flips both sign bits to use
a signed instruction. Combining that flip with the preceding XOR
removes one instruction for every four words. The second subtracted
the same three fixed quantities from every word. Grouping those
subtractions allows the sum to be computed before entering the loop.
Unsigned arithmetic makes the grouping valid even on wraparound.

The baseline is C `1f62374`. Both builds used backend `6a15325`.
The table shows median CPU milliseconds and millions of retired
instructions on x86-64 for 38,200 calls per process, 31 rounds
and four placements.

| Seed | Work | Before ms | After ms | Clang ms | Instructions before / after / Clang |
| --- | --- | ---: | ---: | ---: | ---: |
| 1598015 | Constant XOR | 13.03 | 10.14 | 10.75 | 348.58 / 309.46 / 336.54 |
| 1598164 | Repeated subtraction | 19.61 | 15.42 | 16.68 | 504.20 / 426.05 / 454.50 |

The paired ratios to Clang ranged from 0.60 to 1.01 for the first
case and 0.91 to 0.99 for the second. The first case is sensitive
to code placement. [The boundary tests](tests/85_word_constants.c)
also include a sign-bit XOR and a subtrahend that varies with the index.

```sh
PYTHONPATH=tools python3 - <<'PY' > out/fixed-words.json
from fuzz_perf import generate
import json
print(json.dumps({s: generate(s).record() for s in (1598015, 1598164)}))
PY
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 38200 --confirm 31 --perf \
  --replay out/fixed-words.json --out out/fixed-words
```

### Shifting and adding comparison results

Both loops below store a word for every pair of inputs. In seed 1598031
the sum of a word and a predicate equals zero if the word equals the
negated predicate. This covers both zero and unsigned wraparound. The
packed comparison already produces that negation as an all-ones or
all-zero mask. Seed 1598252 shifts a comparison left by nine. Selecting
bit nine from the mask saves a separate shift.

The baseline is C `14c00dc`. Both builds used backend `6a15325`. The
second build also skips overlap checks for distinct, unchanged pointer
parameters when one is `restrict` qualified. A separate run changing
only those checks saved about 306,000 instructions over 38,200 calls
on the shift case. The per-element changes account for most of the
savings. These x86-64 medians cover 31 rounds at four placements.

| Seed | CPU ms before | CPU ms after | Clang 20 ms | Instructions before → after (millions) | Clang (millions) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1598031 | 17.31 | 15.78 | 14.66 | 455.12 → 415.62 | 415.16 |
| 1598252 | 20.28 | 18.58 | 17.47 | 533.24 → 493.81 | 493.35 |

The instruction totals nearly agree. Stogir still used about 7% more
CPU time. Compare all placements before attributing that difference to
one instruction. [The overlap tests](tests/86_restrict.c) include a
reassigned source pointer and a third stream that can depend on stores.

```sh
PYTHONPATH=tools python3 - <<'PY' > out/word-predicates.json
from fuzz_perf import generate
import json
print(json.dumps({s: generate(s).record() for s in (1598031, 1598252)}))
PY
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 38200 --confirm 31 --perf \
  --replay out/word-predicates.json --out out/word-predicates
```

### Word arithmetic and loop-carried values

[Twelve small loops](tools/loop_cases.json) preserve both wins and
remaining slow cases. The first eight are reductions from an expression
search starting at 1835008. The last four are distinct running sums
from a search starting at 1835776. They were selected for slow generated
code. Report their results separately from whole-program benchmarks.

```sh
python3 tools/fuzz_perf.py --cc out/bin/stogir-cc --baseline "$BEFORE" \
  --clang clang-20 --reps 24000 --confirm 21 --perf \
  --replay tools/loop_cases.json --out out/loop-replay
python3 tools/bench_small.py --case add --case add-short --case add-eight \
  --case recurrence --cc out/bin/stogir-cc --before "$BEFORE" \
  --clang clang-20 --repeat 17 --perf --json out/loop-lengths.json
```

* In 1835513 only bit zero of a square survives. At that bit the
  square equals its input. In 1835322 two products share a factor.
  Factoring it out saves one packed multiply per vector.
* In 1835468 the subtrahend is a multiple of 2048. Negating it
  preserves that property, and adding zero or one cannot affect
  the high bits. [The correctness test](tests/87_word_factors.c)
  reverses the operands too, where borrowing does matter.
* In 1836097 the same value appears twice in a chain of XORs.
  Removing both occurrences shortens the path to the next iteration.
  Replay this case with different backend builds.

The addition cases use the same source with and without `restrict`.
The eight-element version isolates the entry threshold. The short
version cycles through lengths 1–32 and the long version through
993–1024. For simple stores a 16-word body can finish another eight
words in two vectors. This duplicates part of the body, so compare
code sizes as well as cycles.

The [recurrence benchmark](benchmarks/small/recurrence.c) changes only
the grouping of three unsigned addends. In one x86-64 trial of 17 rounds
and four placements, both Stogir versions executed 126.46 million
instructions. Adding the last two results first took 67.28 million
cycles. Adding the older result to the new input first took 35.21
million cycles. Clang 20 took 42.79 and 42.89 million cycles. In the
second grouping, one addition can start before the newest result is
available. Inspect the unrolled body to see whether the generated code
preserves that independence.

### Check correctness on a larger sample

```sh
python3 tools/check_word_loops.py --clang clang-20 --cases 65536 \
  --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --clang clang-20 --family pressure \
  --seed 64000 --cases 32768 --batch 128 --i386 --arm64 "$SYSROOT"
python3 tools/check_word_loops.py --clang clang-20 --family sums \
  --seed 98000 --cases 32768 --batch 128 --i386 --arm64 "$SYSROOT"
python3 tools/check_branches.py --clang clang-20 --cases 131072 \
  --i386 --arm64 "$SYSROOT"
python3 tools/check_fields.py --clang clang-20 --cases 131072 --batch 128 \
  --seed 8192 --i386 --arm64 "$SYSROOT"
```

Omit either optional target if its runtime is unavailable. The Arm64
check needs `qemu-aarch64` and a Linux sysroot. The checker builds 256
loops per translation unit by default. For each loop it compares the
return value and both complete 100-word arrays against a native Clang
`-O0` build with trapping UBSan. This includes the words before and after
the active range. The 84 combinations exercise zero lengths, unaligned
vector accesses, tails, exact groups, equal words, odd factors, zeroes
and isolated bits. All three targets use little-endian words.
Use `--seed N --cases 1` to repeat a reported mismatch.

The second checker generates equality and inequality tests on signed and
unsigned integers of four widths. It covers ranges with holes, repeated
values after narrowing, writes between tests, volatile accesses and
different destinations for matching cases. Each function runs on 1,024
inputs around the tested constants and with higher bits set. It checks
the result and a count of side effects against the same Clang oracle.
With C `3891070` and backend `e13b4ca`, all three targets matched for
branch seeds 0–131071 and loop seeds 131072–262143.

The field checker updates bytes of 16-, 32- and 64-bit local integers
across branches, switch fallthroughs and loop back edges. It includes
unaligned copies, repeated writes to the same byte and whole-value
replacements. Each function runs on 36 combinations of inputs and loop
counts. With C `7adab88` and backend `06af7ec`, all three targets
matched for field seeds 8192–139263. C `599109f` passed the next 65,536
seeds with the same backend.

## What costs time in Lua dispatch?

Use two clean copies of Lua 5.4.7 and the same build flags. On Linux
with the Readline development files installed, run the following from
this repository. Use absolute paths for the two source directories.

```sh
make -C "$lua_stogir/src" -j4 CC="$PWD/out/bin/stogir-cc" linux-readline
make -C "$lua_clang/src" -j4 CC=clang-20 linux-readline
python3 tools/bench_lua.py --stogir "$lua_stogir/src/lua" \
  --clang "$lua_clang/src/lua" --perf --cpu 3 --repeat 27 --json lua.json
```

Add `--before /path/to/older/lua` for a third interpreter. Each program
runs in a fresh process. The tool compares stdout against the Clang
warmup, shuffles the order for each round and records every sample.
The JSON includes the exact Lua programs and executable hashes.
Use `--case number` or `--case float` to isolate a loop.

To separate the VM from table operations and garbage collection, keep
both build directories and their object files. On x86-64 Linux, try

```sh
python3 tools/compare_lua.py --stogir "$lua_stogir/src" --clang "$lua_clang/src" \
  --linker clang-20 --cpu 3 --perf --repeat 17 --json lua-swaps.json \
  --case alloc --case parse --case number --group vm=lvm.o --group gc=lgc.o \
  --group table=ltable.o --group allocator=ltable.o,lgc.o,lmem.o \
  --group parser=lparser.o,lcode.o,llex.o
```

The tool checks the source files, library order and archive members.
It links the objects directly, reserves a common text slot for each
selected object and checks the addresses of surrounding functions.
Each swap runs in both directions at four placements. Every result must
match the original Clang interpreter, including warmups. A positive
paired difference means the Clang object was faster. Look for agreement
across placements and both hosts. The relinked controls can differ from
the original executables, and the effects of separate swaps can overlap.

With C `c90cc3e` and backend `06af7ec`, the ten programs had geometric
mean ratios of 0.989× Clang's CPU time, 0.989× its cycles and 1.031×
its instructions. The range matters. Integer arithmetic took 0.838×
Clang's CPU time, sorting 1.094× and parsing 1.128×. All ten results
matched. The Lua 5.4.7 test suite also passed on the Stogir build.
The same trial gave 0.857× the CPU time of a build from before the
following dispatch and inlining changes.

To isolate dispatch, use the integer and float programs with 10,000
iterations each and count instructions exclusive to `luaV_execute`
under Callgrind. Link each interpreter without PIE for address matching.
The two changes remove work repeated at every dispatch.

| Code in the interpreter loop | Integer | Float |
| --- | ---: | ---: |
| Original | 2,190,449 | 5,320,656 |
| Direct dispatch through a constant array of label pointers | 1,890,380 | 4,660,550 |
| Also move a conversion into just the switch arms that use it | 1,590,321 | 4,000,461 |
| Clang 20 | 1,750,337 | 4,090,486 |

The original code loaded a label from the array and then mapped the
label back to a destination. C `8d0b6e4` uses the array index directly.
The second saving came from backend `aa0831c`. Integer-to-float conversion
for a few handlers had been scheduled before every switch. Sorting had
a different cause. Inlining just the decision tree in `index2value`
reproduced the improvement from the more general rule in C `7adab88`.

## Does an object help on more than one workload?

Use a single clean CPython 3.12.8 source tree and two fresh build directories
on x86-64 Linux. Capture the full link command in each build. For example,
with an absolute source directory in `src`, run the following from this repo.

```sh
export PYTHONHASHSEED=738 LC_ALL=C.UTF-8
work=$(mktemp -d)
stogir=$PWD/out/bin/stogir-cc
clang=$(command -v clang-20)
for name in stogir clang; do
  mkdir "$work/$name"
  cc=$stogir
  if [ "$name" = clang ]; then cc=$clang; fi
  (cd "$work/$name" &&
   "$src/configure" "CC=$cc" 'CFLAGS=-O2 -g0' --without-ensurepip &&
   make -j8 >make.log 2>&1) || exit 1
done
python3 tools/compare_cpython.py --linker "$clang" --cpu 11 --perf \
  --stogir "$work/stogir" --clang "$work/clang" --test sort \
  --iterations 3 --repeat 13 --group long=Objects/longobject.o \
  --group list=Objects/listobject.o \
  --group both=Objects/longobject.o,Objects/listobject.o \
  --json "$work/sort.json"
```

The tool accepts the default static interpreter link with `-ldl -lm`,
matching ordered object lists and matching `pyconfig.h` except for
`PY_SUPPORT_TIER`. It uses GNU binutils to reserve a common text slot
for each selected object, including cold paths emitted into `.text.*`.
It rejects other code sections and alignments above 16 bytes.
The tool verifies the slot addresses and all symbol
addresses in the rest of `.text`. Data, relocations and the order of
functions within a slot can change. All temporary interpreters use the
same standard library and extensions in the Stogir build directory.
Both original interpreters must agree on the workload result, and every
trial must reproduce it.

Each round randomizes the four placements and the runs within each
placement. The first round warms up the executables. CPU time is the
median per iteration inside Python. Optional counters cover the whole
process including startup and one extra warmup iteration. Positive
paired differences favor Clang on either host.

On the Ryzen machine, C `4dae9b8` and backend `7af7ff6` produced these
median changes in CPU milliseconds per iteration. The bigint run used
only the long group, 41 iterations and nine paired rounds.

| Workload | Object group | Stogir host | Clang host |
|---|---|---:|---:|
| sort | long | +4.96 | +8.56 |
| sort | list | −3.67 | −1.01 |
| sort | both | +4.48 | +5.52 |
| bigint | long | −0.60 | −0.62 |

The groups interact. Adding their individual effects would give a poor
prediction for the combined swap. With C `718a16a` and backend `2276187`,
the long swap on sort measured +1.23 and +6.83 ms. The Stogir host ranged
from −0.56 to +3.26 ms across placements. The Clang host favored Clang
at all four. Separate runs can differ in machine load.

To isolate the narrowing change in `2276187`, a separate run replaced
only `long_richcompare` in a fixed 640-byte slot. Every other byte of
linked `.text` matched at each placement. Across 19 rounds at four
placements the median fell from 286.32 to 269.98 M cycles per sort.
The Clang body measured 262.94 M. Those counts include a share of startup.
Using `-fgnuc-version=4.5.0` on the new body also let the headers select
`__builtin_unreachable` and measured 259.73 M. That changes the input
seen by the compiler and is a separate experiment.

### Does fixing a short-input hash help the parser?

```sh
python3 tools/compare_cpython.py --linker "$clang" --cpu 3 --perf \
  --stogir "$work/stogir" --clang "$work/clang" --test parse_compile \
  --iterations 2 --repeat 17 --layouts 4 --group hash=Python/pyhash.o \
  --json "$work/hash.json"
```

Exchanging just `Python/pyhash.o` identified a large instruction gap in
`parse_compile`. Two patterns in `siphash13` accounted for most of it.
A rotate with a count written as a subtraction survived as two shifts
and an OR. Also, the short tail was assembled with overlapping byte
and word writes to a stack slot before a wide read. Backend `4c8859d`
recognizes complementary shifts after folding. Backend `06af7ec`
updates the fields of a private integer in registers.

In an isolated loop over 4,095 inputs of lengths 1–16, repeated 1,300
times, these were the medians across four placements with 23 randomized
rounds each. The driver used the same input and checked the output
against Clang at `-O0` with trapping UBSan. The changes had quite
different effects on the two counters.

| Hash loop | M instructions | M cycles |
| --- | ---: | ---: |
| Before either change | 1,149.54 | 446.82 |
| With rotates | 704.34 | 340.35 |
| Also with field updates | 700.35 | 240.94 |
| Clang 20 at `-O2` | 719.00 | 266.97 |

In CPython the Stogir object's excess over Clang fell from 36.96 to
0.28 M instructions in the Stogir host and from 32.91 to 3.81 M in
the Clang host. These are separate trials, with nine and 17 rounds
respectively, each with two measured iterations per process.

For a direct comparison, put the older Stogir `pyhash.o` in a copy of
the Clang build tree and use that copy as `--clang`. Keep the newer
Stogir object in the Stogir tree. With three iterations, 23 rounds
and four placements, changing just this object saved 51.23 and 58.35 M
instructions per process in the two hosts. The cycle differences
disagreed in sign. The full interpreter has no reliable timing win from
this swap on this machine under concurrent load.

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

Backend `af4be57` simplified the initial rewrite walk, skipped rules
that cannot match a node's operation, and split instruction selection
by operation to let the host inline graph accessors. In 11 pairs the
native-built compiler's extra time fell to 30.7 ms in simplification
and 10.1 ms in selection. The Callgrind instruction difference in the
executables fell from 3.57 B to 2.80 B.

In a separate four-way rotation of both versions built both ways, each
producing identical objects, median SQLite compile cycles fell from
5.20 B to 4.79 B for native and 4.12 B to 3.93 B for LLVM. That still
leaves a 21.8% gap. On CPython's `ceval.c` the native build saved 3.5%,
and on Linux x86-64 `mm/filemap.c` it saved 2.0%. SQLite at `-O0` and
the i386 compiler path showed little change.

With C `c170954` and backend `8dd11a1`, 13 further pairs produced the
same SQLite object throughout. Median CPU times were 1042.07 and 863.24 ms
(20.7% extra) and cycles were 4.83 B and 3.96 B. The native and LLVM
profiles counted 10.10 B and 7.36 B instructions in the executables.
The memory operations based on `rsp` alone differed by 748 M. Including
`rbp` reduced the difference to 472 M. Measuring the cycle cost of those
operations requires a separate change to the generated code.

Backend `7af7ff6` removed redundant checks of dead graph nodes. In 11
pairs the native compiler's median branch misses on SQLite fell from
60.41 to 52.57 M and its cycles fell from 4.84 to 4.60 B. The LLVM build
moved from 3.98 to 3.97 B cycles. Backend `b12b7a0` precomputed the
rewrite actions for each opcode. That saved another 297 M native
instructions. Native cycles varied from a 0.5% increase in 11 pairs to
a 2.7% reduction in 21 pairs. All versions produced identical objects.

With C `718a16a` and backend `2276187`, building the compiler took
22.96 seconds with native and 112.45 seconds with LLVM. The backend
spans alone took 5.83 and 95.41 seconds. Compiling SQLite with the
resulting executables took 1032.02 and 886.98 ms of CPU time over 13
pairs, a 16.4% runtime gap. Simplification still accounted for 25.70 ms
of extra wall time in the median paired steps.

### Why does the order of a designated initializer matter?

The Linux Rockchip video decoder has a large probability table. A
small reproducer fills the same four rows of byte pairs in two orders.
When the parser saw an offset below the highest one it had visited,
it scanned all earlier entries to clear a possible override. Filling
the columns first made that scan quadratic even though no entry
actually needed clearing.

For a small subobject the parser can probe the existing offset index
first. It compacts the list only if the range contains an initializer.
The next cost was constructing a constant evaluator result for every
literal index and every byte. The parser now handles simple integer
literals directly, including conversion to the destination width.

Median CPU milliseconds on x86-64 over 31 shuffled rounds with
`-O2 -c`. The baseline uses C `18b2652` and backend `b7cb858`. The
updated build uses backend `ebcb4ff`. Before timing, the benchmark
compares each compiler's complete table with the expected bytes.

| Columns | Order | Before | After | Clang 20 |
| ---: | --- | ---: | ---: | ---: |
| 1,024 | Row | 7.40 | 6.83 | 37.58 |
| 1,024 | Column | 38.04 | 7.79 | 38.39 |
| 2,048 | Row | 13.46 | 12.69 | 50.22 |
| 2,048 | Column | 135.22 | 13.95 | 52.80 |

Separate counter runs for 2,048 columns showed 3,354 million
instructions before, 135 million with the index check, and 117
million with both changes. For Linux 7.3 `rkvdec-cabac.o` the
corresponding counts were 430, 269 and 241 million. The kernel
counts include preprocessing and the rest of the driver.

```sh
python3 tools/bench_initializers.py --before "$BEFORE" --clang clang-20 --repeat 31
```

### Does keeping optimizer storage cost memory?

Compile SQLite 3.47.2 with `-O2 -fPIC -c` and the LLVM-built release
compiler. The first change lets one backend worker reuse its pass tables
across functions. On this input Valgrind counted 2,519,951,553 bytes
allocated through the heap before the change and 315,366,814 after it.
This measures cumulative allocation. Large tables kept for later functions
still raised peak resident memory by 6.6%.

The front end can save more space than that increase. Its arena now
returns complete pages of retired large buffers to Linux after a resize.
Ordinary constants also used to allocate an empty byte list and an
extended floating-point value. Only string literals and long doubles
now carry those payloads.

| C and backend | Peak RSS (KiB) | User instructions (B) | User cycles (B) |
| --- | ---: | ---: | ---: |
| C `6ea6425`, backend `06af7ec` | 501,592 | 7.823 | 5.851 |
| Same C, backend `1f1eaab` | 534,948 | 7.350 | 5.291 |
| Plus page release and compact constants | 480,576 | 7.324 | 5.221 |

The table gives medians across 13 rounds using GNU time (`-f %M`) and
27 separate rounds using `perf stat`. Each round ran all three compilers
in shuffled order on one pinned CPU after a warmup. All objects were
byte-identical. The median paired cycle reduction from the first to the
last row was 9.8% (95% bootstrap interval 8.5–11.2%). The front-end
changes alone reduced peak RSS by 10.2% and cycles by 1.8% (0.6–2.2%).
Run `STOGIR_CC="$cc" python3 tools/check_memory.py` for the Valgrind
checks, including a 48,000-token expansion that crosses buffer boundaries.

### Why does a series of equality tests matter?

The native compiler's `x64.cfg.blocks` read the same 16-bit opcode
repeatedly to test for 1, 3, 4, 6, 7, 9 or 10. Short-circuit joins
hid the shared load from forwarding. Forwarding the pointer also left
two equivalent index expressions with different node IDs. Backend
`e13b4ca` routes the known Boolean value through a join earlier, reuses
the load and combines cases with a common destination. On x86-64 the
hot sequence now has one opcode load, a bounds check and a register
`bt` with mask `0x6da`. For the SQLite compile, Callgrind counted
249.2 M instructions in this function before and 175.8 M after.
The LLVM build used 138.8 M. These profiles cover successive versions
of the compiler, including frontend changes.

A separate experiment kept the compiler sources fixed at C `718a16a`
and backend `2276187`. Only the backend used to build that executable
changed. Over 21 rounds all three compilers emitted byte-identical
objects on each input. These are medians in millions of user cycles.

| Input | Native 2276187 | Native e13b4ca | LLVM 21 |
|---|---:|---:|---:|
| SQLite `-O2` | 5,736 | 5,592 | 4,937 |
| SQLite `-O0` | 1,436 | 1,440 | 1,265 |
| CPython ceval.c | 881 | 859 | 738 |
| Linux x86-64 mm/filemap.c | 1,063 | 1,058 | 925 |
| Linux arm64 mm/filemap.c | 1,523 | 1,516 | 1,319 |
| Linux i386 mm/filemap.c | 1,079 | 1,067 | 951 |

The optimized SQLite compile executed 352 M fewer instructions. A
standalone C lookup with the same constants and roughly 60% zero tags
fell from 12.20 to 5.41 cycles per call including driver overhead.
Clang measured 5.06. The driver checked the sum over 512 passes through
4,096 inputs, with 19 rounds at four code placements. The gain did
not extend to SQLite execution. Across 27 rounds at four placements,
the main workload moved from 526.6 to 529.2 M cycles, ORM from 207.3
to 206.5 M and floating point from 1,298.9 to 1,309.3 M. Clang 20
measured 500.0, 186.4 and 1,212.3 M respectively.

Finally, building C `3891070` and backend `e13b4ca` from the same
LLVM-enabled Coil host took 14.17 seconds with native and 100.85
seconds with LLVM. Lowering plus code generation took 4.10 and 90.09
seconds. In 17 pairs the resulting executables compiled SQLite in
1,280.22 and 1,124.31 ms of CPU time, a 13.9% gap. Other builds were
running during this trial. Use comparisons within each run.
