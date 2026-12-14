#!/usr/bin/env python3
"""Build an out-of-tree Linux kernel and optionally run a PID 1 check."""
import argparse
from collections import Counter
from pathlib import Path
import os
import re
import shlex
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
READY = b"STOGIR LINUX BOOTED INTO USERSPACE"
FATAL = re.compile(rb"\b(?:Kernel panic|BUG:|Oops:|STOGIR USERSPACE CHECK FAILED|"
                   rb"general protection fault|unable to handle kernel|"
                   rb"kernel BUG at|soft lockup|hard LOCKUP|stack-protector:|"
                   rb"KASAN:|UBSAN:|KMSAN:|alg: self-tests for [^\n]* failed\b)")

# tinyconfig alone has no serial console, executable loader or initramfs.
BOOT = """HYPERVISOR_GUEST PVH PRINTK TTY SERIAL_8250 SERIAL_8250_CONSOLE
    EARLY_PRINTK BLK_DEV_INITRD BINFMT_ELF PROC_FS SYSFS DEVTMPFS
    KALLSYMS KALLSYMS_ALL BUG FUTEX POSIX_TIMERS MULTIUSER PRINTK_TIME RD_GZIP"""
ARM_BOOT = """PRINTK PRINTK_TIME TTY SERIAL_AMBA_PL011 SERIAL_AMBA_PL011_CONSOLE
    SERIAL_EARLYCON BLK_DEV_INITRD BINFMT_ELF PROC_FS SYSFS DEVTMPFS KALLSYMS
    KALLSYMS_ALL BUG FUTEX POSIX_TIMERS MULTIUSER RD_GZIP ARM_PSCI_FW ARM_ARCH_TIMER"""
ARM_TARGET = "--target=aarch64-unknown-linux-gnu"
CONFIGS = {
    "tinyconfig": ("tinyconfig", "", ""),
    "boot": ("tinyconfig", BOOT, "RANDOMIZE_BASE STACKPROTECTOR PARAVIRT"),
    "boot64": ("defconfig", "HYPERVISOR_GUEST PVH KALLSYMS_ALL", ""),
    "defconfig": ("defconfig", "", ""),
    "allmodconfig": ("allmodconfig", "", ""),
    "allyesconfig": ("allyesconfig", "", ""),
    "randconfig": ("randconfig", "", ""),
}


def run(*args, **kwargs):
    print("+", shlex.join(map(str, args)), flush=True)
    subprocess.run(args, check=True, **kwargs)


def check_modules(out, arch):
    """Check each configured module, ignoring leftovers in resumed build trees."""
    out = out.resolve()
    order = out / "modules.order"
    if not order.is_file():
        raise SystemExit(f"Missing {order} after building modules")
    # ELF class, EM_* for the little-endian targets of this harness.
    bits, machine = {"i386": (1, 3), "x86_64": (2, 62), "arm64": (2, 183)}[arch]
    modules = set()
    for entry in order.read_text().splitlines():
        path = Path(entry)
        if path.is_absolute() or path.suffix not in (".o", ".ko"):
            raise SystemExit(f"Unexpected module path in {order}: {entry!r}")
        # Some drivers use ../ to refer to another Kbuild directory.
        module = (out / path.with_suffix(".ko")).resolve()
        if not module.is_relative_to(out):
            raise SystemExit(f"Module outside build directory in {order}: {entry!r}")
        if module in modules:
            continue
        modules.add(module)
        try:
            with module.open("rb") as f:
                header = f.read(64)
        except OSError as error:
            raise SystemExit(f"Cannot read configured module {module}: {error}") from error
        # ET_REL with the expected class, data encoding and machine.
        if (len(header) < 64 or header[:6] != b"\x7fELF" + bytes([bits, 1])
                or header[16:20] != bytes([1, 0, machine, 0])):
            raise SystemExit(f"Expected a relocatable {arch} ELF module at {module}")
    return len(modules)


