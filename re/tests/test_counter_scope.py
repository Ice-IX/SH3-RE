"""counter_scope_search.py: loop analysis, liveness and variant text (no compiler needed).

Run: python -m pytest re/tests/test_counter_scope.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import counter_scope_search as cs  # noqa: E402

SRC = '''// FUNCTION: SH3 0x00401000
void F(int n)
{
    int i, j;
    char buf[8];
    for (i = 0; i < n; i++)          // 0: dead after
        sprintf(buf, "%s i=%d", "for (i = 0", i);   /* for (i = 1; .. ) in a comment */
    for (j = 0; j < n; j++) {        // 1: j read after the loop
        if (j == 3) break;
    }
    Use(j);
    for (int k = 0; k < n; k++)      // 2: own
        Use(k);
    for (i = 0; i < 4; i++)          // 3
        for (j = 0; j < 2; j++)      // 4: nested, j written next by loop 5
            Use(i + j);
    for (j = 1; j < 3; j++) Use(j);  // 5
    int* p = &n;
    for (int* q = p; q; q = 0) Use(*q);   // 6: pointer counter
}
'''


class T(unittest.TestCase):
    def setUp(self):
        self.f = cs.analyse(SRC, 0x401000)

    def test_loops(self):
        f = self.f
        self.assertEqual([L.name for L in f.loops], ['i', 'j', 'k', 'i', 'j', 'j', 'q'])
        self.assertEqual([L.ok for L in f.loops], [True, False, True, True, True, True, True])
        self.assertTrue(f.loops[2].declared and f.loops[6].ptr)
        self.assertIn('read after', f.loops[1].why)

    def test_strings_and_comments_untouched(self):
        new = cs.make_variant(self.f, {0: 'F', 3: 'F'}, 'cnt')
        self.assertIn('"for (i = 0"', new)
        self.assertIn('/* for (i = 1; .. ) in a comment */', new)
        self.assertIn('"%s i=%d"', new)
        self.assertIn('for (cnt = 0; cnt < n; cnt++)', new)
        self.assertIn('Use(cnt + j)', new)
        self.assertEqual(new.count('\n'), SRC.count('\n'))
        self.assertIn('{ int cnt;', new)

    def test_own_and_shared(self):
        new = cs.make_variant(self.f, {0: 'O', 2: 'S'}, 'cnt')
        self.assertIn('for (int i = 0; i < n; i++)', new)
        self.assertIn('for (k = 0; k < n; k++)', new)
        self.assertIn('{ int k;', new)          # no other k: a function-scope declaration is added
        new = cs.make_variant(self.f, {6: 'S'}, 'cnt')
        self.assertIn('{ int * q;', new)
        self.assertIn('for (q = p;', new)

    def test_refusals(self):
        with self.assertRaises(ValueError):
            cs.make_variant(self.f, {1: 'O'}, 'cnt')          # live after the loop
        with self.assertRaises(ValueError):
            cs.make_variant(self.f, {3: 'F', 4: 'F'}, 'cnt')  # nested loops in F
        with self.assertRaises(ValueError):
            cs.make_variant(self.f, {0: 'F'}, 'buf')         # name in use
        with self.assertRaises(ValueError):
            cs.make_variant(self.f, {6: 'F'}, 'cnt')          # pointer counter

    def test_goto(self):
        src = SRC.replace('    Use(j);\n', '    Use(0);\n')
        f = cs.analyse(src, 0x401000)
        self.assertTrue(f.loops[0].ok)          # loop 3 writes i first
        src = src.replace('    Use(0);\n', '    if (n) goto L1;\n').replace('    for (int* q', 'L1: Use(i);\n    for (int* q')
        f = cs.analyse(src, 0x401000)
        self.assertFalse(f.loops[0].ok)         # the goto reaches L1's read of i before any write
        self.assertIn('read after', f.loops[0].why)

    def test_drop_pins(self):
        src = SRC.replace('    int i, j;\n', '    int i, j; for (int z = 0; z < 0; z++) ;\n')
        f = cs.analyse(src, 0x401000)
        text, n = cs.drop_pins(src, f)
        self.assertEqual(n, 1)
        self.assertEqual(text, SRC.replace('    int i, j;\n', '    int i, j; \n'))


    def test_pins_inline(self):
        for pos in ('top', 'end', 'brace', 'stmt1', 'line12'):
            new = cs.add_pins(SRC, 0x401000, pos, 3)
            self.assertEqual(new.count('\n'), SRC.count('\n'))
            self.assertEqual(new.count('for (int zp'), 3)
            self.assertIn('for (int zp2 = 0; zp2 < 0; zp2++) ;', new)
            self.assertIn('"for (i = 0"', new)
        self.assertIn('{ for (int zp0', cs.add_pins(SRC, 0x401000, 'top', 1))
        self.assertIn('zp0++) ; for (int* q', cs.add_pins(SRC, 0x401000, 'end', 1))
        self.assertIn('zp0++) ; }', cs.add_pins(SRC, 0x401000, 'brace', 1))
        self.assertIn('zp0++) ; char buf', cs.add_pins(SRC, 0x401000, 'stmt1', 1))
        self.assertEqual(cs.add_pins(SRC, 0x401000, 'top', 0), SRC)
        with self.assertRaises(ValueError):
            cs.add_pins(SRC, 0x401000, 'line2', 1)        # the signature line has no body token

    def test_pins_macro(self):
        src = '\n' + SRC
        new = cs.add_pins(src, 0x401000, 'end', 2, macro='F_PINS', comment='FITTED: two zero-trip loops')
        self.assertEqual(new.count('\n'), src.count('\n'))
        self.assertTrue(new.startswith('#define F_PINS for (int zp0 = 0; zp0 < 0; zp0++) ; for (int zp1 = 0; '
                                       'zp1 < 0; zp1++) ;  // FITTED: two zero-trip loops\n'))
        self.assertIn('F_PINS for (int* q', new)
        with self.assertRaises(ValueError):
            cs.add_pins(SRC, 0x401000, 'end', 2, macro='F_PINS')   # no blank line above the annotation
        crlf = src.replace('\n', '\r\n')
        new = cs.add_pins(crlf, 0x401000, 'brace', 1, macro='F_PINS')
        self.assertEqual(new.count('\r\n'), new.count('\n'))

    def test_pins_macro_above_comment_block(self):
        src = '\n// a comment heading the function\n' + SRC
        new = cs.add_pins(src, 0x401000, 'top', 1, macro='G_PINS')
        self.assertTrue(new.startswith('#define G_PINS for (int zp0'))
        self.assertIn('{ G_PINS ', new)
        self.assertEqual(new.count('\n'), src.count('\n'))

    def test_statement_lines(self):
        f = self.f
        lines = cs.statement_lines(f)
        self.assertIn(4, lines)            # int i, j;
        self.assertIn(6, lines)            # for (i = ..
        self.assertNotIn(7, lines)         # the unbraced body of loop 0
        self.assertNotIn(13, lines)        # Use(k): an unbraced body
        new = cs.add_pins(SRC, 0x401000, 'line9', 2)   # inside the braced loop body
        self.assertIn('for (int zp1 = 0; zp1 < 0; zp1++) ; if (j == 3) break;', new)

    def test_labels_and_counts(self):
        f = self.f
        lab = cs.label_of({0: 'F', 3: 'F', 2: 'S'}, f)
        self.assertEqual(lab, 'F-SF...')
        self.assertEqual(cs.states_from_label(f, lab), {0: 'F', 2: 'S', 3: 'F'})
        self.assertEqual(cs.parse_counts('0-4,10,20-30:5'), [0, 1, 2, 3, 4, 10, 20, 25, 30])


if __name__ == '__main__':
    unittest.main()
