"""regwatch.py REG LO HI (ec.py's arguments): an ec.py run that prints, for code executed in [LO, HI) of either
image, every instruction after which register REG changed (old -> new value, eip).  (P8 debugging aid)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import ec  # noqa: E402


def main(argv):
    reg = argv[0].upper()
    lo, hi = int(argv[1], 16), int(argv[2], 16)
    import unicorn as U
    from unicorn import x86_const as X
    rid = getattr(X, 'UC_X86_REG_' + reg)
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        st = {'prev': None, 'val': None, 'n': 0}

        def cb(uc, addr, size, data):
            v = uc.reg_read(rid)
            if st['val'] is not None and v != st['val'] and st['n'] < 300:
                st['n'] += 1
                print('    %s %08x -> %08x after %08x (run from %08x)' % (reg, st['val'], v, st['prev'], begin))
            st['val'], st['prev'] = v, addr
        self.hook_add(U.UC_HOOK_CODE, cb, None, lo, hi)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start
    return ec.main(argv[3:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