def module_path(out, config):
    if "CONFIG_MODULE_UNLOAD=y" not in config:
        raise SystemExit("--module-test requires CONFIG_MODULE_UNLOAD")
    if "CONFIG_TEST_BITMAP=m" in config:
        module = out / "lib/test_bitmap.ko"
    elif "CONFIG_NETFILTER_XTABLES=y" in config and "CONFIG_NETFILTER_XT_MARK=m" in config:
        module = out / "net/netfilter/xt_mark.ko"
    elif "CONFIG_NETFILTER_XTABLES=m" in config and "CONFIG_NETFILTER=y" in config:
        # The arm64 default builds xt_mark's prerequisite as a module.
        module = out / "net/netfilter/x_tables.ko"
    elif "CONFIG_TEST_LKM=m" in config:
        # allyesconfig builds test_bitmap and xt_mark into the kernel.
        module = out / "lib/test_module.ko"
    else:
        raise SystemExit("No supported standalone test module in this configuration")
    return module


def neon_module(out, work, kbuild):
    """Link a temporary test module against the kernel's own NEON objects."""
    directory = work / "neon"
    directory.mkdir()
    objects = [out / "lib/crc/crc64-neon.o"]
    objects.extend(out / f"lib/raid/raid6/arm/neon{n}.o" for n in (1, 2, 4, 8))
    for obj in objects:
        if not obj.is_file():
            raise SystemExit(f"Missing {obj}. Build the arm64 kernel and modules first")
        shutil.copyfile(obj, directory / obj.name)
    shutil.copyfile(ROOT / "tools/kernel/neon.c", directory / "verify.c")
    names = " ".join(obj.name for obj in objects)
    (directory / "Makefile").write_text(
        f"obj-m += vector_check.o\nvector_check-y := verify.o {names}\n")
    run(*kbuild, f"M={directory}", "modules")
    return directory / "vector_check.ko"


def test_module(out, work, neon_kbuild=None):
    """Choose a self-contained module and sign its guest copy if Kbuild requires it."""
    config = (out / ".config").read_text().splitlines()
    module = neon_module(out, work, neon_kbuild) if neon_kbuild else module_path(out, config)
    if not module.is_file():
        raise SystemExit(f"Missing {module}. Build modules before booting with --module-test")
    appraise = "CONFIG_IMA_APPRAISE_REQUIRE_MODULE_SIGS=y" in config
    if appraise or "CONFIG_MODULE_SIG_FORCE=y" in config:
        if 'CONFIG_MODULE_SIG_KEY="certs/signing_key.pem"' not in config:
            raise SystemExit("--module-test expects Kbuild's generated signing key")
        algorithm = next(line.split('"')[1] for line in config if line.startswith("CONFIG_MODULE_SIG_HASH="))
        signed = work / module.name
        run(out / "scripts/sign-file", algorithm, out / "certs/signing_key.pem",
            out / "certs/signing_key.x509", module, signed)
        module = signed
        if appraise:
            if not shutil.which("evmctl"):
                raise SystemExit("IMA module appraisal requires evmctl from ima-evm-utils")
            # Only sign the temporary copy. The guest needs the public
            # certificate to verify security.ima on the signed .ko file.
            run("evmctl", "ima_sign", "-n", "--sigfile", "--key",
                out / "certs/signing_key.pem", module, stdout=subprocess.DEVNULL)
            shutil.copyfile(out / "certs/signing_key.x509", work / "x509_ima.der")
    return module


