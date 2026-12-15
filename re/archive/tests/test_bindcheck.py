"""tools/bindcheck.py: byte-identical twins (adjustor thunks whose jmp targets nothing binds) bound to
each other's addresses must be reported; the correct bindings must not (pb36: MisNet's TMisNetMsg
`??_E` thunks).  Synthetic COFF object and a fake image: two ctors store vftables A / B, whose slot 0
names thunk T1 / T2; the thunks jmp to unbound bodies E1 / E2.

Run: python -m pytest re/tests/test_bindcheck.py   (no toolchain needed)"""
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import bindcheck  # noqa: E402
from coff import CoffObject, Section, Symbol, Reloc  # noqa: E402

TEXT, RDATA = 0x60000020, 0x40000040
GA, GB, T1, T2, E1, E2 = 0x401000, 0x401010, 0x401020, 0x401030, 0x401040, 0x401050
VA, VB = 0x402000, 0x402010


class FakeImage:
    def __init__(self, mem):
        self.mem = mem          # {va: bytes}

    def section_of(self, va):
        for base, data in self.mem.items():
            if base <= va < base + len(data):
                return ('s', base, len(data), 0, len(data))
        return None

    def read(self, va, n):
        for base, data in self.mem.items():
            if base <= va and va + n <= base + len(data):
                return data[va - base:va - base + n]
        raise ValueError('outside image')


class NoImports:
    def address_of(self, name):
        return None


def image():
    """The fake original: ctors GA/GB, thunks T1/T2, bodies E1/E2 and the vftables VA/VB."""
    text = bytearray(b'\xcc' * 0x60)

    def put(va, b):
        text[va - 0x401000:va - 0x401000 + len(b)] = b
    put(GA, b'\xc7\x01' + struct.pack('<I', VA) + b'\xc3')
    put(GB, b'\xc7\x01' + struct.pack('<I', VB) + b'\xc3')
    put(T1, b'\x83\xe9\x04\xe9' + struct.pack('<i', E1 - (T1 + 8)))
    put(T2, b'\x83\xe9\x04\xe9' + struct.pack('<i', E2 - (T2 + 8)))
    put(E1, b'\xc3')
    put(E2, b'\xc3')
    rdata = struct.pack('<I', T1) + b'\0' * 12 + struct.pack('<I', T2)
    return FakeImage({0x401000: bytes(text), 0x402000: rdata})


def make_obj():
    """The compiled object of the same code: one section per function / vftable, with relocations."""
    obj = CoffObject()
    secs = [Section('.text', TEXT, b'\xc7\x01\0\0\0\0\xc3'), Section('.text', TEXT, b'\xc7\x01\0\0\0\0\xc3'),
            Section('.text', TEXT, b'\x83\xe9\x04\xe9\0\0\0\0'), Section('.text', TEXT, b'\x83\xe9\x04\xe9\0\0\0\0'),
            Section('.text', TEXT, b'\xc3'), Section('.text', TEXT, b'\xc3'),
            Section('.rdata', RDATA, b'\0\0\0\0'), Section('.rdata', RDATA, b'\0\0\0\0')]
    names = ['_GA', '_GB', '_T1', '_T2', '_E1', '_E2', '_vtA', '_vtB']
    for i, s in enumerate(secs):
        s.index = i + 1
    obj.sections = secs
    obj.symbols = [Symbol(n, 0, i + 1, 0x20 if i < 6 else 0, 2, index=i) for i, n in enumerate(names)]
    obj.symbol_by_index = {s.index: s for s in obj.symbols}
    secs[0].relocs = [Reloc(2, 6, 0x06)]
    secs[1].relocs = [Reloc(2, 7, 0x06)]
    secs[2].relocs = [Reloc(4, 4, 0x14)]
    secs[3].relocs = [Reloc(4, 5, 0x14)]
    secs[6].relocs = [Reloc(0, 2, 0x06)]
    secs[7].relocs = [Reloc(0, 3, 0x06)]
    return obj


def report(t1, t2):
    rows = [(GA, '_GA'), (GB, '_GB'), (t1, '_T1'), (t2, '_T2')]
    return {'tu': 'x.cpp', 'functions': [{'address': '%08x' % a, 'symbol': s, 'status': 'MATCH'} for a, s in rows]}


class BindCheck(unittest.TestCase):
    def run_check(self, t1, t2):
        bad, twins = bindcheck.check(make_obj(), report(t1, t2), {}, img=image(), db=NoImports())
        return {b[1] for b in bad}, twins

    def test_correct_bindings_pass(self):
        bad, twins = self.run_check(T1, T2)
        self.assertEqual(bad, set())
        self.assertEqual(twins, 4)          # GA/GB and T1/T2 are byte-identical pairs

    def test_swapped_thunks_reported(self):
        bad, twins = self.run_check(T2, T1)
        self.assertTrue({'_T1', '_T2'} <= bad, bad)

    def test_masked_key_ignores_targets(self):
        o = make_obj()
        self.assertEqual(bindcheck.masked_key(o.sections[2]), bindcheck.masked_key(o.sections[3]))
        self.assertNotEqual(bindcheck.masked_key(o.sections[0]), bindcheck.masked_key(o.sections[2]))


if __name__ == '__main__':
    unittest.main()
