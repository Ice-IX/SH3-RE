"""Tests for the reconstruction tooling (coff, symbols, match, arlib).

Run: python -m pytest re/tests/test_tools.py
(the old line `python -m unittest discover -s E:/SH3/re/tests -v` runs the whole suite)
The compiler-backed tests need cl 13.10.3077 at E:\\tools\\vc71 and the
original image E:\\SH3\\vanilla\\sh3.exe.vanilla; they are skipped when those are missing.
Compiles go to tempfile.TemporaryDirectory() (TEMP/TMP).
"""
import os
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), 'tools')
sys.path.insert(0, TOOLS)

import coff  # noqa: E402
from coff import CoffObject, Section, Reloc  # noqa: E402
from symbols import SymbolDB, SymbolConflict, undecorate_import  # noqa: E402

VC = r'E:\tools\vc71'
SH3 = r'E:\SH3\vanilla\sh3.exe.vanilla'
HAVE_CL = os.path.exists(os.path.join(VC, 'bin', 'cl.exe'))
HAVE_SH3 = os.path.exists(SH3)


class CoffRoundTrip(unittest.TestCase):
    def build(self):
        """A small object: .text$mn with a REL32, .data with a DIR32, a long external name, @comp.id."""
        obj = CoffObject()
        text = obj.add_section(Section('.text$mn', coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ |
                                       coff.align_flag(16), b'\xe8\0\0\0\0\xc3' + b'\xcc' * 10))
        text.relocs.append(Reloc(1, 0, coff.IMAGE_REL_I386_REL32))
        data = obj.add_section(Section('.data', coff.SCN_CNT_INITIALIZED_DATA | coff.SCN_MEM_READ |
                                       coff.SCN_MEM_WRITE | coff.align_flag(4), struct.pack('<I', 0)))
        data.relocs.append(Reloc(0, 0, coff.IMAGE_REL_I386_DIR32))
        obj.add_symbol('_external_function_with_a_long_name', 0, 0, coff.SYM_CLASS_EXTERNAL, 0x20)
        obj.add_symbol('_f', 0, text.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        obj.add_symbol('_g', 0, data.index)
        coff.comp_id_symbol(obj, 96, 3077)
        return obj

    def test_roundtrip_preserves_everything(self):
        obj = self.build()
        blob = obj.serialize()
        back = CoffObject.parse(blob)
        self.assertEqual([s.name for s in back.sections], ['.text$mn', '.data'])
        self.assertEqual(bytes(back.sections[0].data), bytes(obj.sections[0].data))
        self.assertEqual([(r.offset, r.symidx, r.type) for r in back.sections[0].relocs], [(1, 0, 0x14)])
        self.assertEqual(back.find_symbol('_f').secnum, 1)
        self.assertEqual(back.symbols[0].name, '_external_function_with_a_long_name')
        comp = [s for s in back.symbols if s.name == '@comp.id'][0]
        self.assertEqual(comp.value, (96 << 16) | 3077)
        # serialize(parse(x)) must be byte-stable
        self.assertEqual(CoffObject.parse(blob).serialize(), blob)

    def test_align_flags(self):
        for n in (1, 2, 4, 8, 16, 32, 4096):
            self.assertEqual(coff.flag_align(coff.align_flag(n)), n)

    @unittest.skipUnless(HAVE_CL, 'needs cl 13.10')
    def test_reads_compiler_output_and_reserializes(self):
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, 'a.cpp')
            with open(src, 'w') as f:
                f.write('struct S{virtual int f();int x;};int S::f(){return x*7;}\n'
                        'int g(int a){static int c; c+=a; return c;}\n'
                        'const char* h(){return "a fairly long string literal";}\n')
            from cc import compile_tu
            objp = compile_tu(src, os.path.join(d, 'a.obj'))
            raw = open(objp, 'rb').read()
            obj = CoffObject.parse(raw)
            names = {s.name for s in obj.symbols}
            self.assertIn('?f@S@@UAEHXZ', names)
            self.assertIn('?g@@YAHH@Z', names)
            comp = [s.value for s in obj.symbols if s.name == '@comp.id']
            self.assertEqual(comp, [(96 << 16) | 3077])  # Utc1310_CPP build 3077
            again = CoffObject.parse(obj.serialize())
            self.assertEqual([bytes(s.data) for s in again.sections], [bytes(s.data) for s in obj.sections])
            self.assertEqual([[(r.offset, r.symidx, r.type) for r in s.relocs] for s in again.sections],
                             [[(r.offset, r.symidx, r.type) for r in s.relocs] for s in obj.sections])


