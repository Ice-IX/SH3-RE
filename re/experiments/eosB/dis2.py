r"""dis2.py OUT IMAGE ORIGADDR [--side o|n|both] [--grep TEXT] [--ctx N]: disassembly of one annotated function of the
original (from a temporary copy, read as data) and of ours (OUT\<image>\<dll> + map), with every absolute operand
named (map names on our side, annotations on the original's) and every read-only x87 operand shown by its value.
--grep prints only the lines containing TEXT with N lines of context.  Triage helper for constcmp.py / coverage."""
import argparse
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402
import progress  # noqa: E402


def lines(img, side, va, end):
    out = []
    code = side.pe.read(va, end - va) or b''
    for ins in C.MD.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        t = '%08x  %-7s %s' % (ins.address, ins.mnemonic, ins.op_str)
        notes = []
        for op in ins.operands:
            a = None
            if op.type == C.X.X86_OP_MEM and op.mem.base == 0:
                a = op.mem.disp & 0xffffffff
            elif op.type == C.X.X86_OP_IMM and side.pe.section_of(op.imm & 0xffffffff):
                a = op.imm & 0xffffffff
            if a is None:
                continue
            nm = side.pe.names.get(a)
            if nm:
                notes.append(sorted(nm)[0][:60])
            elif a in side.imp_at:
                notes.append(side.imp_at[a])
            if op.type == C.X.X86_OP_MEM and op.size in (4, 8) and op.mem.index == 0:
                b = C.readonly(side, a, op.size)
                if b is not None:
                    v = struct.unpack('<f' if op.size == 4 else '<d', b)[0]
                    notes.append('=%r' % v)
        if notes:
            t += '   ; ' + ' '.join(notes)
        out.append(t)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('image')
    ap.add_argument('addr')
    ap.add_argument('--side', default='both')
    ap.add_argument('--grep', default=None)
    ap.add_argument('--ctx', type=int, default=6)
    a = ap.parse_args(argv)
    tmp = tempfile.mkdtemp(prefix='eosBd_')
    try:
        img = C.Img(a.image, a.out, tmp)
        f = None
        for p, rep in progress.select_reports(a.image):
            for g in rep['functions']:
                if g['address'].lower() == a.addr.lower():
                    f, tu = g, rep['tu']
        ova = int(a.addr, 16)
        oend = ova + f['size'] if f and f.get('size') and f['status'] == 'MATCH' else img.o.extent(ova)
        nva = img.our_va([f['symbol']] + list(f.get('aliases') or []), tu) if f else None
        for lab, side, va, end in (('original', img.o, ova, oend), ('ours', img.n, nva, nva and img.n.extent(nva))):
            if va is None or (a.side != 'both' and {'o': 'original', 'n': 'ours'}[a.side[0]] != lab):
                continue
            ls = lines(img, side, va, end)
            print('==== %s %08x..%08x %s' % (lab, va, end, f and f['symbol']))
            if a.grep:
                keep = set()
                for i, t in enumerate(ls):
                    if a.grep in t:
                        keep.update(range(max(0, i - a.ctx), min(len(ls), i + a.ctx + 1)))
                last = -2
                for i in sorted(keep):
                    if i != last + 1:
                        print('  ...')
                    print(ls[i])
                    last = i
            else:
                print('\n'.join(ls))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
