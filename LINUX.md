# Building and testing Linux on x86 and arm64

Use a clean kernel source tree, a separate output directory for each
configuration, and absolute paths. A release build of the compiler makes
a substantial difference on large translation units.

```sh
export COIL=/path/to/coil
./tools/build.sh --release
export KERNEL=/path/to/linux-7.3
export CC_STOGIR="$PWD/out/bin/stogir-cc"
export BUILD="$PWD/out/linux64"
python3 tools/kernel.py --kernel "$KERNEL" --build "$BUILD" \
  --config defconfig -j8 --boot --accel kvm --cpus 4 --module-test
```

The release command uses LLVM to build the compiler executable. Stogir
compiles target C, including the compressed kernel, vDSO, real-mode boot
code and modules. Pass `--stogir-hostcc` to use the same Stogir
executable for native host C tools, including Kconfig, objtool and
modpost. This leaves the host ABI unchanged when targeting i386 or arm64.
Without that flag Kbuild chooses its usual compiler for host programs.

For a large build, check space on both the output and temporary volumes.
Set `TMPDIR` to an existing writable directory to place Stogir's assembly
and link intermediates there. An unset or empty `TMPDIR` uses `/tmp`.
Stogir preprocesses .S inputs and invokes GNU as on Linux. The
driver also uses the assembler for C output that requires GNU assembly.
Kbuild still runs binutils, objtool, modpost
and its normal linking and signing steps. No kernel source patches are
required.

Use a recent Coil with the sibling backend checkout (tested with Coil
d77d62), a host C toolchain, Python 3, and the normal kernel build
prerequisites. These include make, flex, bison, bc, perl, OpenSSL, libelf
and compression tools. Configurations with `CONFIG_AIC7XXX_BUILD_FIRMWARE`
or `CONFIG_AIC79XX_BUILD_FIRMWARE` also need Berkeley DB development
files for the host tool `aicasm` (`libdb-dev` on Ubuntu). Its makefile
looks for `db_185.h` under `/usr/include`. A missing `aicdb.h` after
`Install db development libraries` means that probe failed.
Allow tens of GiB of space per large build and sufficient
RAM for parallel jobs. In particular, objtool on an allyesconfig vmlinux
can exceed a 12 GiB virtual memory limit. Boot tests use qemu-system-x86_64,
and IMA appraisal of signed modules requires evmctl. Omit `--accel kvm`
for software emulation and increase `--timeout` if needed.

## Building all configured targets

```sh
for arch in x86_64 i386
do
  python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/mod-$arch" \
    --arch "$arch" --config allmodconfig -j8 || exit 1
done
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/yes64" \
  --config allyesconfig -j8
```

These commands run Kbuild's configuration target, then build bzImage
and all configured modules. Use `--resume` for an existing .config.
When changing the compiler binary in place use a fresh build directory
so Kbuild cannot reuse objects from an earlier compiler. The equivalent
manual commands for 64-bit allmodconfig are

```sh
out="$PWD/out/manual"
version=$(ARCH=x86_64 "$KERNEL/scripts/min-tool-version.sh" gcc)
make -C "$KERNEL" O="$out" ARCH=x86_64 CC="$CC_STOGIR -fgnuc-version=$version" allmodconfig
make -C "$KERNEL" O="$out" ARCH=x86_64 CC="$CC_STOGIR -fgnuc-version=$version" -j8 bzImage modules
```

For i386 set ARCH=i386 and add `-m32` to CC. The GNU compatibility
version selects the kernel headers' GNU C paths. Kbuild determines
feature availability through its compiler probes. Check the generated
.config when comparing compilers. allmodconfig and allyesconfig select
different subsets of the kernel and cannot cover mutually exclusive
architectures, drivers or compiler-dependent instrumentation.

### Repeating a random configuration

Use `randconfig` to exercise combinations of features that the larger
configurations miss. For example, this Linux 7.3 build exercises the
compressed x86 kernel's relocation checks.

```sh
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/random-x86" \
  --arch x86_64 --gnuc-version 14.2.0 --stogir-hostcc \
  --config randconfig --seed 0x1517 -j8
```

Kconfig prints `KCONFIG_SEED` during configuration. Omit `--seed` to let
Kconfig choose the seed or read it from the environment. For a replay,
use a fresh directory and the same architecture, source, host tools,
compiler feature probes and Kconfig environment. Keep the generated
`.config` as well. To reuse it with another compiler, copy it to an empty
output directory and pass `--resume` without `--seed`. Kbuild can still
change settings when compiler capabilities differ.

During development, seeds `0xc013`, `0x1517` and `0x8891` produced linked images
on x86-64, i386 and arm64 with Stogir as both CC and HOSTCC. The x86 builds
used GNU C compatibility version 14.2.0 and arm64 used 13.3.0. These
were build checks. A random configuration can lack a serial console,
initramfs support or the drivers needed to boot a particular guest.

| Seed | x86-64 modules | i386 modules | arm64 modules |
| --- | ---: | ---: | ---: |
| `0xc013` | 1,448 | 1,460 | 1,165 |
| `0x1517` | 0 | 0 | 2,287 |
| `0x8891` | 1,174 | 1,375 | 0 |

On arm64, `0x8891` enables DAX and disables transparent huge pages.
The first link failed with references to `vmf_insert_folio_pmd` in
`fs/dax.o` and `vma_thp_gfp_mask` in `mm/swap_state.o`. Kbuild passes
`-fno-inline-functions-called-once`. The compiler now proves the
corresponding parameters are zero across all direct calls, including
the two assignments to the allocation order. Both private functions
remain out of line. A fresh build with the same `.config` linked
the image after 5,649 CC and 51 HOSTCC steps. The small regression
case is in [kernel_bounds.c](tests/coverage/kernel_bounds.c).

