"""Tests for tools/literal_scan.py (damaged literals in STUB bodies).

Synthetic TUs are compiled in a scratch project under E:\\SH3\\build\\tmp and bound (through
scan_tu's `bound` override) to real sh3.exe functions whose original code pushes a known literal:
  0x401e90 pushes "SilentHunter3" at +0xf (a short function);
  0x46a400 pushes "CAREER %03d" at +0x916 (a long function: the scan must cover its whole extent).

Run: python -m pytest re/tests/test_literal_scan.py   (needs cl.exe and sh3.exe.vanilla)
"""
import json
import os
import shutil
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import literal_scan  # noqa: E402
import sh3match  # noqa: E402

SHORT_FN = 0x401e90
LONG_FN = 0x46a400

TU = r'''extern void use(const char*);
extern void use2(const char*, double);
// STUB: SH3 0x%08x
void good() { use("%s"); }
// STUB: SH3 0x%08x
void bad() { use("%s"); }
void helper() { use("no such literal in sh3.exe 1234"); }
'''


class _Scratch:
    def __init__(self, text):
        os.makedirs(sh3match.TMP_ROOT, exist_ok=True)
        self.dir = tempfile.mkdtemp(prefix='litscan_test.', dir=sh3match.TMP_ROOT)
        with open(os.path.join(self.dir, 'build.json'), 'w') as f:
            json.dump({'image': 'sh3exe', 'flags': '/nologo /c /O2 /MD /W3'}, f)
        self.cpp = os.path.join(self.dir, 'Synth.cpp')
        with open(self.cpp, 'w', newline='\r\n') as f:
            f.write(text)

    def close(self):
        shutil.rmtree(self.dir, ignore_errors=True)


class LiteralScanTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.orig = literal_scan.Original('sh3exe')

    def scan(self, good_addr, good_text, bad_addr, bad_text, bound):
        s = _Scratch(TU % (good_addr, good_text, bad_addr, bad_text))
        try:
            return literal_scan.scan_tu(s.cpp, self.orig, bound=bound)
        finally:
            s.close()

    def test_short_function(self):
        bound = {SHORT_FN: ('?good@@YAXXZ', 'DIFF')}
        r = self.scan(SHORT_FN, 'SilentHunter3', SHORT_FN, 'Silent\\\\Hunter3', bound)
        self.assertIsNone(r['error'])
        # good() finds its literal; bad() is unbound (the annotation went to good) -> helper and
        # bad are informational only, and their absent literals are listed there
        self.assertEqual([s for s in r['suspects']], [])
        info = {s['function'] for s in r['info']}
        self.assertIn('?helper@@YAXXZ', info)

    def test_damaged_literal_is_suspect(self):
        bound = {SHORT_FN: ('?bad@@YAXXZ', 'DIFF')}
        r = self.scan(LONG_FN, 'CAREER %03d', SHORT_FN, 'Silent\\\\Hunter3', bound)
        self.assertIsNone(r['error'])
        self.assertEqual(len(r['suspects']), 1, r['suspects'])
        s = r['suspects'][0]
        self.assertEqual(s['function'], '?bad@@YAXXZ')
        self.assertTrue(s['absent'])
        self.assertEqual(s['note'], 'backslashes differ')
        self.assertEqual(s['original'], repr('SilentHunter3'))

    def test_long_function_extent(self):
        # the literal is pushed 0x916 bytes into 0x46a400; a fixed window would miss it
        bound = {LONG_FN: ('?good@@YAXXZ', 'DIFF')}
        r = self.scan(LONG_FN, 'CAREER %03d', LONG_FN, 'CAREER %03d', bound)
        self.assertIsNone(r['error'])
        self.assertEqual(r['suspects'], [])
        self.assertGreaterEqual(self.orig.extent(LONG_FN), 0x91a)

    def test_unbound_comdat_is_informational(self):
        # no binding at all: every literal belongs to an unbound function -> nothing is suspect
        r = self.scan(SHORT_FN, 'SilentHunter3', LONG_FN, 'CAREER %03x', {})
        self.assertIsNone(r['error'])
        self.assertEqual(r['suspects'], [])
        self.assertTrue(any(s['function'] == '?helper@@YAXXZ' and s['absent'] for s in r['info']))

    def test_pow2_scaled(self):
        five = struct.pack('<d', -5.0)
        folded = struct.pack('<d', -5.0 / 4294967296.0)
        self.assertEqual(literal_scan.pow2_scaled(folded, {five, struct.pack('<d', 3.0)}), five)
        self.assertIsNone(literal_scan.pow2_scaled(struct.pack('<d', -7.0), {five}))
        self.assertIsNone(literal_scan.pow2_scaled(struct.pack('<f', 57.29578), {struct.pack('<f', 57.295784)}))

    def test_nearest_backslashes(self):
        c, note = literal_scan.nearest(b'datacfgPatrols_0.cfg\0', {b'data\\cfg\\Patrols_0.cfg\0', b'xyz\0'})
        self.assertEqual(c, b'data\\cfg\\Patrols_0.cfg\0')
        self.assertEqual(note, 'backslashes differ')


if __name__ == '__main__':
    unittest.main()
