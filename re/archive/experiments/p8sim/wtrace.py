"""wtrace.py LO HI (ec.py's arguments): an ec.py run that prints the eip (and the side: the image it runs in)
of every write into [LO, HI) - to find which instruction stores to a surprising address.  (P8 debugging aid)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import ec  # noqa: E402


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    import unicorn as U
    from unicorn import x86_const as X
    real = U.Uc.emu_start
    seen = []

    def emu_start(self, begin, until, timeout=0, count=0):
        def cb(uc, access, addr, size, value, data):
            e = uc.reg_read(X.UC_X86_REG_EIP)
            if len(seen) < 200:
                seen.append(e)
                print('    write %08x size %d value %08x at eip %08x (run from %08x)' % (addr, size, value & 0xffffffff,
                                                                               e, begin))
        self.hook_add(U.UC_HOOK_MEM_WRITE, cb, None, lo, hi)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start
    return ec.main(argv[2:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
