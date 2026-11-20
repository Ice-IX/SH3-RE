"""ss_try.py for another .act: try source variants of one function against the original.

Usage: cb_try.py <ss_funcs target> <TU.cpp> <symbol-substring> <orig-addr-hex> <variants.py>
(target: camerabehavior, ...; see ss_funcs.TARGETS).  The TU is restored afterwards; use it on a
scratch copy when the relink test must stay green meanwhile.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
import ss_try  # noqa: E402

if __name__ == '__main__':
    ss_try._INV = ss_dis.inventory(sys.argv[1])
    ss_try.main(sys.argv[2:])
