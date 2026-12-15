# k3emu --gen: a NUL-terminated random string at 0x34000000 (K3)
import random


def pages(seed, case):
    rng = random.Random(seed * 4241 + case)
    n = rng.randint(0, 40)
    pool = [10, 32, 32] + list(range(0x21, 0x80)) + [0x7f, 0x80, 0x9f, 0xff, 1, 9, 0x30, 0x35, 0x39, 0x75, 0x7e]
    s = bytes(rng.choice(pool) for _ in range(n)) + b'\0'
    return {0x34000000: s + bytes(0x1000 - len(s))}
