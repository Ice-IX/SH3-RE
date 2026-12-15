r"""lsworld.py lips|facial KEY=VALUE...: prints p1ec.py arguments for LipsSync::Action / FacialExpression::Action
(package P1, docs/dll-rebuild/P1.md).  `this` 0x50000000 with a hand-made vftable (engine pops, slot 14 Play(name)
pops 4); target OBJ (IsKindOf(8) -> kind8, +0x24 controllers, +0x28 geometry GEO); set / expression names at NAMES
(entry 1 NULL when hole=1); FindMorphCtl -> MC (IsKindOf(24) -> kind24) or 0; EngAlloc the bump allocator, EngFree
logged; the CMorph ctor as code (arguments logged, m_pCtl = CC or 0, m_nNeutral = neut); the current clone CUR
(running, the +0x38 flag pointer, keys, times); the speech controller lookup (FindByID / Create -> SP or 0); the
phrase queue (std::list<std::string>: queue=1 one node).
Keys: init (m_bInit / m_bActive), kind8, geom, cur (m_pCurrent set), morphs (m_ppMorphs allocated), n (names),
hole, mc, kind24, cc, neut, myneut (this m_nNeutral), running, flag (0 none, 1 -> false, 2 -> true), finished, keys,
ctls, fbid, create, queue, blink, ftime (the clone's time), t1, t4.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import (ENGINE_POPS, vtable, vstub, memargs, d, f, b, engalloc, appender, logger)  # noqa: E402

L, VT, VTS = 0x50000000, 0x50010000, 0x50011000
OBJ, OVT, OVTS, GEO = 0x50001000, 0x50012000, 0x50013000, 0x50002000
NAMES, MORPHS = 0x50003000, 0x50003800
MC, CC, CUR, SP, CVT, CVTS = 0x50004000, 0x50004400, 0x50004800, 0x50004c00, 0x50014000, 0x50015000
IVT, IVTS = 0x50016000, 0x50017000
FLAG, TIMES, LOG, QH, QN =0x50005000, 0x50005100, 0x50006000, 0x50007000, 0x50007100
DEF = dict(init=0, kind8=1, geom=1, cur=0, morphs=0, n=3, hole=1, mc=1, kind24=1, cc=1, neut=3, myneut=3,
           running=0, flag=2, finished=1, keys=2, ctls=1, fbid=0, create=1, queue=0, blink=0, ftime=0.5,
           t1=0.25, t4=0.75, tgt=1, neutalt=0)


def main(argv):
    which = argv[0]
    p = dict(DEF)
    for kv in argv[1:]:
        k, v = kv.split('=', 1)
        p[k] = float(v) if k in ('ftime', 't1', 't4') else int(v, 0)
    m1, p1 = vtable(VT, VTS, ENGINE_POPS + [4, 4, 4, 4])
    m2, p2 = vtable(OVT, OVTS, ENGINE_POPS)
    m3, p3 = vtable(CVT, CVTS, ENGINE_POPS)
    # the secondary interface's vftable at +0x40 (IFacial: slot 1 ChangeSet(name) pops 4; ILipsSync)
    m4, p4 = vtable(IVT, IVTS, [4] * 8)
    m3, p3 = m3 + m4 + [('%08x' % (L + 0x40), d(IVT))], p3 + p4
    names = [NAMES + 0x100 + 0x10 * i for i in range(p['n'])]
    if p['hole'] and p['n'] > 1:
        names[1] = 0
    mem = m1 + m2 + m3 + [
        ('%08x' % L, d(VT)), ('%08x' % (L + 0x2c), d(OBJ if p['tgt'] else 0)),
        ('%08x' % OBJ, d(OVT)), ('%08x' % (OBJ + 0x24), d(0x50008000 if p['ctls'] else 0) + d(GEO if p['geom'] else 0)),
        ('%08x' % NAMES, ''.join(d(x) for x in names) or '00'),
        ('%08x' % MORPHS, ''.join(d(0) for _ in range(max(p['n'], 1)))),
        ('%08x' % MC, d(CVT)), ('%08x' % CC, d(CVT)), ('%08x' % SP, d(CVT)), ('%08x' % CUR, d(CVT)),
        ('%08x' % (CUR + 0x38), d(FLAG if p['flag'] else 0) + b(p['running'])),
        ('%08x' % (CUR + 0x44), f(p['ftime']) + d(0) + d(p['keys']) + d(TIMES)),
        ('%08x' % FLAG, b(p['flag'] == 2)),
        ('%08x' % TIMES, f(0.0) + f(p['t1']) + f(0.5) + f(0.6) + f(p['t4'])),
        # std::list<std::string> m_Queue: head QH; queue=1: one node QN (string at +8)
        ('%08x' % QH, d(QN if p['queue'] else QH) + d(QN if p['queue'] else QH)),
        ('%08x' % QN, d(QH) + d(QH))]
    if which == 'lips':
        mem += [('%08x' % (L + 0x48), d(QH) + d(1 if p['queue'] else 0)),
                ('%08x' % (L + 0x5c), d(NAMES) + d(p['n']) + b(p['init']) + '000000' + d(0) +
                 d(MORPHS if p['morphs'] else 0) + d(CUR if p['cur'] else 0) + d(p['myneut']) + b(p['finished']))]
    else:
        mem += [('%08x' % (L + 0x44), b(p['init'])), ('%08x' % (L + 0x60), b(p['blink']) + '000000' + d(NAMES) +
                d(p['n']) + d(MORPHS if p['morphs'] else 0) + d(CUR if p['cur'] else 0) + d(p['myneut']))]
    acode, amem = engalloc()
    fcode, fmem = appender('imp:kernel.dll!?EngFree@@YAXPAX@Z', LOG + 0x80, LOG + 0x100)
    # CMorph(ctl, owned): log the arguments, m_pCtl = CC (or 0), m_nNeutral = neut (thiscall, 2 arguments)
    lg = lambda i, k: '8b4424%02x' % (4 + 4 * i) + 'a3' + d(LOG + k)
    morph = lg(0, 0) + lg(1, 4) + '89c8' + 'c74004' + d(CC if p['cc'] else 0) + 'c7400c' + d(p['neut']) + 'c20800'
    if p['neutalt']:    # m_nNeutral = neut + (call number & 1): the later sets' counts differ from the first's
        cnt = LOG + 0x40
        morph = (lg(0, 0) + lg(1, 4) + '8b15' + d(cnt) + 'ff05' + d(cnt) + '83e201' + '0315' + d(LOG + 0x44) +
                 '89c8' + 'c74004' + d(CC if p['cc'] else 0) + '89500c' + 'c20800')
        amem = amem + [('%08x' % (LOG + 0x40), d(0) + d(p['neut']))]
    out = ['--ecx', 'k:0x%08x' % L, '--args', 'f:0:0.1'] + memargs(mem + amem + fmem) + p1 + p2 + p3 + acode + fcode
    out += ['--code', '??0CMorph@@QAE@PAUsRuntimeInstance@@_N@Z=' + morph]
    # msvcp71's basic_string::c_str (no pop count known to emucheck): lea eax, [ecx + 4]; ret
    out += ['--code', 'imp:msvcp71.dll!?c_str@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBEPBDXZ='
            '8d4104c3']
    out += logger('?FindMorphCtl@@YAPAUsRuntimeInstance@@PADPAUsObject@@@Z', 2, LOG + 0x10, ret=MC if p['mc'] else 0)
    out += ['--ret-of', 'indirect:0x%08x=%d' % (vstub(OVTS, 2), p['kind8']),
            '--ret-of', 'indirect:0x%08x=%d' % (vstub(CVTS, 2), p['kind24']),
            '--ret-of', 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=%d' % (SP if p['fbid'] else 0),
            '--ret-of', 'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z=%d' % (
                SP if p['create'] else 0)]
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
