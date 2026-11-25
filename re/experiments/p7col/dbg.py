"""dbg.py (ec.py's arguments) [--dbg-case N]: an ec.py run that, for each DIFFERENT case (or only case N), prints
both sides' outcome and call trace (callee, args, ecx) to find out whether a difference is the code's or the
harness's."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import emucheck as E  # noqa: E402
import ec  # noqa: E402


def _trace_faults():
    """print the eip of every emulation that stops with a unicorn error (which instruction faulted)"""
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
    while '--followmap' in argv:
        i = argv.index('--followmap')
        o, s = argv[i + 1].split('=', 1)
        new_ = argv[argv.index('--new') + 1]
        argv = argv[:i] + ['--follow', '%s=%08x' % (o, ec.map_addr(new_, s))] + argv[i + 2:]
    want = None
    if '--dbg-case' in argv:
        i = argv.index('--dbg-case')
        want = int(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    new = argv[argv.index('--new') + 1]
    while '--mapname' in argv:
        i = argv.index('--mapname')
        n, v = argv[i + 1].split('=', 1)
        o, s = v.split(',', 1)
        argv = argv[:i] + ['--name', '%s=%s,%08x' % (n, o, ec.map_addr(new, s))] + argv[i + 2:]
    if '--image' not in argv:
        argv += ['--image', 'sh3collisions']
    if '--dlls' not in argv:
        argv += ['--dlls', os.path.join(os.path.dirname(os.path.abspath(new)), 'deps')]
    argv += ec.pair_args(new)
    real = E.compare
    count = [0]

    def compare(t, ra, rb, kind, ftol):
        d, n = real(t, ra, rb, kind, ftol)
        case = count[0]
        count[0] += 1
        if (want is None and d) or want == case:
            print('---- case %d: %s' % (case, d))
            for lab, r in (('orig', ra), ('new', rb)):
                print('  %s outcome %s ret %s' % (lab, r.get('outcome'), r.get('ret')))
                for c in r['calls'][:40]:
                    print('    %-50s args %s ecx %s' % (sorted(c['callee'])[0][:50],
                          ' '.join('%08x' % x for x in c['args'][:6]), '%08x' % c['ecx'] if 'ecx' in c else '-'))
        return d, n
    E.compare = compare
    return E.main(argv)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
