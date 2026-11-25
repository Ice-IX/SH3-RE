"""p4emu harness: EnvDate members (EnvSim SetZone 0x10007380, MoveToLongitude 0x10007440, JulianDay 0x10007530,
DaysInMonth, GetTime): ecx = an EnvDate with a real date / time (years 1900..2100 incl. century and leap years,
months 1..12, days 1..31, hours 0..23, minutes / seconds 0..59, zone -12..12), the argument a zone -14..14
(SetZone) or a longitude in radians -3.3..3.3 (MoveToLongitude)."""
import random
import struct


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 3331 + case)
    d = mem.alloc(0x1c)
    regs['ecx'] = d
    year = rng.choice([1900, 2000, 2100, 1940, 1944, 1943, rng.randint(1800, 2200), 1582, 1582, 1500, 1000])
    month = 10 if year == 1582 and rng.random() < 0.7 else rng.randint(1, 12)       # the Gregorian switch
    mem.i(d, year, month, rng.randint(1, 31), rng.randint(0, 23), rng.randint(0, 59),
          rng.randint(0, 59), rng.randint(-12, 12))
    if opts.get('arg') == 'zone':
        args[0] = rng.randint(-14, 14) & 0xffffffff
    elif opts.get('arg') == 'lon':
        args[0] = struct.unpack('<I', struct.pack('<f', rng.uniform(-3.3, 3.3)))[0]
