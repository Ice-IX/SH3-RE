"""tools/constcheck.py: a function whose code matches but loads a different constant than the original
(wrong __real@ value, wrong string literal) must be reported (sh3match status CONST; the Kernel
sFloatArrayController::Reset 1/65535 vs 1/65534 case).  Synthetic COFF objects and a fake image.

Run: python -m pytest re/tests/test_constcheck.py   (no toolchain needed)"""
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import constcheck  # noqa: E402
from coff import CoffObject, Section, Symbol, Reloc  # noqa: E402

TEXT, RDATA = 0x60000020, 0x40000040
FUNC_VA, CONST_VA = 0x401000, 0x402000


class FakeImage:
    def __init__(self, mem):
        self.mem = mem          # {va: bytes}

    def read(self, va, n):
        for base, data in self.mem.items():
            if base <= va and va + n <= base + len(data):
                return data[va - base:va - base + n]
        raise ValueError('outside image')


def make_obj(const_name, const_data):
    """code: `fld dword ptr [const]; ret` (D9 05 <dir32> C3) referencing a COMDAT .rdata constant."""
    obj = CoffObject()
    code = Section('.text', TEXT, b'\xd9\x05\x00\x00\x00\x00\xc3')
    rdata = Section('.rdata', RDATA, const_data)
    obj.sections = [code, rdata]
    fsym = Symbol('_f', 0, 1, 0x20, 2, index=0)
    csym = Symbol(const_name, 0, 2, 0, 2, index=1)
    obj.symbols = [fsym, csym]
    obj.symbol_by_index = {0: fsym, 1: csym}
    code.relocs = [Reloc(2, 1, 0x06)]
    return obj, code


def image_with(const_bytes):
    func = b'\xd9\x05' + struct.pack('<I', CONST_VA) + b'\xc3'
    return FakeImage({FUNC_VA: func, CONST_VA: const_bytes + b'\x00' * 16})


class ConstCheck(unittest.TestCase):
    def test_real_same_value_passes(self):
        v = struct.pack('<f', 1.0 / 65534)
        obj, code = make_obj('__real@%08x' % struct.unpack('<I', v)[0], v)
        self.assertEqual(constcheck.const_mismatches(obj, code, FUNC_VA, image_with(v)), [])

    def test_real_wrong_value_reported(self):
        ours = struct.pack('<f', 1.0 / 65535)
        orig = struct.pack('<f', 1.0 / 65534)
        obj, code = make_obj('__real@%08x' % struct.unpack('<I', ours)[0], ours)
        m = constcheck.const_mismatches(obj, code, FUNC_VA, image_with(orig))
        self.assertEqual(len(m), 1)
        self.assertEqual(m[0][2], ours)
        self.assertEqual(m[0][3], orig)
        self.assertIn('original', constcheck.describe(m[0]))

    def test_double_width_from_name(self):
        ours = struct.pack('<d', 0.001)
        obj, code = make_obj('__real@%016x' % struct.unpack('<Q', ours)[0], ours)
        self.assertEqual(constcheck.const_mismatches(obj, code, FUNC_VA, image_with(ours)), [])
        self.assertEqual(len(constcheck.const_mismatches(obj, code, FUNC_VA, image_with(struct.pack('<d', 0.002)))), 1)

    def test_string_literal_wrong_reported(self):
        obj, code = make_obj('??_C@_05ABCD@Hello?$AA@', b'Hello\x00')
        self.assertEqual(constcheck.const_mismatches(obj, code, FUNC_VA, image_with(b'Hello\x00')), [])
        m = constcheck.const_mismatches(obj, code, FUNC_VA, image_with(b'Hellp\x00'))
        self.assertEqual(len(m), 1)
        self.assertEqual(m[0][2], b'Hello\x00')

    def test_string_compared_up_to_nul_only(self):
        # bytes after the literal's NUL (the next literal in the original) do not matter
        obj, code = make_obj('??_C@_02ABCD@Hi?$AA@', b'Hi\x00')
        self.assertEqual(constcheck.const_mismatches(obj, code, FUNC_VA, image_with(b'Hi\x00XYZ')), [])

    def test_writable_data_ignored(self):
        obj, code = make_obj('?g_x@@3HA', b'\x01\x00\x00\x00')
        obj.sections[1].chars |= 0x80000000      # .data: values change at run time, not a constant
        self.assertEqual(constcheck.const_mismatches(obj, code, FUNC_VA, image_with(b'\x02\x00\x00\x00')), [])


if __name__ == '__main__':
    unittest.main()
