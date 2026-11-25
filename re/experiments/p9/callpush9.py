r"""callpush9.py FUNC... [--new OUR\SH3Sim.act]: the stack-argument bytes each call site of FUNC pushes, on
both sides (the original, a copy read as data, and our build), to check every call's argument count against
the original's paired site and, for a direct call into the image, against the callee's own `ret n`
(coordinator 2026-11-25: a view class with one argument too few passed an emulation whose stub popped the
view's count).  Static and linear: from each call back to the previous call / jump target, `push` = +4,
`pop` = -4, `sub esp, n` = +n, `add esp, n` = -n; a jump target met while bytes are pending is marked
`split` (read that site by hand); the `add esp, n` right after a call is its cleanup (cdecl).  Calls are
listed in address order with the callee named (direct: our map / the original's reports; indirect: the
operand), then paired in order per callee name and the differing pairs printed.  (P9c, docs/dll-rebuild/P9.md)
Environment: H9_NEW as h9.py."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
if '--new' in sys.argv:
    os.environ['H9_NEW'] = sys.argv[sys.argv.index('--new') + 1]
import h9  # noqa: E402
import capstone  # noqa: E402


def ret_pop(side, va):
    """The `ret n` of the function at va (the first ret in its extent), None if unknown."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    try:
        end = side.extent(va)
    except Exception:   # noqa: BLE001
        return None
    for ins in md.disasm(side.pe.read(va, end - va) or b'', va):
        if ins.mnemonic == 'ret':
            return int(ins.op_str, 0) if ins.op_str else 0
    return None


def name_of(side, v):
    try:
        n = side.identity(v)
    except Exception:   # noqa: BLE001
        n = None
    if n:
        return sorted(x.lstrip('~') for x in n)[0]
    return 'va:%08x' % v


def sites(side, va):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    end = side.extent(va)
    ins = list(md.disasm(side.pe.read(va, end - va) or b'', va))
    targets = set()
    for x in ins:
        if x.mnemonic.startswith('j') and x.op_str.startswith('0x'):
            t = int(x.op_str, 16)
            if va <= t < end:
                targets.add(t)
    out = []
    pend, split = 0, False
    for i, x in enumerate(ins):
        if x.address in targets and pend:
            split = True
        m, op = x.mnemonic, x.op_str
        if m == 'push':
            pend += 4
        elif m == 'pop':
            pend -= 4
        elif m == 'sub' and op.startswith('esp, '):
            pend += int(op.split(', ')[1], 0)
        elif m == 'add' and op.startswith('esp, '):
            if not (i and ins[i - 1].mnemonic == 'call'):      # (a call's own cleanup: counted as `clean`)
                pend -= int(op.split(', ')[1], 0)
        elif m == 'call':
            nxt = ins[i + 1] if i + 1 < len(ins) else None
            clean = int(nxt.op_str.split(', ')[1], 0) if nxt is not None and nxt.mnemonic == 'add' and \
                nxt.op_str.startswith('esp, ') else 0
            if op.startswith('0x'):
                t = int(op, 16)
                callee, rp = name_of(side, t), ret_pop(side, t)
            elif 'ptr [0x' in op and op.endswith(']') and '+' not in op:
                slot = int(op.split('[')[1].rstrip(']'), 16)
                callee, rp = (side.pe.iat.get(slot) or 'slot:%08x' % slot), None
            else:
                callee, rp = 'ind:' + op.split('[')[-1].rstrip(']') if '[' in op else 'reg:' + op, None
            out.append(dict(at=x.address - va, callee=callee, pushed=pend, clean=clean, ret=rp, split=split))
            pend, split = 0, False
        elif m in ('ret', 'jmp'):
            pend, split = 0, False
    return out


def norm(n):
    import re
    n = re.sub(r'^ind:\w+ \+ ', 'ind:+', n)
    return re.sub(r'^ind:\w+$', 'ind:+0', n)


def main(argv):
    funcs = [a for i, a in enumerate(argv) if not a.startswith('--') and (i == 0 or argv[i - 1] != '--new')]
    orig, new = h9.sides()
    bad = 0
    for f in funcs:
        ova, nva = h9.addrs(f)
        so, sn = sites(orig, ova), sites(new, nva)
        print('== %s  original %08x (%d calls)  ours %08x (%d calls)' % (f, ova, len(so), nva, len(sn)))
        for s in so + sn:
            if s['ret'] is not None and s['clean'] == 0 and s['ret'] != s['pushed'] and not s['split']:
                print('  RET MISMATCH %s +%#x %s pushed %d, callee ret %d' % ('orig' if s in so else 'ours',
                                                                            s['at'], s['callee'], s['pushed'],
                                                                            s['ret']))
                bad += 1
        bykey = {}
        for side, lst in (('o', so), ('n', sn)):
            for s in lst:
                bykey.setdefault(norm(s['callee']), {'o': [], 'n': []})[side].append(s)
        for k, d in sorted(bykey.items()):
            pa = [(s['pushed'] - s['clean'], s['split']) for s in d['o']]
            pb = [(s['pushed'] - s['clean'], s['split']) for s in d['n']]
            va_ = [p for p, _ in pa]
            vb_ = [p for p, _ in pb]
            flag = 'ok' if sorted(va_) == sorted(vb_) else 'DIFF'
            if flag == 'DIFF':
                bad += 1
            sp = ' (split site: read by hand)' if any(s for _, s in pa + pb) else ''
            print('  %-4s %-70s orig %s ours %s%s' % (flag, k[:70], va_, vb_, sp))
    print('%d differing' % bad)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
