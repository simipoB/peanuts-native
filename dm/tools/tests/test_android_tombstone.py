"""A native crash's tombstone as text for Share log (TombstoneText.java with android/app/src/jvmtest's TombstoneTextJvmTest; ExitWatch writes it beside the
run's log as <log>.tombstone.txt when Android's exit reason is REASON_CRASH_NATIVE, and LogProvider serves it). The JVM part is skipped without a JDK."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'android/app/src/main/java/dev/nxnative/android/TombstoneText.java'
TEST = REPO / 'android/app/src/jvmtest/java/dev/nxnative/android/TombstoneTextJvmTest.java'
JAVA = REPO / 'android/app/src/main/java/dev/nxnative/android'


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class Tombstone(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix='tombstone_'))
        subprocess.run(['javac', '-Xlint:all', '-Werror', '-encoding', 'UTF-8', '-d', str(cls.tmp / 'classes'), str(SRC), str(TEST)], check=True, capture_output=True, text=True)

    @classmethod
    def tearDownClass(cls): shutil.rmtree(cls.tmp, ignore_errors=True)

    def text(self, which):
        r = subprocess.run(['java', '-Dstdout.encoding=UTF-8', '-cp', str(self.tmp / 'classes'), 'dev.nxnative.android.TombstoneTextJvmTest', which],
                           capture_output=True, text=True, encoding='utf-8')
        self.assertEqual(r.returncode, 0, r.stderr)
        return r.stdout

    def test_segv(self):
        t = self.text('segv')
        self.assertIn('process: dev.nxnative.android:game', t)
        self.assertIn('pid 4321, tid 1234', t)
        self.assertIn('signal 11 (SIGSEGV), code 1 (SEGV_MAPERR), fault address 0xdead0000', t)
        self.assertIn('abort message: boom line two', t)
        self.assertIn('thread 1234 "GameThread", backtrace:', t)
        self.assertIn('  #00 pc 00000000001a2b3c  /data/app/lib/arm64/libgame.so (nn::gfx::Draw+36) (BuildId: abcdef01)', t)
        self.assertIn('  #01 pc 0000000000004000  /system/lib64/libc.so\n', t)
        self.assertIn('other threads: 4321=main', t)

    def test_crashing_thread_missing(self):
        t = self.text('nothread')
        self.assertIn('signal 6 (SIGABRT)', t)
        self.assertIn('the crashing thread is not in the tombstone', t)

    def test_not_a_tombstone(self):
        for which in ('truncated', 'empty', 'junk'):
            with self.subTest(which=which):
                self.assertEqual(self.text(which), 'null')


class Wiring(unittest.TestCase):
    def test_share_log_carries_it(self):
        watch = (JAVA / 'ExitWatch.java').read_text(encoding='utf-8')
        self.assertIn('REASON_CRASH_NATIVE', watch)
        self.assertIn('getTraceInputStream', watch)
        self.assertIn('TombstoneText.text', watch)
        self.assertIn('TOMBSTONE', (JAVA / 'LogProvider.java').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
