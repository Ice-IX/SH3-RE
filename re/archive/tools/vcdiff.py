"""Minimal RFC 3284 VCDIFF decoder (xdelta3 output without secondary compression).

Used to apply H.sie's patch kit deltas without executing third-party binaries.
decode(delta, source) -> target bytes. Also reports, per target byte range,
whether it was COPYed from the source or ADDed/RUN by the delta.

Library (no command line), used by mkpatchlayers_sh3exe.py (patch provenance analysis).
"""
import zlib

VCD_SOURCE, VCD_TARGET, VCD_ADLER32 = 1, 2, 4
NOOP, ADD, RUN, COPY = 0, 1, 2, 3


def _default_code_table():
    """RFC 3284 section 5.6 default instruction code table: 256 (inst1, inst2) pairs of
    (type, size, mode); size 0 means the size follows as a varint."""
    t = []
    t.append(((RUN, 0, 0), (NOOP, 0, 0)))
    for size in [0] + list(range(1, 18)):
        t.append(((ADD, size, 0), (NOOP, 0, 0)))
    for mode in range(9):
        t.append(((COPY, 0, mode), (NOOP, 0, 0)))
        for size in range(4, 19):
            t.append(((COPY, size, mode), (NOOP, 0, 0)))
    for mode in range(6):
        for add_size in range(1, 5):
            for copy_size in range(4, 7):
                t.append(((ADD, add_size, 0), (COPY, copy_size, mode)))
    for mode in range(6, 9):
        for add_size in range(1, 5):
            t.append(((ADD, add_size, 0), (COPY, 4, mode)))
    for mode in range(9):
        t.append(((COPY, 4, mode), (ADD, 1, 0)))
    assert len(t) == 256
    return t


CODE_TABLE = _default_code_table()


class Reader:
    def __init__(self, data, pos=0):
        self.d, self.p = data, pos

    def byte(self):
        b = self.d[self.p]
        self.p += 1
        return b

    def varint(self):
        v = 0
        while True:
            b = self.byte()
            v = (v << 7) | (b & 0x7F)
            if not b & 0x80:
                return v

    def take(self, n):
        out = self.d[self.p:self.p + n]
        self.p += n
        return out


def adler32(data):
    return zlib.adler32(data) & 0xFFFFFFFF


def decode(delta, source, provenance=None):
    """Apply a VCDIFF delta to `source` and return the target bytes.  provenance, if a list,
    receives (target offset, length, kind) records per instruction; kind is 'add', 'run',
    ('copy', source offset) or 'copy-target'."""
    r = Reader(delta)
    if r.take(4) != b'\xd6\xc3\xc4\x00':
        raise ValueError('not VCDIFF')
    hdr = r.byte()
    if hdr & 1:
        raise ValueError('secondary compression not supported')
    if hdr & 2:
        raise ValueError('custom code table not supported')
    if hdr & 4:
        r.take(r.varint())  # application header
    target = bytearray()
    while r.p < len(delta):
        win = r.byte()
        src_seg = None
        if win & (VCD_SOURCE | VCD_TARGET):
            seg_len = r.varint()
            seg_pos = r.varint()
            src_seg = (win & VCD_SOURCE, seg_pos, seg_len)
        r.varint()                      # length of the delta encoding
        tlen = r.varint()
        delta_ind = r.byte()
        if delta_ind:
            raise ValueError('compressed sections not supported')
        add_len, inst_len, addr_len = r.varint(), r.varint(), r.varint()
        cksum = None
        if win & VCD_ADLER32:
            cksum = int.from_bytes(r.take(4), 'big')
        adds = Reader(r.take(add_len))
        insts = Reader(r.take(inst_len))
        addrs = Reader(r.take(addr_len))
        if src_seg:
            is_src, pos, n = src_seg
            seg = bytes(source[pos:pos + n]) if is_src else bytes(target[pos:pos + n])
        else:
            seg = b''
        out = bytearray()
        near = [0, 0, 0, 0]
        next_slot = 0
        same = [0] * (3 * 256)
        here_base = len(seg)

        def decode_addr(mode):
            # RFC 3284 5.3 address cache: VCD_SELF (0), VCD_HERE (1), near (2-5), same (6-8)
            nonlocal next_slot
            here = here_base + len(out)
            if mode == 0:
                a = addrs.varint()
            elif mode == 1:
                a = here - addrs.varint()
            elif mode < 6:
                a = near[mode - 2] + addrs.varint()
            else:
                a = same[(mode - 6) * 256 + addrs.byte()]
            near[next_slot] = a
            next_slot = (next_slot + 1) % 4
            same[a % (3 * 256)] = a
            return a

        while insts.p < len(insts.d):
            code = insts.byte()
            for typ, size, mode in CODE_TABLE[code]:
                if typ == NOOP:
                    continue
                if size == 0:
                    size = insts.varint()
                start = len(target) + len(out)
                if typ == ADD:
                    out += adds.take(size)
                    kind = 'add'
                elif typ == RUN:
                    out += adds.take(1) * size
                    kind = 'run'
                else:
                    a = decode_addr(mode)
                    for k in range(size):       # byte-wise: copies may overlap the output
                        p = a + k
                        out.append(seg[p] if p < len(seg) else out[p - len(seg)])
                    kind = ('copy', src_seg[1] + a) if (src_seg and src_seg[0] and a < len(seg)) else 'copy-target'
                if provenance is not None:
                    provenance.append((start, size, kind))
        if len(out) != tlen:
            raise ValueError('window length mismatch: %d != %d' % (len(out), tlen))
        if cksum is not None and adler32(bytes(out)) != cksum:
            raise ValueError('window checksum mismatch at target offset %d' % len(target))
        target += out
    return bytes(target)
