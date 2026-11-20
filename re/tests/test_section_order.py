"""The FITTED link device FULL_SECTION_ORDER (layouts/sh3exe.py, tools/permsec.py; docs/sh3exe-link.md, fableL17
item 5 / fableL18): MisNet.obj's fourteen `??_E?$TMisNetMsg<N>` adjustor thunks in sh3.exe's address order.

The copy a whole-member link takes must be the compiled object with nothing but the listed sections' headers
permuted among their own slots.  One compile of Mission/MisNet.cpp (private directory), no link.

Run: python -m pytest E:/SH3/re/tests/test_section_order.py -q
Environment: RELINK_TMP (parent of the temporary directory for the MisNet.obj compile; default the
system temp directory).  The compile goes through sh3match.compile_tu (cl's TMP from tools/cltmp.py).
"""
import ast
import json
import os
import shutil
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
LAYOUT = os.path.join(RE, 'layouts', 'sh3exe.py')
MISNET = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Mission\MisNet.cpp'
REPORT = os.path.join(RE, 'progress', 'sh3exe', 'silenthunter3', 'src', 'Mission', 'MisNet.json')


def layout_section_order():
    """FULL_SECTION_ORDER of the layout, read from its source (loading the layout compiles every TU)."""
    with open(LAYOUT, encoding='latin1') as f:
        tree = ast.parse(f.read())
    for node in tree.body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], 'id', None) == 'FULL_SECTION_ORDER':
            return eval(compile(ast.Expression(node.value), LAYOUT, 'eval'), {})
    raise AssertionError('no FULL_SECTION_ORDER in the layout')


class Synthetic(unittest.TestCase):
    def test_check_rejects_what_is_not_the_device(self):
        """permsec.check on a hand-made object: the permutation passes; an untouched object, a changed byte and a
        name that is no thunk do not."""
        import coff
        import permsec
        o = coff.CoffObject()
        names = []
        for k in range(3):
            sec = coff.Section('.text', 0x60501020, bytes([0x83, 0xe9, 4 + k, 0xe9, 0, 0, 0, 0]))
            o.add_section(sec)
            o.add_section_symbol(sec, comdat_sel=2)
            names.append('?thunk%d@@YAXXZ' % k)
            o.add_symbol(names[-1], 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        sec = coff.Section('.text', 0x60501020, b'\xc3')
        o.add_section(sec)
        o.add_section_symbol(sec, comdat_sel=2)
        o.add_symbol('?plain@@YAXXZ', 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        o.assign_indices()
        d = o.serialize()
        want = [names[2], names[0], names[1]]
        p = permsec.permute(d, want)
        self.assertEqual(permsec.check(d, p, want), [])
        self.assertEqual([n for s, n in permsec.thunks(p)], want)
        self.assertTrue(permsec.check(d, d, want))
        q = bytearray(p)
        q[q.index(b'\x83\xe9\x05') + 2] = 9
        self.assertTrue(permsec.check(d, bytes(q), want))
        self.assertTrue(permsec.check(d, p, want[:2] + ['?plain@@YAXXZ']))


@unittest.skipUnless(os.path.exists(MISNET) and os.path.exists(REPORT), 'no MisNet.cpp / report')
class MisNetSectionOrder(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import sh3match
        cls.tmp = tempfile.mkdtemp(prefix='secorder_', dir=os.environ.get('RELINK_TMP') or None)
        cls.obj = os.path.join(cls.tmp, 'MisNet.obj')
        proj, cfg = sh3match.find_build_json(MISNET)
        sh3match.compile_tu(MISNET, proj, cfg, cls.obj)
        with open(cls.obj, 'rb') as f:
            cls.data = f.read()
        cls.names = layout_section_order()['G.Mission_MisNet']

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_only_misnet_is_listed(self):
        self.assertEqual(sorted(layout_section_order()), ['G.Mission_MisNet'])

    def test_copy_is_the_compiled_object_but_for_the_section_order(self):
        """(a) same length, symbol table and multiset of sections (symbol, bytes, relocation targets);
        (b) every listed name is an adjustor thunk; (c) no other slot changes; (d) the listed order."""
        import permsec
        perm = permsec.permute(self.data, self.names)
        self.assertEqual(permsec.check(self.data, perm, self.names), [])
        self.assertNotEqual(perm, self.data)

    def test_list_is_the_objects_own_batch_in_sh3_exe_order(self):
        """The list is a permutation of the object's `??_E?$TMisNetMsg<N>` thunks without 0x6f's (MisUnits.obj
        defines that one first; its copy here is dropped), their slots are consecutive but for that one, and the
        order is the address order of the match report (the annotations bind each thunk by its jump target)."""
        import permsec
        batch = [(s, n) for s, n in permsec.thunks(self.data) if n.startswith('??_E?$TMisNetMsg@$0')]
        own = [n for s, n in batch if '@$0GP@' not in n]
        self.assertEqual(sorted(own), sorted(self.names))
        self.assertEqual(len(self.names), 14)
        slots = [s for s, n in batch]
        self.assertEqual(slots, list(range(slots[0], slots[0] + len(slots))))
        with open(REPORT) as f:
            addr = {r['symbol']: int(r['address'], 16) for r in json.load(f)['functions']
                    if r.get('symbol') in set(self.names) and r.get('status') == 'MATCH'}
        self.assertEqual(sorted(addr), sorted(self.names))
        self.assertEqual(sorted(self.names, key=addr.get), self.names)
        self.assertEqual([addr[n] for n in self.names], list(range(0x4c55b0, 0x4c5690, 0x10)))


if __name__ == '__main__':
    unittest.main()
