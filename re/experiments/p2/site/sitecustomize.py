"""Branch-edge recorder (copy of re/experiments/kbool/sitecustomize.py for package p2) that tells the two sides
apart by the PE header mapped at the image base (BRANCHCOV_BASE, default 0x10000000) instead of the code bytes at
the start address, so functions whose first bytes are equal on both sides are recorded too.  Env: BRANCHCOV_LOG,
BRANCHCOV_ORIG (copy of the original), BRANCHCOV_NEW (our build)."""
import atexit
import json
import os

_LOG = os.environ.get('BRANCHCOV_LOG')

if _LOG:
    import unicorn as _U

    _BASE = int(os.environ.get('BRANCHCOV_BASE', '0x10000000'), 0)
    _hdr = {'orig': open(os.environ['BRANCHCOV_ORIG'], 'rb').read(0x400),
            'new': open(os.environ['BRANCHCOV_NEW'], 'rb').read(0x400)}
    _edges = {'orig': set(), 'new': set()}
    _starts = {'orig': set(), 'new': set()}
    _real_start = _U.Uc.emu_start

    def _side(uc):
        try:
            b = bytes(uc.mem_read(_BASE, 0x400))
        except _U.UcError:
            return None
        for k, h in _hdr.items():
            if b == h:
                return k
        return None

    def _emu_start(self, begin, until, timeout=0, count=0):
        st = getattr(self, '_branchcov', None)
        if st is None:
            side = _side(self)
            if side is not None:
                st = {'side': side, 'prev': None}

                def on_block(uc, addr, size, data, st=st):
                    p = st['prev']
                    if p is not None:
                        _edges[st['side']].add((p, addr))
                    st['prev'] = addr + size
                self.hook_add(_U.UC_HOOK_BLOCK, on_block, None, _BASE, _BASE + 0xfffff)
                self._branchcov = st
        if st is not None:
            st['prev'] = None
            _starts[st['side']].add(begin)
        return _real_start(self, begin, until, timeout, count)

    _U.Uc.emu_start = _emu_start

    @atexit.register
    def _dump():
        if not (_edges['orig'] or _edges['new']):
            return
        with open(_LOG, 'a') as f:
            f.write(json.dumps({'starts': {k: sorted(v) for k, v in _starts.items()},
                                'edges': {k: sorted(v) for k, v in _edges.items()}}) + '\n')
