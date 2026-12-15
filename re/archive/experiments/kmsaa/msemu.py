"""msemu.py --new OUT\\Kernel.dll FUNC <emuk4 args> [--poke-static ORIG=V[/W] ...]: differential emulation of
the functions the KERNEL_MSAA hooks touch (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11): K4's emuk4.py
(the fake IDirect3DDevice9 in pD3DDevice, the TU-static pairs, the K4-layout addresses moved to this build's
layout) with

  * the user32 imports of PresentFrame stubbed (SetRect, GetClientRect, the device-lost message loop);
  * the MSAA switches _MsRequest / _MsActive as new-only data (emucheck NEW_ONLY_DATA): their zero reads
    by our side (the hooks' tests; no SetMultiSampling request) are not compared, every other read is;
  * --poke-static ORIG=V[/W]: an initial value of the TU static at the original's address ORIG on both
    sides, our address found by emuk4's automatic pairs (relocated operands of byte-identical functions);
  * --fake-d3d (kcompose, 2026-11-21): Direct3DCreate9 returns a fake IDirect3D9 (0x860000) whose 17
    methods have names (d3d:<name>) and the stdcall pops of the SDK's d3d9.h, and CreateDevice stores the
    fake device into its out parameter.  Without it the object is generated memory: its calls have unknown
    pops, the stack drifts by the arguments of every call, and the two sides soon run on garbage that
    depends on their code addresses (return addresses read back as data; Init3DEngine seed 2 case 36,
    KERNEL_ASSESSMENT.md sections 12.4 and 13).

The original DLL is emulated from a copy, as in every K4 run (nothing of it is executed natively).
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
os.environ.setdefault('EMUCHECK_NEW_ONLY_DATA', '_MsRequest,_MsActive')
sys.path.insert(0, os.path.join(HERE, '..', 'k4emu'))
import emuk4  # noqa: E402

emuk4.emucheck.IMPORT_POP.update({
    'user32.dll!SetRect': 20, 'user32.dll!GetClientRect': 8, 'user32.dll!GetMessageA': 16,
    'user32.dll!TranslateMessage': 4, 'user32.dll!DispatchMessageA': 4})


D3DOBJ, D3DVT, D3DMETH = 0x00860000, 0x00860100, 0x00870000


def d3d_methods():
    """[(name, argument dwords incl. this)] of IDirect3D9's vtable, from the SDK header."""
    txt = open(emuk4.D3D9_H).read()
    body = txt[txt.index('DECLARE_INTERFACE_(IDirect3D9,'):txt.index('DECLARE_INTERFACE_(IDirect3DDevice9,')]
    out = []
    for m in re.finditer(r'STDMETHOD_?\(([^)]*)\)\s*\((THIS_?)([^)]*)\)', body):
        name = m.group(1).split(',')[-1].strip()
        n = 1 + (len([p for p in m.group(3).split(',') if p.strip()]) if m.group(2) == 'THIS_' else 0)
        out.append((name, n))
    assert len(out) == 17, len(out)
    return out


def install_fake_d3d():
    """--fake-d3d: the IDirect3D9 that Direct3DCreate9 returns, with named methods and known pops; returns
    the extra emucheck arguments (--pop per method, --ret-of for Direct3DCreate9)."""
    E = emuk4.emucheck
    meths = d3d_methods()
    names = {D3DMETH + 16 * i: 'd3d:%s' % n for i, (n, _) in enumerate(meths)}
    # CreateDevice(this, Adapter, Type, hWnd, Flags, pPP, ppDevice): *ppDevice = the fake device
    E.CODEHOOK['d3d:CreateDevice'] = bytes.fromhex('8B4C241C' 'C701') + struct.pack('<I', emuk4.DEV)
    pc = E.page_content

    def page_content(seed, case, page, fill):
        if page != D3DOBJ:
            return pc(seed, case, page, fill)
        b = bytearray(pc(seed, case, page, fill))
        struct.pack_into('<I', b, 0, D3DVT)
        for i in range(len(meths)):
            struct.pack_into('<I', b, D3DVT - D3DOBJ + 4 * i, D3DMETH + 16 * i)
        return bytes(b)
    E.page_content = page_content
    ident = E.Side.identity

    def identity(self, va):
        if va in names:
            return frozenset([names[va]])
        return ident(self, va)
    E.Side.identity = identity
    extra = ['--ret-of', 'imp:d3d9.dll!Direct3DCreate9=%#x' % D3DOBJ]
    for i, (_, c) in enumerate(meths):
        extra += ['--pop', '%x=%d' % (D3DMETH + 16 * i, 4 * c)]
    return extra


def poke_statics(argv, new):
    out, i = [], 0
    auto = None
    while i < len(argv):
        if argv[i] == '--fake-d3d':
            out += install_fake_d3d()
            i += 1
            continue
        if argv[i] == '--poke-static':
            o, v = argv[i + 1].split('=')
            w = 4
            if '/' in v:
                v, w = v.split('/')
                w = int(w)
            oa = int(o, 16)
            if auto is None:
                auto = emuk4.pairs(new, {})
            if oa not in auto:
                raise SystemExit('msemu: no pair for the static 0x%x' % oa)
            # our address already: straight into emuk4's list (its --poke would move a K4-layout address)
            emuk4.POKES.append((oa, auto[oa], int(v, 0) & ((1 << 8 * w) - 1), w))
            i += 2
            continue
        out.append(argv[i])
        i += 1
    return out


if __name__ == '__main__':
    argv = sys.argv[1:]
    sys.exit(emuk4.main(poke_statics(argv, argv[argv.index('--new') + 1])))
