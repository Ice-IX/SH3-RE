"""rtrace.py ADDR[,ADDR...] (ec.py's arguments): an ec.py run that prints the registers each time execution
reaches one of the given addresses (either image) - to see what a followed callee receives.  (P8 debugging aid)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import ec  # noqa: E402


def main(argv):
    addrs = [int(a, 16) for a in argv[0].split(',')]
    import unicorn as U
    from unicorn import x86_const as X
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        def cb(uc, addr, size, data):
            r = {n: uc.reg_read(getattr(X, 'UC_X86_REG_' + n.upper())) for n in
                 ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp', 'esp')}
            print('    at %08x (run from %08x): %s' % (addr, begin, ' '.join('%s=%08x' % kv for kv in r.items())))
        for a in addrs:
            self.hook_add(U.UC_HOOK_CODE, cb, None, a, a)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start
    return ec.main(argv[1:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
