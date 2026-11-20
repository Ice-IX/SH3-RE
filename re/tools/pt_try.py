"""Try source variants of a Particles.act TU in a scratch copy of the tree and score functions.

Usage: pt_try.py [--tu Particles/FastParticleGenerator.cpp] [--sub REL|||OLD|||NEW ...]
                 [--re REL|||PATTERN|||REPL ...] [--subfile F] [--flags "/O2 ..."]
                 [--fn SYM@ADDR ...] [--show SYM@ADDR] [--order]
  --sub    exact text replacement (must occur exactly once); \\n in OLD/NEW means newline
  --re     regex replacement (all occurrences)
  --subfile a file of blocks: a line '@@@ REL', then OLD, a line '===', then NEW, a line '@@@'
  --fn     score SYM (substring of the decorated name) against ADDR: number of instruction
           lines that differ (jump/call targets ignored); default: all functions with an
           annotation in the TU (bound by sh3match)
  --show   print the aligned diff of one function (mt_cmp style)
  --order  print the emission order of the compiled object
"""
import argparse
import difflib
import io
import os
import re
import shutil
import sys
import tempfile
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
import mt_cmp  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
DIRS = ['Kernel', 'property', 'Utils', 'Particles']
IMAGE = r'E:\SH3\vanilla\steam\Particles.act'


def norm(t):
    t = re.sub(r'([jJ]\w+|call) \+0x[0-9a-f]+', r'\1 +X', t)
    return t


_STARTS = []


def score(code, relocs, img, addr):
    """How close compiled `code` is to the original function at addr (relocated fields masked;
    the original ends at the next pt_funcs start, int3 padding stripped)."""
    masked = set()
    for r in relocs:
        masked.update(range(r.offset, r.offset + 4))
    orig = sh3match.read_upto(img, addr, len(code) + 64)
    import pt_funcs
    global _STARTS
    if not _STARTS:
        _STARTS = sorted(pt_funcs.starts(IMAGE)) + [0x10009a16]
    nxt = min(x for x in _STARTS if x > addr)
    orig = orig[:nxt - addr]
    while orig and orig[-1] == 0xcc:
        orig = orig[:-1]
    import struct
    omask = set()
    for i in range(len(orig) - 3):
        v = struct.unpack_from('<I', orig, i)[0]
        if img.base + 0x1000 <= v < img.base + 0x10000:
            omask.update(range(i, i + 4))
    A = [norm(t) for _, t in mt_cmp.listing(code, 0x1000000, masked)]
    B = [norm(t) for _, t in mt_cmp.listing(orig, 0x2000000, omask)]
    # cut the original at its end: first int3 run after len(A) instructions or so
    sm = difflib.SequenceMatcher(None, A, B, autojunk=False)
    d = 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'equal':
            d += max(i2 - i1, j2 - j1)
    # trailing original instructions beyond the matched part are padding or the next function
    return d, len(A)


def apply(root, subs, regs, subfile):
    """Apply the edits to the scratch tree at root: subfile blocks ('@@@ path' / old / '===' / new),
    then the literal (subs) and regex (regs) substitutions; each old text must occur once."""
    if subfile:
        blocks = open(subfile, encoding='latin1').read().split('@@@ ')[1:]
        for b in blocks:
            head, body = b.split('\n', 1)
            body = body.rsplit('\n@@@', 1)[0]
            old, new = body.split('\n===\n', 1)
            p = os.path.join(root, head.strip())
            txt = open(p, encoding='latin1').read()
            if txt.count(old) != 1:
                raise SystemExit('%s: %d occurrences of %r' % (head, txt.count(old), old[:80]))
            open(p, 'w', encoding='latin1').write(txt.replace(old, new))

    for s in subs:
        rel, old, new = s.split('|||', 2)
        old = old.replace('\\n', '\n')
        new = new.replace('\\n', '\n')
        p = os.path.join(root, rel)
        txt = open(p, encoding='latin1').read()
        if txt.count(old) != 1:
            raise SystemExit('%s: %d occurrences of %r' % (rel, txt.count(old), old))
        open(p, 'w', encoding='latin1').write(txt.replace(old, new))
    for s in regs:
        rel, pat, new = s.split('|||', 2)
        p = os.path.join(root, rel)
        txt = open(p, encoding='latin1').read()
        txt2, n = re.subn(pat, new.replace('\\n', '\n'), txt)
        if not n:
            raise SystemExit('%s: no match for %r' % (rel, pat))
        open(p, 'w', encoding='latin1').write(txt2)

