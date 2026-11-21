# k3emu --gen for sCamera::SortObject: preset blocks / left_block / poolpos / bp[] (K3)
import random
import struct

ZB = 0x35000000


def _rng(seed, case):
    return random.Random(seed * 5501 + case)


def pages(seed, case):
    rng = _rng(seed, case)
    zs = sorted((rng.uniform(0, 100) for _ in range(64)), reverse=True)
    page = bytearray(0x1000)
    for i, z in enumerate(zs):
        struct.pack_into('<If', page, 16 * i, 0x12340000 + i, z)
    return {ZB: bytes(page)}


def pokes(seed, case):
    rng = _rng(seed, case)
    rng.random()
    n = rng.randint(0, 40)
    if rng.random() < 0.08:
        n = rng.choice((999, 1000))
    lb = rng.randint(0, min(n, 40))
    pp = rng.choice((0, 3, 15, rng.randint(0, 9990), 9985, 9986, 9997, 9998))
    bp = b''.join(struct.pack('<I', ZB + 16 * i) for i in range(min(n, 60)))
    return [('?blocks@sCamera@@2HA', 0, struct.pack('<i', n), 0x1007719c), ('?left_block@sCamera@@2HA', 0, struct.pack('<i', lb), 0x100771a0),
            ('?poolpos@sCamera@@2HA', 0, struct.pack('<i', pp), 0x10077198), ('?bp@sCamera@@2PAPAMA', 0, bp, 0x100761f8)]