The failures included absolute references to string literals in early
boot code, references to unavailable driver routines on unreachable
i386 paths, and a jump out of a GNU statement expression in arm64
`flow_classify`. See C revisions `0a0e982`, `b8b8e26`, `ee1450b` and
`0b848a3`. Some configurations require extra compression tools such
as `lz4` on the host.

Two more x86-64 cases showed where the optimizer needs to prove a
branch unreachable even when it leaves a loop or call intact.

* With IA32 emulation disabled, a local flag masked by zero guards a
  call to the unavailable `convert_to_fxsr`. C `57b56d5` tracks the zero
  through the short-circuit test and preserves the assignment. See
  [kernel_masks.c](tests/coverage/kernel_masks.c).
* Seed `0x6a17` selects `CONFIG_CC_OPTIMIZE_FOR_SIZE`. Turning off loop
  unrolling at `-Os` exposed the fixed-counter range check in KVM's
  `pmu_intel.c`. C `493483d` propagates the counter bound into the
  inlined check. See [kernel_index.c](tests/coverage/kernel_index.c).
  A fresh replay using the fix linked `bzImage` after 9,264 CC and
  56 HOSTCC steps. The saved configuration has neither modules nor
  initramfs support, so this is a link check only.

To test size optimization through userspace, copy a defconfig build's
`.config` into an empty output directory and run

```sh
"$KERNEL/scripts/config" --file "$BUILD/.config" \
  -d CC_OPTIMIZE_FOR_PERFORMANCE -e CC_OPTIMIZE_FOR_SIZE
python3 tools/kernel.py --kernel "$KERNEL" --build "$BUILD" --resume \
  --arch x86_64 --config defconfig --stogir-hostcc --gnuc-version 14.2.0 \
  -j8 --boot --accel kvm --cpus 4 --compat --module-test
```

With C `811bf4f` and backend `5749156`, both x86-64 and i386 booted
with `-Os`, executed the 32-bit vDSO clock test, loaded and unloaded
`xt_mark` and rebooted. The builds verified 12 linked modules each.
The Arm64 defconfig with the same size option verified 1,701 modules
and booted under QEMU. PID 1 forked, waited, loaded and unloaded
`x_tables` and rebooted. For Arm64 use `--arch arm64` and
`--gnuc-version 13.3.0` with the cross tools below. Omit `--accel kvm`
and `--compat` on an x86-64 host.

## Cross-compiling for Linux arm64

On an x86-64 Linux host, put the GNU `aarch64-linux-gnu-` binutils on
PATH. Boot tests use qemu-system-aarch64 with a virtual Arm machine and
software emulation. The following commands use the same Stogir binary for
host and target C. The second command checks the CRC64 implementation
and four RAID6 NEON variants against scalar results in a temporary module
linked to the actual objects in the first build. It expects the Linux 7.3
arm64 defconfig object paths and kernel SIMD API.

```sh
arm="$PWD/out/arm64"
python3 tools/kernel.py --kernel "$KERNEL" --build "$arm" --arch arm64 \
  --config defconfig --gnuc-version 13.3.0 --stogir-hostcc -j10 \
  --boot --cpus 4 --module-test
cp "$arm/arch/arm64/boot/stogir-boot.log" "$arm/defconfig.log"
python3 tools/kernel.py --kernel "$KERNEL" --build "$arm" --arch arm64 \
  --gnuc-version 13.3.0 --stogir-hostcc --boot-only --cpus 4 --neon-test
```

The separate ABI tests use aarch64-linux-gnu-gcc, the target libc and
qemu-aarch64. Add `--sysroot /path/to/root` if the cross toolchain and
target files are installed under a separate root. These tests mix callers
and callees built by both compilers, exercise TLS in shared objects, run
packed arithmetic and inspect signed returns and patchable entries.

```sh
python3 tools/test_arm64.py
python3 tools/gcc_torture.py /path/to/gcc/testsuite/gcc.c-torture --arch arm64 -O2
```

## Verified builds

These are completed builds during development on x86-64 Linux.
Counts are linked .ko files, including the ones Kbuild produces in an
allyesconfig build. A successful build requires completion of the final
link and modpost. After a modules build the harness reads modules.order
and checks the ELF class, byte order, object type and machine in every
listed module. This excludes stale files from previous configurations.
Booting tests a smaller subset of that code.

| Linux | Architecture | Configuration | Modules |
| --- | --- | --- | ---: |
| 7.3 | arm64 | defconfig | 1,701 |
| 7.3 | arm64 | allmodconfig | 10,731 |
| 7.3 | arm64 | allyesconfig | 66 |
| 7.3 | x86_64 | defconfig | 12 |
| 7.3 | x86_64 | allmodconfig | 11,171 |
| 7.3 | x86_64 | allyesconfig | 66 |
| 7.3 | i386 | defconfig with extra self-tests | 12 |
| 7.3 | i386 | allmodconfig | 11,047 |
| 7.3 | i386 | allyesconfig | 57 |
| 6.18 | x86_64 | allmodconfig | 10,642 |
| 6.18 | i386 | allmodconfig | 10,531 |
| 6.12 | x86_64 | allmodconfig | 10,046 |
| 6.12 | x86_64 | allyesconfig | 71 |

The x86-64 Linux 7.3 `allmodconfig` build at C revision `c17caab` and
backend `a655bb2` used `--stogir-hostcc --gnuc-version 13.3.0` in a
fresh output tree. All 11,171 entries in `modules.order` had corresponding
linked modules. Kbuild logged 38,037 CC and 64 HOSTCC invocations,
including generated module metadata. The four-CPU KVM check with
`preempt=full` below repeated the 391,544 bitmap tests and reached userspace.
The 46 diagnostics also occurred in the GCC reference log.

