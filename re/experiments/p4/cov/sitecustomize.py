"""Branch-edge recorder for the Kernel differential-emulation harnesses (kfinal, docs/dll-rebuild/KERNEL_ASSESSMENT.md
section 9).  Put this directory on PYTHONPATH and set BRANCHCOV_LOG (a JSON-lines file), BRANCHCOV_ORIG (a COPY of
the original Kernel.dll) and BRANCHCOV_NEW (our build); every unicorn emu_start of the process then records the
block-to-block edges it executes inside the image range, separately for the original's and our image (told apart by
the code bytes at the start address), and appends them to the log at exit.  branchcov.py turns the log into per-jcc
coverage (both directions taken or not) of a function on each side.  Without BRANCHCOV_LOG nothing is changed.
"""
import atexit
import json
import os
import struct

_LOG = os.environ.get('BRANCHCOV_LOG')


def _sections(path):
    raw = open(path, 'rb').read()
    pe = struct.unpack_from('<I', raw, 0x3c)[0]
    nsec = struct.unpack_from('<H', raw, pe + 6)[0]
    opt = struct.unpack_from('<H', raw, pe + 20)[0]
    base = struct.unpack_from('<I', raw, pe + 24 + 28)[0]
    out = []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        vsize, va, rawn, rawp = struct.unpack_from('<IIII', raw, o + 8)
        out.append((base + va, vsize, raw[rawp:rawp + min(rawn, vsize)]))
    return out


def _reader(path):
    secs = _sections(path)

    def read(va, n):
        for lo, vs, data in secs:
            if lo <= va and va + n <= lo + len(data):
                return data[va - lo:va - lo + n]
        return None
    return read


if _LOG:
    import unicorn as _U

    _orig_read = _reader(os.environ['BRANCHCOV_ORIG'])
    _new_read = _reader(os.environ['BRANCHCOV_NEW'])
    _edges = {'orig': set(), 'new': set()}
    _starts = {'orig': set(), 'new': set()}
    _hooked = {}
    _real_start = _U.Uc.emu_start

    def _side(uc, begin):
        try:
            b = bytes(uc.mem_read(begin, 4096))       # P4 copy: 4 KB window (functions at the same address
        except _U.UcError:                             # in both builds share their first bytes)
            return None
        o, n = _orig_read(begin, 4096), _new_read(begin, 4096)
        if b == o and b != n:
            return 'orig'
        if b == n and b != o:
            return 'new'
        return None

    def _emu_start(self, begin, until, timeout=0, count=0):
        side = _side(self, begin)
        if side is not None:
            st = getattr(self, '_branchcov', None)
            if st is None:
                st = {'side': side, 'prev': None}       # no reference to the Uc (a Uc per case must be freed)
                self._branchcov = st

                def on_block(uc, addr, size, data, st=st):
                    p = st['prev']
                    if p is not None:
                        _edges[st['side']].add((p, addr))
                    st['prev'] = addr + size
                self.hook_add(_U.UC_HOOK_BLOCK, on_block, None, 0x10000000, 0x100fffff)
            st['side'] = side
            st['prev'] = None
            _starts[side].add(begin)
        return _real_start(self, begin, until, timeout, count)

    _U.Uc.emu_start = _emu_start

    @atexit.register
    def _dump():
        if not (_edges['orig'] or _edges['new']):
            return
        with open(_LOG, 'a') as f:
            f.write(json.dumps({'starts': {k: sorted(v) for k, v in _starts.items()},
                                'edges': {k: sorted(v) for k, v in _edges.items()}}) + '\n')
