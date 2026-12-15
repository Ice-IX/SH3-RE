"""msgvt.py NEW: the Serialize slot (IMessage slot 2) of every SH3Sim message class, original against ours.  The
original's IMessage vftable of a class is taken from the code of its creator (TSimCreator<M>::CreateObject: the
inline ctor's `mov dword ptr [reg + 4], vftable`, or the out-of-line ctor it calls / jumps to), never from the
reports' inferred vftable names.  Prints per class: the original's table and Serialize target (with its report
name if any) and ours (map name), so that unwritten or placeholder Serialize bodies show (P10)."""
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
import capstone  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def vt_stores(side, va, depth=2):
    """[(offset, imm)] of `mov dword ptr [reg + off], imm32` (imm in the image's read-only data) in the code
    at va and in the functions it calls / jumps to directly (depth levels)"""
    out = []
    end = side.extent(va)
    for ins in MD.disasm(side.pe.read(va, end - va) or b'', va):
        if ins.mnemonic == 'int3':
            break
        m = re.fullmatch(r'dword ptr \[e\w\w(?: \+ (0x[0-9a-f]+|\d+))?\], (0x[0-9a-f]+)', ins.op_str)
        if ins.mnemonic == 'mov' and m:
            imm = int(m.group(2), 16)
            if side.in_image(imm) and not side.pe.is_code(imm):
                out.append((int(m.group(1), 0) if m.group(1) else 0, imm))
        if ins.mnemonic in ('call', 'jmp') and depth and re.fullmatch(r'0x[0-9a-f]+', ins.op_str):
            t = int(ins.op_str, 16)
            if side.pe.is_code(t) and not va <= t < end:
                out += vt_stores(side, t, depth - 1)
    return out


def main(argv):
    new_path = argv[0]
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10mv_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        for sym in sorted(new.by_name):
            m = re.match(r'\?CreateObject@\?\$TSimCreator@V(\w+)@@\$(\w+)@@@UAEPAVIBaseObject@MsgNet@@XZ', sym)
            if not m:
                continue
            cls = m.group(1)
            ova = next((a for a, ns in orig.pe.names.items() if sym in ns and orig.pe.is_code(a)), None)
            nvt = new.by_name.get('??_7%s@@6BIMessage@MsgNet@@@' % cls)
            nser = new.pe.u32(nvt + 8) if nvt else None
            nname = sorted(new.pe.names.get(nser, ()))[:1] if nser else []
            if ova is None:
                print('%-22s original creator not named | ours %s' % (cls, nname))
                continue
            stores = vt_stores(orig, ova)
            if '--slots' in argv:           # every slot of both tables (IBaseObject +0, IMessage +4)
                import check_dll
                import vtcmp
                for off, base in ((0, 'IBaseObject'), (4, 'IMessage')):
                    ot = [imm for o_, imm in stores if o_ == off]
                    na = new.by_name.get('??_7%s@@6B%s@MsgNet@@@' % (cls, base))
                    if not ot or not na:
                        print('%s %s: no table' % (cls, base))
                        continue
                    oa = ot[-1]
                    for i in range(30):
                        if i and any(x.startswith('??_7') for x in new.pe.names.get(na + 4 * i, ())):
                            break
                        tn, to = new.pe.u32(na + 4 * i), orig.pe.u32(oa + 4 * i)
                        if not new.pe.is_code(tn):
                            break
                        ok = bool(set(orig.pe.names.get(to, ())) & set(new.pe.names.get(tn, ()))) or \
                            (vtcmp.thunk_import(orig, to) and vtcmp.thunk_import(orig, to) ==
                             vtcmp.thunk_import(new, tn)) or \
                            (orig.pe.is_code(to) and check_dll.same_code(orig.pe, to, new.pe, tn))
                        if not ok:
                            print('  %s %s slot %d: original %08x %s | ours %08x %s' % (
                                cls, base, i, to, sorted(orig.pe.names.get(to, ()))[:1], tn,
                                sorted(new.pe.names.get(tn, ()))[:1]))
            ovt = [imm for off, imm in stores if off == 4]
            ovt = ovt[-1] if ovt else None
            oser = orig.pe.u32(ovt + 8) if ovt else None
            oname = sorted(orig.pe.names.get(oser, ()))[:1] if oser else []
            print('%-22s original table %s Serialize %s %s | ours %s' % (
                cls, ovt and '%08x' % ovt, oser and '%08x' % oser, oname, nname))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
