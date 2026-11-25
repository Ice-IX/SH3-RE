"""callargs.py NEW [ADDR...]: the indirect calls (`call dword ptr [reg + disp]`, the virtual calls through view
classes) of each P10 function on both sides, with the bytes pushed since the previous call (push / sub esp, minus
pop / add esp), compared as sequences per slot displacement.  A call site whose argument bytes differ between the
original and ours is printed: the source's view declares a different parameter list than the callee the
original passes arguments to (P10: the K-guns' Fire(rec, n, depth, dist), 0x1001bfa0).  A rough static aid:
nested calls between the pushes make the count approximate; both sides are counted the same way.
Default ADDRs: every non-MATCH function of the P10 TUs in the private reports (P10_PROGRESS)."""
import collections
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import progress  # noqa: E402
import capstone  # noqa: E402

TUS = ('AIAirplane', 'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'SimMessages', 'SimNet',
       'SimNetEx')


def sites(side, va, md):
    end = side.extent(va)
    code = side.pe.read(va, end - va)
    out = collections.defaultdict(list)
    pushed = 0
    for ins in md.disasm(code, va):
        m, ops = ins.mnemonic, ins.op_str
        if m == 'int3':
            break
        if m == 'push':
            pushed += 4
        elif m == 'pop':
            pushed -= 4
        elif m == 'sub' and ops.startswith('esp, ') and '--frames' in sys.argv:
            pushed += int(ops.split(', ')[1], 0)
        elif m == 'add' and ops.startswith('esp, ') and '--frames' in sys.argv:
            pushed -= int(ops.split(', ')[1], 0)
        elif m == 'sub' and ops.startswith('esp, ') and int(ops.split(', ')[1], 0) <= 8:
            pushed += int(ops.split(', ')[1], 0)    # (sub esp, 4 / 8: a float / double argument slot)
        elif m == 'call':
            mm = re.match(r'dword ptr \[(e\w\w)(?: \+ (0x[0-9a-f]+|\d+))?\]$', ops)
            if mm:
                disp = int(mm.group(2) or '0', 0)
                out[disp].append(max(pushed, 0))
            pushed = 0
        elif m in ('ret', 'jmp'):
            pushed = 0
    return out


def main(argv):
    new = argv[0]
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10ca_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3sim')
        n = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        funcs = {}
        for p, rep in progress.select_reports('sh3sim'):
            if not any(('/' + t + '.') in p.replace('\\', '/') for t in TUS):
                continue
            for f in rep['functions']:
                if f.get('symbol'):
                    funcs[f['address']] = (f['symbol'], f['status'])
        want = [x for x in argv[1:] if not x.startswith('--')] or sorted(funcs)
        bad = 0
        for a in want:
            sym, st = funcs.get(a, (None, None))
            if not sym or sym not in n.by_name:
                continue
            so, sn = sites(o, int(a, 16), md), sites(n, n.by_name[sym], md)
            diffs = []
            for disp in sorted(set(so) | set(sn)):
                ca, cb = sorted(so.get(disp, [])), sorted(sn.get(disp, []))
                if ca != cb:
                    diffs.append('slot +0x%x: original %s, ours %s' % (disp, ca, cb))
            if diffs:
                bad += 1
                print('%s %s %s\n   %s' % (a, st, sym[:70], '\n   '.join(diffs)))
        print('%d functions, %d with differing indirect-call argument bytes' % (len(want), bad))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