def initramfs(compiler, dest, compat=False, module=None, i386=False, arm64=False):
    """Build the userspace checks with the same compiler as the kernel."""
    files = [("dev", 0o40755, b""), ("proc", 0o40755, b""), ("sys", 0o40755, b"")]
    # allmodconfig builds the serial driver as a module. The early
    # console can still display kernel messages from the guest checks.
    files.append(("dev/kmsg", 0o020600, b""))
    if module:
        files.append(("probe.ko", 0o100644, module.read_bytes()))
        signature = module.with_suffix(".ko.sig")
        if signature.exists():
            files.extend([("etc", 0o40755, b""), ("etc/keys", 0o40755, b""),
                          ("etc/keys/x509_ima.der", 0o100644, (module.parent / "x509_ima.der").read_bytes()),
                          ("probe.sig", 0o100644, signature.read_bytes())])
    with tempfile.TemporaryDirectory() as work:
        for name in (["init", "compat"] if compat else ["init"]):
            obj = Path(work) / (name + ".o")
            binary = Path(work) / name
            ilp32 = i386 or name == "compat"
            flags = [ARM_TARGET] if arm64 else ["-m32"] if ilp32 else []
            if name == "init" and compat:
                flags.append("-DCHECK_I386=1")
            if name == "init" and module:
                flags.append(f'-DMODULE_NAME="{module.stem}"')
                if signature.exists():
                    flags.append(f"-DIMA_BYTES={signature.stat().st_size}")
            run(compiler, "-O2", "-ffreestanding", "-fno-PIE", *flags, "-c",
                ROOT / f"tools/kernel/{name}.c", "-o", obj)
            linker = ["aarch64-linux-gnu-ld"] if arm64 else [
                "ld", "-m", "elf_i386" if ilp32 else "elf_x86_64"]
            run(*linker, "-static", "-o", binary, obj)
            files.append((name, 0o100755, binary.read_bytes()))
    files.append(("TRAILER!!!", 0, b""))
    archive = bytearray()

    def append(blob):
        archive.extend(blob)
        archive.extend(b"\0" * (-len(archive) % 4))

    for ino, (name, mode, contents) in enumerate(files, 1):
        major, minor = {"dev/kmsg": (1, 11)}.get(name, (0, 0))
        fields = [ino, mode, 0, 0, 1, 0, len(contents), 0, 0, major, minor, len(name) + 1, 0]
        append(("070701" + "".join(f"{i:08x}" for i in fields) + name + "\0").encode())
        append(contents)
    dest.write_bytes(archive)


def compat_cmdline(config, compat, append):
    """Enable facilities needed by the i386 clock probe in the guest."""
    if not compat:
        return ""
    provided = {a.partition("=")[0] for a in append.split()}
    extra = ""
    if "CONFIG_IA32_EMULATION_DEFAULT_DISABLED=y" in config and "ia32_emulation" not in provided:
        extra += " ia32_emulation=on"
    # COMPAT_VDSO disables the 32-bit vDSO by default for old glibc.
    # The freestanding probe resolves its symbols through AT_SYSINFO_EHDR.
    if ("CONFIG_COMPAT_VDSO=y" in config and "vdso32" not in provided and
            ("CONFIG_X86_32=y" not in config or "vdso" not in provided)):
        extra += " vdso32=1"
    return extra


def boot(compiler, image, out, args, neon_kbuild=None):
    cpus, timeout, compat, accel = args.cpus, args.timeout, args.compat, args.accel
    memory = args.memory or (3072 if args.config == "allyesconfig" else 1024)
    cfg = out / ".config"
    config = set(cfg.read_text().splitlines()) if cfg.is_file() else set()
    # The MA35D1 driver can enable its console before probing it.
    # Selecting a port makes printk call its setup method, which detects
    # absent hardware. Otherwise ttyNVT-1 warns on every console write.
    console = "console=ttyNVT0 " if "CONFIG_SERIAL_NUVOTON_MA35D1_CONSOLE=y" in config else ""
    arm64 = args.arch == "arm64"
    if arm64:
        console += "console=ttyAMA0 "
        # allmodconfig builds the virt machine's PL011 as a module.
        console += "earlycon=smh keep_bootcon" if args.semihosting else "earlycon=pl011,mmio32,0x9000000"
    else:
        console += "console=ttyS0 earlyprintk=serial,ttyS0,115200"
    log = image.parent / "stogir-boot.log"
    with tempfile.TemporaryDirectory() as work:
        ramdisk = Path(work) / "initramfs.cpio"
        module = test_module(out, Path(work), neon_kbuild) if args.module_test else None
        initramfs(compiler, ramdisk, compat, module, "CONFIG_X86_32=y" in config, arm64)
        # Avoid the guest's persistent disks and the host network.
        qemu, machine = ("qemu-system-aarch64", "virt") if arm64 else ("qemu-system-x86_64", "pc")
        cmd = [qemu, "-machine", f"{machine},accel={accel}",
               "-cpu", args.cpu_model or ("host" if accel == "kvm" else "max"),
               "-smp", str(cpus), "-m", f"{memory}M", "-nodefaults", "-no-reboot",
               "-display", "none", "-serial", "stdio", "-monitor", "none",
               "-kernel", image, "-initrd", ramdisk, "-append",
               console + " panic=1 rdinit=/init"
               + (" loglevel=8" if module or args.config in ("allmodconfig", "allyesconfig") else "")
               + compat_cmdline(config, compat, args.append)
               + (" nokaslr" if args.nokaslr else "")
               + (" " + args.append if args.append else "")]
        if "CONFIG_OF_UNITTEST=y" in config:
            cmd.extend(["-device", "pci-testdev"])
        if args.semihosting:
            cmd.extend(["-semihosting-config", "enable=on,target=native"])
        try:
            with log.open("wb") as output:
                run(*cmd, timeout=timeout, stdout=output, stderr=subprocess.STDOUT)
        except (subprocess.TimeoutExpired, subprocess.CalledProcessError) as exc:
            raise SystemExit(f"{exc}\nSee {log}") from exc
    check_log(log, cpus, compat, module, args.reference_log, args.kernel.resolve())


