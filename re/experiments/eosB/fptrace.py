r"""fptrace.py HARNESS.py ARGS...: runs an emucheck-based harness (p4emu.py / p5emu.py style: imports emucheck and
calls its main) with every x87 value-multiset entry (--fpx) tagged by the eip that made it; for each case whose
multisets differ, the entries of one side only are printed as `fptrace orig|new 0xEIP value` (P10's P10_FPTRACE,
generalised).  emucheck itself is not changed (patched in this process only).  Used for P5's --fpx leftovers
(EOS1_eosB.md)."""
import collections
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck  # noqa: E402
from unicorn import x86_const as X_  # noqa: E402

LIMIT = int(os.environ.get('FPTRACE_CASES', '3'))
_shown = [0]


ROUND = os.environ.get('FPTRACE_ROUND') == '1'     # stores compared by the value they write (store width)
import capstone as _cs  # noqa: E402
import struct as _st  # noqa: E402
_md = _cs.Cs(_cs.CS_ARCH_X86, _cs.CS_MODE_32)
_md.detail = True


def _stored(eip, uc, v):
    """('w', width, value written) for an x87 store entry: the register value rounded to the destination"""
    try:
        ins = next(_md.disasm(bytes(uc.mem_read(eip, 15)), eip))
    except Exception:
        return v
    n = next((op.size for op in ins.operands if op.type == _cs.x86.X86_OP_MEM), 10)
    x = emucheck.fpx_value(v[1])
    if isinstance(x, str) or n == 10:
        return ('w', n, str(x))
    if ins.mnemonic.startswith('fi'):
        return ('w', n, 'int', round(x))          # (rounding mode: nearest; integers are exact compares here)
    f = float(x)
    if n == 4:
        f = _st.unpack('<f', _st.pack('<f', f))[0]
    return ('w', n, f)


class TraceList(list):
    def __init__(self, uc):
        super().__init__()
        self.uc, self.eips = uc, []

    def append(self, v):
        eip = self.uc.reg_read(X_.UC_X86_REG_EIP)
        self.eips.append(eip)
        if ROUND and isinstance(v, tuple) and v and v[0] == 's':
            v = _stored(eip, self.uc, v)
        super().append(v)


_real_inst = emucheck.install_fpx_hooks


def _inst(uc, side, ranges, state, map_page=None):
    state['fpx'] = TraceList(uc)
    return _real_inst(uc, side, ranges, state, map_page)


emucheck.install_fpx_hooks = _inst
_real_cmp = emucheck.compare


def _cmp(t, ra, rb, ret_kind, ftol):
    out = _real_cmp(t, ra, rb, ret_kind, ftol)
    xa, xb = ra.get('fpx'), rb.get('fpx')
    if isinstance(xa, TraceList) and isinstance(xb, TraceList) and _shown[0] < LIMIT:
        ca, cb = collections.Counter(map(repr, xa)), collections.Counter(map(repr, xb))
        if ca != cb:
            _shown[0] += 1
            print('  fptrace case (other differences: %s)' % (repr(out)[:200] if out else 'none'))
            for lab, x, other in (('orig', xa, cb), ('new', xb, ca)):
                left = collections.Counter(other)
                for e, v in zip(x.eips, x):
                    if left[repr(v)] > 0:
                        left[repr(v)] -= 1
                    else:
                        print('  fptrace %s 0x%08x %s' % (lab, e, repr(v)[:140]))
    return out


emucheck.compare = _cmp


def main(argv):
    path = os.path.abspath(argv[0])
    sys.path.insert(0, os.path.dirname(path))
    spec = importlib.util.spec_from_file_location('harness_mod', path)
    mod = importlib.util.module_from_spec(spec)
    sys.modules['harness_mod'] = mod
    spec.loader.exec_module(mod)
    sys.argv = [path] + argv[1:]
    return mod.main(argv[1:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
