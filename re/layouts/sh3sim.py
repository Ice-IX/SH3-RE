"""SH3Sim.act relink, first pass (docs/sh3sim.md): the game's 38 /GL (LTCG) objects and its 2
plain objects as verbatim blobs (tools/es_actblob.py); the CRT, thunks, IAT, import directory
and .reloc made by link 7.10.

The LTCG link model (docs/ltcg.md section 5) shows in the original:
  * .text: all LTCG code first (0x10001000-0x1003168e), then the import thunks and the pass-1
    CRT members (atonexit, crtdll, dllmain, sehprolg), then the members only the generated
    code needs (ftol2 and the _CIpow/_CIasin thunks: their imports are loaded after KERNEL32's
    DisableThreadLibraryCalls), then .text$yc/$yd (0x10031bd0-0x10032a5b);
  * data: the pass-1 CRT data (crtdll's scope tables right after the IAT) before the game's
    LTCG data, loadcfg and the security cookie after it.
The blob reproduces this with two pieces: the code object (first on the command line) and the
data object packaged as a library searched after msvcrt.lib (es_actblob.BlobLibPart); the late
CRT symbols are referenced through weak aliases (es_actblob.LateLib, as kernel.py's klate.lib).
Library order = import directory order: Kernel, property, MessageNet, SimData, FileManager,
Utils, MSVCR71, KERNEL32.

Since then the ltcgmatch MATCH functions of the reconstructed LTCG TUs are spliced into the
blob (tools/sim2_splice.py, below); layouts/sh3sim_src.py is the from-source /LTCG link.

Usage: python re/tools/relink.py re/layouts/sh3sim.py
Environment:
  SH3SIM_SRC     source tree of the LTCG TUs (default the E:\\ubi_projects build path)
  SH3SIM_SPLICE  0 disables the function splice
Tested by re/tests/test_relink_sh3sim.py and test_relink_sh3sim_ltcg.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib  # noqa: E402
import cameramanager as cm  # noqa: E402
import es_actblob  # noqa: E402
from envsim import ImpLib as _EnvImpLib  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\SH3Sim.act'   # the GWX copy is patched (H.sie + Stiebler)
EXPORT = r'E:\SH3\re\analysis\SH3Sim'
STEAM = r'E:\SH3\vanilla\steam'


class ImpLib(_EnvImpLib):
    def build(self, img, outdir):
        import mkimplib
        out = os.path.join(outdir, os.path.splitext(self.name)[0] + '.lib')
        if not os.path.exists(out):
            _, patched, wanted = mkimplib.build(self.dll, out, (IMAGE,), self.name)
            if patched != wanted:
                raise SystemExit('%s: %d/%d hints' % (out, patched, wanted))
        return out


# dllsupp (__fltused; masm, 15/3077) is loaded after code generation like ftol2
LATE = ['__fltused', '__ftol2', '__CIpow', '__CIasin']

LIBS = [
    Lib(os.path.join(cm.IMPLIB, 'Kernel.lib')),
    ImpLib(cm.PROPERTY_DLL, 'property.dll'),
    Lib(os.path.join(cm.IMPLIB, 'DrawLib.lib')),        # all-phantom DLL (Rich 93/3077 x17), see CFG
    ImpLib(os.path.join(STEAM, 'MessageNet.dll'), 'MessageNet.dll'),
    ImpLib(os.path.join(STEAM, 'SimData.dll'), 'SimData.dll'),
    ImpLib(os.path.join(STEAM, 'FileManager.dll'), 'FileManager.dll'),
    ImpLib(cm.UTILS_DLL, 'Utils.dll'),
    Lib(os.path.join(cm.VC7LIB, 'msvcrt.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    es_actblob.LateLib(LATE),
    Lib(os.path.join(cm.VC7LIB, 'oldnames.lib')),
]

CODE = [(0x10001000, 0x10032a5b)]
DATA = [(0x10033000, 0x10045e64)]

CFG = {
    'image': IMAGE,
    'export_dir': EXPORT,
    'text': [('.text', 0x10001000, 0x1003168e, 16)],
    'text_tail': [('.text$yc', 0x10031bd0, 0x10032a5b, 16)],
    'rdata': [('.rdata', 0x100332cc, 0x10039ad8, 4)],
    'xcu': [('.CRT$XCU', 0x1003c004, 0x1003c0e8, 4)],
    # the game .data under a name that sorts after .CRT$XIZ and before .data: link aligns each
    # section-name group to its largest contribution, and the late dllsupp's empty .data (align 16)
    # must not move the game data (the original's LTCG data come before the late CRT .data:
    # 0x1003c0f4, cookie 0x1003c560).  A layout device, not a property of the original objects.
    'data': [('.CRT$ZZ', 0x1003c0f4, 0x1003c560, 4)],
    'bss': [('.bss', 0x1003c568, 0x10045e54, 4)],
    'objects': [('code', CODE), ('data', DATA)],
    'lib_objects': {1: 8},        # the data object: a library searched after msvcrt.lib
    # Rich: 96/3077 x3 = the two blob objects + the CRT's; 100/3077 x38 = the /GL objects
    'extra_objects': [(100, 3077)] * 38,
    'late': LATE,
    'crt_refs': [(147, '_atexit'), (147, '__fltused'), (147, '__ftol2')],
    'crt_imports': ['__dllonexit', '_onexit', 'free', '_initterm', 'malloc', '_adjust_fdiv',
                    '__CppXcptFilter', '_except_handler3', 'DisableThreadLibraryCalls'],
    # Rich Import0 275 = 159 imports + 116 phantoms.  Placement: tools/es_iatfit.py fit 116
    # --dll DrawLib.dll@107 --cap property.dll=67 --cap Utils.dll=66 --cap MessageNet.dll=65
    # (greedy + annealing; 50 IAT slots still differ).  The all-phantom import library leaves its
    # DLL name string in .idata$6: .rdata is 12 bytes longer than without it, so the name has 10
    # or 11 characters (DrawLib.dll fits; StateMachine.dll gives a better IAT fit, 29, but 6
    # bytes too many).  Any library between property and MessageNet gives the two extra 93/3077
    # records.  The phantom names are arbitrary unused exports.
    'phantom_gaps': json.load(open(os.path.join(HERE, 'sh3sim_phantoms.json'))),
    'phantom_dll': ('DrawLib.dll', 107),
    # .reloc reserve: 2,592 DIR32 relocations of discarded COMDATs (measured); the phantom stubs
    # count twice each
    'reloc_ballast': 2361,
}

# Reconstructed LTCG TUs (docs/sh3sim.md "Relink"): their ltcgmatch MATCH functions replace the
# blob bytes at their original addresses (tools/sim2_splice.py: generated code of a scratch /LTCG
# link of these TUs, relocations bound by the original's targets).  SH3SIM_SPLICE=0 disables it.
SRC = os.environ.get('SH3SIM_SRC', r'E:\ubi_projects\silenthunter_root\silenthunter3\src\SH3Sim')   # SH3SIM_SRC: a scratch source tree
# Link order = object order (docs/sh3sim.md TU map); Sim.cpp first (it emits Sim.h's header
# inlines).  SimRefs.cpp is a FITTED placeholder for the callers in TUs not written yet.
LTCG_TUS = [os.path.join(SRC, t) for t in ('Sim.cpp', 'Airplane.cpp', 'CostalDefense.cpp', 'Hydro.cpp', 'Ship.cpp', 'Submarine.cpp', 'BoldsLauncher.cpp', 'Cannon.cpp', 'DCRack.cpp', 'Hedgehog.cpp', 'KGun.cpp', 'Searchlight.cpp', 'SubTorpedoSys.cpp', 'Turret.cpp', 'AIAirplane.cpp', 'AICostalDefense.cpp', 'AIFight.cpp', 'AIHumanSub.cpp', 'AIShip.cpp', 'AIUnit.cpp', 'Bold.cpp', 'Bomb.cpp', 'DepthCharge.cpp', 'Shell.cpp', 'Torpedo.cpp', 'LuTorpedo.cpp', 'FaTorpedo.cpp', 'AcousticTorpedo.cpp', 'SimNetEx.cpp', 'SimMessages.cpp', 'SimNet.cpp', 'SimLabel.cpp', 'Extensible.cpp', 'Funnel.cpp', 'Sensor.cpp', 'SimUnit.cpp', 'SimRefs.cpp')]
if os.environ.get('SH3SIM_SPLICE', '1') != '0':
    import sim2_splice
    CFG['ltcg_splice'] = LTCG_TUS
    CFG['splice_fn'] = sim2_splice.splices

PIECES = es_actblob.pieces(CFG, LIBS)

LINK_FLAGS = cm.LINK_FLAGS

TIMESTAMP = 0x42AE99A7


def POST(data):
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    # LateLib's alias objects have no @comp.id (a 0/0 Rich record the original lacks)
    return es_actblob.drop_late_rich(bytes(data), 0xE0)
