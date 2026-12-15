r"""SH3Sim.act: summarise the 21 network messages (creators registered by .CRT$XCU slots 29-49):
type id, name, size, the creator's CreateObject inits and the non-thunk vftable slots.
Usage: python re/tools/sim2_msgs.py
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402
import sim2_funcs  # noqa: E402

THUNKS = (0x1003179c, 0x10031850)
A_NAMES = ['GetInterface', 'GetObjectType', 'GetID', 'HandleMessage', '??_G']
B_NAMES = ['GetRole', 'GetPhysicalDest', 'Serialize', 'GetOwner', 'CheckFlags', 'SetFlags', 'GetAllFlags',
           'ResetFlags', 'SetOrgFlags', 'GetOrgFlags', 'OnEnterInQueue', 'OnSend', 'OnReceive', 'Get_To',
           'Get_From', 'Get_ToMacID', 'Get_DispatchRate', 'Get_TimePosted', 'Get_TimeToDispatch', 'Set_To',
           'Set_From', 'Set_ToMacID', 'Set_DispatchRate', 'Set_TimePosted', 'Set_TimeToDispatch', 'DeleteMe',
           '??_G']


def main(argv):
    img = Image(sim2_funcs.IMAGE)
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for k in range(21):
        obj = 0x1003c50c + 4 * k
        thunk = 0x10032600 + 0x30 * k
        code = img.read(thunk, 0x30)
        mid = struct.unpack_from('<I', code, 1)[0]
        vft = struct.unpack_from('<I', code, 11)[0]
        slots = [img.u32(vft + 4 * i) for i in range(5)]
        nm = struct.unpack_from('<I', img.read(slots[1], 5), 1)[0]
        name = img.read(nm, 40).split(b'\0')[0].decode()
        co = img.read(slots[2], 0x80)
        size = None
        inits, vfts = [], []
        for ins in md.disasm(co, slots[2]):
            if ins.mnemonic == 'ret':
                break
            if ins.mnemonic == 'push' and size is None and ins.op_str.startswith('0x'):
                size = int(ins.op_str, 16)
            if ins.mnemonic in ('mov', 'or') and '[esi' in ins.op_str or ins.mnemonic == 'or':
                if '0x1003' in ins.op_str:
                    vfts.append(int(ins.op_str.split(',')[1], 16))
                else:
                    inits.append('%s %s' % (ins.mnemonic, ins.op_str.replace('dword ptr ', '').replace('byte ptr ', 'b').replace('word ptr ', 'w')))
        print('%2d %04x %-20s size %#x creator %08x vft %08x slots %s' % (
            k, mid, name, size or 0, obj, vft, ' '.join('%x' % s for s in slots)))
        print('     inits: %s' % '; '.join(inits))
        if len(vfts) == 2:
            va, vb = vfts
            a = ['%s=%x' % (A_NAMES[i], img.u32(va + 4 * i)) for i in range(5)
                 if not THUNKS[0] <= img.u32(va + 4 * i) < THUNKS[1]]
            b = ['%s=%x' % (B_NAMES[i], img.u32(vb + 4 * i)) for i in range(27)
                 if not THUNKS[0] <= img.u32(vb + 4 * i) < THUNKS[1]]
            print('     A %08x: %s' % (va, ' '.join(a)))
            print('     B %08x: %s' % (vb, ' '.join(b)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
