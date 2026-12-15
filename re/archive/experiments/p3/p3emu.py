r"""p3emu.py <emucheck args>: re/tools/emucheck.py (the shared tool: literals by content, --fpx x87 multiset) plus
two P3 harness additions:
  * P3_COVLOG=FILE: branch edges of both sides into FILE (branchcov.py's JSON-lines format), per side by label;
  * P3_GEN=FILE.py[:FUNC]: per-case hand-made inputs: FUNC(rng, case, regs, args, ov) may change regs / args and
    fill ov {address: bytes} (generated-memory overlays for that case; the --mem ones stay)."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import atexit
import json
import os
import random
import runpy
import sys

sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402

COVLOG = os.environ.get('P3_COVLOG')
EDGES = {'orig': set(), 'new': set()}

if COVLOG:
    _real_emulate = E.emulate

    def emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
        import unicorn as U
        real_start = U.Uc.emu_start
        key = 'orig' if side.label == 'original' else 'new'

        def emu_start(self, begin, until, timeout=0, count=0):
            if not getattr(self, '_p3cov', False):
                self._p3cov = True
                st = {'prev': None}

                def on_block(uc, addr, size, data, st=st):
                    p = st['prev']
                    if p is not None:
                        EDGES[key].add((p, addr))
                    st['prev'] = addr + size
                self.hook_add(U.UC_HOOK_BLOCK, on_block, None, 0x10000000, 0x100fffff)
            return real_start(self, begin, until, timeout, count)
        U.Uc.emu_start = emu_start
        try:
            return _real_emulate(side, fn_va, fn_end, regs, args, seed, case, opts)
        finally:
            U.Uc.emu_start = real_start
    E.emulate = emulate

    @atexit.register
    def _dump():
        if EDGES['orig'] or EDGES['new']:
            with open(COVLOG, 'a') as f:
                f.write(json.dumps({'starts': {}, 'edges': {k: sorted(v) for k, v in EDGES.items()}}) + '\n')

_GEN = os.environ.get('P3_GEN')
if _GEN:
    _gpath, _, _gfn = _GEN.partition(':')
    _gen = runpy.run_path(_gpath)[_gfn or 'gen']
    _real_inputs = E.make_inputs
    _base_ov = None

    def make_inputs(seed, case, args_spec, ecx_spec):
        global _base_ov
        if _base_ov is None:
            _base_ov = dict(E.OVERLAYS)
        regs, args = _real_inputs(seed, case, args_spec, ecx_spec)
        ov = {}
        _gen(random.Random(seed * 99991 + case), case, regs, args, ov)
        E.OVERLAYS.clear()
        E.OVERLAYS.update(_base_ov)
        E.OVERLAYS.update(ov)
        return regs, args
    E.make_inputs = make_inputs

if __name__ == '__main__':
    sys.exit(E.main(sys.argv[1:]))
