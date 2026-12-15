"""dbg.py (ec.py's arguments) [--dbg-case N]: an ec.py run (all of ec.py's options) that, for each DIFFERENT
case (or only case N), prints both sides' outcome and call trace (callee, args, ecx), and the eip of every
emulation that stops with a unicorn error, to find out whether a difference is the code's or the harness's.
(copied from p7col/dbg.py for P8, now a thin layer over p8sim/ec.py)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import emucheck as E  # noqa: E402
import ec  # noqa: E402


def _trace_faults():
    import unicorn as U
    from unicorn import x86_const as X
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        try:
            return real(self, begin, until, timeout, count)
        except U.UcError as e:
            print('    [fault at eip 0x%08x: %s]' % (self.reg_read(X.UC_X86_REG_EIP), e))
            raise
    U.Uc.emu_start = emu_start


def main(argv):
    if argv[:1] == ['--argsfile']:
        import json
        argv = json.load(open(argv[1])) + argv[2:]
    _trace_faults()
    want = None
    if '--dbg-case' in argv:
        i = argv.index('--dbg-case')
        want = int(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    real = E.compare
    count = [0]

    def compare(t, ra, rb, kind, ftol):
        d, n = real(t, ra, rb, kind, ftol)
        case = count[0]
        count[0] += 1
        if (want is None and d) or want == case:
            print('---- case %d: %s' % (case, d))
            for lab, r in (('orig', ra), ('new', rb)):
                print('  %s outcome %s eax %08x' % (lab, r.get('outcome'), r['regs']['eax']))
                for c in r['calls'][:40]:
                    print('    %-50s args %s ecx %s' % (sorted(c['callee'])[0][:50],
                          ' '.join('%08x' % x for x in c['args'][:6]), '%08x' % c['ecx'] if 'ecx' in c else '-'))
        return d, n
    E.compare = compare
    return ec.main(argv)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
