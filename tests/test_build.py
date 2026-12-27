"""Small synthetic preparation inputs only. No installer calls or reader discovery."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build


class SparseImage(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.source = Path(tmp.name) / "input.zst"
        self.dest = self.source.with_suffix(".img")
        self.raw = bytes(4096) + b"x"*4096 + bytes(build.M) + b"y"*4096 + bytes(8192)
        self.sha = sha256(self.raw).hexdigest()
        self.source.write_bytes(subprocess.check_output(["zstd", "-qc"], input=self.raw, timeout=20))

    def test_holes_and_trailing_zeros(self):
        build.unpack_zstd(self.source, self.dest, self.sha, len(self.raw))
        self.assertEqual(self.dest.read_bytes(), self.raw)

    def test_limit_counts_holes(self):
        with self.assertRaisesRegex(ValueError, "exceeds limit"):
            build.unpack_zstd(self.source, self.dest, self.sha, len(self.raw)-1)

    def test_check_full_image(self):
        with self.assertRaisesRegex(ValueError, "Wrong image digest"):
            build.unpack_zstd(self.source, self.dest, "0"*64, len(self.raw))

    def test_preexisting_file(self):
        self.dest.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            build.unpack_zstd(self.source, self.dest, self.sha, len(self.raw))
        self.assertEqual(self.dest.read_bytes(), b"keep")