def diagnostics(serial, source=None):
    """Keep the warning site, message, test name and occurrence count."""
    result = Counter()
    lines = serial.splitlines()
    for i, line in enumerate(lines):
        line = re.sub(rb"^(?:<\d+>)?\[ *\d+\.\d+\](?:\[[^]]+\])? *", b"", line)
        if line.startswith(b"### dt-test ### EXPECT"):
            # Text of an expectation. Count the actual warning separately.
            continue
        if (b"WARNING:" in line or b"### dt-test ### FAIL" in line or
                re.search(rb"kgdbts: ERROR \w+ test failed$", line) or
                re.search(rb"(?:^|\s)not ok [0-9]+(?: |$)", line)):
            line = re.sub(rb"WARNING: CPU: \d+ PID: \d+ at ", b"WARNING: at ", line)
            line = re.sub(rb"(\b[\w.]+)\+0x[0-9a-f]+/0x[0-9a-f]+", rb"\1", line)
            # Newer kernels report CPU and PID after the warning site.
            # Preserve the task name, location and number of occurrences.
            if line.startswith(b"WARNING: "):
                line = re.sub(rb", CPU#\d+: (.+)/\d+$", rb", task \1", line)
                # Workers in a pool take turns running the same callback.
                # Compare the actual work when the trace identifies it.
                worker = re.search(rb", task kworker/(u?)\d+:\d+(H?)$", line)
                if worker:
                    # Other CPUs may interleave hundreds of lines between
                    # the warning and this worker's own stack trace.
                    task = re.search(rb"\[ *T\d+\]", lines[i])
                    details = 0
                    for j in range(i + 1, len(lines)):
                        detail = lines[j]
                        if task and task[0] not in detail:
                            continue
                        details += 1
                        if details > 12:
                            break
                        if b"WARNING:" in detail or b"Call Trace:" in detail:
                            break
                        if b"Workqueue: " in detail:
                            queue = detail.split(b"Workqueue: ", 1)[1]
                            line = (line[:worker.start()] + b", kworker" +
                                    worker[1] + worker[2] + b" on " + queue)
                            break
            if source is not None:
                # Older compiler builds emitted absolute __FILE__ names.
                # Match only the supplied source tree. Keep file, line,
                # symbol, message and number of occurrences intact.
                line = line.replace(b"WARNING: at " + os.fsencode(source) + b"/", b"WARNING: at ", 1)
            result[line] += 1
    return result


def reported(serial, message):
    # Another CPU can print a timestamped kernel line in the middle
    # of a serial write by PID 1. Keep the original log for diagnostics.
    if message in serial:
        return True
    userspace = re.sub(rb"\[ *[0-9]+\.[0-9]+\](?:\[[^\]\n]*\])? [^\n]*\n", b"", serial)
    return message in userspace


