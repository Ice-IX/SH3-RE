"""SdMusic::GetState (SH3Sound 0x10003ec0): hand-made owner (this+0x40) with IsKindOf (vftable slot 2) true /
false, game (+0x83c) set / NULL, player (+0x7f8) NULL / above / below -15 m (world.t[1] at +0x94), the game
state at game+0x1FEA58 = every value 0..90."""
import struct, sys
from p2lib import run_set, f32
THIS, OWN, VT, GAME, PL = 0x20000000, 0x20001000, 0x20002000, 0x20100000, 0x20003000
ISKIND = 0x23000000            # generated address: the call is stubbed, its result set by --ret-of
variants = []
for s in list(range(0, 91)) + [-1, 1000]:
    for depth in (None, -20.0, -15.0, 0.0):
        own = bytearray(0x840)
        struct.pack_into('<I', own, 0, VT)
        struct.pack_into('<I', own, 0x83c, GAME)
        struct.pack_into('<I', own, 0x7f8, PL if depth is not None else 0)
        v = ['--reg', 'ecx=0x%08x' % THIS, '--mem', '%08x=%s' % (THIS + 0x40, struct.pack('<I', OWN).hex()),
             '--mem', '%08x=%s' % (OWN, own.hex()), '--mem', '%08x=%s' % (VT + 8, struct.pack('<I', ISKIND).hex()),
             '--mem', '%08x=%s' % (GAME + 0x1FEA58, struct.pack('<i', s).hex()),
             '--ret-of', 'indirect:0x%08x=1' % ISKIND]
        if depth is not None:
            v += ['--mem', '%08x=%s' % (PL + 0x94, f32(depth))]
        variants.append(v)
# owner NULL, IsKindOf false, game NULL
variants.append(['--reg', 'ecx=0x%08x' % THIS, '--mem', '%08x=00000000' % (THIS + 0x40)])
variants.append(['--reg', 'ecx=0x%08x' % THIS, '--mem', '%08x=%s' % (THIS + 0x40, struct.pack('<I', OWN).hex()),
                 '--mem', '%08x=%s' % (OWN, struct.pack('<I', VT).hex()),
                 '--mem', '%08x=%s' % (VT + 8, struct.pack('<I', ISKIND).hex()), '--ret-of', 'indirect:0x%08x=0' % ISKIND])
variants.append(['--reg', 'ecx=0x%08x' % THIS, '--mem', '%08x=%s' % (THIS + 0x40, struct.pack('<I', OWN).hex()),
                 '--mem', '%08x=%s' % (OWN, struct.pack('<I', VT).hex()), '--mem', '%08x=00000000' % (OWN + 0x83c),
                 '--mem', '%08x=%s' % (VT + 8, struct.pack('<I', ISKIND).hex()), '--ret-of', 'indirect:0x%08x=1' % ISKIND])
run_set('sh3sound', sys.argv[1], '10003ec0', variants, cases=1, fpcws=('0x037f', '0x027f', '0x007f'),
        common=['--pop', '%08x=4' % ISKIND])    # IsKindOf(unsigned int): thiscall, ret 4
