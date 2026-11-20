"""Fast checks of the full-array tools (tools/fullarray*.py, docs/sh3exe-link.md, fableL1).  No link is run.

Run: python -m pytest E:/SH3/re/tests/test_fullarray.py -q
"""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

VANILLA = r'E:\SH3\vanilla\sh3.exe.vanilla'


@unittest.skipUnless(os.path.exists(VANILLA), 'no sh3.exe.vanilla')
class OriginalLoadSequence(unittest.TestCase):
    def test_sequence_gives_the_original_iat(self):
        """fullarray_iat.original_sequence(): 651 imports + 61 phantoms + 18 null thunks, and link's sort of
        it (linkorder.sort_idata) is sh3.exe's IAT, slot for slot: the reference the full-array link's load
        sequence is aligned with."""
        import fullarray_iat as F
        import linkorder
        seq = F.original_sequence()
        self.assertEqual(len(seq), 730)
        self.assertEqual(sum(1 for d, n in seq if n == '<ph>'), 61)
        self.assertEqual(sum(1 for d, n in seq if n is None), 18)
        got, order = linkorder.sort_idata(list(seq))
        want = {d.upper(): v for d, v in F.iat(VANILLA)}
        got = {d.upper(): [n for n in v if n != '<ph>'] for d, v in got.items()}
        self.assertEqual(F.slots_off(got, want), 0)
        self.assertEqual(sorted(got), sorted(want))


class LogParsing(unittest.TestCase):
    LOG = '''
    Selected symbol:
        "public: virtual void __thiscall A::f(void)" (?f@A@@UAEXXZ) from G.X_Y.lib(G.X_Y.obj)
    Replaced symbol(s):
        "public: virtual void __thiscall B::f(void)" (?f@B@@UAEXXZ) from G.X_Z.lib(Z.obj)
        '.text' from Main.obj

    Discarded "void __cdecl g(void)" (?g@@YAXXZ) from G.X_Y.lib(G.X_Y.obj)
    Discarded _h@4 from kernel32.lib(KERNEL32.dll)
'''

    def test_groups_and_discards(self):
        """fullarray_report.parse_log: survivor / replaced with the member each comes from (the library name is
        the member; a command-line object is E.<name>), and the /OPT:REF discards."""
        import fullarray_report as R
        d = tempfile.mkdtemp()
        p = os.path.join(d, 'link.log')
        with open(p, 'w') as f:
            f.write(self.LOG)
        groups, loads, discarded = R.parse_log(p)
        self.assertEqual(groups, [('?f@A@@UAEXXZ', 'G.X_Y', [('?f@B@@UAEXXZ', 'G.X_Z'), ("'.text'", 'E.Main')])])
        self.assertIn(('?g@@YAXXZ', 'G.X_Y'), discarded)
        os.remove(p)
        os.rmdir(d)


class IcfModelNames(unittest.TestCase):
    def test_static_sections_enter_per_object(self):
        """fullarray_icf.model: a COMDAT named by an external symbol enters the node array once (its first
        definition); one named only by a static symbol is every object's own node (two TUs' `static` helpers of
        one name are two nodes: the real array of the full link has them, 5,945 = 5,945 keys in order)."""
        import coff
        from coff import CoffObject, Section
        import fullarray_icf as F
        d = tempfile.mkdtemp()
        paths = []
        chars = coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ | coff.SCN_LNK_COMDAT | coff.align_flag(16)
        for k in range(2):
            o = CoffObject()
            for name, sclass, body in (('?shared@@YAXXZ', coff.SYM_CLASS_EXTERNAL, b'\xc3'),
                                       ('?helper@@YAXXZ', coff.SYM_CLASS_STATIC, b'\x90\xc3')):
                sec = o.add_section(Section('.text', chars, body))
                o.add_section_symbol(sec, comdat_sel=2)
                o.add_symbol(name, 0, sec.index, sclass, 0x20)
            p = os.path.join(d, 'o%d.obj' % k)
            o.save(p)
            paths.append((p, 'G.T%d' % k))
        secs, owner, aux = F.model(paths, set())
        names = [s['name'] for s in secs]
        self.assertEqual(names, ['?shared@@YAXXZ', '?helper@@YAXXZ@G.T0', '?helper@@YAXXZ@G.T1'])
        self.assertEqual(owner['?shared@@YAXXZ'], 'G.T0')
        for p, t in paths:
            os.remove(p)
        os.rmdir(d)


if __name__ == '__main__':
    unittest.main()