def report_unmatched(warnings, reference_only):
    """Pair unmatched lines for investigation without relaxing the check."""
    def site(line):
        match = re.match(rb"WARNING: (?:at )?(\S+:\d+) (?:at )?\S+", line)
        return match[1] if match else None

    by_site = {}
    for line, count in reference_only.items():
        key = site(line)
        if key:
            by_site.setdefault(key, []).append((line, count))
    for line, count in warnings.items():
        print(f"  {count}x unexpected {line.decode(errors='replace')}")
        # The compiler may have inlined a helper or cloned its caller.
        # Task and symbol differences are still significant.
        for other, occurrences in by_site.pop(site(line), []):
            print(f"    same location in reference ({occurrences}x) "
                  f"{other.decode(errors='replace')}")


def check_log(log, cpus, compat, module, reference, source=None):
    serial = log.read_bytes()
    passed = reported(serial, READY) and not FATAL.search(serial)
    warnings = diagnostics(serial, source)
    reference_only = Counter()
    if reference:
        baseline = reference.read_bytes()
        version = re.search(rb"\bLinux version (\S+)", baseline)
        candidate = re.search(rb"\bLinux version (\S+)", serial)
        if (log.samefile(reference) or not version or not candidate or version[1] != candidate[1]
                or not reported(baseline, READY) or FATAL.search(baseline)):
            raise SystemExit("Reference must be a separate boot of the same Linux release "
                             "that reached userspace without fatal errors")
        known = diagnostics(baseline, source)
        common = warnings & known
        if common:
            print(f"{sum(common.values())} diagnostics also in {reference}")
            for line, count in common.items():
                print(f"  {count}x {line.decode(errors='replace')}")
        reference_only = known - common
        warnings -= common
    if warnings:
        report_unmatched(warnings, reference_only)
        passed = False
    if module:
        passed &= reported(serial, f"STOGIR MODULE CHECK PASSED {module.stem}".encode())
        if module.stem == "test_bitmap":
            passed &= re.search(rb"test_bitmap: (?:all|remaining) [1-9][0-9]* tests passed", serial) is not None
        elif module.stem == "test_module":
            passed &= b"test_module: Hello, world" in serial and b"test_module: Goodbye" in serial
        elif module.stem == "vector_check":
            passed &= b"CRC64 and RAID6 NEON checks passed" in serial
    if compat:
        passed &= reported(serial, b"STOGIR I386 CLOCK CHECK PASSED")
    if cpus > 1:
        passed &= re.search(rb"smp: Brought up [^\n]*\b%d CPUs\b" % cpus, serial) is not None
    if not passed:
        raise SystemExit(f"Kernel boot check failed. See {log}\n{serial[-1000:].decode(errors='replace')}")
    checks = "PID 1, fork, wait4, " + ("i386 exec, vDSO clock, " if compat else "")
    checks += (f"load and unload {module.stem}, " if module else "") + "reboot"
    print(f"{READY.decode()} ({checks})\nSerial log at {log}")


