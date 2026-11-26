r"""untaken.py OUT IMAGE ORIGADDR LOG[,LOG...] [--show]: for every jcc of the original that the evidence did not
take both ways, compares the path the evidence did NOT run, on both sides: the original's instructions from the
untaken direction's address up to the next control transfer (jmp / jcc / ret / call included as the block's last
instruction) against ours from the aligned jcc's same direction.  Instructions are normalised (registers to R,
stack offsets to [esp+N], image addresses to ADDR: relocations / layout); the two functions are aligned with
difflib, so the "aligned jcc" is the one at the paired position.  Prints per site: IDENTICAL (the untaken block
has the same normalised instructions on both sides), or DIFFERS with both blocks (to read by hand).  A review aid
for audit 4 (EOS1_eosB.md): an untaken block that is the same code on both sides is the same behaviour there,
given equal inputs, as far as its own instructions go (its callees are the evidence of their own records)."""
import difflib
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402
import cov  # noqa: E402
import jccsbs as J  # noqa: E402
import progress  # noqa: E402

END = ('jmp', 'ret', 'call') + tuple(cov.JCC)


def listing(side, va, end):
    code = side.pe.read(va, end - va) or b''
    out = []
    for x in C.MD.disasm(code, va):
        if x.mnemonic == 'int3':
            break
        out.append(x)
    return out


def block(ins, idx, start):
    i = idx.get(start)
    if i is None:
        return None, []
    b = []
    while i < len(ins):
        b.append(ins[i])
        if ins[i].mnemonic in END:
            break
        i += 1
    return idx[start], b


def norm(x):
    n = J.norm(x)
    if x.mnemonic in END and x.operands and x.operands[0].type == C.X.X86_OP_IMM:
        n = x.mnemonic + ' TGT'          # targets compared by position (the alignment), not by address
    return n


def main(argv):
    out, image, addr, logs = argv[0], argv[1], argv[2].lower(), argv[3]
    show = '--show' in argv
    tmp = tempfile.mkdtemp(prefix='eosBu_')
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
        io, inn = listing(img.o, ova, img.o.extent(ova)), listing(img.n, nva, img.n.extent(nva))
        xo, xn = {x.address: i for i, x in enumerate(io)}, {x.address: i for i, x in enumerate(inn)}
        so, sn = [norm(x) for x in io], [norm(x) for x in inn]
        sm = difflib.SequenceMatcher(None, so, sn, autojunk=False)
        m = {}
        for op, i1, i2, j1, j2 in sm.get_opcodes():
            if op in ('equal', 'replace'):
                for d in range(min(i2 - i1, j2 - j1)):
                    m[i1 + d] = j1 + d
        same_ins = sum(1 for op, i1, i2, j1, j2 in sm.get_opcodes() if op == 'equal' for _ in range(i2 - i1))
        eo = edges.get('orig', set())
        tot = {'IDENTICAL': 0, 'DIFFERS': 0, 'UNPAIRED': 0}
        lines = []
        for i, x in enumerate(io):
            if x.mnemonic not in cov.JCC or not x.operands or x.operands[0].type != C.X.X86_OP_IMM:
                continue
            tgt = x.operands[0].imm & 0xffffffff
            k = cov.classify(eo, x, tgt)
            if k == 'both':
                continue
            dirs = {'taken': ['fall'], 'fall': ['taken'], 'none': ['taken', 'fall']}[k]
            j = m.get(i)
            for d in dirs:
                start = tgt if d == 'taken' else x.address + x.size
                bi, bo = block(io, xo, start)
                if j is None or j >= len(inn) or inn[j].mnemonic != x.mnemonic:
                    st, bn = 'UNPAIRED', []
                else:
                    y = inn[j]
                    ntgt = y.operands[0].imm & 0xffffffff if y.operands else None
                    nstart = ntgt if d == 'taken' else y.address + y.size
                    _, bn = block(inn, xn, nstart)
                    st = 'IDENTICAL' if [norm(z) for z in bo] == [norm(z) for z in bn] and bo else 'DIFFERS'
                tot[st] += 1
                lines.append('  %-9s %-5s %08x %s %s, untaken %s -> %08x (%d insns)' % (
                    st, k, x.address, x.mnemonic, x.op_str, d, start, len(bo)))
                if show and st != 'IDENTICAL':
                    lines.append('      orig: ' + ' ; '.join('%s %s' % (z.mnemonic, z.op_str) for z in bo)[:400])
                    lines.append('      ours: ' + ' ; '.join('%s %s' % (z.mnemonic, z.op_str) for z in bn)[:400])
        print('#### %s %s %08x / ours %08x: %d / %d insns, %d in equal runs; untaken blocks: %s' % (
            image, names[0][:50] if names else '?', ova, nva or 0, len(io), len(inn), same_ins, tot))
        print('\n'.join(lines))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
