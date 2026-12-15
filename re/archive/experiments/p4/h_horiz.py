"""p4emu harness (P4b): EnvSim's horizontal-coordinate helpers with realistic astronomy inputs.
--hopt fn=horiz  HorizontalCoords(double T, float lon, float lat, double ra, double dec, float *az, float *alt):
                 T in [-1.5, 1.5] centuries, lon in [-pi, pi], lat in [-1.55, 1.55], ra in [-pi, pi],
                 dec in [-0.5, 0.5] (both signs of every term; az / alt pointers keep the generated values).
--hopt fn=lonlat (StarPositions / SunHorizontal / MoonHorizontal): float lon, float lat as the first two args."""
import math
import random
import struct


def _d(args, k, v):
    args[k], args[k + 1] = struct.unpack('<II', struct.pack('<d', v))


def _f(args, k, v):
    args[k] = struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 7919 + case)
    fn = opts.get('fn', 'horiz')
    if fn == 'horiz':
        _d(args, 0, rng.choice([0.0, -0.6, 0.43]) if rng.random() < 0.1 else rng.uniform(-1.5, 1.5))
        _f(args, 2, rng.uniform(-math.pi, math.pi))
        _f(args, 3, rng.uniform(-1.55, 1.55))
        _d(args, 4, rng.uniform(-math.pi, math.pi))
        _d(args, 6, rng.uniform(-0.5, 0.5))
    elif fn == 'lonlat':
        _f(args, 0, rng.uniform(-math.pi, math.pi))
        _f(args, 1, rng.uniform(-1.55, 1.55))
