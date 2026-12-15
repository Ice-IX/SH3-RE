"""link.exe 7.10: imports referenced only from a COMDAT that /OPT:REF discards.

Measured (docs/sh3exe-link.md, "Discarded-COMDAT imports"):
  * the import member is still loaded during the library search (/VERBOSE 'Found');
  * it counts as an Import0 object in the Rich header;
  * it is dropped from the import table;
  * but it takes part in the .idata$5 qsort, so it changes the order of the
    surviving entries: linkorder.sort_idata with the phantom entry, then filtered,
    predicts the result.

Run: python -m pytest re/tests/test_comdat_imports.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71; skipped when link.exe is missing).
"""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import coff  # noqa: E402
from coff import CoffObject, Section  # noqa: E402
from linkorder import sort_idata  # noqa: E402

LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
TEXT = coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ | coff.align_flag(16)
LNK_COMDAT = 0x1000


@unittest.skipUnless(os.path.exists(LINK), 'link.exe 7.10 not installed')
class DiscardedComdatImports(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.mkdtemp(prefix='comdatimp_')
        cls.funcs = ['f%02d' % i for i in range(8)]
        d = os.path.join(cls.dir, 'foo.def')
        open(d, 'w').write('LIBRARY foo.dll\nEXPORTS\n' + ''.join('  %s\n' % f for f in cls.funcs))
        cls.lib = os.path.join(cls.dir, 'foo.lib')
        subprocess.run([LINK, '/lib', '/nologo', '/machine:x86', '/def:' + d, '/out:' + cls.lib],
                       check=True, capture_output=True)

    def link(self, live, dead):
        """Link an object calling `live` imports from kept code and `dead` ones from an
        unreferenced COMDAT; returns (imports loaded per /VERBOSE, IAT names, Rich Import0)."""
        o = CoffObject()
        s = o.add_section(Section('.text', TEXT, b'\xc3' + b'\xff\x15\0\0\0\0' * len(live)))
        o.add_section_symbol(s)
        o.add_symbol('_start', 0, s.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        if dead:
            c = o.add_section(Section('.text', TEXT | LNK_COMDAT, b'\xc3' + b'\xff\x15\0\0\0\0' * len(dead)))
            o.add_section_symbol(c, comdat_sel=2)
            o.add_symbol('_unused', 0, c.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        syms = {f: o.add_symbol('__imp__' + f, 0, 0, coff.SYM_CLASS_EXTERNAL, 0) for f in dead + live}
        for k, f in enumerate(live):
            s.relocs.append(coff.Reloc(3 + 6 * k, syms[f], coff.IMAGE_REL_I386_DIR32))
        for k, f in enumerate(dead):
            c.relocs.append(coff.Reloc(3 + 6 * k, syms[f], coff.IMAGE_REL_I386_DIR32))
        coff.comp_id_symbol(o, 96, 3077)
        objp = os.path.join(self.dir, 'o.obj')
        o.save(objp)
        exe = os.path.join(self.dir, 't.exe')
        p = subprocess.run([LINK, '/nologo', '/verbose', '/opt:ref', '/entry:start', '/subsystem:console',
                            '/nodefaultlib', '/out:' + exe, objp, self.lib], capture_output=True, text=True)
        self.assertEqual(p.returncode, 0, p.stdout)
        import pefile
        pe = pefile.PE(exe)
        iat = [i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports]
        v = pe.parse_rich_header()['values']
        import0 = sum(v[i + 1] for i in range(0, len(v), 2) if v[i] == 1 << 16)
        pe.close()
        loaded = [l.split('Found __imp__')[1].strip() for l in p.stdout.splitlines() if 'Found __imp__' in l]
        return loaded, iat, import0

    def test_discarded_imports_are_loaded_counted_dropped_and_sorted(self):
        live, dead = self.funcs[:5], self.funcs[5:8]
        loaded, iat, import0 = self.link(live, [])
        self.assertEqual(iat, ['f01', 'f02', 'f03', 'f04', 'f00'])  # n < 8: rotation
        self.assertEqual(import0, 5)
        loaded, iat, import0 = self.link(live, dead)
        self.assertEqual(sorted(loaded), sorted(live + dead))        # loaded
        self.assertEqual(import0, 8)                                  # counted in Rich
        self.assertEqual(sorted(iat), sorted(live))                   # dropped from the IAT
        model, _ = sort_idata([('foo.dll', f) for f in dead + live] + [('foo.dll', None)])
        self.assertEqual(iat, [f for f in model['foo.dll'] if f not in dead])  # but sorted with them
        self.assertEqual(iat, live)


if __name__ == '__main__':
    unittest.main()
