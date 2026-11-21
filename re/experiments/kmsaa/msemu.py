"""msemu.py --new OUT\\Kernel.dll FUNC <emuk4 args> [--poke-static ORIG=V[/W] ...]: differential emulation of
the functions the KERNEL_MSAA hooks touch (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11): K4's emuk4.py
(the fake IDirect3DDevice9 in pD3DDevice, the TU-static pairs, the K4-layout addresses moved to this build's
layout) with

  * the user32 imports of PresentFrame stubbed (SetRect, GetClientRect, the device-lost message loop);
  * the MSAA switches _MsRequest / _MsActive as new-only data (emucheck NEW_ONLY_DATA): their zero reads
    by our side (the hooks' tests; no SetMultiSampling request) are not compared, every other read is;
  * --poke-static ORIG=V[/W]: an initial value of the TU static at the original's address ORIG on both
    sides, our address found by emuk4's automatic pairs (relocated operands of byte-identical functions).

The original DLL is emulated from a copy, as in every K4 run (nothing of it is executed natively).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
os.environ.setdefault('EMUCHECK_NEW_ONLY_DATA', '_MsRequest,_MsActive')
sys.path.insert(0, os.path.join(HERE, '..', 'k4emu'))
import emuk4  # noqa: E402

emuk4.emucheck.IMPORT_POP.update({
    'user32.dll!SetRect': 20, 'user32.dll!GetClientRect': 8, 'user32.dll!GetMessageA': 16,
    'user32.dll!TranslateMessage': 4, 'user32.dll!DispatchMessageA': 4})


def poke_statics(argv, new):
    out, i = [], 0
    auto = None
    while i < len(argv):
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
