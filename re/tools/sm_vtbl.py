"""StateMachineCtl.act / EffectManagers.act helper: list the vftables (runs of code pointers in
.rdata) with the import/function names of their slots, plus the .data/.rdata references to them.

Usage: python sm_vtbl.py [--image NAME]
"""
import struct
import sys

import sm_dis

BASE = 0x10000000


def main(argv):
    name = 'StateMachineCtl'
    if argv[:1] == ['--image']:
        name = argv[1]
    pe, mm, names, starts, lo, hi = sm_dis.load(name)
    for sec in pe.sections[1:]:
        if sec.Name.rstrip(b'\x00') != b'.rdata':
            continue
        d = sec.get_data()
        va = BASE + sec.VirtualAddress
        o = 0
        while o < len(d) - 3:
            v = struct.unpack_from('<I', d, o)[0]
            if lo <= v < hi or (v in names and '!' in names.get(v, '') and o >= 0x200 and False):
                run = []
                while o < len(d) - 3:
                    v = struct.unpack_from('<I', d, o)[0]
                    if lo <= v < hi:
                        run.append((va + o, v, names.get(v, 'FUN_%08x' % v)))
                    elif v in names and 'Kernel!' in names[v] or v in names and '!' in names[v] and run:
                        run.append((va + o, v, 'IMPSLOT ' + names[v]))
                    else:
                        break
                    o += 4
                print('vftable %08x (%d slots), prev dword %08x' % (run[0][0], len(run), struct.unpack_from('<I', d, run[0][0] - va - 4)[0]))
                for a, v, n in run:
                    print('   %08x  %08x %s' % (a, v, n))
            else:
                o += 4


if __name__ == '__main__':
    main(sys.argv[1:])
