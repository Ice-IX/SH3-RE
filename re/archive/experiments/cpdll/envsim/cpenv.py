r"""cpenv.py [--skip-read SIDE:WHAT ...] [--follow-side SIDE:WHAT ...] P4EMU-ARGS: experiments/p4/p4emu.py (and through it
re/tools/emucheck.py) for N3's EnvSim community-patch evidence (docs/community-patches/N3.md), with two additions
that act on ONE side only.  SIDE is `orig` (the original / GWX's / H.sie's EnvSim.act) or `new` (our build).
WHAT is LO-HI (hex addresses, HI exclusive) or a symbol of that side (our map / the --name pairs) with an
optional :NBYTES (default 4).

--skip-read SIDE:WHAT   the input reads of SIDE in WHAT are left out of the read comparison.  Used for the
                        gates only: GWX's fixed sh3.exe addresses (the selector bytes 0x63cf14 / 0x63cf15, the
                        0x63c000 constants, g_sunDirection 0x541cec, g_pSim 0x554a88) on the original side, and
                        our gate (g_cpEnvSim), our band constants and the harness's CPPluginOptions block on our
                        side.  Their VALUES are set equal by the harness (N3.md); every other read, every
                        write and the call trace are compared unchanged.
--set-side SIDE:NAME[+OFF]=VALUE[:SIZE]  initial image data of SIDE only (our gate g_cpEnvSim, our states;
                        GWX's states in its .text / .patch are named with --name and set with --set when
                        both sides have them)
--follow-side SIDE:WHAT a code range executed for real on SIDE only: GWX's caves (reached by jmp, outside the
                        hooked function) on the original side, our CPEnvSim helpers on ours (emucheck's
                        --follow needs a pair).  Calls made inside are recorded / stubbed / followed as usual.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'p4'))
import p4emu  # noqa: E402

E = p4emu.E
SKIP = {'original': [], 'new': []}
FOLLOW = {'original': [], 'new': []}
LABEL = {'orig': 'original', 'new': 'new'}


def _resolve(side, what):
    if '-' in what and ':' not in what:
        lo, hi = (int(x, 16) for x in what.split('-'))
        return lo, hi
    name, _, n = what.partition(':')
    if name not in side.by_name:
        raise SystemExit('cpenv: %s not known on the %s side' % (name, side.label))
    va = side.by_name[name]
    if n == 'code':
        return va, side.extent(va)
    return va, va + int(n or '4', 0)


_inner = E.emulate
SETS = {'original': [], 'new': []}      # --set-side SIDE:NAME[+OFF]=VALUE:SIZE (image data of one side only)


def _apply_sets(side):
    if getattr(side, '_cpenv_set', False):
        return
    side._cpenv_set = True
    buf = bytearray(side.image_bytes)
    for spec in SETS[side.label]:
        lhs, _, rhs = spec.partition('=')
        name, _, off = lhs.partition('+')
        val, _, size = rhs.partition(':')
        if name not in side.by_name:
            raise SystemExit('cpenv: --set-side %s: not known on the %s side' % (name, side.label))
        o = side.by_name[name] + int(off or '0', 0) - side.lo
        n = int(size or '4', 0)
        buf[o:o + n] = (int(val, 0) & ((1 << (8 * n)) - 1)).to_bytes(n, 'little')
    side.image_bytes = bytes(buf)


CUR = {'key': None}


def _install_imp_overlays():
    """GWX's fixed sh3.exe block 0x63C000-0x63FFFF lies inside emucheck's pre-mapped fake-import range
    (IMP_BASE 0x00600000-0x006FFFFF), where the harness overlays (generated memory only) never land: the
    harness's bytes for that range are written at the start of each emulation instead.  Import stubs are
    identified by address, not by their bytes, so the writes change no call."""
    import unicorn as U
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        if not getattr(self, '_cpenv_imp', False):
            self._cpenv_imp = True
            ovl = p4emu.HARNESS['ovl'].get(CUR['key']) or {}
            for addr, data in ovl.items():
                if E.IMP_BASE <= addr < E.IMP_BASE + E.IMP_SIZE:
                    self.mem_write(addr, data)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start


_install_imp_overlays()


def _emulate(side, *a, **kw):
    lab = side.label
    _apply_sets(side)
    if len(a) >= 6:
        CUR['key'] = (a[4], a[5])           # (seed, case): emulate(side, fn_va, fn_end, regs, args, seed, case, ..)
    skip = [_resolve(side, w) for w in SKIP[lab]]
    follow = [_resolve(side, w) for w in FOLLOW[lab]]
    old_skip = E.READ_SKIP
    old_follow = list(E.FOLLOW_RANGES.get(lab, []))
    E.READ_SKIP = list(old_skip) + skip
    if follow:
        E.FOLLOW_RANGES[lab] = old_follow + follow
    try:
        return _inner(side, *a, **kw)
    finally:
        E.READ_SKIP = old_skip
        if follow:
            E.FOLLOW_RANGES[lab] = old_follow


E.emulate = _emulate


def main(argv):
    rest = []
    i = 0
    while i < len(argv):
        if argv[i] in ('--skip-read', '--follow-side', '--set-side'):
            s, _, what = argv[i + 1].partition(':')
            {'--skip-read': SKIP, '--follow-side': FOLLOW, '--set-side': SETS}[argv[i]][LABEL[s]].append(what)
            i += 2
            continue
        rest.append(argv[i])
        i += 1
    return p4emu.main(rest)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
