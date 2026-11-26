"""Generic branch-edge recorder for any differential-emulation harness of any image (end-of-stage-1 coverage audit,
docs/dll-rebuild/EOS1_eosB.md).  A copy of re/experiments/p2/site/sitecustomize.py (itself kbool's) that needs no
per-image setup: put this directory FIRST on PYTHONPATH and set EOSB_COV_LOG (a JSON-lines file) and EOSB_COV_OUT
(a build_all_dlls.py output directory).  Every unicorn Uc of the process is classified once, by the 0x400 header
bytes mapped at 0x10000000, as one of the 27 originals (re/tools/dll_recipes.py) or one of our builds in OUT; its
executed block-to-block edges inside the image are recorded under "<image>:orig" / "<image>:new" and appended to the
log at exit ({"edges": {key: [[from, to], ...]}, "starts": {key: [...]}}).  A Uc whose header is neither is not
hooked.  Without EOSB_COV_LOG nothing is changed.  If another sitecustomize sits later on the path it is NOT loaded
(set BRANCHCOV_LOG for the old ones only when this directory is not on the path)."""
import atexit
import json
import os
import struct
import sys

_LOG = os.environ.get('EOSB_COV_LOG')

if _LOG:
    import unicorn as _U

    _BASE = 0x10000000
    _HERE = os.path.dirname(os.path.abspath(__file__))
    _hdrs = {}

    def _add(key, path):
        try:
            raw = open(path, 'rb').read(0x400)
        except OSError:
            return
        pe = struct.unpack_from('<I', raw, 0x3c)[0]
        size = struct.unpack_from('<I', raw, pe + 24 + 56)[0]          # SizeOfImage
        _hdrs[raw] = (key, size)

    try:
        sys.path.insert(0, os.path.join(_HERE, '..', '..', '..', 'tools'))
        import dll_recipes as _R
        _out = os.environ.get('EOSB_COV_OUT', '')
        for _k, _r in _R.RECIPES.items():
            _add(_k + ':orig', _r['original'])
            if _out:
                _add(_k + ':new', os.path.join(_out, _k, os.path.basename(_r['original'])))
        for _extra in filter(None, os.environ.get('EOSB_COV_EXTRA', '').split(';')):   # key=path
            _k, _p = _extra.split('=', 1)
            _add(_k, _p)
    finally:
        sys.path.pop(0)
    _edges = {}
    _starts = {}
    _real_start = _U.Uc.emu_start

    def _side(uc):
        try:
            b = bytes(uc.mem_read(_BASE, 0x400))
        except _U.UcError:
            return None
        return _hdrs.get(b)

    def _emu_start(self, begin, until, timeout=0, count=0):
        st = getattr(self, '_eosbcov', None)
        if st is None:
            ks = _side(self)
            if ks is not None:
                key, size = ks
                es = _edges.setdefault(key, set())
                st = {'key': key, 'prev': None}

                def on_block(uc, addr, size_, data, st=st, es=es):
                    p = st['prev']
                    if p is not None:
                        es.add((p, addr))
                    st['prev'] = addr + size_
                self.hook_add(_U.UC_HOOK_BLOCK, on_block, None, _BASE, _BASE + size - 1)
            else:
                st = {'key': None}
            self._eosbcov = st
        if st.get('key') is not None:
            st['prev'] = None
            _starts.setdefault(st['key'], set()).add(begin)
            _n[0] += 1
            if _FLUSH and _n[0] % _FLUSH == 0:       # EOSB_COV_FLUSH=N: append the edges every N starts, so that a
                _dump()                              # run killed by its timeout keeps what it executed
        return _real_start(self, begin, until, timeout, count)

    _n = [0]
    _FLUSH = int(os.environ.get('EOSB_COV_FLUSH', '0') or 0)

    _U.Uc.emu_start = _emu_start

    @atexit.register
    def _dump():
        if not _edges:
            return
        with open(_LOG, 'a') as f:
            f.write(json.dumps({'starts': {k: sorted(v) for k, v in _starts.items()},
                                'edges': {k: sorted(v) for k, v in _edges.items()}}) + '\n')
