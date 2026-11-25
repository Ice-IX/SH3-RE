"""p4emu harness (P4b): EnvColors (EnvSim).
--hopt fn=at      GetFloatAt / GetColorAt (EnvWeatherType *type, float alt, int off): type = {colors, count}, count
                  0..6 colour sets of 0x48 bytes (altitude in degrees descending, with ties; the other dwords
                  random floats / colours), alt in radians over and beyond the range and exactly on a set, off a
                  multiple of 4 in 4..0x44.
--hopt fn=find    FindWeather(float weather, int *lo, int *hi, float *t): ecx+0x1C m_nWeatherTypes 0..6,
                  weather in [-1.5, 7.5] with integers and halves; the three outputs distinct words."""
import math
import random
import struct


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 5309 + case)
    if opts.get('fn', 'at') == 'at':
        n = rng.choice([0, 1, 2, 3, 4, 6, 6])
        sets = mem.alloc(max(n, 1) * 0x48)
        alts = sorted([rng.uniform(-90, 90) for _ in range(n)], reverse=True)
        if n > 2 and rng.random() < 0.2:
            alts[1] = alts[0]
        for k in range(n):
            mem.f(sets + 0x48 * k, alts[k], *[rng.uniform(0, 1) for _ in range(17)])
            if rng.random() < 0.5:          # colours as packed dwords
                mem.i(sets + 0x48 * k + 4, *[rng.getrandbits(32) for _ in range(17)])
        t = mem.alloc(8)
        mem.i(t, sets, n)
        args[0] = t
        r = rng.random()
        if r < 0.15 and n:
            a = math.radians(alts[rng.randrange(n)])
        else:
            a = math.radians(rng.uniform(-100, 100))
        args[1] = _f(a)
        args[2] = 4 * rng.randint(1, 17)
    else:
        mem.i(regs['ecx'] + 0x1c, rng.choice([0, 1, 2, 3, 6]))
        w = rng.choice([rng.uniform(-1.5, 7.5), float(rng.randint(-1, 7)), rng.randint(-2, 14) / 2.0])
        args[0] = _f(w)
        out = mem.alloc(12, fill=0)
        args[1], args[2], args[3] = out, out + 4, out + 8