def config_seed(text):
    try:
        seed = int(text, 0)
    except ValueError:
        raise argparse.ArgumentTypeError("expected a decimal or hexadecimal seed") from None
    if not 0 <= seed <= 0xffffffff:
        raise argparse.ArgumentTypeError("expected an unsigned 32-bit seed")
    return seed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", required=True, type=Path, help="clean Linux source tree")
    parser.add_argument("--build", required=True, type=Path, help="separate Kbuild output directory")
    parser.add_argument("--cc", type=Path, default=ROOT / "out/bin/stogir-cc")
    parser.add_argument("--stogir-hostcc", action="store_true",
                        help="also use --cc for Kbuild's native C tools (without target ABI flags)")
    parser.add_argument("--arch", choices=("x86_64", "i386", "arm64"), default="x86_64")
    parser.add_argument("--gnuc-version", help="GNU C compatibility version (default from Kbuild)")
    parser.add_argument("--config", choices=CONFIGS, default="defconfig")
    parser.add_argument("--seed", type=config_seed,
                        help="32-bit KCONFIG_SEED for a fresh randconfig, in decimal or hex")
    parser.add_argument("--image", choices=("vmlinux", "bzImage", "Image"))
    parser.add_argument("--modules", action=argparse.BooleanOptionalAction,
                        help="build configured modules (default when CONFIG_MODULES=y)")
    probe = parser.add_mutually_exclusive_group()
    probe.add_argument("--module-test", action="store_true",
                       help="load and unload test_bitmap, xt_mark, x_tables or test_module in the guest")
    probe.add_argument("--neon-test", action="store_true",
                       help="check Linux 7.3 arm64 CRC64 and RAID6 objects inside the guest")
    parser.add_argument("--compat", action=argparse.BooleanOptionalAction,
                        help="test the 32-bit vDSO when booting (default if IA32 emulation is enabled)")
    parser.add_argument("--nokaslr", action="store_true", help="disable address randomization in QEMU")
    parser.add_argument("--boot", action="store_true")
    parser.add_argument("--boot-only", action="store_true", help="use an existing kernel image")
    parser.add_argument("--check-log", type=Path, help="only check an existing serial log")
    parser.add_argument("--reference-log", type=Path,
                        help="report matching warnings and test failures from an independent boot, fail on extras")
    parser.add_argument("--resume", action="store_true", help="retain the current build configuration")
    parser.add_argument("--cpus", type=int, default=1, help="QEMU virtual CPU count")
    parser.add_argument("--cpu-model", help="QEMU -cpu argument, defaults to max for TCG or host for KVM")
    parser.add_argument("--memory", type=int, metavar="MIB", help="guest RAM in MiB (default 3072 for allyesconfig, 1024 otherwise)")
    parser.add_argument("--accel", choices=("tcg", "kvm"), default="tcg",
                        help="use QEMU software emulation or hardware virtualization")
    parser.add_argument("--semihosting", action="store_true",
                        help="arm64 TCG only, use the semihosting console when PL011 is modular. "
                             "Only use with trusted kernels, the guest can access host files")
    parser.add_argument("--append", default="", metavar="ARGS",
                        help="extra guest kernel parameters, passed verbatim to QEMU -append")
    parser.add_argument("--timeout", type=int, help="guest time limit in seconds")
    parser.add_argument("-j", "--jobs", type=int, default=min(12, os.cpu_count() or 1))
    args = parser.parse_args()
    if args.seed is not None and (args.config != "randconfig" or args.resume or args.boot_only or args.check_log):
        parser.error("--seed requires a fresh --config randconfig build")
    if args.timeout is None:
        # The event self-tests run twice, including with function tracing.
        # Allow enough time for their thousands of cases under QEMU TCG.
        args.timeout = 14400 if args.config in ("allmodconfig", "allyesconfig") else 90
    if args.append and not (args.boot or args.boot_only):
        parser.error("--append requires --boot or --boot-only")
    if args.check_log and (args.boot or args.boot_only or args.resume):
        parser.error("--check-log is for offline use only")
    if args.reference_log and not (args.check_log or args.boot or args.boot_only):
        parser.error("--reference-log requires a boot or --check-log")
    if args.neon_test and args.arch != "arm64":
        parser.error("--neon-test requires --arch arm64")
    args.module_test = args.module_test or args.neon_test
    if args.module_test and not (args.boot or args.boot_only or args.check_log):
        parser.error("module checks require --boot, --boot-only or --check-log")
    src, out, cc = (p.resolve() for p in (args.kernel, args.build, args.cc))
    if out == src:
        parser.error("--build must be separate from --kernel")
    if args.memory is not None and args.memory < 1:
        parser.error("guest memory must be positive")
    if args.jobs < 1 or args.cpus < 1 or args.timeout < 1:
        parser.error("jobs, cpus and timeout must be positive")
    if not args.check_log and (not cc.is_file() or not (src / "scripts/config").is_file()):
        parser.error("provide a built compiler and a Linux source checkout")
    arm64 = args.arch == "arm64"
    if args.semihosting and not (arm64 and args.accel == "tcg" and (args.boot or args.boot_only)):
        parser.error("--semihosting requires --arch arm64, --accel tcg and --boot or --boot-only")
    if arm64 and args.compat:
        parser.error("--compat is an x86-only check")
    if arm64 and args.config == "boot64":
        parser.error("--config boot64 is an x86 PVH configuration, use boot or defconfig for arm64")
    if arm64 and args.image == "bzImage" or not arm64 and args.image == "Image":
        parser.error("image format does not match the selected architecture")
    if arm64 and args.image is None:
        args.image = "Image"
    if args.image is None:
        args.image = "vmlinux" if args.config in ("tinyconfig", "boot", "boot64") else "bzImage"
    cfg = out / ".config"
    image = out / {"bzImage": "arch/x86/boot/bzImage", "Image": "arch/arm64/boot/Image",
                   "vmlinux": "vmlinux"}[args.image]
    if not args.check_log and (not args.boot_only or args.neon_test):
        out.mkdir(exist_ok=True, parents=True)
        # Kbuild selects compiler features from the GNU compatibility
        # macros, and the required baseline depends on the kernel release.
        gnuc = args.gnuc_version
        if not gnuc:
            versions = src / "scripts/min-tool-version.sh"
            gnuc = subprocess.check_output([versions, "gcc"], text=True,
                                           env=dict(os.environ, ARCH=args.arch)).strip() if versions.is_file() else "5.1.0"
        if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){0,2}", gnuc):
            parser.error("invalid GNU C compatibility version")
        mode = " -m32" if args.arch == "i386" else ""
        kbuild = ["make", "-C", src, f"ARCH={args.arch}", f"O={out}", f"-j{args.jobs}",
                  f"CC={cc}{mode} -fgnuc-version={gnuc}"]
        if arm64:
            kbuild[-1] += " " + ARM_TARGET
            kbuild.append("CROSS_COMPILE=aarch64-linux-gnu-")
        if args.stogir_hostcc:
            kbuild.append(f"HOSTCC={cc}")
    if not (args.boot_only or args.check_log):
        if args.resume:
            if not cfg.exists():
                parser.error("--resume requires an existing .config")
        else:
            if cfg.exists():
                parser.error("use a fresh --build directory or --resume to keep its .config")
            base, enable, disable = CONFIGS[args.config]
            if arm64 and args.config == "boot":
                enable, disable = ARM_BOOT, ""
            seed = [] if args.seed is None else [f"KCONFIG_SEED={args.seed:#x}"]
            run(*kbuild, *seed, base)
            opts = []
            for flag, names in (("-e", enable), ("-d", disable)):
                for name in names.split():
                    opts.extend((flag, name))
            if opts:
                run(src / "scripts/config", "--file", cfg, *opts)
                run(*kbuild, "olddefconfig")
        if args.modules is None:
            args.modules = "CONFIG_MODULES=y" in cfg.read_text().splitlines()
        start = time.monotonic()
        run(*kbuild, args.image, *(["modules"] if args.modules else []))
        elapsed = time.monotonic() - start
        if args.modules:
            print(f"Verified {check_modules(out, args.arch)} linked {args.arch} modules")
        print(f"Built {image} in {elapsed:.2f}s")
    if args.boot or args.boot_only or args.check_log:
        config = set(cfg.read_text().splitlines()) if cfg.is_file() else set()
        if args.compat is None:
            args.compat = ("CONFIG_X86_32=y" in config or
                           ("CONFIG_IA32_EMULATION=y" in config and
                            "CONFIG_IA32_EMULATION_DEFAULT_DISABLED=y" not in config))
        if args.check_log:
            module = (Path("vector_check.ko") if args.neon_test else
                      module_path(out, config) if args.module_test else None)
            check_log(args.check_log, args.cpus, args.compat, module, args.reference_log, src)
        else:
            boot(cc, image, out, args, kbuild if args.neon_test else None)


if __name__ == "__main__":
    main()
