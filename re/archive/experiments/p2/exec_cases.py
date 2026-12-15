"""CFakeAction::Execute (StateMachineCtl 0x100010a0) on hand-made condition lists: event types 0..3, the two key
arrays (sInput::Input reads 0 from the harness' import data: the arrays at +4 and +0x404) with 1.0 / 0.0 / 0.5 and
0.0 / 1.0, ParamName 'abc' / 'abd' / '', args 'abc' / NULL, a second condition or none."""
import itertools, struct, sys
from p2lib import run_set
KEY = 0x10000
A0, A1 = 4 + KEY * 4, 0x404 + KEY * 4


def cond(nxt, etype, param):
    b = bytearray(0x54)
    struct.pack_into('<II', b, 0, 0x11111110, nxt)
    struct.pack_into('<I', b, 0xc, KEY)
    p = param.encode() + b'\0'
    b[0x10:0x10 + len(p)] = p
    struct.pack_into('<I', b, 0x50, etype)
    return b.hex()


variants = []
for etype, key, prev, param, args, second in itertools.product(
        (0, 1, 2, 3), (1.0, 0.0, 0.5), (0.0, 1.0), ('abc', 'abd', ''), ('k:0x20002000', 'z'), (0, 1)):
    if args == 'z' and param != 'abc':
        continue
    act = bytearray(0x10)
    struct.pack_into('<I', act, 0xc, 0x20001000)
    c2 = 0x20001100 if second else 0
    mems = ['20000000=' + act.hex(), '20001000=' + cond(c2, etype, param), '20001100=' + cond(0, 0, 'abc'),
            '20002000=' + b'abc\0'.hex(), '%08x=%s' % (A1, struct.pack('<f', key).hex()),
            '%08x=%s' % (A0, struct.pack('<f', prev).hex())]
    v = ['--reg', 'ecx=0x20000000', '--args', 'p,' + args]
    for m in mems:
        v += ['--mem', m]
    variants.append(v)
run_set('statemachinectl', sys.argv[1], '100010a0', variants, cases=1, fpcws=('0x037f', '0x027f', '0x007f'))
