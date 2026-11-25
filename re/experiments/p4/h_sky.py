"""p4emu harness (P4b): FindSkyTextures 0x10008280 / FindSkyEntries 0x100083b0 (int *lo, int *hi, float *t,
EnvSkyParams *sky, float alt): sky = SEnvMgr::m_sky[13] (0xc bytes each: altitude in degrees, relative size,
texture index), altitudes descending from 90 to -90 (with ties), texture indices -1 for about a third of the
entries (both edges included), alt in radians over the whole range and exactly on an entry; lo / hi / t are
distinct words."""
import math
import random


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 4241 + case)
    sky = mem.alloc(13 * 12)
    alts = sorted([rng.uniform(-90, 90) for _ in range(13)], reverse=True)
    if rng.random() < 0.2:
        alts[5] = alts[4]
    for k in range(13):
        tex = -1 if rng.random() < 0.35 else rng.randint(0, 7)
        mem.f(sky + 12 * k, alts[k], rng.uniform(0.5, 2))
        mem.i(sky + 12 * k + 8, tex)
    out = mem.alloc(12, fill=0)
    args[0], args[1], args[2], args[3] = out, out + 4, out + 8, sky
    r = rng.random()
    if r < 0.15:
        a = math.radians(alts[rng.randint(0, 12)])
    elif r < 0.25:
        a = rng.choice([math.pi / 2, -math.pi / 2, 2.0, -2.0])
    else:
        a = math.radians(rng.uniform(-95, 95))
    import struct
    args[4] = struct.unpack('<I', struct.pack('<f', a))[0]
