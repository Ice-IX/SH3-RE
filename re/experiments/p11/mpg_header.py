"""mpg_header.py: Sound.act mpglib decode_header (0x100091f0) and the bit reader get1bit (0x100093a0).
decode_header: frame headers varying one field at a time around MPEG-1/2/2.5 layer 2 / 3 bases (sync bad,
version, layer 1/2/3/reserved, protection, bitrate 0 / 1 / 14 / 15, rate 0..3, padding, mode 0..3, mode_ext,
copyright, original, emphasis).  get1bit: the three sources (current word, reservoir with 1..5 pending bytes
and a wrapping ring position, the frame with 0..5 bytes left, none left)."""
import struct
import sys

import p11lib as L

BASES = [0xfffb9064, 0xfff39064, 0xffe39064, 0xfffd9064, 0xfff59064, 0xffe59064]   # MPEG1/2/2.5 x L3 / L2
heads = set()
for b in BASES:
    heads.add(b)
    heads.add(b & ~0x00010000 | 0)                  # protection bit 0 (CRC)
    heads.add(b ^ 0x00010000)
    for lay in range(4):
        heads.add(b & ~0x00060000 | (lay << 17))
    for br in (0, 1, 14, 15):
        heads.add(b & ~0x0000f000 | (br << 12))
    for sr in range(4):
        heads.add(b & ~0x00000c00 | (sr << 10))
    heads.add(b | 0x200)
    for mode in range(4):
        for ext in (0, 3):
            heads.add(b & ~0xf0 | (mode << 6) | (ext << 4))
    heads.add(b | 0x10f)
heads.add(0x7ffb9064)
heads.add(0xffdb9064)
variants = [['--args', 'p,k:0x%08x' % h] for h in sorted(heads)]
fails = 0
if sys.argv[1:2] != ['g1b']:            # `mpg_header.py g1b`: the get1bit set only
    fails = L.run_set('sound', L.P2_OUT + '/log/cov_hdr.log', '_decode_header', variants,
                      common=['--ret', 'int'], cases=1)

# get1bit: this = a hand-made decoder object at 0x30000000
OBJ = 0x30000000


def obj(bitcnt, bitbuf, bsrem, bspos, inpos, insize, ring=b'', inbytes=b''):
    m = ['--reg', 'ecx=0x%08x' % OBJ,
         '--mem', '%08x=%s' % (OBJ, struct.pack('<IIIII', bitbuf, bitcnt, OBJ + 0x40000, inpos, insize).hex()),
         '--mem', '%08x=%s' % (OBJ + 0xb580, struct.pack('<iiI', bsrem, bspos, 0x1234).hex())]
    if ring:
        m += ['--mem', '%08x=%s' % (OBJ + 0x3580, ring.hex()),
              '--mem', '%08x=%s' % (OBJ + 0x3580 + 0x7ffc, ring[:4].hex())]     # the ring's last 4 bytes only
    if inbytes:
        m += ['--mem', '%08x=%s' % (OBJ + 0x40000, inbytes.hex())]
    return m


R = bytes(range(0x91, 0x99))
V = []
for bc in (1, 5, 32):
    V.append(obj(bc, 0xa5c3e10f, 0, 0, 0, 0))
for rem in (1, 3, 4, 5):
    for pos in (0, 2, 100):
        V.append(obj(0, 0, rem, pos, 0, 0, ring=R))
for left in (0, 1, 3, 4, 5):
    V.append(obj(0, 0, 0, 0, 10, 10 + left, inbytes=bytes(range(0x40, 0x60))))
V.append(obj(0, 0, -2, 0, 4, 9, inbytes=bytes(range(0x40, 0x60))))
fails += L.run_set('sound', L.P2_OUT + '/log/cov_g1b.log', '?get1bit@mpstr@@QAEIXZ', V, cases=1)
sys.exit(1 if fails else 0)
