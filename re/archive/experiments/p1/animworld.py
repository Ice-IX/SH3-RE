r"""animworld.py KEY=VALUE...: prints p1ec.py arguments (--ecx / --mem / --impdata / --ret-of) for a hand-made
AnimationControl world (AnimationControl::Play evidence, package P1, docs/dll-rebuild/P1.md).  Pass --args yourself
(name, flags, speed): the name `walk` is at NAME.

  this 0x50000000: +0x2c target, +0x40 m_pAnims (Animation AN), +0x44 m_bFirst
  AN: +0x04 next (AN2), +0x28 nodes N1 -> N2 -> N3; AN2: node N4.  AnimNode: +0x04 next, +0x0c ctl, +0x10 target
  N1: C1 on TG1; N2: C2, no target; N3: C3 on TG2; N4: C4 (not running)
  TG1 +0x24 controllers: O1 (running, self O3) -> O5 (running) ; TG2: O2 (not running)
  controllers (sKeyController): +0x28 self, +0x2c target, +0x30 speed, +0x3c running, +0x4c keyCount, +0x50 keyTimes,
  +0x58 flags, +0x59 priority (Play's chain counter / the template's type), +0x60 mask, +0x64 mask count
  sRuntimeInstance::globallist (imported) -> OB (name walk / run, data D, size) -> next OB2 (name walk)
  FindByName -> AN or 0 (key found); FindBypID -> CT (type byte = key type) or 0; FindNode -> OO (geometry or 0) or 0
Keys: target found glob obname next2 ctype geom fbp fnode first ovl (Overlaps' stubbed result, -1: run it: use
--follow) kind (IsKindOf's result) prio1 prio3 sameT running1 recs (records: p = !par!, n = body, l = a long name).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import ENGINE_POPS, vtable, vstub, memargs, d, f, b, engalloc  # noqa: E402

A, TG, AN, AN2, NAME = 0x50000000, 0x50001000, 0x50002000, 0x50002800, 0x50003000
TG1, TG2 = 0x50001100, 0x50001200
N = [0x50010000 + 0x100 * i for i in range(4)]
C = [0x50020000 + 0x100 * i for i in range(4)]
O1, O2, O3, O5 = 0x50021000, 0x50021100, 0x50021200, 0x50021300
CT, CC, VC, VCS = 0x50022000, 0x50023000, 0x50030000, 0x50031000      # VCS: VC's slot stubs
OB, OB2, VO, VOS, D, D2 = 0x50004000, 0x50004400, 0x50005000, 0x50006000, 0x50007000, 0x50007800
KIND, OBKIND, CLONE = vstub(VCS, 2), vstub(VOS, 2), vstub(VCS, 5)
OO, GG = 0x50009000, 0x5000a000
DEF = dict(target=1, found=1, glob=1, obname=1, next2=0, ctype=4, geom=1, fbp=1, fnode=1, first=1, ovl=1, kind=1,
           prio1=5, prio3=3, sameT=1, running1=1, recs='pnl', keyflags=0x80, keycount=2, obkind=1,
           anims=1, nonodes=0, noctl=0, chain3=0, subfound=0, kindalt=0, cnta=-1, cntb=-1, failat=0)


def ctl(addr, self_, target, running, prio, p):
    m = [('%08x' % addr, d(VC)),
         ('%08x' % (addr + 0x28), d(self_) + d(target) + f(1.0) + d(0) + d(0) + b(running)),
         ('%08x' % (addr + 0x4c), d(p['keycount']) + d(0x50040000) + d(0x50040100) + b(p['keyflags']) + b(prio)),
         ('%08x' % (addr + 0x60), d(0x50041000 + (addr & 0xff00)) + d(3))]
    return m


def main(argv):
    p = dict(DEF)
    for kv in argv:
        k, v = kv.split('=')
        p[k] = v if k == 'recs' else int(v, 0)
    mem = [('%08x' % (A + 0x2c), d(TG if p['target'] else 0)),
           ('%08x' % (A + 0x40), d(AN) + b(p['first'])),
           ('%08x' % NAME, '77616c6b00'), ('%08x' % (NAME + 0x100), '72756e00'),
           ('%08x' % (AN + 4), d(AN2)), ('%08x' % (AN + 0x28), d(N[0])),
           ('%08x' % (AN2 + 4), d(0)), ('%08x' % (AN2 + 0x28), d(N[3])),
           # AnimNode: +0x04 next, +0x08 pprev, +0x0c ctl, +0x10 target
           ('%08x' % (N[0] + 4), d(N[1]) + d(0) + d(C[0]) + d(TG1)),
           ('%08x' % (N[1] + 4), d(N[2]) + d(0) + d(C[1]) + d(0)),
           ('%08x' % (N[2] + 4), d(0) + d(0) + d(C[2]) + d(TG2)),
           ('%08x' % (N[3] + 4), d(0) + d(0) + d(C[3]) + d(TG1)),
           ('%08x' % (TG1 + 0x24), d(O1)), ('%08x' % (TG2 + 0x24), d(O2)),
           ('%08x' % (O1 + 4), d(O5)), ('%08x' % (O2 + 4), d(0)), ('%08x' % (O5 + 4), d(0)), ('%08x' % (O3 + 4), d(0)),
           ('%08x' % (OO + 0x28), d(GG if p['geom'] else 0))]
    tc = 0x50050000
    mem += ctl(C[0], 0, tc, 1, 2, p) + ctl(C[1], 0, tc, 1, 2, p) + ctl(C[2], 0, tc, 1, 2, p) + ctl(C[3], 0, tc, 0, 2, p)
    mem += ctl(O1, O3, tc if p['sameT'] else tc + 4, p['running1'], p['prio1'], p)
    mem += ctl(O3, 0, tc, 1, p['prio3'], p) + ctl(O5, 0, tc, 1, 1, p) + ctl(O2, 0, tc, 0, 1, p)
    mem += ctl(CT, 0, tc, 1, p['ctype'], p) + ctl(CC, 0, tc, 1, 2, p)
    vc_mem, vc_pops = vtable(VC, VCS, ENGINE_POPS)
    vo_mem, vo_pops = vtable(VO, VOS, ENGINE_POPS)
    mem += vc_mem + vo_mem
    # the globallist objects and their record data
    recs = b''
    for r in p['recs']:
        nm = {'p': b'!par!', 'n': b'body', 'l': b'a' * 100, 'q': b'!x', 'm': b'zz'}[r]
        recs += struct.pack('<II', 0x1234, 0x5678) + nm + b'\0'
    data = b'\x01\x02\x03\x04walk\0' + recs
    mem += [('%08x' % OB, d(VO) + d(OB2 if p['next2'] else 0)),
            ('%08x' % (OB + 0x1c), d(NAME if p['obname'] else NAME + 0x100) + d(0) + d(0x50008000) + d(D) + d(len(data))),
            ('%08x' % D, data.hex()),
            ('%08x' % OB2, d(VO) + d(0)),
            ('%08x' % (OB2 + 0x1c), d(NAME) + d(0) + d(0x50008000) + d(D) + d(len(data)))]
    out = ['--ecx', 'k:0x%08x' % A] + memargs(mem) + vc_pops + vo_pops
    out += ['--impdata', 'kernel.dll!?globallist@sRuntimeInstance@@2PAU1@A=' + d(OB if p['glob'] else 0)]
    out += ['--ret-of', 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z=%d' % (AN if p['found'] else 0),
            '--ret-of', 'imp:kernel.dll!?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z=%d' % (CT if p['fbp'] else 0),
            '--ret-of', '?FindNode@AnimationControl@@QAEPAUsObject@@PAU2@PAD@Z=%d' % (OO if p['fnode'] else 0),
            '--ret-of', 'indirect:0x%08x=%d' % (KIND, p['kind']),
            '--ret-of', 'indirect:0x%08x=%d' % (OBKIND, p['obkind']),
            '--ret-of', 'indirect:0x%08x=%d' % (CLONE, CC)]
    if p['ovl'] >= 0:
        out += ['--ret-of', '?Overlaps@AnimationControl@@QAE_NPAUsKeyController@@0@Z=%d' % p['ovl']]
    else:
        out += ['--follow', '?Overlaps@AnimationControl@@QAE_NPAUsKeyController@@0@Z']
    # coverage keys: anims=0 (no animation list), nonodes (the first animation has no nodes), noctl (the first
    # node's target has no controllers), chain3 (O3 -> self = O5: a longer chain), subfound (FindByName: NULL
    # for the animation, then AN for a "!name!" sub-animation, as code), kindalt (IsKindOf of the controllers
    # alternates 1, 0, 1, ... as code), cnta / cntb (the mask counts of C1 / O1), failat (the bump-allocator
    # EngAlloc's N-th call fails)
    extra = []
    if not p['anims']:
        extra.append(('%08x' % (A + 0x40), d(0)))
    if p['nonodes']:
        extra.append(('%08x' % (AN + 0x28), d(0)))
    if p['noctl']:
        extra.append(('%08x' % (TG1 + 0x24), d(0)))
    if p['chain3']:
        extra.append(('%08x' % (O3 + 0x28), d(O5)))
    if p['cnta'] >= 0:
        extra.append(('%08x' % (C[0] + 0x64), d(p['cnta'])))
    if p['cntb'] >= 0:
        extra.append(('%08x' % (O1 + 0x64), d(p['cntb'])))
    extra += [('5000f000', d(0)), ('5000f100', d(0))]       # the call counters of the code callees below
    out += memargs(extra)
    if p['subfound']:
        cnt = 0x5000f000
        # FindByName(name) (thiscall, pops 4): 0 on the first call, AN after it
        i = out.index('imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z=0')     # (no --ret-of beside it)
        del out[i - 1:i + 1]
        out += ['--code', 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z=' +
                'a1' + d(cnt) + 'ff05' + d(cnt) + '85c0' + '7405' + 'b8' + d(AN) + 'c20400']
    if p['kindalt']:
        cnt = 0x5000f100
        # IsKindOf(id) (pops 4): 1, 0, 1, 0, ...
        out += ['--code', 'indirect:0x%08x=' % KIND + 'a1' + d(cnt) + 'ff05' + d(cnt) + '83e001' + '83f001' +
                'c20400']
    if p['failat']:
        code, amem = engalloc(fail_at=p['failat'])
        out += code + memargs(amem)
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
