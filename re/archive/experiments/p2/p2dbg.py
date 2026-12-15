"""p2dbg.py CASE emucheck-args... : run emucheck (via p2emu) and dump both sides' results of one case (writes near
the differing addresses, call traces)."""
import sys
sys.path.insert(0, 'E:/SH3/re/tools')
HERE = __import__('os').path.dirname(__import__('os').path.abspath(__file__))
sys.path.insert(0, HERE)
import emucheck
want = int(sys.argv[1])
_cmp = emucheck.compare
state = {'n': -1}


def compare(t, ra, rb, rkind, ftol):
    state['n'] += 1
    d = _cmp(t, ra, rb, rkind, ftol)
    if state['n'] == want:
        print('outcome', ra['outcome'], rb['outcome'])
        for k in ('calls',):
            for x, y in zip(ra[k], rb[k]):
                print('  call', x.get('callee'), [hex(v) for v in x['args']], '|', y.get('callee'), [hex(v) for v in y['args']])
        wa, wb = ra['writes'], rb['writes']
        print('writes', type(wa), len(wa), len(wb))
        ka = sorted(wa) if isinstance(wa, dict) else wa
        kb = sorted(wb) if isinstance(wb, dict) else wb
        sa, sb = set(ka), set(kb)
        print('only orig', [hex(x) if isinstance(x, int) else x for x in sorted(sa - sb)][:40])
        print('only new ', [hex(x) if isinstance(x, int) else x for x in sorted(sb - sa)][:40])
    return d


emucheck.compare = compare

import os
WATCH = [int(x, 16) for x in os.environ.get('P2WATCH', '').split(',') if x]
if WATCH:
    import unicorn as U
    from unicorn import x86_const as X
    _hook_add = U.Uc.hook_add

    def hook_add(self, htype, cb, *a, **k):
        if htype & (U.UC_HOOK_MEM_WRITE | U.UC_HOOK_MEM_READ | U.UC_HOOK_MEM_READ_AFTER):
            def wrap(uc, access, addr, size, value, data, cb=cb):
                if any(addr <= w < addr + size for w in WATCH) and state['n'] == want - 1:
                    print('   access %d pc %08x addr %08x size %d value %x' % (access, uc.reg_read(X.UC_X86_REG_EIP),
                                                                             addr, size, value))
                return cb(uc, access, addr, size, value, data)
            return _hook_add(self, htype, wrap, *a, **k)
        return _hook_add(self, htype, cb, *a, **k)
    U.Uc.hook_add = hook_add
sys.argv = [sys.argv[0]] + sys.argv[2:]
exec(open(HERE + '/p2emu.py').read())
