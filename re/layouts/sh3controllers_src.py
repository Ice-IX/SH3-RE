"""Whole-file rebuild of SH3Controllers.act from source (docs/sh3controllers.md, "From-source link"):
no blobs.

The FROM-SOURCE link.  re/layouts/sh3controllers.py is the HYBRID relink (original bytes + the
sh3match MATCH functions spliced in); this layout compiles every TU of src/SH3Controllers (STUB
and DIFF functions as written, placeholder TUs included) and links the objects with the import
libraries and the VC7.1 CRT, as layouts/camerabehavior_src.py does.  The residue therefore
measures how much is not reconstructed (missing/STUB code, emission order, data layout).

Objects (link order = alphabetical, case-insensitive, as the original's __FILE__ TUs): the
reconstructed TUs, then SC_Phantoms (FITTED, generated here, not source): one discardable COMDAT
stub per phantom import (`jmp [__imp_X]`, dropped by /OPT:REF, tools/relink.add_phantom_stubs),
standing for the dead callers of the 65 phantom imports of the Rich header (Import0 339 = 274 +
65).  The real split of the phantoms over the DLLs is unsolved (tools/cb_phsearch.py); this layout
makes the same choice as the hybrid: all 65 are MSVCP71 imports with the FITTED names of
layouts/sh3controllers_phantoms.json.  SC_Phantoms also carries the `.reloc` ballast (FITTED, a
dead-code relocation stand-in, not recovered): one unreferenced rdata COMDAT with RELOC_BALLAST (382
since the P5 review, 403 since the rsw pass, 402 before) DIR32 relocations, standing for the relocations of the original's
discarded COMDATs; the count gives the original's .reloc VirtualSize 0x3184 and file size (without
it .reloc is 0x2e60, one page short).  SCSRC_BALLAST overrides the count.
Libraries in import descriptor order (layouts/sh3controllers.py LIBS).  The export directory's
module name ("SH3Controllers.act") comes from a .def without EXPORTS (the exports are the
dllexport rtClass members of TRuntime.h).

SC4_PROJECT overrides the source directory (scratch copies, tools/ss_scratch.py style).

Usage: python re/tools/relink.py re/layouts/sh3controllers_src.py
Tested by re/tests/test_relink_sh3controllers_src.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import coff  # noqa: E402
import relink  # noqa: E402
from relink import Lib, Obj  # noqa: E402
from cb_actblob import HintImpLib  # noqa: E402
import cameramanager as cm  # noqa: E402  (CompiledObj)

IMAGE = r'E:\SH3\vanilla\steam\SH3Controllers.act'      # == the GWX copy
IMPLIB = r'E:\SH3\build\implib'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
SRC = os.environ.get('SC4_PROJECT') or r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Controllers'

LIBS = [
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    HintImpLib(r'E:\SH3\vanilla\steam\property.dll', 'property.dll', IMAGE),
    Lib(os.path.join(IMPLIB, 'StateMachine.lib')),
    HintImpLib(r'E:\SH3\vanilla\steam\FileManager.dll', 'FileManager.dll', IMAGE),
    HintImpLib(r'E:\SH3\GWX\Utils.dll', 'Utils.dll', IMAGE),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(IMPLIB, 'msvcprt.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

PHANTOMS = json.load(open(os.path.join(HERE, 'sh3controllers_phantoms.json')))
# .reloc reserve (FITTED): DIR32 relocations of the original's discarded COMDATs (dead code) that the
# compiled objects do not bring themselves, tuned to the original's .reloc size (the hybrid's 757)
RELOC_BALLAST = int(os.environ.get('SCSRC_BALLAST', '382'))   # 382 (P5 functional review, 2026-11-21: the fixed functions carry 21 more compiled relocations); 403 (rsw pass, 2026-11-10: one compiled relocation fewer); 402 (rb pass)
TUS = sorted((f for f in os.listdir(SRC) if f.lower().endswith('.cpp')), key=str.lower)


class PhantomObj(Obj):
    """SC_Phantoms.obj (FITTED, generated): the discardable dead callers of the phantom imports."""

    def __init__(self, imports):
        self.imports = list(imports)
        Obj.__init__(self, None)

    def build(self, img, outdir):
        """Write SC_Phantoms.obj: one discardable jmp [__imp_X] stub per phantom import, plus the
        .reloc ballast COMDAT."""
        obj = coff.CoffObject()
        obj.machine = 0x14C
        undef = {}
        relink.add_phantom_stubs(obj, 'SC_Phantoms', self.imports, undef)
        if RELOC_BALLAST:
            # link 7.10 reserves 2 bytes of .reloc per DIR32 relocation of its inputs, discarded COMDATs
            # included (docs/kernel.md): one unreferenced COMDAT (rdata kind, outside link's code ICF,
            # dropped by /OPT:REF) carries the relocations of the original's dead code (es_actblob's
            # reloc_ballast).  FITTED count, not recovered code.
            bsec = obj.add_section(coff.Section('.rdata', relink.SECTION_FLAGS['rdata'] | coff.SCN_LNK_COMDAT |
                                                coff.align_flag(4), bytes(4 * RELOC_BALLAST)))
            bsym = obj.add_section_symbol(bsec, comdat_sel=2)
            obj.add_symbol('$sc_ballast', 0, bsec.index, coff.SYM_CLASS_EXTERNAL, 0)
            bsec.relocs = [coff.Reloc(4 * i, bsym, coff.IMAGE_REL_I386_DIR32) for i in range(RELOC_BALLAST)]
        obj.assign_indices()
        out = os.path.join(outdir, 'SC_Phantoms.obj')
        obj.save(out)
        return out


class DefFile(object):
    """Writes the .def (module name only) into the output directory; not a link input."""
    path = None

    def build(self, img, outdir):
        DefFile.path = os.path.join(outdir, 'SH3Controllers_src.def')
        with open(DefFile.path, 'w') as f:
            f.write('LIBRARY "SH3Controllers.act"\n')
        return None


_DEF = DefFile()
PIECES = [cm.CompiledObj(os.path.join(SRC, f)) for f in TUS] + [PhantomObj(PHANTOMS)] + list(LIBS)


class _Flags(list):
    """LINK_FLAGS, evaluated lazily: the /DEF path is only known once the first piece is built."""

    def __iter__(self):
        base = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
                '/OPT:REF', '/OPT:ICF', '/BASE:0x10000000']
        if DefFile.path is None:
            raise RuntimeError('DefFile not built')
        return iter(base + ['/DEF:' + DefFile.path])


LINK_FLAGS = _Flags()

# the .def must exist before the link: build it with the first object
_first = PIECES[0]
_first_build = _first.build


def _build_first(img, outdir, _b=_first_build):
    _DEF.build(img, outdir)
    return _b(img, outdir)


_first.build = _build_first


def _timestamp():
    with open(IMAGE, 'rb') as f:
        data = f.read(0x400)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    return struct.unpack_from('<I', data, lfanew + 8)[0]


TIMESTAMP = _timestamp()


def POST(data):
    """Timestamps (file header, export directory) as in the original; the Rich header is the link's own."""
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    nsec = struct.unpack_from('<H', data, lfanew + 6)[0]
    opt = lfanew + 24
    exp_rva = struct.unpack_from('<I', data, opt + 96)[0]
    secs = opt + struct.unpack_from('<H', data, lfanew + 20)[0]
    for i in range(nsec):
        vs, va, _, raw = struct.unpack_from('<IIII', data, secs + 40 * i + 8)
        if va <= exp_rva < va + vs:
            struct.pack_into('<I', data, raw + exp_rva - va + 4, TIMESTAMP)
    return bytes(data)
