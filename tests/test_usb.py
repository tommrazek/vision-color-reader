"""Compile the same exchange loop as the ARM candidate, with a stub host."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class Usb(unittest.TestCase):
    def test_controller(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "usb-test"
            source = Path(__file__).with_name("usb_host.c")
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            str(source), "-o", str(exe)], timeout=30, check=True)
            out = subprocess.check_output([exe], timeout=10)
            self.assertIn(b"17 synthetic USB scenarios passed", out)
