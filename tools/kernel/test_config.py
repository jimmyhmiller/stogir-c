"""Check Kbuild arguments without a kernel checkout."""
import contextlib
import io
from pathlib import Path
import runpy
import sys
import tempfile
import unittest
from unittest.mock import patch


KERNEL = runpy.run_path(str(Path(__file__).resolve().parents[1] / "kernel.py"))


class RandomConfig(unittest.TestCase):
    def commands(self, *args):
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp)
            (src / "scripts").mkdir()
            (src / "scripts/config").touch()
            out = src / "out"
            argv = ["kernel.py", "--kernel", str(src), "--build", str(out),
                    "--cc", sys.executable, "--stogir-hostcc", *args]
            with patch.object(sys, "argv", argv), patch("subprocess.run") as run, \
                    contextlib.redirect_stdout(io.StringIO()):
                def make(command, **kwargs):
                    if command[-1] == "randconfig":
                        (out / ".config").write_text("# CONFIG_MODULES is not set\n")

                run.side_effect = make
                KERNEL["main"]()
                return [call.args[0] for call in run.call_args_list]

    def test_seed_only_reaches_configuration(self):
        for seed, value in [("0", "0x0"), ("5399", "0x1517"), ("0xFFFFFFFF", "0xffffffff")]:
            with self.subTest(seed=seed):
                cfg, image = self.commands("--config", "randconfig", "--seed", seed)
                self.assertEqual(cfg[-2:], (f"KCONFIG_SEED={value}", "randconfig"))
                self.assertEqual(image, (*cfg[:-2], "bzImage"))

    def test_kbuild_can_choose_the_seed(self):
        cfg, image = self.commands("--config", "randconfig", "--arch", "arm64")
        self.assertEqual(cfg[-1], "randconfig")
        self.assertFalse(any(str(arg).startswith("KCONFIG_SEED=") for arg in cfg))
        self.assertEqual(image, (*cfg[:-1], "Image"))

    def test_invalid_or_ignored_seed(self):
        for args in [("--seed", "1"), ("--config", "randconfig", "--seed", "-1"),
                     ("--config", "randconfig", "--seed", "bad"),
                     ("--config", "randconfig", "--seed", "4294967296"),
                     ("--config", "randconfig", "--seed", "42", "--resume"),
                     ("--config", "randconfig", "--seed", "42", "--boot-only"),
                     ("--config", "randconfig", "--seed", "42", "--check-log", "serial.log")]:
            with self.subTest(args=args), contextlib.redirect_stderr(io.StringIO()) as err:
                with self.assertRaises(SystemExit):
                    self.commands(*args)
                self.assertIn("--seed", err.getvalue().split("error:")[-1])
