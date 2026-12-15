"""tools/phantoms.py: an import referenced by an object but absent from sh3.exe's IAT
is reported as a phantom candidate; imports present in the IAT are not.

Run: python -m pytest re/tests/test_phantoms.py"""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import coff  # noqa: E402
from coff import CoffObject, Section  # noqa: E402

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'


@unittest.skipUnless(os.path.exists(IMAGE), 'vanilla image missing')
class PhantomHarvest(unittest.TestCase):
    def test_reports_only_imports_missing_from_the_iat(self):
        import phantoms
        o = CoffObject()
        s = o.add_section(Section('.text', coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ, b'\xc3'))
        o.add_section_symbol(s)
        o.add_symbol('__imp_?AngleTo@CEarthCoords@@QAEMAAV1@@Z', 0, 0, coff.SYM_CLASS_EXTERNAL, 0)  # phantom
        o.add_symbol('__imp__Sleep@4', 0, 0, coff.SYM_CLASS_EXTERNAL, 0)                            # in the IAT
        path = os.path.join(tempfile.mkdtemp(), 't.obj')
        o.save(path)
        found = phantoms.phantoms(path, phantoms.import_symbols(), phantoms.image_imports())
        self.assertEqual(found, [('SimData.dll', '?AngleTo@CEarthCoords@@QAEMAAV1@@Z')])


if __name__ == '__main__':
    unittest.main()
