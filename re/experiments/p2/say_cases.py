"""SayNumber (StateMachineCtl 0x10002360) with real sprintf / strncpy stand-ins (--code) so the digit loop runs:
1-, 3-, 4- and 7-digit numbers, prefix NULL / 'Num_' / ''; the SMActionInst is a hand-made object with the p2lib
vftable (PlayPhrase slot 17, pops 4); --deref 64 compares the phrase strings passed."""
import sys
from p2lib import run_set, vt_args, obj_mem
STRNCPY = 'imp:msvcr71.dll!strncpy=8B5424048B4C24088A018802414284C075F68B442404C3'
variants = []
for digits in (b'7', b'123', b'4096', b'1000000'):
    code = bytes.fromhex('8B442404')              # sprintf stand-in: writes `digits` + NUL into [esp+4]
    for i, ch in enumerate(digits + b'\0'):
        code += bytes([0xC6, 0x40, i, ch])
    code += b'\xC3'
    for prefix in ('z', 'k:0x20000000', 'k:0x20000100'):
        variants.append(['--args', 'p,k:0x20000200,x,' + prefix, '--code', 'imp:msvcr71.dll!sprintf=' + code.hex(),
                         '--mem', '20000000=' + (b'Num_' + b'\0').hex(), '--mem', '20000100=00'])
run_set('statemachinectl', sys.argv[1], '10002360', variants, cases=10,
        common=vt_args() + obj_mem(0x20000200) + ['--deref', '64', '--code', STRNCPY])
