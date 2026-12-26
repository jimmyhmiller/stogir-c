# Open issues: stogir-c

Written 2026-12-24. **[ran]**: tried that evening. **[measured]**: from that day's handoffs in `~/handoffs-2026-12-24/`. **[old]**: from earlier notes, not checked again. Delete an entry when it is fixed.

"[ran]" was with a build from that morning on the Mac and with 5f16538f on Linux x86-64.

## Flags accepted and ignored: a different program, no warning [ran]

Each should work or be an error.

| Flag | Ours | clang |
|---|---|---|
| `-fshort-enums` | an enum is 4 bytes | 1 |
| `-fpack-struct` | `{char; int}` is 8 bytes | 5 |
| `-ftrapv` | overflow wraps | traps |
| `-Wp,-DFOO` | dropped | defines FOO |
| `-r` | writes an executable | a relocatable object |

The first three are ignored on Linux too; the last two were tried on the Mac only.

Also reported on 2026-12-23 [old]: `-mlong-double-64/-128`, `-Xarch_ARCH`, `-mmacosx-version-min=`, `-emit-llvm`, `-mbig-endian`, `-mabi=ms`, `-mios-version-min=`, `-fno-leading-underscore`, `-idirafter`, `-iwithprefix`, joined `-isystemDIR` and `-iquoteDIR`, `-mcmodel=large`, `-fsplit-stack`, `-fno-asynchronous-unwind-tables`, `-fuse-ld=`; and `-e`, `-u`, `-T`, `-z`, `-exported_symbols_list`, `-order_file`, `-sectcreate`, `@file` taken for input files.

## Failing tests [ran]

- `test_x86_kernel_flags`, on Linux: at -O2 `clamp` of `tests/coverage/kernel_bounds.c` still calls `invalid`, which no optimized check should. Its cause has not been looked for.

## Missing on macOS arm64 [ran]

- File-scope `asm`, `-S`, and `constructor`, `section` and `alias` attributes stop with "this needs assembly written as text". All work on Linux x86-64. In inline `asm`, a value of 128 bits in general registers and variables in `sp` are refused too.
- `-g` is accepted and writes no debug information.
- `-fstack-protector*` is refused.
- `arm_neon.h` has almost nothing: `vdupq_n_s32`, `vmulq_s32` and `vaddvq_s32` are undeclared.
- Apple's blocks (`^`) don't parse.

## Missing everywhere [ran]

- AVX intrinsics: `__m256i` and `_mm256_*` are undeclared with `-mavx2`. SSE works.
- `-fsanitize=address`, `-fsanitize=undefined` and `-flto` are refused.
- `_BitInt` doesn't parse.

## Faults

- **Stack protector on Linux** [old]: with a variable-length array some overflows aren't noticed (bytes 57 to 88 in the test at `-O2`). See the backend's `ISSUES.md`.
- **16-byte atomics on macOS** shared with clang-compiled code lose updates [old].
- **i386 and the GNU dialect** have known gaps (`LINUX.md`).
- `-Wno-error=int-conversion` is accepted but the conversions stay errors [old].
- `strtod`, `write`, `ctime` called without a declaration are taken to return `int`; clang and gcc know the real types [old].

## Performance

Against clang: `-O1` runs 1.28x the instructions, is 10% smaller and compiles in 0.12x [measured]. `-O0` runs about 1.21x [calculated]. The causes are in the backend's `ISSUES.md`.

## Not declarative yet

The ELF writer in `compiler/bridge/obj.coil` is written by hand and should be a `.layout`.
