r"""evworld.py torpedo|bomb KEY=VALUE...: prints p1ec.py arguments for EvLaunchTorpedo::Action /
EvLaunchBomb::Action (EventCamera.act; package P1, docs/dll-rebuild/P1.md).  The detector at 0x50000000: +0x2c
target T (world translation +0x90 at the origin), +0x40 owner, +0x44 m_bFlag, +0x48 the event camera EC (a
hand-made vftable: Message pops 12) or 0; torpedo: +0x7c cruise time, +0x80 target sent; bomb: +0x4c weapons W
(+0x2a8 range, +0x3d4 -> WW), +0x50 bomb B (+0xfc -> A1 +0x4c -> A2 +0x84 -> A3 +0x2c -> the target TT), +0x54 sent.
FindByID returns EC (or 0: ec=0), FindSubObjectByID S (or 0: sub=0; S+0xa0 -> an id triple or 0: sid),
HFindByID TT (or 0: hf=0), sAutoPointer::Get TT (or 0: get=0).  TT sits at distance `dist` along +x; the
target's forward column is whatever generated memory holds (both sides read the same).
Keys: tgt flag ec sub sid hf get cruise sent dist; bomb: bomb weap a1 a2 a3 att ww ww0 range.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import ENGINE_POPS, vtable, memargs, d, f, b  # noqa: E402

O, T, OW, EC, ECV, ECS, S, IDT, TT = (0x50000000, 0x50001000, 0x50002000, 0x50003000, 0x50004000, 0x50005000,
                                      0x50006000, 0x50006800, 0x50007000)
W, WW, B, A1, A2, A3 = 0x50008000, 0x50009000, 0x5000a000, 0x5000b000, 0x5000b100, 0x5000b200
DEF = dict(tgt=1, flag=1, ec=1, sub=1, sid=1, hf=1, get=1, cruise=0.05, sent=0, dist=10.0, bomb=1, weap=1, a1=1,
           a2=1, a3=1, att=1, ww=1, ww0=1, range=50.0, col=0, guard=0)


def ctor(argv):
    """`ctor [create=0]`: the CEventCamera constructor: sRuntimeClass::Create returns CR (a hand-made vftable with
    the engine pops) or 0; EngAlloc is the bump allocator (sizes compared); CHitListener's local vftable is named
    on both sides (the original's is unnamed; slot by slot the same functions, checked by hand: P1.md)."""
    from p1lib import engalloc
    create = 'create=0' not in argv
    CR, CRV, CRS = 0x50020000, 0x50021000, 0x50022000
    vm, vp = vtable(CRV, CRS, ENGINE_POPS)
    if 'nomem' in argv:     # EngAlloc failing
        code, amem = ['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'], []
    else:
        code, amem = engalloc()
    out = memargs(vm + amem + [('%08x' % CR, d(CRV))]) + vp + code
    out += ['--ret-of', 'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z=%d' % (
        CR if create else 0), '--name', 'CHitListener_vftable=100044e0,1000451c', '--pair-strings']
    for a in argv:      # fval=X: every CIniFile::GetPrivateProfileFloat returns X (thiscall, pops 12)
        if a.startswith('fval='):
            out += memargs([('50023000', f(float(a[5:])))])
            out += ['--code', 'imp:filemanager.dll!?GetPrivateProfileFloat@CIniFile@@UAEMPBD0M@Z=d905' +
                    d(0x50023000) + 'c20c00']
    print(' '.join(out))


def main(argv):
    which = argv[0]
    if which == 'ctor':
        return ctor(argv[1:])
    p = dict(DEF)
    for kv in argv[1:]:
        k, v = kv.split('=', 1)
        p[k] = float(v) if k in ('cruise', 'dist', 'range') else int(v, 0)
    vm, vp = vtable(ECV, ECS, ENGINE_POPS)
    mem = vm + [('%08x' % (O + 0x2c), d(T if p['tgt'] else 0)),
                ('%08x' % (O + 0x40), d(OW) + b(p['flag']) + '000000' + d(EC if p['ec'] else 0)),
                ('%08x' % EC, d(ECV)),
                ('%08x' % (T + 0x90), f(0.0) + f(0.0) + f(0.0)),
                ('%08x' % (TT + 0x90), f(p['dist']) + f(0.5) + f(0.0)),
                ('%08x' % (S + 0xa0), d(IDT if p['sid'] else 0))]
    if which == 'torpedo':
        mem += [('%08x' % (O + 0x7c), f(p['cruise']) + d(p['sent']))]
    else:
        mem += [('%08x' % (O + 0x4c), d(W if p['weap'] else 0) + d(B if p['bomb'] else 0) + d(p['sent'])),
                ('%08x' % (W + 0x2a8), f(p['range'])), ('%08x' % (W + 0x3d4), d(WW if p['ww'] else 0)),
                ('%08x' % (WW + 0xc), d(1 if p['ww0'] else 0)),
                ('%08x' % (B + 0xfc), d(A1 if p['a1'] else 0)), ('%08x' % (A1 + 0x4c), d(A2 if p['a2'] else 0)),
                ('%08x' % (A2 + 0x84), d(A3 if p['a3'] else 0)), ('%08x' % (A3 + 0x2c), d(TT if p['att'] else 0))]
    out = ['--ecx', 'k:0x%08x' % O, '--args', 'f:0.01:0.1'] + memargs(mem) + vp
    out += ['--ret-of', 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=%d' % (EC if p['ec'] else 0),
            '--ret-of', 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z=%d' % (
                (S if which == 'torpedo' else B) if p['sub'] else 0),
            '--ret-of', 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ=%d' % (TT if p['get'] else 0),
            '--ret-of', 'imp:kernel.dll!?HFindByID@sObject@@QAEPAUsRuntimeInstance@@IIEH@Z=%d' % (
                TT if p['hf'] else 0)]
    # col=1..3: Transform3D::GetColumn (thiscall (float (&)[3], int), pops 8) gives the target's forward column
    # (1,0,0) / (0,0,1) / (-0.6,0,0.8) as code; Sub3 (MATCH) runs for real; FastNormalize (cdecl (dst, src))
    # copies src to dst as code (the vectors here are given unit length already where it matters)
    if p['col']:
        cx, cz = {1: (1.0, 0.0), 2: (0.0, 1.0), 3: (-0.6, 0.8)}[p['col']]
        out += ['--code', 'imp:kernel.dll!?GetColumn@Transform3D@@QAEXAAY02MH@Z=' + '8b442404' +
                'c700' + f(cx) + 'c74004' + f(0.0) + 'c74008' + f(cz) + 'c20800',
                '--follow', '?Sub3@@YAXPAM00@Z',
                '--code', 'imp:kernel.dll!?FastNormalize@@YAXAAY02M0@Z=' + '8b442404' + '8b4c2408' +
                '8b11' + '8910' + '8b5104' + '895004' + '8b5108' + '895008' + 'c3']
    if which == 'bomb' and p['guard']:      # cosMax already computed (its guard bit set; the value cos 15 deg)
        out += ['--set', 'EvLaunchBomb_cosMax_guard=1:1', '--set', 'EvLaunchBomb_cosMax=%d' %
                struct.unpack('<I', struct.pack('<f', 0.9659258))[0]]
    if which == 'bomb':
        # the function statics cosMax and its guard: unnamed, 0x100061b4 / 0x100061b8 in both builds; without
        # names the writes are translated through a neighbour that moved (a harness artefact)
        out += ['--name', 'EvLaunchBomb_cosMax=100061b4,100061b4', '--name', 'EvLaunchBomb_cosMax_guard=100061b8,100061b8']
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
