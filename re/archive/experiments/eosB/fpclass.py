r"""fpclass.py OUT IMAGE TRACE.txt...: the one-sided x87 multiset entries that fptrace.py printed, grouped by side
and eip, each with its instruction (original from a temporary copy, ours from OUT's build) and a class:
stack-store (fst / fstp / fist / fistp to [esp + n] / [ebp - n]: a temporary or spill of the function's own frame),
mem-store (any other destination: compared as a memory write anyway), compare (fcom / fucom / ficom / ftst
operands), other.  Triage helper for P5's --fpx leftovers (EOS1_eosB.md)."""
import collections
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402


def klass(ins):
    m = ins.mnemonic
    if m.startswith(('fst', 'fist', 'fisttp')):
        op = ins.op_str
        if re.search(r'\[(esp|ebp)( [+-] 0x[0-9a-f]+)?\]', op):
            return 'stack-store'
        return 'mem-store'
    if m.startswith(('fcom', 'fucom', 'ficom', 'ftst', 'fcomi', 'fucomi')):
        return 'compare'
    return 'other'


def main(argv):
    out, image = argv[0], argv[1]
    tmp = tempfile.mkdtemp(prefix='eosBfc_')
    try:
        img = C.Img(image, out, tmp)
        for path in argv[2:]:
            cnt = collections.Counter()
            for line in open(path, errors='replace'):
                m = re.search(r'fptrace (orig|new) 0x([0-9a-f]{8})', line)
                if m:
                    cnt[(m.group(1), int(m.group(2), 16))] += 1
            print('#### %s' % os.path.basename(path))
            for (side, eip), n in sorted(cnt.items()):
                s = img.o if side == 'orig' else img.n
                b = s.pe.read(eip, 16) or b''
                ins = next(C.MD.disasm(b, eip), None)
                txt = '%s %s' % (ins.mnemonic, ins.op_str) if ins else '?'
                print('  %-4s %08x %4dx %-12s %s' % (side, eip, n, klass(ins) if ins else '?', txt))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
