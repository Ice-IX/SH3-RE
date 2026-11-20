"""sh3_ordsweep.py must leave the TU intact even when the sweep is killed (2026-11-03).

A sweep stopped with TaskStop/TerminateProcess never reaches its `finally`; the TU kept the
typedef pin.  The tool now keeps a backup and recovers from it on the next start / --restore.
These tests run without the compiler: the sweep itself is not started.

Run: python -m unittest tests.test_ordsweep_restore -v   (from E:\\SH3\\re)
"""
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), 'tools')
sys.path.insert(0, TOOLS)

import sh3_ordsweep as ow  # noqa: E402

SRC = b'// tu\r\nint f() { return 1; }\r\n'
PINNED = b'typedef int OrdPinZ0,OrdPinZ1,OrdPinZ2; ' + SRC


class Restore(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp(prefix='ordsweep_', dir=r'E:\SH3\build' if os.path.isdir(r'E:\SH3\build') else None)
        self.old = ow.BACKUP_DIR
        ow.BACKUP_DIR = os.path.join(self.dir, 'bak')
        os.makedirs(ow.BACKUP_DIR)
        self.cpp = os.path.join(self.dir, 'T.cpp')

    def tearDown(self):
        ow.BACKUP_DIR = self.old
        shutil.rmtree(self.dir, ignore_errors=True)

    def killed_state(self):
        """What a killed sweep leaves behind: pinned TU + backup of the original."""
        open(self.cpp, 'wb').write(PINNED)
        open(ow.backup_path(self.cpp), 'wb').write(SRC)

    def test_restore_option(self):
        self.killed_state()
        with redirect_stdout(io.StringIO()):
            ow.main([self.cpp, '--restore'])
        self.assertEqual(open(self.cpp, 'rb').read(), SRC)
        self.assertFalse(os.path.exists(ow.backup_path(self.cpp)))

    def test_recover_on_start(self):
        self.killed_state()
        with redirect_stdout(io.StringIO()):
            self.assertTrue(ow.recover(self.cpp))
        self.assertEqual(open(self.cpp, 'rb').read(), SRC)
        self.assertFalse(ow.recover(self.cpp))     # nothing left to recover

    def test_pinned_without_backup_refused(self):
        open(self.cpp, 'wb').write(PINNED)
        with self.assertRaises(SystemExit):
            ow.main([self.cpp, '401000', '--max', '0'])
        self.assertEqual(open(self.cpp, 'rb').read(), PINNED)   # untouched

    def test_hard_kill_then_rerun(self):
        """A real process killed mid-sweep: the next --restore brings the TU back."""
        open(self.cpp, 'wb').write(SRC)
        env = dict(os.environ, ORDSWEEP_BACKUP_DIR=ow.BACKUP_DIR)
        # replace sh3match with a sleeper so the sweep blocks after writing its first pin
        # first fake sh3match run returns at once (n=0), the second blocks (n=1: pin on disk)
        code = ('import sys, time, types, sh3_ordsweep as ow, subprocess\n'
                'calls = []\n'
                'def fake(*a, **k):\n'
                '    calls.append(1)\n'
                '    if len(calls) > 1: time.sleep(60)\n'
                '    return types.SimpleNamespace(stdout="")\n'
                'subprocess.run = fake\n'
                'ow.main(sys.argv[1:])\n')
        p = subprocess.Popen([sys.executable, '-c', code, self.cpp, '401000', '--max', '3'],
                             cwd=TOOLS, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            import time
            for _ in range(200):
                if open(self.cpp, 'rb').read().startswith(b'typedef int OrdPinZ0'):
                    break
                time.sleep(0.1)
        finally:
            p.kill()                                # TerminateProcess: no finally
            p.wait()
        self.assertTrue(open(self.cpp, 'rb').read().startswith(b'typedef int OrdPinZ0'))   # pin left behind
        self.assertTrue(os.path.exists(ow.backup_path(self.cpp)))
        with redirect_stdout(io.StringIO()):
            ow.main([self.cpp, '--restore'])
        self.assertEqual(open(self.cpp, 'rb').read(), SRC)


if __name__ == '__main__':
    unittest.main()
