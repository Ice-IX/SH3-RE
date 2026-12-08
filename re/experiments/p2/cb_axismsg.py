"""CAxisRotation::Message (CameraBehavior 0x10001730): every case value (and neighbours / default), p1 0 and a
float, running (+0x3c) 0 / 1, keys[2] 0.0 / 1.0 (sInput::Input reads 0 from the harness' import data: the
tested array at +0x404, its element 2 at address 0x40c)."""
import struct, sys
from p2lib import run_set, f32, vt_args
THIS = 0x20000000
variants = []
msgs = [0xCE48E005, 0xCE48E011, 0xCE48E012, 0xCE48E00F, 0xCE48E010, 0xCE48E00E, 0xCE48E004, 0xCE48E02B,
        0xCE48E003, 0xCE48E006, 0xCE48E02C, 0xCE48E013, 0x12345678]
for m in msgs:
    for running in (0, 1):
        for key in (0.0, 1.0):
            for p1 in ('z', 'f:0.5:4'):
                this = bytearray(0x100)
                this[0x3c] = running
                this[0] = 0x00; this[1] = 0x00; this[2] = 0x00; this[3] = 0x21     # vftable 0x21000000 (generated)
                variants.append(['--reg', 'ecx=0x%08x' % THIS, '--mem', '%08x=%s' % (THIS, this.hex()),
                                 '--mem', '0000040c=' + f32(key), '--args', 'k:0x%08x,%s,p' % (m, p1)])
run_set('camerabehavior', sys.argv[1], '10001730', variants, cases=2, fpcws=('0x037f', '0x027f', '0x007f'),
        common=vt_args())    # this' vftable 0x21000000: hand-made, real pops
