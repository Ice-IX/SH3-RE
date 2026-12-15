"""CFreeMove::Action (CameraBehavior 0x100072b0): generic objects plus GetTimeCompr returning its argument (the
time-compression divide), Normalize returning 0 (the len == 0 test), FindInterface returning NULL (no height
limiter) or a hand-made IHeightLimit (vftable 0x21100000: slot 0 Limit(v, v), pops 8)."""
import sys
from p2lib import run_set
GTC = 'imp:utils.dll!?GetTimeCompr@@YAMW4E_TimeCompr@@@Z=DB442404C3'
NRM0 = 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=D9EEC3'
FI = '?FindInterface@@YAPAUsRuntimeInstance@@PAUsObject@@H@Z'
H = ['--ret-of', FI + '=%d' % 0x20300000, '--mem', '20300000=00001021', '--mem', '21100000=00001022',
     '--pop', '22100000=8']
variants = [H, ['--code', GTC] + H, ['--code', NRM0] + H, ['--ret-of', FI + '=0'],
            ['--code', GTC, '--code', NRM0, '--ret-of', FI + '=0']]
run_set('camerabehavior', sys.argv[1], '100072b0', variants, common=['--pair-statics'], cases=40)
