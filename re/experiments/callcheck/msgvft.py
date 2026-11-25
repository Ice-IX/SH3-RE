r"""msgvft.py ORIG NEW MAP: for every SH3Collisions message constructor (annotated ??0C*Message* / TColMessage on
the original's side, the same names in our map) list the vftables it stores last (the class's own) and the
small constants their slot 1 functions return (IBaseObject part: GetObjectType; IMessage part:
GetPhysicalDest), plus slot 4 (the deleting destructor) address.  Read only; callcheck triage helper."""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import capstone  # noqa: E402
import check_dll  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def ret_const(pe, va):
    for ins in MD.disasm(pe.read(va, 12) or b'', va):
        if ins.mnemonic == 'mov' and ins.op_str.startswith(('ax,', 'eax,')):
            return ins.op_str.split(',')[1].strip()
        return '?' + ins.mnemonic
    return '?'


def stores(pe, va, n=0x80):
    """[(dest, vftable)] of `mov dword ptr [reg(+k)], imm` relocated stores, in order"""
    out = []
    for ins in MD.disasm(pe.read(va, n) or b'', va):
        if ins.mnemonic == 'ret':
            break
        if ins.mnemonic == 'mov' and ins.op_str.startswith('dword ptr [') and \
                any(ins.address + i in pe.relocs for i in range(ins.size)):
            v = int(ins.op_str.split(',')[-1], 16)
            if not pe.is_code(v):
                out.append((ins.op_str.split(']')[0] + ']', v))
    return out


def describe(pe, va):
    last = {}
    for d, v in stores(pe, va):
        last[d] = v
    parts = []
    for d, v in sorted(last.items()):
        s1, s4 = pe.u32(v + 4), pe.u32(v + 16)
        parts.append('%s=%08x(slot1 %s, slot4 %08x)' % (d, v, ret_const(pe, s1) if s1 else '-', s4 or 0))
    return '; '.join(parts)


o, n = check_dll.PE(sys.argv[1]), check_dll.PE(sys.argv[2])
nm = {}
for va, name in check_dll.read_map(sys.argv[3]):
    nm.setdefault(name, va)
ann = {}
for p in glob.glob(os.path.join(HERE, '..', '..', 'progress', 'sh3collisions', '**', '*.json'), recursive=True):
    for f in json.load(open(p)).get('functions', []):
        s = f.get('symbol') or ''
        if s.startswith('??0') and 'Message' in s:
            ann.setdefault(s, []).append(int(f['address'], 16))
for s in sorted(set(ann) | {k for k in nm if k.startswith('??0') and 'Message@@QAE@_N@Z' in k}):
    for a in ann.get(s, []):
        print('orig %08x %-40s %s' % (a, s[:40], describe(o, a)))
    if s in nm:
        print('ours %08x %-40s %s' % (nm[s], s[:40], describe(n, nm[s])))
