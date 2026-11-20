r"""tools/frame_map.py on a probe TU (codegen-recipes item 64).

Two compiles of one function stand in for "ours" and "the original":
* orig.cpp declares the inner loop's own counter (`for (int i = ..)` in a block: VC7.1's for-scope
  rule makes it a new variable), and the outer `i` stays live across that block, so the two
  counters need two frame homes;
* ours.cpp uses the function-wide `i` for both loops.
frame_map must report ours' `i` at two original slots (SPLIT), one per line range, and the
original mapped onto itself must give every object exactly its own offset.

Skipped when cl.exe is missing.  Takes a few seconds (two small compiles).

Run: python -m pytest re/tests/test_frame_map.py
Environment: RELINK_TMP / RELINK_KEEP (scratch directory, see relinktmp.py).
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import relinktmp  # noqa: E402
import sh3match  # noqa: E402
import frame_map  # noqa: E402

HAVE = os.path.exists(os.path.join(sh3match.VC, 'bin', 'cl.exe'))

BODY = r'''extern "C" int g(int *p);
extern "C" void h(int v);
void probe(int k)
{
    int i;
    for (i = 0; i < k; i++)         // line 6
        g(&i);
    {
        int buf[8];
        g(buf);
        for (%s = 0; i < k; i++) {  // line 11
            g(&i);
            h(buf[i & 7]);
        }
    }
    h(i);                           // line 16: the outer i is live across the block
}
'''


@unittest.skipUnless(HAVE, 'needs cl 13.10')
class FrameMapProbe(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        d = relinktmp.mkdtemp('t_frame_map.')
        with open(os.path.join(d, 'build.json'), 'w') as f:
            f.write('{"flags": "/nologo /c /O2 /Ob1 /MD /W3"}\n')
        cls.funcs = {}
        for name, decl in (('orig', 'int i'), ('ours', 'i')):
            cpp = os.path.join(d, name + '.cpp')
            with open(cpp, 'w') as f:
                f.write(BODY % decl)
            obj, text = frame_map.compile_listing(cpp)
            func = frame_map.parse_listing(text, 'probe')
            sec = frame_map.function_section(obj, func.name)
            cls.funcs[name] = (func, bytes(sec.data), frame_map.reloc_offsets(sec))

    def map(self, ours, orig):
        func, data, rel = self.funcs[ours]
        _, odata, orel = self.funcs[orig]
        return frame_map.map_frame(func, data, rel, odata, orel)

    def test_listing_parse(self):
        func = self.funcs['orig'][0]
        names = {op[1] for op in func.ops.values()}
        self.assertIn('i', names)
        self.assertTrue(any(n.startswith('buf') for n in names), names)
        self.assertTrue(any(n.startswith('i$') for n in names), names)   # the inner loop's own i
        lines = {op[0] for op in func.ops.values()}
        self.assertTrue(lines <= set(range(3, 18)), lines)

    def test_five_digit_lines(self):
        # cl writes '; 583  : ...' but '; 10510: ...' (no space before the colon from line 10000 on)
        text = ('?f@@YAXXZ PROC NEAR\n\n; 10510:     x = 1;\n\n  00000\t89 44 24 10\t mov\t DWORD PTR _x$[esp+20], eax\n'
                '?f@@YAXXZ ENDP\n')
        func = frame_map.parse_listing(text, 'f@@')
        self.assertEqual(func.ops, {0: (10510, 'x', 20)})

    def test_identity(self):
        fm = self.map('orig', 'orig')
        self.assertEqual(fm.split(), {})
        for name, slots in fm.objects.items():
            self.assertEqual(list(slots), [fm.ours[name]], name)
        self.assertEqual(fm.d0_ours, fm.d0_orig)
        # the first argument sits right above the return address: post-prologue depth + 4
        self.assertEqual(fm.ours['k'], fm.d0_ours + 4)

    def test_split_home(self):
        fm = self.map('ours', 'orig')
        orig = self.map('orig', 'orig')
        inner = [n for n in orig.ours if n.startswith('i$')][0]
        slots = fm.split().get('i')
        self.assertIsNotNone(slots, dict(fm.objects))
        self.assertEqual(set(slots), {orig.ours['i'], orig.ours[inner]})
        # the inner home is used by the inner loop's lines only, the outer one by the rest
        self.assertTrue(all(11 <= x <= 13 for x in slots[orig.ours[inner]]), slots)
        self.assertTrue(all(x < 11 or x > 13 for x in slots[orig.ours['i']]), slots)


if __name__ == '__main__':
    unittest.main()
