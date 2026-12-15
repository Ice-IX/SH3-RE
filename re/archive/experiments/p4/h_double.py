"""p4emu harness: functions taking leading double arguments (EnvSim's astronomy helpers): --hopt n=K doubles,
each uniform in [lo, hi] (--hopt lo=, hi=), with the interval ends and a few round values mixed in; the
arguments after them keep emucheck's generated values."""
import random
import struct


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 1777 + case)
    n = int(opts.get('n', 1))
    lo, hi = float(opts.get('lo', -1)), float(opts.get('hi', 1))
    extra = [float(x) for x in opts.get('pts', '').split('/') if x]
    for k in range(n):
        v = rng.choice(extra) if extra and rng.random() < 0.2 else rng.uniform(lo, hi)
        a, b = struct.unpack('<II', struct.pack('<d', v))
        args[2 * k], args[2 * k + 1] = a, b
