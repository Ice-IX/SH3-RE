"""tools/icf_steer.py (docs/icf-rule.md, fableL23): the section-slot permutation it writes, and link's rule that an
associative COMDAT (`.debug$F`, `.xdata$x`) may not stand in front of the section it belongs to (LNK1243).
Synthetic objects only: no compile, no link.

Run: python -m pytest E:/SH3/re/tests/test_icf_steer.py -q
Environment: RELINK_TMP (parent of the temporary directory; default the system temp directory).
"""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import coff  # noqa: E402
import icf_steer  # noqa: E402
import permsec  # noqa: E402

TEXT = 0x60501020
DEBUG_F = 0x42101040      # .debug$F: initialized data, discardable, read, COMDAT


def make(path, funcs):
    """funcs: [(name, bytes, has .debug$F, has a late .xdata$x child)].  Layout: f0 [dbg0] f1 [dbg1] .. then the
    .xdata$x children."""
    o = coff.CoffObject()
    secs = []
    for name, body, dbg, xd in funcs:
        sec = o.add_section(coff.Section('.text', TEXT, body))
        o.add_section_symbol(sec, comdat_sel=2)
        secs.append(sec)
        if dbg:
            d = o.add_section(coff.Section('.debug$F', DEBUG_F, bytes([sec.index]) * 16))
            o.add_section_symbol(d, comdat_sel=5, assoc=sec.index)
    for (name, body, dbg, xd), sec in zip(funcs, secs):
        if xd:
            x = o.add_section(coff.Section('.xdata$x', 0x40301040, b'\x19\x05\x93\x19'))
            o.add_section_symbol(x, comdat_sel=5, assoc=sec.index)
    for (name, body, dbg, xd), sec in zip(funcs, secs):
        o.add_symbol(name, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
    o.assign_indices()
    with open(path, 'wb') as f:
        f.write(o.serialize())


def table(path):
    """[(section name, COMDAT symbol or None, bytes, the COMDAT symbol of its parent or None)] in slot order."""
    c = coff.CoffObject.load(path)
    sym = {}
    for s in c.symbols:
        if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL:
            sym.setdefault(s.secnum, s.name)
    return [(sec.name, sym.get(sec.index), bytes(sec.data),
             sym.get(sec.comdat_assoc) if sec.is_comdat and sec.comdat_sel == 5 else None) for sec in c.sections]


class Permutation(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='icfsteer_', dir=os.environ.get('RELINK_TMP') or None)
        self.obj = os.path.join(self.tmp, 'a.obj')
        self.funcs = [('?a@@YAXXZ', b'\xc3', True, False), ('?b@@YAXXZ', b'\x33\xc0\xc3', True, True),
                      ('?c@@YAXXZ', b'\x90\xc3', True, False), ('?t@@YAXXZ', b'\x83\xe9\x04\xc3', False, False)]
        make(self.obj, self.funcs)
        self.names = [f[0] for f in self.funcs]

    def tearDown(self):
        import shutil
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_identity_moves_nothing(self):
        s = icf_steer.Slots(self.obj, self.names)
        self.assertEqual(s.mapping(self.names), {})

    def test_a_function_travels_with_its_debug_f(self):
        s = icf_steer.Slots(self.obj, self.names)
        order = ['?c@@YAXXZ', '?a@@YAXXZ', '?b@@YAXXZ', '?t@@YAXXZ']
        mp = s.mapping(order)
        self.assertIsNotNone(mp)
        with open(self.obj, 'rb') as f:
            data = f.read()
        perm = icf_steer.permute_obj(data, mp)
        self.assertEqual(len(perm), len(data))
        out = os.path.join(self.tmp, 'b.obj')
        with open(out, 'wb') as f:
            f.write(perm)
        before, after = table(self.obj), table(out)
        self.assertEqual(sorted(before, key=repr), sorted(after, key=repr))       # the same sections, parents kept
        self.assertEqual([n for sn, n, d, p in after if sn == '.text'], order)
        # every associative section stands behind its parent, each .debug$F right behind its own function here
        pos = {n: k for k, (sn, n, d, p) in enumerate(after) if sn == '.text'}
        for k, (sn, n, d, p) in enumerate(after):
            if p is not None:
                self.assertGreater(k, pos[p])
        # what permsec.check says of the copy: nothing but the listed sections' headers moved
        self.assertEqual(permsec._sections(data)[1], permsec._sections(perm)[1])     # symbol table order

    def test_an_order_link_would_refuse_is_none(self):
        s = icf_steer.Slots(self.obj, self.names)
        # the thunk (no .debug$F) in front shifts every .debug$F in front of its function's new slot
        self.assertIsNone(s.mapping(['?t@@YAXXZ', '?a@@YAXXZ', '?b@@YAXXZ', '?c@@YAXXZ']))

    def test_judge_reads_run_members_want(self):
        # the WANT tags are run_members.py's (the tool must stay in step with it)
        with open(os.path.join(os.path.dirname(HERE), 'tools', 'run_members.py')) as f:
            src = f.read()
        for name, lib, tag in icf_steer.WANT:
            self.assertIn("'%s'" % tag, src)
            self.assertIn(name, src)


if __name__ == '__main__':
    unittest.main()
