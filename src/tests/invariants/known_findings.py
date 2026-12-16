r"""known_findings.py: a recorded finding of an emulator differential (a difference from 1.4b whose fix is the user's
decision) that runs and prints without failing the suite, matched narrowly (round 3).

A case's `known_finding` = {'id': 'NAME: question', 'fix': FIX}: FIX(ra, rb) -> our side's result with exactly the
finding's difference replaced by the original's values (or None: not the finding).  When an input differs, the
comparison runs once more with that result: no difference left -> the input is the finding (counted in HITS, not
as different); anything else left -> different, as before (the finding changed, or another difference came in).
"""
import struct

HITS = []           # (the first difference of each input that was the finding: the evidence printed)


def wrap(compare, finding):
    """emucheck.compare that accepts exactly `finding`'s difference"""
    def cmp(t, ra, rb, ret_kind, ftol):
        diffs, n = compare(t, ra, rb, ret_kind, ftol)
        if diffs:
            rb2 = finding['fix'](ra, rb)
            if rb2 is not None and not compare(t, ra, rb2, ret_kind, ftol)[0]:
                HITS.append(' | '.join(diffs)[:400])
                return [], n
        return diffs, n
    return cmp


def _dword(w, a):
    if all(a + i in w for i in range(4)):
        return w[a] | w[a + 1] << 8 | w[a + 2] << 16 | w[a + 3] << 24
    return None


def _ordered(u):
    return u if u < 0x80000000 else 0x80000000 - u


def _f(u):
    return struct.unpack('<f', struct.pack('<I', u))[0]


def float_ulps(arg, stride, offsets, count, ulps, abs_tol):
    """FIX: our float writes at arg + stride * j + o (o in offsets, j < count; arg: the stack argument number)
    that differ from the original's by at most `ulps` units in the last place and at most abs_tol take the
    original's value"""
    def fix(ra, rb):
        base = rb['inputs'][1][arg]
        wa, wb = ra['writes'], dict(rb['writes'])
        hit = False
        for j in range(count):
            for o in offsets:
                a = base + stride * j + o
                x, y = _dword(wa, a), _dword(wb, a)
                if x is None or y is None or x == y:
                    continue
                if abs(_ordered(x) - _ordered(y)) > ulps or abs(_f(x) - _f(y)) > abs_tol:
                    return None
                for i in range(4):
                    wb[a + i] = wa[a + i]
                hit = True
        return dict(rb, writes=wb) if hit else None
    return fix


def call_arg(callee_part, index, original, ours):
    """FIX: our calls of `callee_part` whose argument `index` is `ours` where the original's call at the same
    place in the call trace passes `original` take the original's value"""
    def fix(ra, rb):
        calls, hit = [], False
        for i, c in enumerate(rb['calls']):
            o = ra['calls'][i] if i < len(ra['calls']) else None
            if any(callee_part in n for n in c['callee']) and o is not None and \
                    any(callee_part in n for n in o['callee']) and len(c['args']) > index and \
                    len(o['args']) > index and c['args'][index] == ours and o['args'][index] == original:
                c = dict(c, args=list(c['args'][:index]) + [original] + list(c['args'][index + 1:]))
                hit = True
            calls.append(c)
        return dict(rb, calls=calls) if hit else None
    return fix
