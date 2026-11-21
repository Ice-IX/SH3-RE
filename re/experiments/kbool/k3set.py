# k3emu.py --gen file (kfinal flag variation): the pages of KB_BASE (hex, KB_SIZE bytes, default 0x1000) hold
# emucheck's pointer/float values, and in every case with case % KB_EVERY == 0 (default 2) the bytes of KB_SET
# ("OFF=HEX;OFF=HEX", offsets from KB_BASE) are written over them.  KB_POKE ("SYMBOL:OFF=HEX;...") sets image
# globals (by name on both sides) in the same cases.
import os
import random
import struct

_BASE = int(os.environ.get('KB_BASE', '0'), 16)
_SIZE = int(os.environ.get('KB_SIZE', '0x1000'), 0)
_EVERY = int(os.environ.get('KB_EVERY', '2'))


def _items(spec):
    out = []
    for it in filter(None, (spec or '').split(';')):
        k, v = it.split('=')
        out.append((k, bytes.fromhex(v)))
    return out


_SET = [(int(k, 0), v) for k, v in _items(os.environ.get('KB_SET'))]
_POKE = [(k.split(':')[0], int(k.split(':')[1], 0), v) for k, v in _items(os.environ.get('KB_POKE'))]


def _pval(rng):
    hi = rng.choice((0x3e, 0x3f, 0x40, 0xbe, 0xbf, 0xc0))
    return (hi << 24) | rng.getrandbits(24)


def pages(seed, case):
    if not _BASE:
        return {}
    out = {}
    for page in range(_BASE & ~0xfff, _BASE + _SIZE, 0x1000):
        rng = random.Random((seed * 1000003 + case) * 0x100000 + (page >> 12) + 91)
        b = bytearray(0x1000)
        for i in range(0, 0x1000, 4):
            struct.pack_into('<I', b, i, _pval(rng))
        out[page] = b
    if case % _EVERY == 0:
        for off, v in _SET:
            a = _BASE + off
            out[a & ~0xfff][a & 0xfff:(a & 0xfff) + len(v)] = v
    return {k: bytes(v) for k, v in out.items()}


def pokes(seed, case):
    return list(_POKE) if case % _EVERY == 0 else []
