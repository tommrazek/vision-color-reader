"""Feed exact checker bytes to the same decision function used in the guest."""
from pathlib import Path
import subprocess
import tempfile
import unittest


STALE = (b"fsck.fat 4.2 (2021-01-31)\n"
         b"Free cluster summary wrong (1657614 vs. really 1657615)\n"
         b"  Auto-correcting.\n\nLeaving filesystem unchanged.\n"
         b"/dev/mmcblk0p12: 641 files, 33846/1691461 clusters\n")


class FatCheck(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.exe = Path(tmp.name) / "check"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                        "-I", Path(__file__).resolve().parents[1] / "src",
                        "-x", "c", "-", "-o", cls.exe], input=b"""
#include "fat_check.h"
#include <stdio.h>
int main(void){
    int code=getchar();
    char buf[512];
    size_t n=fread(buf,1,sizeof(buf),stdin);
    return stale_free_count(code,buf,n) ? 0 : 1;
}
""", check=True, timeout=30)

    def check(self, data, accepted=False, code=1):
        run = subprocess.run([self.exe], input=bytes([code])+data, timeout=5)
        self.assertEqual(run.returncode, 0 if accepted else 1)

    def test_only_stale_hint(self):
        self.check(STALE, True)
        self.check(STALE.replace(b"1657614", b"1657616"), True)
        for code in (0, 2, 4, 8, 127, 255):
            self.check(STALE, code=code)

    def test_another_warning(self):
        for warning in (b"Dirty bit is set.\n", b"FATs differ\n", b"Lost clusters\n",
                        b"Read error\n", b"\0", b"X"*256):
            for pos in (0, STALE.index(b"Leaving"), len(STALE)):
                with self.subTest(warning=warning, pos=pos):
                    self.check(STALE[:pos]+warning+STALE[pos:])

    def test_unknown_or_inconsistent(self):
        self.check(b"")
        self.check(STALE[:-1])
        for old, new in [(b"4.2", b"4.3"), (b"p12", b"p10"), (b"33846", b"33847"),
                         (b"1657614", b"1657615"), (b"1657614", b"1691462"),
                         (b"1657614", b"4294967295"), (b"641", b"-1"),
                         (b"641", b"000641"), (b"641", b""), (b"641", b" 641")]:
            with self.subTest(replacement=new):
                self.check(STALE.replace(old, new))
