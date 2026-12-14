"""Check serial log validation without launching QEMU."""
import contextlib
import io
from pathlib import Path
import runpy
import tempfile
import unittest

KERNEL = runpy.run_path(str(Path(__file__).resolve().parents[1] / "kernel.py"))
READY = KERNEL["READY"] + b"\n"
START = b"[    0.000000] Linux version 6.12.0 (test)\nsmp: Brought up 1 node, 4 CPUs\n"
WARNING = b"[   10.001111][   T12] WARNING: CPU: 1 PID: 12 at dir/test.c:15 foo+0x36/0x42\n"
FAILURE = b"[  123.123456] ### dt-test ### FAIL probe():37 did not probe\n"


class ModulesTest(unittest.TestCase):
    def test_configured_modules(self):
        check = KERNEL["check_modules"]
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            order = out / "modules.order"
            with self.assertRaisesRegex(SystemExit, "Missing"):
                check(out, "arm64")
            order.write_text("")
            (out / "stale.ko").touch()
            self.assertEqual(check(out, "arm64"), 0)
            order.write_text("drivers/a/../b.o\ndrivers/b.ko\n")
            (out / "drivers/a").mkdir(parents=True)
            with self.assertRaisesRegex(SystemExit, "Cannot read"):
                check(out, "arm64")
            module = out / "drivers/b.ko"
            module.write_bytes(b"\x7fELF")
            with self.assertRaisesRegex(SystemExit, "relocatable"):
                check(out, "arm64")
            for arch, bits, machine in (("arm64", 2, 183), ("i386", 1, 3), ("x86_64", 2, 62)):
                header = bytearray(64)
                header[:6] = b"\x7fELF" + bytes([bits, 1])
                header[16:20] = bytes([1, 0, machine, 0])
                module.write_bytes(header)
                self.assertEqual(check(out, arch), 1)
                with self.assertRaisesRegex(SystemExit, "relocatable"):
                    check(out, "i386" if bits == 2 else "arm64")
                header[16] = 2
                module.write_bytes(header)
                with self.assertRaisesRegex(SystemExit, "relocatable"):
                    check(out, arch)
            for path in ("../outside.o", "/absolute.ko", "invalid.a"):
                order.write_text(path + "\n")
                with self.assertRaises(SystemExit):
                    check(out, "x86_64")


