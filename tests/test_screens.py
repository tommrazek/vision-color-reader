import tempfile
from pathlib import Path
import struct
import unittest
import zlib
from tools import screens


class Screens(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()

    def test_neutral(self):
        first = self.root/'first'
        self.assertEqual(screens.build(first), screens.build(self.root/'second'))
        self.assertEqual({str(p.relative_to(first)) for p in first.rglob('*') if p.is_file()},
                         set(screens.TARGETS))
        y8 = (first/screens.TARGETS[0]).read_bytes()
        self.assertEqual(len(y8),1264*1680)
        self.assertEqual(set(y8),{0,255})
        self.assertEqual(y8[0],0)
        raw = (first/screens.TARGETS[1]).read_bytes()
        self.assertEqual(struct.unpack('>II',raw[16:24]), (1264,1680))
        data = zlib.decompress(raw[41:41+int.from_bytes(raw[33:37],'big')])
        self.assertEqual(data,
                         b''.join(b'\0'+bytes(255-v for v in y8[i:i+1264]) for i in range(0,len(y8),1264)))
        with self.assertRaises(ValueError):
            screens.build(first)

    def test_explicit_overlay_only(self):
        private = self.root/'private'
        original = screens.build(private)
        (private/screens.TARGETS[2]).write_text('-- synthetic private overlay')
        self.assertEqual(original, screens.build(self.root/'neutral'))
        self.assertNotEqual(original,screens.build(self.root/'local',private))
        (private/screens.TARGETS[1]).write_bytes(b'bad')
        with self.assertRaises(ValueError):
            screens.build(self.root/'invalid',private)
        self.assertFalse((self.root/'invalid').exists())
        with self.assertRaises(ValueError):
            screens.build(self.root/'inside',screens.ROOT)
        link = self.root/'alias'
        link.symlink_to(private,target_is_directory=True)
        with self.assertRaises(ValueError):
            screens.build(self.root/'linked',link)
