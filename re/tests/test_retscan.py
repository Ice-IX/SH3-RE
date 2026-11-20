"""tools/retscan.py: the constant return-value kinds of synthetic functions (no toolchain needed).

Run: python -m pytest re/tests/test_retscan.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
import retscan  # noqa: E402


class TestRetKinds(unittest.TestCase):
    def test_false_vs_true(self):
        ours = bytes.fromhex('32c05ec3')            # xor al,al / pop esi / ret
        orig = bytes.fromhex('b0015ec3')            # mov al,1  / pop esi / ret
        self.assertEqual(retscan.ret_kinds(ours), {'0'})
        self.assertEqual(retscan.ret_kinds(orig), {'1'})

    def test_paths_into_a_shared_epilogue(self):
        # test ecx,ecx / je L / mov al,1 / jmp E / L: xor al,al / E: pop esi / ret
        code = bytes.fromhex('85c97404b001eb0232c05ec3')
        self.assertEqual(retscan.ret_kinds(code), {'0', '1'})

    def test_relocated_and_address_immediates_are_not_constants(self):
        code = bytes.fromhex('b800000000c3')        # mov eax, offset sym (relocated) / ret
        self.assertEqual(retscan.ret_kinds(code, 0, {1}), set())
        self.assertEqual(retscan.ret_kinds(code), {'0'})
        self.assertEqual(retscan.ret_kinds(bytes.fromhex('b860050210c3'), 0x10001000), set())

    def test_call_result_is_not_constant(self):
        self.assertEqual(retscan.ret_kinds(bytes.fromhex('b001e8000000005ec3')), set())


if __name__ == '__main__':
    unittest.main()
