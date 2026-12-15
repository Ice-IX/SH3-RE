"""pairs.py NEW [--out FILE]: pairs the original's UNNAMED data (statics without a report binding) with ours, for
emucheck's --name (P7, docs/dll-rebuild/P7.md "Harness").  --pair-statics only reads MATCH functions; the TU
statics of DIFF functions (CZonesCtrlClass::s_bEnabled, g_ZonesCtrlClass, GetCenter's static, the manager's
lists, ...) stay unnamed on the original's side, and emucheck then compares them by raw address (false FAIL).

Method: every annotated function of the image (MATCH and DIFF) is disassembled on both sides; the instruction
streams are aligned with difflib on (mnemonic, operand text with relocated values masked); in aligned runs
the relocated data operands at the same instruction and operand position vote for (original va -> our va).
A pair is kept when it has the majority of the votes of its original address and of its new address.  Pairs
whose original address the reports already name are left out (emucheck translates those by name).
Prints `--name st_<ova>=<ova>,<nva>` lines (an args file for ec.py)."""
import collections
import difflib
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import capstone  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def stream(side, va, end):
    code = side.pe.read(va, end - va) or b''
    out = []
    for ins in MD.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        txt = ins.op_str
        datas = []
        for off in range(ins.size - 3):
            a = ins.address + off
            if a in side.pe.relocs:
                v = struct.unpack_from('<I', code, a - va)[0]
                txt = re.sub(r'0x0*%x\b' % v, 'R', txt)
                if not side.pe.is_code(v):
                    datas.append(v)
        if ins.mnemonic.startswith('j') or ins.mnemonic == 'call':
            txt = 'T'
        out.append(((ins.mnemonic, txt), datas))
    return out


def writable(side, va):
    return any(lo <= va < lo + n and (ch & 0x80000000) for _, lo, n, ch, _, _ in side.pe.sections)


def main(argv):
    new_path = argv[0]
    import dll_recipes
    import progress
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp()
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        votes = collections.defaultdict(collections.Counter)
        for p, rep in progress.select_reports('sh3sim'):
            for f in rep['functions']:
                ova = int(f['address'], 16)
                nva = next((new.by_name[n] for n in [f.get('symbol')] + list(f.get('aliases') or [])
                            if n and n in new.by_name), None)
                if nva is None:
                    continue
                A = stream(orig, ova, orig.extent(ova))
                B = stream(new, nva, new.extent(nva))
                sm = difflib.SequenceMatcher(None, [x[0] for x in A], [x[0] for x in B], autojunk=False)
                for tag, i1, i2, j1, j2 in sm.get_opcodes():
                    if tag == 'equal' or (tag == 'replace' and i2 - i1 == j2 - j1):
                        for k in range(i2 - i1):
                            da, db = A[i1 + k][1], B[j1 + k][1]
                            if len(da) == len(db):
                                for a, b in zip(da, db):
                                    votes[a][b] += 1
        back = collections.defaultdict(collections.Counter)
        for a, c in votes.items():
            for b, n in c.items():
                back[b][a] += n
        lines = []
        for a in sorted(votes):
            if orig.pe.names.get(a):
                continue
            b, n = votes[a].most_common(1)[0]
            if n * 2 <= sum(votes[a].values()) or back[b].most_common(1)[0][0] != a:
                continue
            if not orig.in_image(a) or not new.in_image(b) or writable(orig, a) != writable(new, b):
                continue            # (read-only data: vftables and literals, stored as values)
            lines.append('--name st_%08x=%08x,%08x' % (a, a, b))
        out = argv[argv.index('--out') + 1] if '--out' in argv else None
        text = '\n'.join(lines) + '\n'
        if out:
            with open(out, 'w', newline='\n') as fh:
                fh.write(text)
        print('%d pairs' % len(lines))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
