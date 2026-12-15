r"""jccsbs.py OUT IMAGE ORIGADDR LOG[,LOG...] [--all]: side-by-side review aid for the jccs the evidence left one way
or never reached (EOS1_eosB.md, audit 4).  Both sides' conditional jumps are listed in address order, each as its
test (the instruction(s) that set the flags: cmp / test / fcom + fnstsw + test ah, ...; registers normalised to
R, frame offsets to [esp+N], member offsets and immediates kept) and the jump's condition; the two lists are
aligned with difflib.  Printed: every original jcc that is not taken both ways, with its coverage class, its
aligned partner in ours (and that one's class), and whether the normalised tests are identical.  A site whose
test is identical on both sides and reached the same way on both sides is the same decision on the same operand;
what its untaken branch does is then read in dis2.py's listings."""
import difflib
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402
import cov  # noqa: E402
import progress  # noqa: E402

REG = r'\b(e?[abcd]x|e?[sd]i|e?bp|[abcd][lh]|st\(\d\))\b'


def norm(ins):
    s = '%s %s' % (ins.mnemonic, ins.op_str)
    s = re.sub(r'\[esp \+ 0x[0-9a-f]+\]', '[esp+N]', s)
    s = re.sub(r'\[esp\]', '[esp+N]', s)
    s = re.sub(REG, 'R', s)
    s = re.sub(r'0x1[0-9a-f]{7}', 'ADDR', s)
    return s


def sites(side, va, end, edges):
    ins, js = cov.jccs(side, va, end)
    out = []
    for i, x, tgt in js:
        k = cov.classify(edges, x, tgt)
        test = []
        for p in reversed(ins[max(0, i - 4):i]):
            if p.mnemonic in ('cmp', 'test') or p.mnemonic.startswith(('fcom', 'fucom', 'ftst', 'fnstsw', 'ficom')) \
                    or p.mnemonic in ('dec', 'inc', 'sub', 'and', 'or', 'xor', 'add', 'sahf'):
                test.insert(0, norm(p))
                if p.mnemonic in ('cmp', 'test') and not p.op_str.startswith('ah'):
                    break
                if p.mnemonic.startswith(('fcom', 'fucom', 'ftst', 'ficom')):
                    break
        # the load of the tested register (its memory operand: which field the decision reads)
        src = ''
        tested = None
        for p in reversed(ins[max(0, i - 4):i]):
            if p.mnemonic in ('cmp', 'test'):
                tested = p.op_str.split(',')[0].strip()
                break
        if tested and re.fullmatch(REG, tested):
            for p in reversed(ins[max(0, i - 12):i - 1]):
                if p.mnemonic in ('mov', 'movzx', 'movsx', 'lea', 'call') and \
                        (p.op_str.split(',')[0].strip() == tested or (p.mnemonic == 'call' and tested == 'eax')):
                    src = norm(p) + ' -> '
                    break
        key = '%s%s | %s' % (src, ' ; '.join(test), x.mnemonic)
        out.append((x.address, k, key))
    return out


def main(argv):
    out, image, addr, logs = argv[0], argv[1], argv[2].lower(), argv[3]
    show_all = '--all' in argv
    tmp = tempfile.mkdtemp(prefix='eosBj_')
    try:
        img = C.Img(image, out, tmp)
        edges = cov.load_edges(logs, image)
        reps = {g['address'].lower(): (g, rep['tu']) for p, rep in progress.select_reports(image)
                for g in rep['functions']}
        g, tu = reps.get(addr, ({}, None))
        rec = img.funceq.get(addr, {})
        names = [x for x in [rec.get('symbol'), g.get('symbol')] + list(g.get('aliases') or []) if x]
        ova = int(addr, 16)
        nva = img.our_va(names, tu)
        so = sites(img.o, ova, img.o.extent(ova), edges.get('orig', set()))
        sn = sites(img.n, nva, img.n.extent(nva), edges.get('new', set()))
        sm = difflib.SequenceMatcher(None, [k for _, _, k in so], [k for _, _, k in sn], autojunk=False)
        pair = {}
        for op, i1, i2, j1, j2 in sm.get_opcodes():
            if op in ('equal', 'replace'):
                for d in range(min(i2 - i1, j2 - j1)):
                    pair[i1 + d] = j1 + d
        same = sum(1 for i, j in pair.items() if so[i][2] == sn[j][2])
        print('#### %s %s %08x / ours %08x: %d / %d jccs, %d aligned with the same test' % (
            image, names[0][:60] if names else '?', ova, nva or 0, len(so), len(sn), same))
        for i, (a, k, key) in enumerate(so):
            if k == 'both' and not show_all:
                continue
            j = pair.get(i)
            if j is None:
                print('  %-5s %08x  %-70s | ours: -' % (k, a, key[:70]))
            else:
                b, kn, keyn = sn[j]
                print('  %-5s %08x  %-70s | ours %-5s %08x %s' % (k, a, key[:70], kn, b,
                                                                   'same test' if keyn == key else 'TEST: ' + keyn[:60]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
