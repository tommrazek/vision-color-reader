"""Small synthetic preparation inputs only. No installer calls or reader discovery."""
from hashlib import sha256
import io
from pathlib import Path
import subprocess
import sys
import tarfile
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


class ReaderArchive(unittest.TestCase):
    def unpack(self, name, kind=tarfile.REGTYPE):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        archive = Path(tmp.name) / "reader.tar.xz"
        with tarfile.open(archive, "w:xz") as tar:
            for path, entry_type in (("koreader/reader.lua", tarfile.REGTYPE),
                                     ("koreader/resources/koreader.png", tarfile.REGTYPE),
                                     (name, kind)):
                item = tarfile.TarInfo(path)
                item.type = entry_type
                item.size = 1 if item.isfile() else 0
                tar.addfile(item, io.BytesIO(b"x"))
        root = Path(tmp.name) / "guest"
        build.unpack_reader(archive, root)
        return root

    def test_skip_only_launcher_icon(self):
        root = self.unpack("koreader.png")
        self.assertEqual({p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()},
                         {"opt/koreader/reader.lua", "opt/koreader/resources/koreader.png"})

    def test_unknown_paths_still_rejected(self):
        for name in ("other.png", "../koreader.png", "koreader/../../escape", "/koreader/bad"):
            with self.subTest(path=name), self.assertRaisesRegex(ValueError, "Unexpected archive entry"):
                self.unpack(name)

    def test_icon_cannot_be_a_link(self):
        with self.assertRaisesRegex(ValueError, "Non-file"):
            self.unpack("koreader.png", tarfile.SYMTYPE)
