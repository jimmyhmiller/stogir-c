# Compression and application results, 16 December 2026

Stogir O3 beat Clang O3 on GNU gzip at level 9, FLAC at level 8 and
the zlib workload on both platforms. The advantage depends on compression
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

Stogir O3 used **8.0% fewer cycles on the Mac and 5.8% less CPU time
on Linux** than Clang O3 at level 8. It finished ahead in all six
rotations on each machine. Levels 0 and 5 still favored Clang.

The [FLAC comparison](programs/README.md#flac) used stogir-c
`3fe7b12` and coil-stogir-declarative `ed4fdfb`. Prior refers to
`be52fc2` and `0d6c8a0`, the first sliding filter build. The six
application and gzip measurements above predate these changes.

| Host and level | Clang O3 | Prior Stogir O3 | Stogir O3 | Run / Clang | Run / prior |
| --- | ---: | ---: | ---: | ---: | ---: |
| Mac 0, million cycles | 907 | 1,488 | 1,091 | 1.204 | 0.733 |
| Mac 5, million cycles | 1,499 | 3,012 | 1,543 | 1.029 | 0.512 |
| Mac 8, million cycles | 3,775 | 7,179 | 3,471 | 0.920 | 0.484 |
| Linux 0, CPU ms | 183 | 307 | 205 | 1.121 | 0.668 |
| Linux 5, CPU ms | 354 | 811 | 373 | 1.054 | 0.460 |
| Linux 8, CPU ms | 1,035 | 2,348 | 974 | 0.942 | 0.415 |

| Build CPU seconds | Clang O3 | Prior Stogir O3 | Stogir O3 | Compile speed |
| --- | ---: | ---: | ---: | ---: |
| Mac arm64 | 5.220 | 1.186 | 1.175 | 4.44× |
| Linux x86-64 | 3.966 | 0.568 | 0.572 | 6.94× |

The largest changes kept independent autocorrelation sums in paired
registers in their original rounding order, shared reads across
predictors, and vectorized magnitude sums and weighted samples.
The x86 filter accumulates even and odd products separately. Scheduling
independent additions before a dependent term shortened the checksum
calculation. These changes apply to matching C loops and expressions.

All three builds used the same 51 C files with `-O3 -ffp-contract=off`
and FLAC's assembly optimizations disabled. The input was 61,561,920
bytes of signed little-endian stereo PCM at 48 kHz, from the 12 RFC
8251 test vectors. The table gives medians of three builds and six
runs after warmup. Apple Clang 21 and Clang 20.1.8 linked the Mac and
Linux executables respectively. Both machines were shared. The Mac
also had background tests running during the comparison.

Every compressed stream matched the Clang reference for that level
and the hashes also agreed across machines. Decoding the reference
streams reproduced the input exactly. The final compiler passed
192 C suite checks on the Mac with 25 platform skips and 217 on Linux.

### Earlier sliding filter trial

The first sliding filter build runs four adjacent outputs together
when neither samples nor coefficients overlap the output range. The
table below uses the compiler pair from the six application cases as
the baseline for the last two columns.

| Level | Mac run | Linux run | Fewer Mac cycles vs prior | Less Linux CPU time vs prior |
| --- | ---: | ---: | ---: | ---: |
| 5 | 2.025 | 2.293 | 8.4% | 6.7% |
| 8 | 1.930 | 2.251 | 32.2% | 23.8% |

This earlier trial used three runs per level after warmup. All output
hashes matched Clang for each level.
