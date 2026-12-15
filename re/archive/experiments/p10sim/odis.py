"""odis.py ADDR... : disassembly of original SH3Sim functions (a copy, read as data) with call targets named by the
reports and constants shown by their bytes (float / double), to the end of each function (P10 aid)."""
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
import dll_recipes  # noqa: E402
import capstone  # noqa: E402


def main(argv):
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10od_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3sim')
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        if '--new' in argv:             # (our build instead: FUNC = our map symbol or address)
            i = argv.index('--new')
            np_ = argv[i + 1]
            o = E.Side('new', np_, map_path=os.path.splitext(np_)[0] + '.map')
            argv = argv[:i] + argv[i + 2:]
        for a in argv:
            va = o.by_name[a] if a in o.by_name else int(a, 16)
            end = o.extent(va)
            print('==== %08x (%d bytes) %s' % (va, end - va, sorted(o.pe.names.get(va, ()))[:1]))
            for ins in md.disasm(o.pe.read(va, end - va) or b'', va):
                if ins.mnemonic == 'int3':
                    break
                note = ''
                m = re.search(r'0x([0-9a-f]{8})', ins.op_str)
                if m:
                    t = int(m.group(1), 16)
                    if t in o.imp_at or t in o.pe.iat:
                        note = o.pe.iat.get(t, '')
                    elif o.pe.is_code(t):
                        note = (sorted(o.pe.names.get(t, ())) or ['?'])[0]
                    elif o.in_image(t):
                        b = o.pe.read(t, 8) or b''
                        if 'qword' in ins.op_str and len(b) == 8:
                            note = 'double %r' % struct.unpack('<d', b)[0]
                        elif len(b) >= 4:
                            note = 'dword %08x / float %r %s' % (struct.unpack('<I', b[:4])[0],
                                                                  struct.unpack('<f', b[:4])[0],
                                                                  (sorted(o.pe.names.get(t, ())) or [''])[0])
                print('  +%03x %-7s %-40s %s' % (ins.address - va, ins.mnemonic, ins.op_str, note))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
