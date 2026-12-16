# Compression and application results, 16 December 2026

Stogir O3 beat Clang O3 on GNU gzip at level 9 and on the zlib
workload on both platforms. The advantage depends on compression
level and target. The six application cases together remain slightly
behind. The [earlier measurements](results-2026-12-16.md) cover
CPython, CoreMark and the comparison to Stogir O2.

Run columns divide Stogir O3 by Clang O3. Smaller is better.
Mac numbers use cycles on an M2 Max and Linux numbers use process CPU
time pinned to one CPU on a Ryzen AI Max+ 395. Compile speed is the
inverse ratio of compiler CPU times through object generation.
The [comparison instructions](programs/README.md) describe the
inputs, validation and flags. These are medians of three builds and
six runs per case after warmup. The hosts were shared, so differences
around 1% are inconclusive.

## Six application cases

| Workload | Mac run | Linux run | Mac compile speed | Linux compile speed |
| --- | ---: | ---: | ---: | ---: |
| Lua | 0.990 | 0.993 | 3.90× | 7.23× |
| QuickJS | 1.013 | 1.041 | 6.70× | 11.31× |
| SQLite | 1.063 | 1.015 | 7.38× | 10.99× |
| bzip2 compress | 1.048 | 1.040 | 5.90× | 9.48× |
| bzip2 decompress | 1.041 | 1.029 | 5.32× | 9.53× |
| zlib | 0.873 | 0.962 | 3.79× | 8.20× |
| Geometric mean | 1.020 | 1.013 | 5.33× | 9.34× |

The compiler pair was stogir-c `bd1230a` and coil-stogir-declarative
`6874b37`. Relative to `fd6fd56` and `5a17fbd` in the earlier report,
zlib used 12.7% fewer cycles on Mac and 5.5% less CPU time on Linux.
Across the six cases the reductions were 1.5% and 0.9%.

## GNU gzip 1.15

Each compiler built the same portable configuration with gnulib
fallback headers and optional x86 PCLMUL disabled. Stogir built the
61 Mac sources 2.56× as fast and the 55 Linux sources 5.05× as fast.
Linux used `c0f2384` and `600eff9`, just before the Arm CRC changes.
The Mac used the pair from the six application cases. The changes
include guarded adjacent byte comparisons, vectorized saturating
subtraction and hardware CRC for verified lookup tables on Arm
targets with the CRC extension.

| Input and host | Level 1 | Level 6 | Level 9 | Decode |
| --- | ---: | ---: | ---: | ---: |
| SQLite source, Mac | 1.041 | 0.962 | 0.884 | 0.944 |
| QuickJS source, Mac | 1.010 | 0.995 | 0.867 | 0.924 |
| Seeded text, Mac | 1.078 | 0.894 | 0.850 | 0.907 |
| SQLite source, Linux | 1.120 | 1.020 | 0.940 | 1.098 |
| QuickJS source, Linux | 1.130 | 1.036 | 0.919 | 1.102 |
| Seeded text, Linux | 1.153 | 0.975 | 0.954 | 1.129 |

Every compressed stream matched Clang byte for byte. Python checked
decompression independently. Relative to the earlier Stogir O3,
level 9 compression of the two source files used about 12% fewer
cycles on Mac and 10–11% less CPU time on Linux.

## FLAC 1.5.0 encoding

This separate trial compares the sliding filter change at `be52fc2`
and `0d6c8a0` with the compiler pair from the six application cases.
It runs four adjacent outputs together when neither samples nor
coefficients overlap the output range. Short loops, tails and possible
overlap use the scalar code.

| Level | Mac run | Linux run | Fewer Mac cycles vs prior | Less Linux CPU time vs prior |
| --- | ---: | ---: | ---: | ---: |
| 5 | 2.025 | 2.293 | 8.4% | 6.7% |
| 8 | 1.930 | 2.251 | 32.2% | 23.8% |

Both compilers rebuilt 51 C files with `-O3 -ffp-contract=off`
and the same FLAC configuration, including `--disable-shared`,
`--disable-asm-optimizations`, `--disable-cpplibs` and `--disable-ogg`.
The input concatenates the RFC 8251 Opus test vectors matching
`testvector[01][0-9].dec` in filename order, 61,561,920 bytes of
signed little-endian stereo PCM at 48 kHz and 16 bits per sample.
After a warmup, three runs rotated compiler order. All output hashes
matched Clang for each level. The numbers above use the final run
of this experiment. A separate three-run trial produced identical
executables and level 8 savings of 33.2% on Mac and 23.9% on Linux.
FLAC still takes roughly twice as long as Clang.

The six application and gzip measurements predate the filter pass.
The final filter change passed the O3 control checks and the new C
regression at O0 through O3 on both targets. The full compiler suite
and randomized tests were last run before this change.
