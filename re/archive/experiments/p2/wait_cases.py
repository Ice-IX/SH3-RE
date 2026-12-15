"""SMActionInst::WaitUntilElapsed (StateMachineCtl 0x100033e0): atof stand-ins (1.0, 0.0, pi), m_fWaitStart 0 /
1 / 1000 / 3.5, GetTickCount 0 / 1000 / 2000 / 4600 / 0x80000001 (the unsigned fixup), seconds NULL / '' / '1';
both x87 precisions."""
import struct, sys
from p2lib import run_set
variants = []
for atof in ('D9E8C3', 'D9EEC3', 'D9EBC3'):
    for start in (0.0, 1.0, 1000.0, 3.5):
        for tick in (0, 1000, 2000, 4600, 0x80000001):
            for sec in ('z', 'k:0x20000100', 'k:0x20000200'):
                this = bytearray(0x50)
                struct.pack_into('<f', this, 0x48, start)
                variants.append(['--reg', 'ecx=0x20000000', '--args', sec, '--code', 'imp:msvcr71.dll!atof=' + atof,
                                 '--ret-of', 'imp:kernel32.dll!GetTickCount=%d' % tick,
                                 '--mem', '20000000=' + this.hex(), '--mem', '20000100=00', '--mem', '20000200=3100'])
run_set('statemachinectl', sys.argv[1], '100033e0', variants, cases=1)