def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--tu', default='Particles/FastParticleGenerator.cpp')
    ap.add_argument('--sub', action='append', default=[])
    ap.add_argument('--re', action='append', default=[])
    ap.add_argument('--subfile')
    ap.add_argument('--flags')
    ap.add_argument('--fn', action='append', default=[])
    ap.add_argument('--show')
    ap.add_argument('--context', type=int, default=3)
    ap.add_argument('--order', action='store_true')
    ap.add_argument('--keep', action='store_true')
    a = ap.parse_args(argv)
    tmp = tempfile.mkdtemp(prefix='pt_try_')
    try:
        root = os.path.join(tmp, 'silenthunter_root', 'silenthunter3', 'src')
        for d in DIRS:
            shutil.copytree(os.path.join(SRC, d), os.path.join(root, d))
        apply(root, a.sub, a.re, a.subfile)
        cpp = os.path.join(root, a.tu.replace('/', os.sep))
        proj, cfg = sh3match.find_build_json(cpp)
        if a.flags:
            cfg['flags'] = a.flags
        obj = os.path.join(tmp, 'o.obj')
        sh3match.compile_tu(cpp, proj, cfg, obj)
        co = CoffObject.load(obj)
        funcs = sh3match.compiled_functions(co)
        img = Image(IMAGE)
        if a.order:
            for n, sec in funcs:
                print('%5d %s' % (len(sec.data), n))
        targets = a.fn
        if a.show:
            sym, addr = a.show.rsplit('@', 1)
            sym = sym.strip()
            for n, sec in funcs:
                if sym in n:
                    break
            else:
                raise SystemExit('no %s' % sym)
            # reuse mt_cmp's printer on the compiled obj
            mt_cmp_main_obj(n, sec, img, int(addr, 16), a.context)
        tot = 0
        for t in targets:
            sym, addr = t.rsplit('@', 1)
            c = [(n, s) for n, s in funcs if sym in n]
            if not c:
                print('%-60s missing' % sym)
                continue
            n, sec = c[0]
            d, ln = score(sec.data, sec.relocs, img, int(addr, 16))
            tot += d
            print('%5d/%5d  %s @%s %s' % (d, ln, sym, addr, '' if d else 'SAME'))
        if len(targets) > 1:
            print('total %d' % tot)
        if a.keep:
            print('kept', tmp)
    finally:
        if not a.keep:
            shutil.rmtree(tmp, ignore_errors=True)


def mt_cmp_main_obj(name, sec, img, addr, context):
    """mt_cmp.py's aligned diff for an already compiled COMDAT section against the original at addr."""
    import struct
    code = sec.data
    masked = set()
    for r in sec.relocs:
        masked.update(range(r.offset, r.offset + 4))
    orig = sh3match.read_upto(img, addr, len(code) + 64)
    omask = set()
    for i in range(len(orig) - 3):
        v = struct.unpack_from('<I', orig, i)[0]
        if img.base + 0x1000 <= v < img.base + 0x10000:
            omask.update(range(i, i + 4))
    mine = mt_cmp.listing(code, 0x1000000, masked)
    theirs = mt_cmp.listing(orig[:len(code) + 64], 0x2000000, omask)
    A = [norm(t) for _, t in mine]
    B = [norm(t) for _, t in theirs]
    sm = difflib.SequenceMatcher(None, A, B, autojunk=False)
    print('%s: %d vs %d instructions, ratio %.3f' % (name, len(A), len(B), sm.ratio()))
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            if i2 - i1 > 2 * context:
                for k in range(i1, i1 + context):
                    print('  %04x %-44s %04x %s' % (mine[k][0], mine[k][1], theirs[j1 + k - i1][0], theirs[j1 + k - i1][1]))
                print('  ...')
                for k in range(i2 - context, i2):
                    print('  %04x %-44s %04x %s' % (mine[k][0], mine[k][1], theirs[j1 + k - i1][0], theirs[j1 + k - i1][1]))
            else:
                for k in range(i1, i2):
                    print('  %04x %-44s %04x %s' % (mine[k][0], mine[k][1], theirs[j1 + k - i1][0], theirs[j1 + k - i1][1]))
            continue
        n = max(i2 - i1, j2 - j1)
        for k in range(n):
            l = '%04x %-44s' % (mine[i1 + k][0], mine[i1 + k][1]) if i1 + k < i2 else ' ' * 49
            r = '%04x %s' % (theirs[j1 + k][0], theirs[j1 + k][1]) if j1 + k < j2 else ''
            print('! %s %s' % (l, r))


if __name__ == '__main__':
    main(sys.argv[1:])
