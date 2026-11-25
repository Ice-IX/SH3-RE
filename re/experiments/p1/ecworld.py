r"""ecworld.py KEY=VALUE...: prints p1ec.py arguments for CEventCamera::Message (EventCamera.act; package P1,
docs/dll-rebuild/P1.md).  The camera at 0x50000000 is generated memory except: +0x40 root (its +0x7f8 player PL
or 0), +0x44 waypoints, +0x204 / +0x208 the camera / target sAutoPointers (or 0), +0x210 m_nEvent, +0x240 m_bActive,
the camera object's world translation (+0xd8) = (1, 1, 1).  sAutoPointer::Get returns OBJ (or 0 with get=0);
GetGameplaySettings returns GS (+0x30 switch, +0x9c the distance limit); Normalize returns `norm` (real code);
utl::FindCtl returns CT (hand-made vftable) or 0; sCameraShake::IsActive returns `shake`.  P1 (0x50030000) is an
sObject whose world translation (+0x90) is near the camera's (near=1) or not; pass --args yourself (msg, p1, p2).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import ENGINE_POPS, vtable, memargs, d, f, b  # noqa: E402

O, R, PL, W, AP, AP2, OBJ, GS, CT, CTV, CTS, P1, NORM = (0x50000000, 0x50010000, 0x50011000, 0x50012000,
                                                       0x50013000, 0x50013100, 0x50014000, 0x50015000, 0x50016000,
                                                       0x50017000, 0x50018000, 0x50030000, 0x50019000)
DEF = dict(player=1, wp=1, cam=1, tgt=1, ev=5, active=1, get=1, sw=0, limit=3000.0, norm=50.0, ctl=1, shake=0,
           near=1, norm2=-1.0)


def main(argv):
    p = dict(DEF)
    for kv in argv:
        k, v = kv.split('=', 1)
        p[k] = float(v) if k in ('limit', 'norm', 'norm2') else int(v, 0)
    vm, vp = vtable(CTV, CTS, ENGINE_POPS)
    # the camera's own vftable (message -91 calls this->Message(-97, 0, 0) through it: pops 12, recorded)
    vm2, vp2 = vtable(0x5001c000, 0x5001d000, ENGINE_POPS)
    vm, vp = vm + vm2 + [('%08x' % O, d(0x5001c000))], vp + vp2
    mem = vm + [('%08x' % (O + 0x40), d(R) + d(W if p['wp'] else 0)),
                ('%08x' % (O + 0xd8), f(1.0) + f(1.0) + f(1.0)),
                ('%08x' % (O + 0x204), d(AP if p['cam'] else 0) + d(AP2 if p['tgt'] else 0) + d(0) + d(p['ev'])),
                ('%08x' % (O + 0x240), b(p['active'])),
                ('%08x' % (R + 0x7f8), d(PL if p['player'] else 0)),
                ('%08x' % (GS + 0x30), d(p['sw'])), ('%08x' % (GS + 0x9c), f(p['limit'])),
                ('%08x' % NORM, f(p['norm'])), ('%08x' % CT, d(CTV)),
                ('%08x' % (P1 + 0x90), f(1.1 if p['near'] else 5.0) + f(1.0) + f(1.0))]
    out = ['--ecx', 'k:0x%08x' % O] + memargs(mem) + vp
    out += ['--ret-of', 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ=%d' % (OBJ if p['get'] else 0),
            '--ret-of', 'imp:utils.dll!?GetGameplaySettings@@YAPAUGameplaySettings@@XZ=%d' % GS,
            '--ret-of', 'imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z=%d' % (CT if p['ctl'] else 0),
            '--ret-of', '?IsActive@sCameraShake@@QAE_NXZ=%d' % p['shake'],
            '--code', 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=' +
            # (alternately norm and norm2: the camera test, then the target test)
            'a1' + d(NORM + 8) + 'ff05' + d(NORM + 8) + '83e001' + 'd90485' + d(NORM) + 'c3']
    out += memargs([('%08x' % NORM, f(p['norm']) + f(p['norm2'] if p['norm2'] >= 0 else p['norm']) + d(0))])
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
