"""call_seq.py BEFORE AFTER [--image NAME ...]: for every function V1 reports as changed, the sequence of its call
targets before and after (direct calls and calls through an import, including an import address loaded into a
register or a frame slot first; an indirect call through a vftable or another pointer is listed as `indirect`).

A change that only moves registers, caches an import address or reorders independent stores leaves the sequence
equal.  Prints SAME / DIFF per function; exit status 1 on any DIFF.  (A proof aid next to V1, not a replacement for
reading the change.)
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone  # noqa: E402
import v1_compare as v  # noqa: E402


def calls(img, md, s, e):
    seq, regs = [], {}
    for m, h, toks in v.normalise(img, md, s, e, True):
        t = [x for x in toks if x != 'line']
        if m == 'mov' and t and t[0].startswith('__imp_'):
            regs[h[:4]] = t[0]          # mov reg, [__imp_X]: remember by the instruction's opcode/modrm bytes
            seq_mark = t[0]
            regs['last'] = seq_mark
            continue
        if m == 'call':
            if t and not t[0].startswith('L+'):
                seq.append(t[0].replace('IMM:', '').split('|')[0])
            elif len(h) <= 6 and 'last' in regs:            # call reg / call [esp+x] after an import load
                seq.append(regs['last'])
            else:
                seq.append('indirect')
    return seq


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('before')
    ap.add_argument('after')
    ap.add_argument('--image', action='append')
    a = ap.parse_args()
    names = a.image or sorted(f for f in os.listdir(a.before) if f.lower().endswith(v.IMAGE_EXT)
                              and os.path.exists(os.path.join(a.after, f)))
    bad = 0
    for n in names:
        r = v.compare_image(os.path.join(a.before, n), os.path.join(a.after, n), True)
        if not r['changed']:
            continue
        A, B = v.Image(os.path.join(a.before, n)), v.Image(os.path.join(a.after, n))
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        ta, tb = {}, {}
        for img, t in ((A, ta), (B, tb)):
            for fn, o, s, e in v.function_bounds(img):
                t.setdefault(fn, (s, e))
        for c in r['changed']:
            f = c['name']
            if f not in ta or f not in tb:
                print('----  %s %s (not a function: %s)' % (n, f, f))
                continue
            sa, sb = calls(A, md, *ta[f]), calls(B, md, *tb[f])
            ok = sa == sb
            bad += not ok
            print('%s  %s %s  (%d calls)' % ('SAME' if ok else 'DIFF', n, f, len(sa)))
            if not ok:
                print('      before: %s\n      after:  %s' % (sa, sb))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
