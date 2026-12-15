"""t7cases_fixb_2.py: round 2 slice fix_b, part 2 of the per-entry T7 emulator cases (the method and helpers:
t7cases_fixb.py; run by run_t7_fixb.py, which imports every t7cases_fixb_*.py part)."""
import struct

from t7cases_fixb import *  # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real,
                          M, P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME)

MOD = 'module'
PART = 't7cases_fixb_2'


def acase2(*a, **kw):
    kw[MOD] = PART
    acase(*a, **kw)


def calls_to(r, s):
    return [c for c in r['calls'] if any(s in x for x in c['callee'])]


# --------------------------------------------------------------------------- Kernel: sTexture (A2-CPK-02)
DEVICE = (0x100775a4, '?pD3DDevice@@3PAUIDirect3DDevice9@@A')


def _tex(rt, tex, data_format=0, typ=1, auto=1):
    """sTexture obj(0): matFlags +0x38, pixels +0x3c, dataFormat +0x40, texFormat +0x44, type +0x48, data +0x4c =
    obj(1) (sTexData: tex +0 = obj(2) or 0, autoMip +0x24), renderTarget +0x50; the texture obj(2) (vtable obj(3):
    GenerateMipSubLevels slot 16, GetSurfaceLevel slot 18, a stub that writes no surface)."""
    ov = {obj(0) + 0x28: P(64) + P(64), obj(0) + 0x38: P(0) + P(0) + P(data_format) + P(5) + P(typ) + P(obj(1)) +
          bytes([rt]), obj(1): P(obj(2) if tex else 0) + bytes(0x20) + bytes([auto]) + bytes(3), obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3), 32))
    ov.update(fake_vtable(obj(5), 32))
    return (regs(ecx=obj(0), eax=obj(0), edi=obj(0)), [0] * 12, ov, {},
            [DEVICE + (P(obj(4)),)] if True else [])


TEX_OWN = [(obj(0) + 0x4c, obj(0) + 0x50), (obj(1), obj(1) + 4)]     # (the fix's tests of data->tex)
TEX_POPS = {obj(3) + 0x800 + 16 * 16: 4, obj(3) + 0x800 + 16 * 18: 12, obj(3) + 0x800 + 16 * 2: 4,
            obj(5) + 0x800 + 16 * 23: 36, obj(5) + 0x800 + 16 * 25: 32}

acase2('sTexture::UpdateMipMap', 'kernel', 0x1001a700, '?UpdateMipMap@sTexture@@QAEXXZ', 'void', 'A2-CPK-02',
       lambda: [_tex(1, 1, auto=1), _tex(1, 1, auto=0)],
       trig([('the texture was not created (tex NULL), autoMip set: no GenerateMipSubLevels through NULL',
              _tex(1, 0, auto=1), lambda r, o: returned(r) and not r['calls'])]),
       'trigger: UpdateMipMap returns when the creation failed', pops=TEX_POPS, own_reads=TEX_OWN)
acase2('sTexture::Update', 'kernel', 0x1001a610, '?Update@sTexture@@QAEXHHHHHHHHH@Z', 'void', 'A2-CPK-02',
       lambda: [_tex(0, 1), _tex(1, 1, 2), _tex(1, 1, 7)],
       trig([('a render target whose creation failed (tex NULL): no GetSurfaceLevel through NULL',
              _tex(1, 0, 0), lambda r, o: returned(r) and not r['calls'])]),
       'trigger: Update returns when the creation failed', pops=TEX_POPS, own_reads=TEX_OWN)


def _texload(tex_before, data_format=6):
    """Load of a render target (dataFormat 6, type 1) whose CreateTexture fails (the device obj(4), vtable obj(5):
    CreateTexture slot 23 a stub that writes no texture); tex_before: a texture an earlier Load left (obj(2))."""
    rg, args, ov, rets, data = _tex(0, tex_before, data_format, 1)
    ov[obj(4)] = P(obj(5))
    ov[obj(0) + 0x30] = P(1)                     # depth 1
    if data_format == 0:
        ov[obj(0) + 0x3c] = P(obj(6))            # pixels: a 64 x 64 32-bit image
        ov[obj(6)] = bytes(64 * 64 * 4)
    return rg, args, ov, rets, data


def _texload_trigger(pair, f):
    out = []
    for before, fmt, desc in ((0, 6, 'no texture'), (1, 6, 'an old texture left in data->tex'),
                              (0, 0, 'a 64 x 64 image texture (dataFormat 0), no texture')):
        ro, r = run2(pair, f, _texload(before, fmt))
        rel = calls_to(r, slot(obj(3), 2))
        what = ('render target' if fmt == 6 else 'image') + ', CreateTexture fails, ' + desc
        out.append(('%s: renderTarget = 0, dataSize = 0 (Load returns false)%s (1.4b: %s)' % (
                    what, ', the old texture released and cleared' if before else '', ro['outcome']),
                    written(r, obj(0) + 0x50, 1) == b'\0' and wint(r, obj(0) + 0x34) == 0 and
                    (not before or (len(rel) == 1 and wint(r, obj(1)) == 0))))
    return out


acase2('sTexture::Load', 'kernel', 0x10019910, '?Load@sTexture@@QAE_NXZ', 'bool', 'A2-CPK-02',
       lambda: [_tex(1, 1, 6), _tex(0, 1, 0)],
       _texload_trigger,
       'trigger: a render target whose creation fails is not left a render target, what was created is released',
       pops=TEX_POPS, follow=[(None, '?StabLoadFailed@@YAXPAUsTexture@@@Z')],
       )
