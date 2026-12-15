r"""cov.py OUT IMAGE LOG[,LOG...] [--addr A,...] [--json F] [--show] [--ctx N]: branch coverage of every FUNC-EQ record
of IMAGE (re/tools/data/func_eq/<image>.json) in the edge logs of the evidence runs (end-of-stage-1 audit,
EOS1_eosB.md).  LOG: JSON lines of eosB/site/sitecustomize.py (keys "<image>:orig" / "<image>:new") or of
kbool's / p2's recorders (keys "orig" / "new", taken as IMAGE's); globs allowed.

For each record the original's function (its extent: up to the next annotated / named start, stopping at int3
padding) and our copy (the record's symbol in OUT's map) are disassembled and every conditional jump classified:
both directions taken, one way only (taken / fall-through), never reached.  `jecxz` / `loop` count too.  Prints
one line per record (original's counts; ours in brackets) and with --show the one-way / unreached jccs of the
original with N instructions of context.  The original is read from a temporary copy, as data."""
import argparse
import collections
import glob
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402

JCC = {'ja', 'jae', 'jb', 'jbe', 'je', 'jne', 'jg', 'jge', 'jl', 'jle', 'jo', 'jno', 'jp', 'jnp', 'js', 'jns',
       'jecxz', 'jcxz', 'loop', 'loope', 'loopne'}


def load_edges(spec, image):
    out = collections.defaultdict(set)
    for p in (q for s in spec.split(',') for q in sorted(glob.glob(s)) if not q.endswith('.act')):  # (orig copies)
        for line in open(p):
            line = line.strip()
            if not line:
                continue
            d = json.loads(line)
            for k, v in d.get('edges', {}).items():
                if ':' in k:
                    img, side = k.split(':', 1)
                    if img != image:
                        continue
                else:
                    side = k
                out[side].update(tuple(e) for e in v)
    return out


def jccs(side, va, end):
    code = side.pe.read(va, end - va) or b''
    ins = []
    for x in C.MD.disasm(code, va):
        if x.mnemonic == 'int3':
            break
        ins.append(x)
    # switch tables inside the extent (cl places them after the function's code): `jmp [r*4 + T]` /
    # `movzx r, byte [r + T]` with T in the extent; the listing stops at the first one (fork D: the data decoded
    # as code gave phantom jccs, e.g. 26 of cEngAnswer::Answer's "200")
    cut = end
    for x in ins:
        if x.mnemonic in ('jmp', 'movzx', 'mov') and x.operands:
            for op in x.operands:
                if op.type == C.X.X86_OP_MEM and op.mem.index != 0 and va < (op.mem.disp & 0xffffffff) < cut \
                        and (x.mnemonic == 'jmp' or op.size == 1):
                    cut = op.mem.disp & 0xffffffff
    ins = [x for x in ins if x.address < cut]
    js = []
    for i, x in enumerate(ins):
        if x.mnemonic in JCC and x.operands and x.operands[0].type == C.X.X86_OP_IMM:
            js.append((i, x, x.operands[0].imm & 0xffffffff))
    return ins, js


def classify(edges, x, tgt):
    e = x.address + x.size
    t, f = (e, tgt) in edges, (e, e) in edges
    if tgt == e:                      # a jcc to the next instruction: both directions are the same edge
        return 'both' if t else 'none'
    return {(True, True): 'both', (True, False): 'taken', (False, True): 'fall', (False, False): 'none'}[(t, f)]


def count(side, va, end, edges, ctx=0, show=False):
    ins, js = jccs(side, va, end)
    c = collections.Counter()
    lines = []
    for i, x, tgt in js:
        k = classify(edges, x, tgt)
        c[k] += 1
        if show and k != 'both':
            pre = ins[max(0, i - ctx):i]
            lines.append('    %-5s %08x %s %s   <- %s' % (k, x.address, x.mnemonic, x.op_str,
                                                          ' ; '.join('%s %s' % (p.mnemonic, p.op_str) for p in pre)))
    reached = any(va <= b < end for _, b in edges)
    return {'jcc': len(js), 'both': c['both'], 'one': c['taken'] + c['fall'], 'never': c['none'],
            'taken': c['taken'], 'fall': c['fall'], 'entered': bool(reached)}, lines


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('image')
    ap.add_argument('log')
    ap.add_argument('--addr', default='')
    ap.add_argument('--json', default=None)
    ap.add_argument('--show', action='store_true')
    ap.add_argument('--ctx', type=int, default=3)
    a = ap.parse_args(argv)
    tmp = tempfile.mkdtemp(prefix='eosBcov_')
    try:
        img = C.Img(a.image, a.out, tmp)
        edges = load_edges(a.log, a.image)
        import progress
        reps = {g['address'].lower(): (g, rep['tu']) for p, rep in progress.select_reports(a.image)
                for g in rep['functions']}
        want = [x.lower() for x in a.addr.split(',') if x] or sorted(k for k in img.funceq if len(k) == 8 and isinstance(img.funceq[k], dict))
        res = {}
        tot = collections.Counter()
        for addr in want:
            rec = img.funceq.get(addr, {})
            g, tu = reps.get(addr, ({}, None))
            names = [rec.get('symbol'), g.get('symbol')] + list(g.get('aliases') or [])
            ova = int(addr, 16)
            oc, ol = count(img.o, ova, img.o.extent(ova), edges.get('orig', set()), a.ctx, a.show)
            nva = img.our_va([x for x in names if x], tu)
            nc = None
            if nva is not None and rec.get('symbol') in img.n.by_name or (nva is not None and not rec):
                nc, _ = count(img.n, nva, img.n.extent(nva), edges.get('new', set()))
            res[addr] = {'symbol': rec.get('symbol') or g.get('symbol'), 'original': oc, 'ours': nc}
            for k in ('jcc', 'both', 'one', 'never'):
                tot[k] += oc[k]
            frac = (oc['one'] / oc['jcc']) if oc['jcc'] else 0
            flag = ''
            if oc['jcc'] and (oc['never'] or frac > 0.2):
                flag = ' WEAK'
            if not oc['entered']:
                flag += ' NOT-ENTERED'
            print('%s %s %-60s jcc %3d: %3d both %3d one %3d never  [ours %s]%s' % (
                a.image, addr, (res[addr]['symbol'] or '?')[:60], oc['jcc'], oc['both'], oc['one'], oc['never'],
                '%d/%d/%d/%d' % (nc['jcc'], nc['both'], nc['one'], nc['never']) if nc else '-', flag))
            for ln in ol:
                print(ln)
        print('== %s: %d records, %s' % (a.image, len(want), dict(tot)))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