### Rebuilding after the inlining changes

With C `82636a2` and backend `06af7ec`, six fresh Linux 7.3 builds used
Stogir for both CC and HOSTCC. All linked the module counts above.
The logs contained no compiler or objtool warnings. The counts include
generated module metadata. The x86 builds used `--gnuc-version 14.2.0`
and arm64 used `--gnuc-version 13.3.0`.

| Target | defconfig CC | HOSTCC | allmodconfig CC | HOSTCC |
| --- | ---: | ---: | ---: | ---: |
| x86_64 | 3,031 | 32 | 38,065 | 64 |
| i386 | 2,924 | 32 | 37,027 | 65 |
| arm64 | 10,789 | 49 | 36,175 | 60 |

All three defconfig guests reached PID 1, forked, waited and rebooted
with four CPUs. The i386 and arm64 allmodconfig guests also loaded and
unloaded signed `test_bitmap` modules. They passed 208,664 and 391,544
checks respectively. All 39 i386 and 33 arm64 diagnostics matched the
corresponding GCC logs. The x86-64 allmodconfig results are [below](#investigating-x86-64-allmodconfig-on-73).

### Why did the allyesconfig warning symbols change?

With C `158b473` and backend `9b71913`, three more clean Linux 7.3 builds
used Stogir for CC and HOSTCC with the same GNU versions as above. All
linked without compiler or objtool warnings. The table separates build
results from the **failed strict boot comparisons** against GCC. Counts
include repetitions. The last column gives the number of extra Stogir
diagnostics under the strict check.

| Target | CC | HOSTCC | Linked modules | Matched | Extra |
| --- | ---: | ---: | ---: | ---: | ---: |
| x86_64 | 26,850 | 64 | 66 | 325 | 12 |
| x86_64 repeat, same image | | | | 346 | 2 |
| i386 | 25,953 | 65 | 57 | 268 | 6 |
| arm64 | 25,602 | 60 | 66 | 277 | 12 |

Each Stogir guest reached PID 1, loaded and unloaded the signed
`test_module` and passed all bitmap checks (208,664 on i386 and 391,544
on each 64-bit target). These were restricted boots. The arm64 run
used the [settings below](#investigating-arm64-allyesconfig-on-73).
The x86 runs used KVM, 3,072 MiB, `--compat --module-test`, one CPU
for x86-64 and four for i386. To reproduce the x86 command lines, pass
`--append "$x64"` or `--append "$i386"` after setting

```sh
stress=lock_torture_init,test_rslib_init,rcu_torture_init,rcu_scale_init,test_init,ref_scale_init
radio=aztech_init,fmr2_init,gemtek_init,terratec_init,trust_init,typhoon_init,zoltrix_init,rtrack_init,rtrack2_init
common='kunit.enable=0 ftrace=nop test_vmalloc.test_loop_count=5000 highres=off nohz=off loglevel=7'
watch='watchdog_thresh=120 workqueue.watchdog_thresh=180'
skip=kallsyms_test_init,kcov_init,init_kgdbts,scf_torture_init
x64="initcall_blacklist=$skip,$stress,$radio $common log_buf_len=64M $watch"
skip=scf_torture_init,init_kgdbts,init_btrfs_fs,test_debug_virtual_init
i386="initcall_blacklist=$skip,$stress,$radio mem=1344M vmalloc=208M slub_debug=- kfence.sample_interval=0 $common log_buf_len=16M $watch"
```

Every additional warning came from a source line present in the
corresponding GCC boot. Symbols, tasks and repetition counts differed.
In the x86-64 repeat even the counts at each source line agreed. The two
remaining mismatches were attributable to inlining.

* At `lib/debugobjects.c:672`, GCC reported `lookup_object_or_alloc`.
  Stogir reported `__debug_object_init`. The Stogir inlining trace shows
  three calls with estimated cost 74 and a budget of 80, all inlined.
* At `kernel/time/timer.c:1786`, GCC reported `__run_timers`. Stogir
  reported `expire_timers`. The latter has a single direct caller but
  costs 154. All three configurations enable
  `CONFIG_DEBUG_SECTION_MISMATCH`, so Kbuild passes
  `-fno-inline-functions-called-once`. Replaying the x86-64 compile
  command from `kernel/time/.timer.o.cmd` with the front end's inlining
  trace of that time showed a limit of 80. Appending only `-finline-functions-called-once`
  removed the limit. The trace recorded the expansion and the separate
  `expire_timers` symbol disappeared from the object.

### Three Linux 7.3 allmodconfig builds

I repeated the builds with the compiler sources in C `0f81ee5`
(two comments were in different positions) and backend `4d77bb8`.
Each build used eight jobs, `--stogir-hostcc`, and a separate clean
output directory. The CC and HOSTCC columns count Kbuild steps.
The module check verified the architecture and ELF type of every
linked module listed in `modules.order`.

| Target | `--gnuc-version` | CC | HOSTCC | Modules | `test_bitmap` checks |
| --- | --- | ---: | ---: | ---: | ---: |
| x86-64 | 14.2.0 | 38,063 | 64 | 11,171 | 391,544 |
| arm64 | 13.3.0 | 36,162 | 60 | 10,731 | 391,544 |
| i386 | 14.2.0 | 37,019 | 65 | 11,047 | 208,664 |

All three kernels reached userspace, loaded and unloaded the signed
module, passed the checks above and rebooted. The four-CPU arm64 run
used the semihosting settings below. Its 33 diagnostics matched GCC.
The four-CPU i386 KVM run used
`kfence.sample_interval=0 ftrace=nop initcall_blacklist=init_kgdbts`.
Its 39 diagnostics also matched GCC.

On x86-64 I ran three pairs on four KVM CPUs with 1,024 MiB and
`highres=off nohz=off ftrace=nop kgdbts=V1 preempt=full kfence.sample_interval=0 initcall_blacklist=kcov_init`.
Stogir reached userspace three times. In the first pair two extra
`lib/refcount.c` diagnostics appeared in delayed kobject cleanup.
The second pair matched all 46 diagnostics. In the third pair GCC
stopped before userspace. All three Stogir logs matched the second
GCC log, so only one of the three original pairs was a strict match.
The KCOV startup test was disabled for this series.

### Compiler and kernel features

The x86-64 defconfig build was also repeated with Stogir as both
`CC` and `HOSTCC`, including the host object tools and generated C
sources. A further 7.3 run with `--gnuc-version 13.3.0` enabled
`CONFIG_X86_KERNEL_IBT=y`, `CONFIG_CALL_PADDING=y`,
`CONFIG_STACKPROTECTOR_STRONG=y` and `CONFIG_INIT_STACK_ALL_ZERO=y`.
This build passed objtool, linked the image and modules, and booted
with four virtual CPUs. Reproduce it with

```sh
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/host64" \
  --arch x86_64 --config defconfig --stogir-hostcc --gnuc-version 13.3.0 \
  --boot --accel kvm --cpus 4 --module-test -j8
```

Linux 7.3 also enables `CONFIG_CC_HAS_NAMED_AS` and
`CONFIG_USE_X86_SEG_SUPPORT` with this compiler. The kernel uses GS for
x86-64 per-CPU data and FS on i386. Its GCC compatibility headers additionally
enable the per-CPU type qualifier with `--gnuc-version 14.2.0`, when they
can use `__typeof_unqual__`. The version switch controls feature selection.
Stogir compiles the C sources for both the host and kernel with
`--stogir-hostcc`.

The x86-64 and i386 defconfig builds with the 13.3.0 setting and x86-64
with 14.2.0 booted in four-vCPU KVM guests. Each loaded and unloaded
`xt_mark`, ran a 32-bit executable and rebooted. The separate
[`segments.c`](tests/gnu/segments.c) test uses Linux userspace TLS to
check segment-relative reads and writes, bitfields, vector elements,
assembly memory operands and packed record copies. It uses FS on x86-64
and GS on i386, the reverse of the kernel convention.

Both 7.3 allmodconfig runs with the 14.2.0 setting used Stogir as
the host compiler too. Kbuild compiled 38,065 target and 64 host C
files on x86-64 and 37,027 target and 65 host C files on i386. The
builds produced 11,171 and 11,047 modules respectively. Each image
booted on four virtual CPUs with the debugging options described below,
loaded a signed `test_bitmap` module and rebooted after all 391,544
(x86-64) or 208,664 (i386) checks passed. The serial log comparisons
allowed only diagnostics also present in the GCC reference boots.

After changing the C inliner, clean allmodconfig builds with the same
14.2.0 setting and Stogir as CC and HOSTCC produced the same file and
module counts, with no compiler warnings. Both used backend `2e6a21a`.
The i386 build (C `256ec69`) passed all 208,664 checks and matched the
39 diagnostics in its reference boot. For the x86-64 build (C
`36be231`), three of four boots with `preempt=full kfence.sample_interval=0`
panicked in the KCOV startup test described below. The fourth boot and
both boots with `initcall_blacklist=kcov_init` passed all 391,544 checks,
ran the i386 clock test and rebooted. All three failed the strict log
comparison. They matched 45 diagnostics and reported the same warning
at `lib/refcount.c:28` in a different task from the reference.

We also rebuilt 7.3 x86-64 defconfig with DWARF 4 using the compiler
after the unsigned loop changes. Kbuild emitted no warnings. All 2,911
units in `vmlinux` passed verification. The four-vCPU KVM guest ran PID 1,
forked, waited, executed a 32-bit binary, read the vDSO clock, loaded and
unloaded `xt_mark` and rebooted. To repeat in a fresh output tree, run

```sh
debug="$PWD/out/linux-dwarf4"
mkdir -p "$debug"
cc="$CC_STOGIR -fgnuc-version=13.3.0"
make -C "$KERNEL" O="$debug" ARCH=x86_64 CC="$cc" HOSTCC="$CC_STOGIR" defconfig
"$KERNEL/scripts/config" --file "$debug/.config" -d DEBUG_INFO_NONE \
  -d DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT -d DEBUG_INFO_DWARF5 \
  -e DEBUG_INFO_DWARF4 -d DEBUG_INFO_BTF
make -C "$KERNEL" O="$debug" ARCH=x86_64 CC="$cc" HOSTCC="$CC_STOGIR" olddefconfig
grep '^CONFIG_DEBUG_INFO_DWARF4=y' "$debug/.config"
python3 tools/kernel.py --kernel "$KERNEL" --build "$debug" --arch x86_64 \
  --config defconfig --resume --stogir-hostcc --gnuc-version 13.3.0 \
  --boot --accel kvm --cpus 4 --module-test -j7
llvm-dwarfdump-21 --verify "$debug/vmlinux"
python3 tools/kernel/check_debug.py "$debug"
```

The GDB check reads `init_task` from the linked image and compares the
layout of `struct task_struct` and `struct pt_regs` with Kbuild's
`include/generated/asm-offsets.h`. Use `--gdb gdb-multiarch` for a
cross build. On Linux 7.3 x86-64, the original image passed DWARF
verification but GDB reported the typedef `lock_task_lock_t` for
`init_task`. A macro had introduced another name for the same record.
The compiler now preserves the spelling used in each declaration.
Recompiling `init/init_task.o` produced the same bytes after stripping
debug information. With GNU compatibility version 14.2.0, GDB reported
`struct task_struct`, read the initial task name `swapper` and matched
all 20 layout constants. The rebuilt image passed all 2,911 DWARF
unit checks and booted with four virtual CPUs.

The i386 defconfig build with the same debug settings used Stogir for
2,924 CC and 32 HOSTCC steps. All 12 modules passed the ELF checks.
LLVM 21 verified 2,836 compilation units in `vmlinux` and 2,834 in
`vmlinux.o`. GDB read `swapper` and matched all 21 layout constants.
The four-CPU KVM guest reached PID 1, forked, waited, ran the i386
executable, read the vDSO clock and rebooted. The i386 writer uses
EBP-relative offsets for fixed stack slots and omits locations it
cannot describe with a fixed offset.

The x86-64 allmodconfig rebuild with GNU compatibility version 13.3.0
used Stogir for both host and target C, including the generated module
metadata. The build took 25 minutes 36 seconds with 11 jobs on a Ryzen AI
Max+ 395 under concurrent load. Kbuild reported 38,050 CC and 64 HOSTCC
steps with no warnings or errors. The configuration included kernel IBT,
call depth tracking, strong stack protection, stack pattern initialization
and the KCOV self-test. All 70 device trees and overlays matched the
reference tree byte for byte. A separate replay of 190 assembly commands
produced identical objects using Stogir or GCC preprocessing with GNU as.

```sh
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/host-mod64" \
  --arch x86_64 --config allmodconfig --stogir-hostcc --gnuc-version 13.3.0 -j11
```

The Linux 7.3 i386 allmodconfig build with Stogir as CC and HOSTCC and
`--gnuc-version 13.3.0` completed 36,988 CC and 65 HOSTCC steps without
warnings or errors. It linked 11,047 modules in 18 minutes 37 seconds
with 12 jobs. The default four-CPU boot loaded the signed bitmap module,
passed 208,664 tests and rebooted. The strict comparison reported three
KGDB warnings with different inlined function names and one refcount
warning in a different task from the GCC log. The KGDB-disabled run below
matched all 39 diagnostics.

With C `3891070` and backend `e13b4ca`, the native-built Stogir compiler
completed a fresh i386 allmodconfig build in 19 minutes 27 seconds with
10 jobs, 37,027 CC steps and 65 HOSTCC steps. All 11,047 distinct
entries in modules.order passed the ELF checks. The first boot passed
all 208,664 bitmap tests and rebooted but matched only 38 of the 39
diagnostics in the earlier GCC log. Three fresh pairs with the second
command below all reached PID 1 and rebooted. Stogir passed the signed
module check in all three and matched all 39 diagnostics in two pairs.
In the third, both compilers reported lib/refcount.c:28 during device
tree testing. The Stogir log showed `of_unittest` in `swapper/0` and
the GCC log showed a worker running `kobject_delayed_cleanup`. The
checker treats the task change as a difference.

The Linux 7.3 arm64 defconfig build with the same compiler roles and
compatibility version completed 10,789 CC, 49 HOSTCC and 78 AS steps.
It had strong per-task stack protection and kernel return address signing
enabled. Both the x_tables load and unload test and the separate NEON
test passed on four virtual CPUs.

Two clean Linux 7.3 arm64 builds also used Stogir for both target and
host C with `--gnuc-version 13.3.0`. The allmodconfig build took 33 minutes
10 seconds with 11 jobs and completed 36,127 CC steps, including the
generated module objects. The allyesconfig build took 34 minutes
9 seconds with 9 jobs and completed 25,614 CC steps. Each ran 60 HOSTCC
steps and linked the final Image and all modules without diagnostics.
Both enabled strong per-task stack protection and kernel pointer
authentication. These times include other work on the machine.

A further arm64 allmodconfig build with C `4dae9b8` and backend
`b12b7a0` took 20 minutes 1 second with 11 jobs, 36,175 CC steps and
60 HOSTCC steps. All 10,731 distinct entries in modules.order had
corresponding AArch64 relocatable ELF modules. The restricted four-CPU
boot below again passed the signed module and userspace checks and
matched all 33 diagnostics from GCC.

The arm64 allmodconfig boot needs a built-in console. That configuration
builds the virtual machine's PL011 driver as a module. Use the semihosting
console only for trusted guest images. The following run uses QEMU's
implementation-defined pointer authentication algorithm, skips the KGDB
and KCOV startup tests and avoids ISA probing.

```sh
armmod="$PWD/out/arm64-mod"
python3 tools/kernel.py --kernel "$KERNEL" --build "$armmod" --arch arm64 \
  --config allmodconfig --gnuc-version 13.3.0 --stogir-hostcc -j11
python3 tools/kernel.py --kernel "$KERNEL" --build "$armmod" --arch arm64 \
  --config allmodconfig --boot-only --cpus 4 --cpu-model max,pauth-impdef=on \
  --semihosting --module-test --timeout 13800 \
  --append 'ftrace=nop initcall_blacklist=init_kgdbts,kcov_init preempt=full noisapnp'
```

The arm64 allmodconfig kernel loaded and unloaded the signed bitmap
module, passed all 391,544 bitmap checks, ran the userspace process tests
and rebooted. The CPU feature log confirmed address and generic
authentication. A comparison with GCC 13.3 using the same boot parameters
matched all 33 diagnostics, including six device tree test failures.
The pair also matched with `--cpu-model max,pauth=off`. Enabling the KCOV
self-test reproduced a kernel stack overflow in both builds. The stack
repeats coverage tracing, interrupt tracing and the instrumented
`return_address` helper. The checker reports the individual boot
diagnostics until given a reference log as described below.

The additional i386 defconfig checks included the atomic64 and
memory initialization tests. The four-CPU run passed both, including
all 131 memory initialization checks.

## Checking the resulting image

The harness builds a freestanding initramfs, boots the actual image,
checks PID 1, fork and wait4, checks processor bring-up and requests
a reboot. With IA32 emulation it also runs a separate i386 executable
and calls the 32-bit vDSO clock function. The module test loads and
unloads a configured module (test_bitmap, xt_mark, x_tables or test_module).
Signing and appraisal operate on a temporary copy. The serial log goes
beside the image in arch/x86/boot/stogir-boot.log or
arch/arm64/boot/stogir-boot.log. Save a copy before
rebooting the same tree.

On 7.3 defconfig the four-CPU KVM test passed. The stress and self-test
configurations are more complicated. Unrestricted runs have stalled in
tracing tests or stopped in KCOV initialization, including in GCC builds.
The following four-CPU KVM runs reached PID 1 and rebooted on 7.3.
The first used full preemption, completed the KCOV self-test, loaded a
signed module and passed all 391,544 bitmap tests. Its 46 diagnostics
were also seen in the GCC run. The second
ran 208,664 bitmap tests and skipped KGDB startup tests. An i386 run
also reached userspace with the default test settings.

```sh
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/host-mod64" \
  --config allmodconfig --boot-only --module-test --compat --cpus 4 --accel kvm \
  --append 'highres=off nohz=off ftrace=nop kgdbts=V1 preempt=full'
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/mod-i386" \
  --arch i386 --config allmodconfig --boot-only --module-test --cpus 4 --accel kvm \
  --append 'kfence.sample_interval=0 ftrace=nop initcall_blacklist=init_kgdbts'
```

The checker rejects fatal errors, missed milestones, test failures
and unexpected warnings. Some self-tests deliberately emit warnings.
For comparison, build a second tree with GCC and boot it with the same
parameters, machine and test options. Even a run that reports warnings
saves its log. Compare two saved runs with

```sh
python3 tools/kernel.py --kernel "$KERNEL" --build "$PWD/out/mod-x86_64" \
  --config allmodconfig --module-test --cpus 4 --compat \
  --check-log "$PWD/out/mod-x86_64/arch/x86/boot/stogir-boot.log" \
  --reference-log "$PWD/out/gcc/arch/x86/boot/stogir-boot.log"
```

The reference must itself reach userspace without a fatal error. The
checker accounts for source paths and changing addresses and retains
diagnostic identity and occurrence counts. The paired runs above
matched 46 and 39 diagnostics respectively. Other attempts have shown
timing-sensitive failures and differences in task names. Keep the logs
when investigating those. For 7.3 allyesconfig, a restricted boot reached
PID 1 with KUnit and selected initcalls disabled. The reference comparison
still reported differences. Unrestricted boot of every stress configuration
remains unverified.

### Investigating x86-64 allmodconfig on 7.3

A fresh build using C `c170954` and backend `8dd11a1` completed 38,065 CC
and 64 HOSTCC steps. All 11,171 modules linked. The first four-CPU
command above panicked during the KCOV startup test in four of five
boots. In a separate pair, both GCC 13.3 and Stogir logged the same
path through interrupt exit, preemption, scheduling, lock tracking
and the instrumented sched_clock function.

The self-test in kernel/kcov.c enables coverage without a buffer for
300 ms. It deliberately faults if the interrupt causes tracing to run
in that interval. In both logs the fault recurred in the coverage
callback until the kernel exhausted its stack. Rebuilding just tsc.o
with KCOV instrumentation disabled for the experiment exposed a second
path through plist_del in two of four attempts. Exempting sched_clock
alone cannot prevent this failure.

Adding `kfence.sample_interval=0` to the unmodified kernel's boot
arguments gave two strict matches in four additional Stogir/GCC pairs.
Both matches reached userspace with the 46 shared diagnostics. One
other Stogir boot panicked during KCOV and one reached userspace but
logged a refcount warning in a different task. The GCC runs in this
series supplied the diagnostic reference without loading a module.
The Stogir runs that reached userspace also passed the signed module
check. Keep the individual logs when comparing boots of these kernels.

Using C `718a16a` and backend `2276187`, I built the compiler with
Coil's native backend and used it for both CC and HOSTCC. The same
38,065 CC and 64 HOSTCC steps took 18 minutes 4 seconds with 11 jobs.
All 11,171 modules passed the ELF checks. The table shows fresh
four-CPU KVM boot pairs with the same boot arguments on both sides.
Each row uses the x86-64 options above with `kfence.sample_interval=0`.

| Preemption and KCOV | GCC boots reaching PID 1 | Stogir boots reaching PID 1 | Strict matches |
|---|---:|---:|---:|
| `preempt=full` | 2/4 | 2/4 | 1 |
| `preempt=lazy` | 2/4 | 2/4 | 0 |
| `preempt=full initcall_blacklist=kcov_init` | 3/3 | 3/3 | 2 |

Every panic was in the KCOV test. When both guests reached PID 1,
the remaining differences were refcount warnings in different tasks.
All seven Stogir runs reaching PID 1 ran the i386 executable, passed
391,544 bitmap tests in the signed module and rebooted. The final row
isolates the startup test by skipping it. It provides no evidence of a
successful KCOV self-test.

The later `82636a2` build used the same four-CPU KVM options with
`preempt=full kfence.sample_interval=0`. Three of six Stogir boots and
one of six GCC boots completed the KCOV test and rebooted. The others
panicked during that test. The successful boots occurred in different
pairs. Comparing the three Stogir logs to the successful GCC log gave
one strict match of 46 diagnostics. The other two reported the warning at
`lib/refcount.c:28` in a different task. With `initcall_blacklist=kcov_init`
both kernels rebooted in both pairs, with one strict match and one
similar task difference. All five successful Stogir guests passed the
391,544 signed module checks and the 32-bit clock test.

The build with C `3d56eb7` and backend `8a6723a` verified 11,171
modules after 38,059 CC and 64 HOSTCC steps. In the first two pairs with
eight CPUs, 3,072 MiB and `preempt=lazy`, both kernels completed KCOV
and rebooted twice. One pair matched all 46 diagnostics. The other
reported `lib/refcount.c:28` from a different task.

A separate series varied CPU count and memory independently. It used
`highres=off nohz=off ftrace=nop kgdbts=V1 preempt=lazy kfence.sample_interval=0`
in every guest and left KCOV enabled. It repeated each combination
three times, running GCC first in each pair.

| CPUs | Memory, MiB | GCC boots reaching PID 1 | Stogir boots reaching PID 1 | Strict matches |
|---:|---:|---:|---:|---:|
| 4 | 1,024 | 0/3 | 1/3 | 0 |
| 4 | 3,072 | 0/3 | 1/3 | 0 |
| 8 | 1,024 | 1/3 | 1/3 | 1 |
| 8 | 3,072 | 1/3 | 1/3 | 0 |

All 18 failed boots in this series panicked during the KCOV test.
Only one pair supplied two successful logs to compare. Each of the four
successful Stogir boots passed the signed module and 32-bit clock tests.
Neither resource setting reliably prevented the failure.

### Investigating arm64 allyesconfig on 7.3

This is a restricted diagnostic run. The unmodified allyesconfig builds
for both Stogir and GCC faulted in `f7188x_gpio_init` during early ISA
port access. Enabling more startup tests also exposed failures in both
builds during driver removal and in the SM4 GCM self-test. The latter
reached `skcipher_walk_done` from `gcm_crypt` and faulted in page freeing.
The following boot skips the four callbacks named
`cpu_feature_match_SM4_init` and leaves the other crypto tests enabled.
It also skips long-running stress tests and selected device probes.
The test requires plenty of host RAM and space for the serial output.

```sh
armyes="$PWD/out/arm64-yes"
python3 tools/kernel.py --kernel "$KERNEL" --build "$armyes" --arch arm64 \
    --config allyesconfig --gnuc-version 13.3.0 --stogir-hostcc -j9
skip=kcov_init,init_kgdbts,scf_torture_init,lock_torture_init,test_rslib_init
skip=$skip,rcu_torture_init,rcu_scale_init,test_init,ref_scale_init,f7188x_gpio_init
skip=$skip,it87_gpio_init,sch311x_gpio_init,winbond_gpio_idriver_init,dmapool_checks
skip=$skip,xarray_checks,test_ww_mutex_init,vmalloc_test_init,physmap_init,init_btrfs_fs
skip=$skip,cpu_feature_match_SM4_init,m_in,test_rht_init,maple_tree_seed,test_parman_init
opts='slub_debug=- kfence.sample_interval=0 region_alloc_benchmark.capacities=10000,1000,100,10'
opts="$opts kunit.enable=0 ftrace=nop test_vmalloc.test_loop_count=5000 highres=off nohz=off"
opts="$opts loglevel=8 initcall_debug log_buf_len=64M noisapnp scsi_debug.add_host=0"
python3 tools/kernel.py --kernel "$KERNEL" --build "$armyes" --arch arm64 \
    --config allyesconfig --boot-only --cpus 4 --memory 4096 --cpu-model max,pauth=off \
    --module-test --timeout 18000 --append "initcall_blacklist=$skip $opts"
```

Both builds passed 391,544 bitmap tests, 131 memory initialization checks
and 2,429 RAID6 tests, loaded and unloaded the signed test module, ran
PID 1 and rebooted. The **strict check still failed**. In one paired run,
278 diagnostics matched and four had the same source lines but different
function or task names. Counts vary with scheduling. The checker prints
the matching reference locations and retains the failure status.

* The ftrace sample returned `-22` in both builds. The gap between
  `ftrace_caller` and `tracee_relevant` in System.map was 300.65 MiB for
  Stogir and 199.36 MiB for GCC. Both exceed the arm64 direct branch
  range of 128 MiB. The fallback in `arch/arm64/kernel/ftrace.c`
  requires a module. This sample is built in. GCC used an `.isra.0`
  clone of `ftrace_find_callable_addr`, and Stogir inlined
  `ops_alloc_init` and `ops_destroy` into `ftrace_ops_sample_init`.
  These account for the three different function names.
* The fourth warning was a null timer function at `kernel/time/timer.c`
  line 1786. It interrupted different tasks. With
  `CONFIG_DEBUG_TEST_DRIVER_REMOVE` the kernel immediately reprobes the
  dummy USB device. With `CONFIG_DEBUG_KOBJECT_RELEASE` cleanup is
  deferred. In both logs the same `gadget.0` object was registered again
  within 8 ms of scheduling its release. `dummy_udc_probe` clears the
  embedded gadget, including the pending timer. At 250 Hz the logged
  500-tick delay predicts two seconds. The warnings followed after
  2.016 and 2.009 seconds. Adding `vhci_hcd_init` to the skip list kept
  the warning in both builds. Adding `dummy_hcd_init` instead removed it
  in both, with the virtual host controller still enabled.

For an independent check of the branch distances and object reuse, keep
each build's System.map and serial log and inspect both.

```sh
grep -E ' (ftrace_caller|tracee_relevant)$' "$armyes/System.map"
grep -E "gadget\\.0'.*(kobject_add_internal|kobject_release)|WARNING: kernel/time/timer.c|initcall ftrace_ops_sample_init" \
    "$armyes/arch/arm64/boot/stogir-boot.log"
```

Two further matched pairs traced the duplicate module requests by adding
`dummy_hcd_init` to the blacklist and `dyndbg="file kernel/module/dups.c +p"`
to the command line. Both builds requested the same 318 distinct names.
With four vCPUs, Stogir logged 99 duplicates and GCC logged 104. With one
vCPU, the counts were 105 and 100. The one-vCPU comparison reported seven
extra warnings in the crypto test task and two fewer in the boot task.

The kernel retains completed requests for a minute. See
`kernel/module/dups.c` lines 167 and 231 in 7.3. One task requested
`crypto-rfc4106(gcm_base(ctr(aes-lib),ghash-lib))` twice in each build.
The second request came 54.81 seconds later with GCC and was a duplicate.
With Stogir it came 75.76 seconds later and was a new request. Workqueue
scheduling affects the exact deletion time. This explains a specific
warning difference, without accounting for every difference in the logs.

In a separate one-vCPU run, the Stogir guest reported `-110` while
allocating the generic GCM implementation at 656.094 seconds. Its test
reported success 30.80 seconds later, after the waiter was gone. See
`crypto/api.c` for the 60-second wait and `crypto/algapi.c` for late
results. This run failed the strict check. The traced runs did not repeat
that timeout. QEMU time includes emulation and contention on the host.
These tests cannot establish performance on physical arm64 hardware.

## Measuring performance

See the [performance evaluation](EVALUATION.md) for the compiler
comparisons, loop controls and measured limits of the speedup.

Use a release compiler, a fixed set of logical CPUs, and an executable
temporary directory with enough space. Compare the same source revision.
For the Clang reference, start from Stogir's configuration. Running
olddefconfig with Clang re-evaluates feature probes. Review the reported
.config differences before interpreting results.

```sh
native="$PWD/out/mod-x86_64"
ref="$PWD/out/clang-x86_64"
mkdir -p "$ref"
cp "$native/.config" "$ref/.config"
make -C "$KERNEL" O="$ref" ARCH=x86_64 CC=clang-20 olddefconfig
diff -U0 "$native/.config" "$ref/.config"
make -C "$KERNEL" O="$ref" ARCH=x86_64 CC=clang-20 -j8 bzImage modules
taskset -c 3 python3 tools/compare_kernel.py "$native" "$ref" \
    --clang clang-20 --sample 64 --repeat 3 --json out/sample.json
taskset -c 5-14 python3 tools/compare_kernel.py "$native" "$ref" \
    --clang clang-20 --all -j10 --pin --repeat 5 --json out/kernel.json
```

The comparison replays the C compile portion of each tree's saved
Kbuild commands into temporary files. The two objects must have matching
ELF class and machine. The script excludes host tools, generated module
metadata and non-C commands from automatic sampling. It alternates order
after warmup and reports CPU time by default, including child processes.
A sample is chosen by hashing paths before timing. The complete comparison
takes hours. Use the JSON to inspect every measurement and command.
Differences in configuration, compiler options, assembly and generated
headers still affect the results. The benchmark excludes Kbuild
postprocessing, module linking and the final link.

Two x86-64 Linux 7.3 `allmodconfig` runs used ten pinned workers and
Clang 20.1.8. The totals sum the median CPU seconds for each common
target C file. A ratio above one favors Stogir.

| Run | Files | Pairs per file | Stogir (s) | Clang (s) | Ratio of totals | Geometric mean | Range |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Earlier development build | 26,013 | 2 | 9,986 | 23,724 | 2.38× | 2.33× | 1.17–8.41× |
| C `c883ce2`, backend `f4eee31` | 26,014 | 5 | 9,592 | 24,857 | 2.59× | 2.53× | 1.37–8.69× |

In the second run Stogir had a lower median for every file and was
at least twice as fast on 25,758. The narrowest lead was on
`drivers/comedi/drivers/ni_routing/ni_device_routes/pxie-6738.c`.
Individual runs varied. In 24 of the 130,070 timed pairs, Stogir
took at least as much CPU time as Clang. The ELF class and machine
matched on all outputs, including 29 objects built for 32-bit x86.
The two Kbuild configurations differed on 52 lines after feature
probes. These measurements apply to the tested revisions and flags.

For smaller C programs and CPython, use

```sh
taskset -c 3 python3 tools/compare.py --clang clang-20 --repeat 15
taskset -c 3 python3 tools/bench_cpython.py --stogir /path/to/stogir/python \
    --clang /path/to/clang/python --repeat 7 --rounds 4
```

Build CPython 3.12.8 in two empty directories. In each, configure with
`/path/to/Python-3.12.8/configure CC=/absolute/path/to/compiler CFLAGS="-O2 -g0" --without-ensurepip`,
then run `make -j8` and `./python -m test -j4 --timeout=360`.
Use the same dependencies and disable PGO and LTO for both compilers.
The C comparison checks output on every run. Timing ratios below one
favor Stogir at runtime. Compile speedup uses the inverse ratio.

For the direct comparison of the backend with LLVM on the Coil
compiler itself, see [the backend tools](../coil-stogir-declarative/tools/README.md).

## Other regression checks

```sh
DECLARATIVE_CHECK=1 python3 tools/test.py
python3 -m unittest discover -s tools/kernel -p 'test_*.py'
python3 tools/gcc_torture.py /path/to/gcc/testsuite/gcc.c-torture --bits 64 -O2 --json out/torture64.json
python3 tools/gcc_torture.py /path/to/gcc/testsuite/gcc.c-torture --bits 32 -O2 --json out/torture32.json
```

The i386 hosted checks require multilib. The torture runner uses a
GCC reference build and separates reference failures from Stogir
failures. It implements a subset of the GCC testsuite directives.
The counts measure portability and depend on the host toolchain.

Current limitations include incomplete support for target-specific
builtins, x86 SIMD beyond the 128-bit intrinsic headers, debug information
and instrumentation flags. The GNU dialect and i386 implementation have
known gaps. Capturing nested functions passed as callbacks require a
libgcc with the heap trampoline helpers.
