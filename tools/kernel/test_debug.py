"""Exercise the Linux debug info checks without requiring a kernel image."""
import unittest

import check_debug


HEADER = """\
#define TASK_threadsp 3160 /* offsetof(struct task_struct, thread.sp) */
#define S_LR 240 /* offsetof(struct pt_regs, regs[30]) */
#define PT_REGS_SIZE 320 /* sizeof(struct pt_regs) */
"""
OUTPUT = r"""type = struct task_struct
$1 = "swapper\000\000\000"
TASK_threadsp 3160
S_LR 240
PT_REGS_SIZE 320
"""


class DebugTest(unittest.TestCase):
    def test_layout(self):
        checks = check_debug.offsets(HEADER)
        self.assertEqual(checks, {
            "TASK_threadsp": (3160, "&((struct task_struct *)0)->thread.sp"),
            "S_LR": (240, "&((struct pt_regs *)0)->regs[30]"),
            "PT_REGS_SIZE": (320, "sizeof(struct pt_regs)"),
        })
        check_debug.verify(checks, OUTPUT)

    def test_incorrect_debug_info(self):
        checks = check_debug.offsets(HEADER)
        for text, replacement in (("struct task_struct", "lock_task_lock_t"),
                                  ("swapper", "swapper123"), ("240", "248"),
                                  ("PT_REGS_SIZE 320", "")):
            with self.subTest(text=text), self.assertRaises(ValueError):
                check_debug.verify(checks, OUTPUT.replace(text, replacement))

    def test_missing_offsets(self):
        with self.assertRaisesRegex(ValueError, "pt_regs"):
            check_debug.offsets(HEADER.replace("regs[30]", "expr()"))