class SymbolDBTests(unittest.TestCase):
    def test_bind_conflict_and_persistence(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, 's.tsv')
            db = SymbolDB(p)
            db.bind('?f@@YAXXZ', 0x401000, 16, 'test')
            db.bind('?f@@YAXXZ', 0x401000)  # idempotent
            with self.assertRaises(SymbolConflict):
                db.bind('?f@@YAXXZ', 0x401010)
            db.save()
            db2 = SymbolDB(p)
            self.assertEqual(db2.address_of('?f@@YAXXZ'), 0x401000)
            self.assertEqual(db2.size_of('?f@@YAXXZ'), 16)

    def test_import_resolution(self):
        db = SymbolDB(os.devnull)
        db.attach_imports({'GetModuleFileNameA': 0x51d23c, '?EngFree@@YAXPAX@Z': 0x51d4a0, 'strrchr': 0x51d71c})
        self.assertEqual(db.address_of('__imp__GetModuleFileNameA@12'), 0x51d23c)
        self.assertEqual(db.address_of('__imp_?EngFree@@YAXPAX@Z'), 0x51d4a0)
        self.assertEqual(db.address_of('__imp__strrchr'), 0x51d71c)
        self.assertIsNone(db.address_of('__imp__Nope@4'))

    def test_undecorate(self):
        self.assertEqual(undecorate_import('_Sleep@4'), 'Sleep')
        self.assertEqual(undecorate_import('_memset'), 'memset')
        self.assertEqual(undecorate_import('?x@@3HA'), '?x@@3HA')


@unittest.skipUnless(HAVE_CL and HAVE_SH3, 'needs cl 13.10 and sh3.exe')
class MatcherTests(unittest.TestCase):
    """End-to-end: known-good reconstructions must match, and a perturbed one must not."""

    SRC = r'''
#include <string.h>
extern "C" __declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void*, char*, unsigned long);
extern "C" __declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char*);
struct CExePath { char m_path[512]; char* SetCwdToExeDir(); };
char* CExePath::SetCwdToExeDir()
{
    GetModuleFileNameA(0, m_path, 512);
    char* p = strrchr(m_path, '/');
    if (p || (p = strrchr(m_path, '\\')))
        m_path[strlen(m_path) - strlen(p) + 1] = 0;
    SetCurrentDirectoryA(m_path);
    return m_path;
}
'''

    def run_match(self, src):
        """Compile src and match.match_object it against sh3.exe with CExePath::SetCwdToExeDir
        bound to 0x401690; returns the per-function results."""
        from cc import compile_tu
        from image import Image
        from match import match_object
        from symbols import imports_of
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, 't.cpp')
            with open(p, 'w') as f:
                f.write(src)
            objp = compile_tu(p, os.path.join(d, 't.obj'))
            db = SymbolDB(os.devnull)
            db.attach_imports(imports_of(SH3))
            db.bind('?SetCwdToExeDir@CExePath@@QAEPADXZ', 0x401690)
            return match_object(objp, Image(SH3), db)

    def test_known_function_matches(self):
        (r,) = self.run_match(self.SRC)
        self.assertTrue(r.ok, r.summary())

    def test_wrong_constant_is_detected(self):
        (r,) = self.run_match(self.SRC.replace('512', '256'))
        self.assertFalse(r.ok)
        self.assertTrue(r.byte_diffs)

    def test_wrong_import_is_detected(self):
        (r,) = self.run_match(self.SRC.replace('SetCurrentDirectoryA(m_path)', 'SetCurrentDirectoryA(0), SetCurrentDirectoryA(m_path)'))
        self.assertFalse(r.ok)

    def match_name_fn(self, literal):
        # 0x482550 is `mov eax, offset "CGameSettingsMessage"; ret` in the original
        src = 'const char* GetName() { return "%s"; }\n' % literal
        from cc import compile_tu
        from image import Image
        from match import match_object
        from symbols import imports_of
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, 's.cpp')
            with open(p, 'w') as f:
                f.write(src)
            objp = compile_tu(p, os.path.join(d, 's.obj'))
            db = SymbolDB(os.devnull)
            db.attach_imports(imports_of(SH3))
            db.bind('?GetName@@YAPBDXZ', 0x482550)
            return match_object(objp, Image(SH3), db)

    def test_right_string_literal_matches(self):
        (r,) = self.match_name_fn('CGameSettingsMessage')
        self.assertTrue(r.ok, r.summary())

    def test_wrong_string_literal_is_detected(self):
        # identical code, literal at the same address, different contents
        (r,) = self.match_name_fn('CGameSettingsMassage')
        self.assertFalse(r.ok)

    def test_reloc_target_mismatch_is_detected(self):
        # same bytes everywhere except the import used: strchr instead of strrchr
        (r,) = self.run_match(self.SRC.replace("strrchr(m_path, '/')", "strchr(m_path, '/')")
                                       .replace("strrchr(m_path, '\\\\')", "strchr(m_path, '\\\\')"))
        self.assertFalse(r.ok)


if __name__ == '__main__':
    unittest.main()