class BootLogTest(unittest.TestCase):
    def test_crypto_selftest(self):
        failed = b"[   70.000000][ T12] alg: self-tests for ctr(aes) using ctr-aes-lib failed (rc=-22)\n"
        self.check(START + b"alg: skcipher: skipping comparison tests for ctr-aes-lib\n" + READY)
        with self.assertRaises(SystemExit):
            self.check(START + failed + READY)
        with self.assertRaises(SystemExit):
            self.check(START + failed + READY, START + failed + READY)

    def check(self, serial, reference=None, module=None, compat=False):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()) as report:
            log = Path(tmp) / "guest.log"
            log.write_bytes(serial)
            if reference is not None:
                base = Path(tmp) / "reference.log"
                base.write_bytes(reference)
            KERNEL["check_log"](log, 4, compat, module, base if reference is not None else None)
            return report.getvalue()

    def test_allyesconfig_module(self):
        config = {"CONFIG_MODULE_UNLOAD=y", "CONFIG_TEST_BITMAP=y", "CONFIG_NETFILTER_XTABLES=y",
                  "CONFIG_NETFILTER_XT_MARK=y", "CONFIG_TEST_LKM=m"}
        module = KERNEL["module_path"](Path("build"), config)
        self.assertEqual(module, Path("build/lib/test_module.ko"))
        log = START + b"STOGIR MODULE CHECK PASSED test_module\n" + READY
        with self.assertRaises(SystemExit):
            self.check(log, module=module)
        self.check(log + b"test_module: Hello, world\ntest_module: Goodbye\n", module=module)

    def test_arm64_defconfig_module(self):
        config = {"CONFIG_MODULE_UNLOAD=y", "CONFIG_NETFILTER=y", "CONFIG_NETFILTER_XTABLES=m",
                  "CONFIG_NETFILTER_XT_MARK=m"}
        module = KERNEL["module_path"](Path("build"), config)
        self.assertEqual(module, Path("build/net/netfilter/x_tables.ko"))
        with self.assertRaises(SystemExit):
            self.check(START + READY, module=module)
        self.check(START + b"STOGIR MODULE CHECK PASSED x_tables\n" + READY, module=module)

    def test_i386_boot_options(self):
        options = KERNEL["compat_cmdline"]
        native = {"CONFIG_X86_32=y", "CONFIG_COMPAT_VDSO=y"}
        compat = {"CONFIG_IA32_EMULATION_DEFAULT_DISABLED=y", "CONFIG_COMPAT_VDSO=y"}
        self.assertEqual(options(native, True, ""), " vdso32=1")
        self.assertEqual(options(native, True, "vdso=0"), "")
        self.assertEqual(options(compat, False, ""), "")
        self.assertEqual(options(compat, True, "vdso=0"), " ia32_emulation=on vdso32=1")
        self.assertEqual(options(compat, True, "ia32_emulation=on vdso32=1"), "")
        self.assertEqual(options(set(), True, ""), "")

    def test_ready(self):
        self.check(START + READY)
        self.check(START + READY[:9] + b"[  12.300] other CPU\n" + READY[9:])
        with self.assertRaises(SystemExit):
            self.check(START)
        with self.assertRaises(SystemExit):
            self.check(START.replace(b"4 CPUs", b"14 CPUs") + READY)

    def test_module(self):
        m = Path("test_bitmap.ko")
        log = START + b"STOGIR MODULE CHECK PASSED test_bitmap\n" + READY
        with self.assertRaises(SystemExit):
            self.check(log, module=m)
        self.check(log + b"test_bitmap: all 100 tests passed\n", module=m)
        with self.assertRaises(SystemExit):
            self.check(log + b"test_bitmap: all 100 tests passed\n", module=m, compat=True)

    def test_neon_module(self):
        module = Path("vector_check.ko")
        loaded = b"STOGIR MODULE CHECK PASSED vector_check\n"
        verified = b"CRC64 and RAID6 NEON checks passed\n"
        for missing in (loaded, verified):
            with self.assertRaises(SystemExit):
                self.check(START + missing + READY, module=module)
        self.check(START + verified + loaded + READY, module=module)

    def test_source_prefix(self):
        diagnostics = KERNEL["diagnostics"]
        absolute = WARNING.replace(b"dir/test.c", b"/tmp/linux/dir/test.c")
        self.assertEqual(diagnostics(absolute, Path("/tmp/linux")), diagnostics(WARNING))
        self.assertNotEqual(diagnostics(absolute, Path("/tmp/different")), diagnostics(WARNING))

    def test_task_suffix(self):
        msg = b"WARNING: dir/test.c:15 at foo+0x36/0x42, CPU#2: io_worker/17\n"
        ref = START + msg + READY
        guest = START + msg.replace(b"#2:", b"#0:").replace(b"/17", b"/39") + READY
        self.assertIn("1 diagnostics", self.check(guest, ref))
        for change in (guest + msg, guest.replace(b"io_worker", b"other"),
                       guest.replace(b"test.c:15", b"test.c:18"), guest.replace(b"foo", b"bar"),
                       guest + b"kgdbts: ERROR hw_breakpoint_test test failed\n"):
            with self.assertRaises(SystemExit):
                self.check(change, ref)

    def test_workqueue(self):
        msg = b"WARNING: file.c:2 at put+0x01/0x02, CPU#1: kworker/1:2/7\n"
        trace = b"Modules linked in:\n[  1.234567][ T7] Workqueue: events delayed_cleanup\n"
        ref = START + msg + trace + READY
        guest = ref.replace(b"1:2/7", b"0:3/88")
        self.assertIn("1 diagnostics", self.check(guest, ref))
        other = b"[  1.200000][ T8] Workqueue: unrelated other\n"
        interleaved = guest.replace(b"WARNING:", b"[  1.123456][ T7] WARNING:")
        interleaved = interleaved.replace(trace, other * 100 + trace)
        self.assertIn("1 diagnostics", self.check(interleaved, ref))
        for change in (guest.replace(b"events", b"system"), guest.replace(b"cleanup", b"init"),
                       guest.replace(trace, b""), guest + msg + trace,
                       guest.replace(b"kworker/0:3", b"swapper/0")):
            with self.assertRaises(SystemExit):
                self.check(change, ref)

    def test_warning_symbols_at_same_site(self):
        # An inlined helper and a clone point to the same source location.
        # Keep the failure and show both symbols without pairing a nearby site.
        original = b"WARNING: trace.c:15 at helper.isra.0+0x10/0x20, CPU#0: swapper/0/1\n"
        inlined = original.replace(b"helper.isra.0", b"sample_init")
        unrelated = original.replace(b"trace.c:15", b"trace.c:16")
        ref = START + original * 2 + unrelated + READY
        test = START + original + inlined + READY
        with self.assertRaises(SystemExit):
            self.check(test, ref)
        for first, second in ((original, inlined), (WARNING, WARNING.replace(b"foo", b"bar"))):
            reference = KERNEL["diagnostics"](first + unrelated)
            candidate = KERNEL["diagnostics"](second)
            with contextlib.redirect_stdout(io.StringIO()) as report:
                KERNEL["report_unmatched"](candidate, reference)
            text = report.getvalue()
            self.assertIn("1x unexpected", text)
            self.assertIn("same location in reference (1x)", text)
            self.assertIn(first.split(b"+")[0].split()[-1].decode(), text)
            self.assertNotIn("trace.c:16", text)

    def test_comparison(self):
        ref = START + WARNING + FAILURE + READY
        log = START + WARNING.replace(b"1 PID: 12", b"3 PID: 77").replace(b"0x36", b"0x20") + FAILURE + READY
        with self.assertRaises(SystemExit):
            self.check(log)
        self.assertIn("2 diagnostics", self.check(log, ref))
        for additional in (WARNING, FAILURE, b"not ok 3 - selfcheck\n", b"BUG: bad state\n"):
            with self.assertRaises(SystemExit):
                self.check(log + additional, ref)
        for invalid in (ref.replace(b"6.12", b"6.13"), ref.replace(READY, b""), ref + b"Oops: fault\n"):
            with self.assertRaises(SystemExit):
                self.check(log, invalid)
        with self.assertRaises(SystemExit):
            self.check(log.replace(b"test.c:15", b"test.c:16"), ref)


if __name__ == "__main__":
    unittest.main()
