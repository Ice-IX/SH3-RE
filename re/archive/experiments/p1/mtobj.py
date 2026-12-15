r"""mtobj.py KEY=VALUE...: prints emucheck --mem / --ret-of / --code arguments for a hand-made movietex object at
0x50000000 (movietex::Action evidence, package P1, docs/dll-rebuild/P1.md).  Offsets from movietex.h and the
original's code: +0x2c target (material 0x50010000: name +0x1c, textures +0x50 / +0x54), +0x40 file name, +0x44
start delay, +0x48 reverse delay, +0x4c FPS, +0x50 frames, +0x54 play mode, +0x58 alpha mode, +0x5c frames buffer,
+0x60 frame, +0x64 width, +0x68 height, +0x6c time, +0x70 buffer, +0x74 step, +0x78 IGetFrame, +0x7c HBINK
(0x50003000: Width, Height, Frames), +0x80 Bink buffer, +0x84 texture unit, +0x88 &texture slot (0x50001000 ->
texture 0x50002000: refcount +0x18, pixels +0x3c, flag +0x51), +0x8c alpha, +0x90 skip frames.
Keys (defaults in DEF): mode alpha amode frames frame w h time step getframe bink fps sd rd unit skip flag name
bw bh bf (Bink size) aw ah af (AVIStreamInfo's frame size / length), bwait (BinkWait's result).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import ENGINE_POPS, vtable, memargs  # noqa: E402

O, MAT, SLOT, TEX, BINK, NAME = 0x50000000, 0x50010000, 0x50001000, 0x50002000, 0x50003000, 0x50020000
DEF = dict(mode=0, amode=0, alpha=255, frames=3, frame=1, w=4, h=2, time=-0.01, step=1, getframe=1, bink=0,
           fps=20, sd=0.05, rd=0.03, unit=0, skip=1, flag=1, name=1, bw=5, bh=3, bf=2, aw=5, ah=3, af=2, bwait=-1,
           mname=1, ext=0, gettex=0, aopen=0, bopen=1, init=1, gfo=1, glob=0, same=1, ounit=0, otex=1, oth=1,
           mtex0=0, bbuf=1)


def main(argv):
    p = dict(DEF)
    for kv in argv:
        k, v = kv.split('=')
        p[k] = float(v) if k in ('time', 'sd', 'rd') else int(v, 0)
    f = lambda x: struct.pack('<f', x).hex()
    d = lambda x: struct.pack('<I', x & 0xffffffff).hex()
    body = ''.join([
        d(NAME if p['name'] else 0), f(p['sd']), f(p['rd']), d(p['fps']), d(p['frames']), d(p['mode']),
        d(p['amode']), d(0x50030000), d(p['frame']), d(p['w']), d(p['h']), f(p['time']), d(0x50040000),
        d(p['step']), d(0x50060000 if p['getframe'] else 0), d(BINK if p['bink'] else 0), d(0x50050000 if p['bbuf'] else 0),
        d(p['unit']), d(SLOT), d(p['alpha']), d(p['skip'] & 0xff)])
    # hand-made vftables (p1lib.py: known pops): this (Stop, slot 12) and the texture (DeleteMe, slot 10); the
    # imported function pointer WriteMessage points to a stub address
    vm1, vp1 = vtable(0x50080000, 0x50081000, ENGINE_POPS)
    vm2, vp2 = vtable(0x50082000, 0x50083000, ENGINE_POPS)
    out = memargs(vm1 + vm2 + [('%08x' % O, d(0x50080000)), ('%08x' % TEX, d(0x50082000)),
                               ('%08x' % 0x50070000, d(0x50084000))]) + vp1 + vp2
    out += ['--impdata', 'kernel.dll!?WriteMessage@@3P6AXPAD@ZA=' + d(0x50070000)]
    out += ['--ecx', 'k:0x%08x' % O,
           '--mem', '%08x=%s' % (O + 0x2c, d(MAT)),
           '--mem', '%08x=%s' % (MAT + 0x50, d(TEX) + d(TEX)),
           '--mem', '%08x=%s' % (O + 0x40, body),
           '--mem', '%08x=%s' % (SLOT, d(TEX)),
           '--mem', '%08x=%s' % (TEX + 0x50, '00' + ('01' if p['flag'] else '00')),
           '--mem', '%08x=%s' % (BINK, d(p['bw']) + d(p['bh']) + d(p['bf'])),
           '--mem', '%08x=%s' % (NAME, '6d6f7669652e62696b00'),       # "movie.bik\0"
           '--mem', '%08x=%s' % (MAT + 0x1c, d(0x50021000 if p['mname'] else 0))]
    # init path: strrchr's result (0: no extension; else the '.'), _strcmpi's (0: ".bik"), GetTexture's (0: new),
    # AVIStreamOpenFromFile's (0: opened), BinkOpen's (the HBINK or 0)
    out += ['--ret-of', 'imp:msvcr71.dll!strrchr=%d' % (NAME + 5 if p['ext'] else 0),
            '--ret-of', 'imp:msvcr71.dll!_strcmpi=%d' % (0 if p['ext'] == 1 else 1),
            '--ret-of', 'imp:kernel.dll!?GetTexture@sTextureManager@@QAEPAUsTexture@@PAD@Z=%d' % p['gettex'],
            '--ret-of', 'imp:avifil32.dll!AVIStreamOpenFromFileA=%d' % p['aopen'],
            '--ret-of', 'imp:binkw32.dll!_BinkOpen@8=%d' % (BINK if p['bopen'] else 0)]
    # AVIStreamInfo(pavi, psi, size) fills dwLength (+0x20) and rcFrame.right / bottom (+0x40 / +0x44)
    code = ('8b442408' + 'c74020' + d(p['af']) + 'c74040' + d(p['aw']) + 'c74044' + d(p['ah']) + '31c0' + 'c20c00')
    out += ['--code', 'imp:avifil32.dll!AVIStreamInfoA=' + code]
    if p['bwait'] >= 0:
        out += ['--ret-of', 'imp:binkw32.dll!_BinkWait@4=%d' % p['bwait']]
    if not p['init']:   # the tables already built (s_bInitTables, 0x10005020 in both builds)
        out += ['--name', 's_bInitTables=10005020,10005020', '--set', 's_bInitTables=0:1']
    if not p['gfo']:
        out += ['--ret-of', 'imp:avifil32.dll!AVIStreamGetFrameOpen=0']
    if p['glob']:
        # sMaterial::globallist -> M1 (its controllers' FindByID returns the other movietex OT, or 0), M1->next =
        # this material (glob=1) or 0 (glob=2); OT plays "movie.bik" (same=1) or "other"; its texture unit and
        # its material's texture (or 0)
        M1, OT, OTN, OM, OTEX = 0x50090000, 0x50092000, 0x50093000, 0x50094000, 0x50095000
        out += memargs([('%08x' % (M1 + 4), d(MAT if p['glob'] == 1 else 0)), ('%08x' % (M1 + 0x24), d(0x50091000)),
                        ('%08x' % (OT + 0x2c), d(OM)), ('%08x' % (OT + 0x40), d(OTN if not p['same'] else NAME)),
                        ('%08x' % (OT + 0x84), d(p['ounit'])), ('%08x' % OTN, '6f7468657200'),
                        ('%08x' % (OM + 0x50), d(OTEX if p['otex'] else 0) + d(OTEX if p['otex'] else 0))])
        out += ['--impdata', 'kernel.dll!?globallist@sMaterial@@2PAU1@A=' + d(M1),
                '--ret-of', 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=%d' % (OT if p['oth'] else 0)]
    if p['mtex0']:      # the material's texture slots empty
        out += memargs([('%08x' % (MAT + 0x50), d(0) + d(0))])
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
