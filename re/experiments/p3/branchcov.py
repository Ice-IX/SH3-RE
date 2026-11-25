r"""branchcov.py LOG --new OUR\Kernel.dll [--orig COPY] FUNC... [--all] [--ctx N]: per-jcc coverage of the
differential-emulation evidence runs recorded by sitecustomize.py (same directory) into LOG.

For each function (original address or decorated symbol) both sides are disassembled over their extents (the
original's from the re/progress reports, ours from our link map) and every conditional jump is classified by the
edges the runs executed: both directions, only taken, only fall-through, never reached.  A one-sided jcc whose test
reads an argument or a member is an input the evidence never varied (the K3 ComputeNormals lesson: a bool tested
the wrong way passes when every case has it true).  Prints the one-sided jccs with N instructions of context
(--all: every jcc).  The original is read only from a copy, as data.
"""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import argparse
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
IMAGE = os.environ.get('BRANCHCOV_IMAGE', 'kernel')     # P3 copy: any image
import emucheck as E  # noqa: E402


def load_edges(spec):
    import glob
    edges = {'orig': set(), 'new': set()}
    paths = [p for s in spec.split(',') for p in sorted(glob.glob(s))]
    for line in (ln for p in paths for ln in open(p)):
        line = line.strip()
        if not line:
            continue
        d = json.loads(line)
        for k in edges:
            edges[k].update(tuple(e) for e in d['edges'].get(k, ()))
    return edges


def jccs(side, va, end):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = side.pe.read(va, end - va) or b''
    ins = list(md.disasm(code, va))
    out = []
    for i, x in enumerate(ins):
        if x.mnemonic.startswith('j') and x.mnemonic != 'jmp' and x.op_str.startswith('0x'):
            out.append((i, x, int(x.op_str, 16)))
    return ins, out


def classify(edges, x, tgt):
    e = x.address + x.size
    t, f = (e, tgt) in edges, (e, e) in edges
    return {(True, True): 'both', (True, False): 'taken', (False, True): 'fall', (False, False): 'none'}[(t, f)]


def report(side, label, va, end, edges, ctx, show_all, out):
    ins, js = jccs(side, va, end)
    counts = {'both': 0, 'taken': 0, 'fall': 0, 'none': 0}
    lines = []
    for i, x, tgt in js:
        c = classify(edges, x, tgt)
        counts[c] += 1
        if show_all or c != 'both':
            pre = ins[max(0, i - ctx):i]
            lines.append('    %-5s %08x %s %s   <- %s' % (c, x.address, x.mnemonic, x.op_str,
                                                          ' ; '.join('%s %s' % (p.mnemonic, p.op_str) for p in pre)))
    out.append('  %s %08x..%08x: %d jcc: %d both, %d only taken, %d only fall-through, %d not reached' % (
        label, va, end, len(js), counts['both'], counts['taken'], counts['fall'], counts['none']))
    out.extend(lines)
    return counts


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('funcs', nargs='+')
    ap.add_argument('--new', required=True)
    ap.add_argument('--orig', default=None)
    ap.add_argument('--ctx', type=int, default=3)
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--json', default=None)
    a = ap.parse_args(argv)
    src = a.orig
    tmp = tempfile.mkdtemp(prefix='branchcov_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image=IMAGE)
        new = E.Side('new', a.new, map_path=os.path.splitext(a.new)[0] + '.map')
        edges = load_edges(a.log)
        res = {}
        for f in a.funcs:
            if '=' in f:        # ORIGVA=NEWVA (unannotated code)
                ova, nva = (int(x, 16) for x in f.split('='))
                sym, status = f, None
            else:
                ova, nva, sym, status = E.find_function(f, orig, new, IMAGE)
            out = ['%s (%s)' % (sym, status)]
            co = report(orig, 'original', ova, orig.extent(ova), edges['orig'], a.ctx, a.all, out)
            cn = report(new, 'ours    ', nva, new.extent(nva), edges['new'], a.ctx, a.all, out)
            res['%08x' % ova] = {'symbol': sym, 'original': co, 'ours': cn}
            print('\n'.join(out))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
