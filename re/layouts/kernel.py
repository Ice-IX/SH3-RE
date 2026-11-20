"""Whole-file relink of Kernel.dll (see docs/kernel.md, "Whole-file relink").

Link model (recovered from the image and from experiments, docs/ltcg.md section 5):
  * the 12 game objects were /GL; link /LTCG emits their code FIRST in .text (before every
    non-/GL object, whatever the command-line order) but their data (.rdata/.data/.bss)
    AFTER the data of every non-/GL object loaded in pass 1;
  * d3dx9.lib (static, VC6-era: D3DX9 + its libjpeg/zlib loaders) and the cServer/cAnswer
    library object are non-/GL library members (blob pieces here);
  * msvcrt.lib members: pass-1 ones (crtdll, atonexit, dllmain, sehprolg, chkstk, ullshr,
    initsect) and the ones only LTCG code generation references (secchk, seccinit, seccook,
    ftol2), whose code/data come after the game's;
  * import libraries: d3d9 (searched before d3dx9.lib: the Direct3DCreate9 thunk sits
    between the game code and D3DX), kernel32, user32, gdi32, advapi32, msvcrt, wsock32.

Game translation units are either compiled from source with /GL (KERNEL_COMPILED) or blob
pieces.  Blob pieces carry a COFF relocation for every base relocation of the original
(.reloc) and for every cross-piece call/jump of the Ghidra export, so the relinked .reloc
and the code bytes follow the pieces wherever they land.

With compiled TUs (class Assembly):
  * blob game code cannot sit between /GL objects by command-line position (LTCG code always
    comes first), so every blob TU is a COMDAT and the layout links with /ORDER: the compiled
    objects' functions in their LTCG order, blob TUs and carves at their original places.
    Functions LTCG made static cannot be ordered (LNK4037) and land after the ordered ones;
  * game data is split into items (referenced addresses) labelled with a TU; the items of
    compiled TUs are dropped, the others stay in the K.data blob;
  * trial links resolve the rest: a name compiled code references that no compiled object
    defines gets a carve (blob copy of that function / data item of the original); a header
    inline a blob TU and a compiled object both define is offered by the blob as its own
    COMDAT (selection LARGEST: KERNEL_SEL), or renamed in the blob when the compiled copy is
    not a COMDAT; names with no known address get a `ret` stub;
  * measurement fillers (KERNEL_PAD): int3 COMDATs after each TU and <group>$zz data, grown
    until every TU starts at its original address and each data group keeps its size, so
    the residue stays local to what differs.  They vanish (size 0) once a TU matches.

Environment:
  KERNEL_COMPILED   comma list of TUs compiled from source (Kernel,UserInput,Lights,Load,
                    Math,Object,Runtime), 'none', or 'all' (every TU with a source file).
                    Default: DEFAULT_COMPILED.
  KERNEL_ORDER=0    no /ORDER: compiled code is one contiguous run, blobs follow it.
  KERNEL_CARVES=0   compiled TUs do not get blob carves for their unwritten functions.
  KERNEL_PAD=0      no measurement fillers.
  KERNEL_OUT        directory for the compiled objects and trial links (default BUILD).
  KERNEL_D3DX=lib   link the real DirectX 9.0a d3dx9.lib instead of the D3DX blob piece.
  KERNEL_PHANTOMS   experimentation hook: phantom imports as "k:DLL,k:DLL" (see PHANTOMS).
  KERNEL_SEL        COMDAT selection of the blob TU sections (default 6 = LARGEST).
  KERNEL_FILLDBG    log the filler state of every padded trial link to stderr.
  RELINK_BUILD      build directory (default E:\\SH3\\build\\relink\\kernel; header_guard sets
                    a private one).
  SH3_VC71          toolchain directory (default E:\\tools\\vc71).

Usage: python re/tools/relink.py re/layouts/kernel.py
Tested by re/tests/test_relink_kernel.py.
"""
import bisect
import json
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), 'tools')
sys.path.insert(0, TOOLS)
import coff  # noqa: E402
from coff import CoffObject, Section  # noqa: E402
from delink import rel32_field  # noqa: E402
from image import Image  # noqa: E402
from layoututil import ordered_imports, place_member_symbols  # noqa: E402
from mkimplib import collect_hints, patch_hints  # noqa: E402
from relink import Lib, Obj, SECTION_FLAGS, kind_of  # noqa: E402

IMAGE = r'E:\SH3\GWX\Kernel.dll'          # identical to the Steam copy
BUILD = os.environ.get('RELINK_BUILD') or r'E:\SH3\build\relink\kernel'   # header_guard sets a private dir
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Kernel'
EXPORT = os.path.join(os.path.dirname(HERE), 'analysis', 'Kernel')
REPORTS = os.path.join(os.path.dirname(HERE), 'progress', 'kernel', 'silenthunter3', 'src', 'Kernel')
VC = os.environ.get('SH3_VC71', r'E:\tools\vc71')
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
PSDK = r'E:\tools\psdk2003\common\Lib'
MSVCRT = os.path.join(VC7LIB, 'msvcrt.lib')

# ---------------------------------------------------------------------------- the image
# Game translation units in object (= link) order with their .text ranges (kernel.md, "TU
# boundaries").  cpp: the source file, None while the TU is not written at all.
TUS = [
    ('Kernel', 0x10001000, 0x10005cd0, 'Kernel.cpp'),
    ('UserInput', 0x10005cd0, 0x10005e40, 'UserInput.cpp'),
    ('Lights', 0x10005e40, 0x10007060, 'Lights.cpp'),
    ('Load', 0x10007060, 0x1000a250, 'Load.cpp'),
    ('Math', 0x1000a250, 0x1000c5b0, 'Math.cpp'),
    ('Object', 0x1000c5b0, 0x10010a70, 'Object.cpp'),
    ('OTLENG_dx', 0x10010a70, 0x10018110, 'OTLENG_dx.CPP'),     # one object (kernel.md "D3D TUs")
    ('Runtime', 0x10018110, 0x100194f0, 'Runtime.cpp'),
    ('TEXMGR_dx', 0x100194f0, 0x1001bd60, 'TEXMGR_dx.CPP'),     # incl. the surface helpers 0x1001b6f0-
    ('tga', 0x1001bd60, 0x1001c3b4, 'tga.cpp'),
]
TU_NAMES = [t[0] for t in TUS]
GAME_TEXT = (0x10001000, 0x1001c3b4)

# Game data blocks (LTCG output: after all pass-1 non-/GL data).
G_RDATA = (0x10055b34, 0x10056a68)     # COMDAT vftables, per-object blocks, __real@ constants
G_DATA = (0x100680a0, 0x10069640)
G_BSS = (0x1006ba48, 0x10077cac)
G_YC = (0x10047930, 0x10047a60)        # dynamic initializers ($E), .text$yc
G_YD = (0x10047a60, 0x10047aeb)        # atexit destructor thunks, .text$yd
G_XCU = (0x1005f008, 0x1005f028)       # .CRT$XCU pointers to the initializers

# Static d3dx9.lib (kernel.md, "The third-party range is D3DX9"); one blob piece.
X_SECTIONS = [('.text', 0x1001c3ba, 0x10046d60, 2), ('.text$x', 0x10047926, 0x10047930, 2),
              ('.rdata', 0x10048190, 0x10055b08, 8), ('.xdata$x', 0x10056a84, 0x10056ad4, 4),
              ('.data', 0x1005f040, 0x100680a0, 16), ('.bss', 0x10069650, 0x1006ba38, 16)]
# cServer/cAnswer (WSOCK32 network code), a non-/GL library object (its code ends with one
# int3 of padding; the _purecall thunk follows 2-aligned).  Compiled from CSERVER_SOURCE with
# its own build.json (plain /O2 /Gy, no /GL); N_SECTIONS is the blob it falls back to.
N_SECTIONS = [('.text', 0x10046d60, 0x100473e2, 16), ('.bss', 0x1006ba38, 0x1006ba40, 4)]
CSERVER_SOURCE = os.path.join(PROJECT, 'cServer', 'cServer.cpp')

IAT = (0x10048000, 0x10048190)
# Section groups of the original (start, end): their sizes are the targets of the data fillers.
DATA_GROUPS = {'.rdata': (0x10048190, 0x10056a74), '.data': (0x1005f040, 0x10069644),
               '.bss': (0x10069650, 0x10077cbc)}
D3D9_THUNK = 0x1001c3b4
CRT_WINDOWS = [(0x100473e2, 0x10047926), (0x10055b08, 0x10055b34), (0x10056a68, 0x10056a84),
               (0x1005f000, 0x1005f040), (0x10069640, 0x10069650), (0x1006ba40, 0x1006ba48),
               (0x10077cac, 0x10077cbc)]
CRT_MEMBERS = ['crtdll.obj', 'atonexit.obj', 'dllmain.obj', 'sehprolg.obj', 'secchk.obj', 'seccinit.obj',
               'seccook.obj', 'chkstk.obj', 'ullshr.obj', 'initsect.obj', 'ftol2.obj', 'ehprolog.obj']
# CRT symbols only LTCG code generation references in the original link: their members
# (secchk, seccinit, seccook, ftol2) are loaded by the library search after code generation,
# so their code and data follow the game's.  Blob pieces reference them through weak
# aliases defined in a library searched after kgame.lib (klate.lib): link resolves an alias
# one library round later, as it does OLDNAMES aliases.
LATE_CRT = ['___security_cookie', '@__security_check_cookie@4', '__ftol2']
# link 7.10 reserves .reloc for every DIR32 relocation of its inputs, including those of
# COMDATs /OPT:REF then discards (2 bytes each; measured).  The original's .reloc is 0x5f8a
# for 0x411c of data: 3,639 relocations more than the kept pieces carry.  They are most likely
# d3dx9.lib's discarded COMDAT functions (VC6 /Gy objects); the d3dx9 piece carries them as
# one discarded COMDAT.
RELOC_BALLAST = 3639
# With the real d3dx9.lib (KERNEL_D3DX=lib) its members' discarded COMDATs supply 3,425 of
# them; the other 214 are not D3DX's (most likely the game /GL objects' discarded duplicate
# COMDATs) and stay as ballast on the game data piece.
RELOC_BALLAST_LIB = 214
# The real d3dx9.lib: DirectX 9.0a SDK (D3DX of December 2002), at E:\tools\dxsdk_2003 (read-only;
# kernel.md "DirectX SDK provenance").  KERNEL_D3DX=lib links it instead of the blob piece:
# references into the D3DX range then bind to the library's own symbols (located with
# tools/libsyms.py), and its members bring their real discarded COMDATs (no ballast needed).
D3DX_LIB = r'E:\tools\dxsdk_2003\Lib\d3dx9.lib'
D3DX_MODE = os.environ.get('KERNEL_D3DX', 'blob')
# compiler-generated COMDATs both the game and D3DX define; the original keeps the game's copy
# (D3DX's CBlt::BltCopy calls 0x10006a50, TF_Row's ??_E calls 0x10001330)
D3DX_SHARED_CODE = {0x10006a50: '??_H@YGXPAXIHP6EPAX0@Z@Z', 0x10001330: '??_I@YGXPAXIHP6EX0@Z@Z'}
# operator new/delete: D3DX's calls bind to the game's definitions (ICF-folded with
# delete[] and the file/line new), not to MSVCR71's
D3DX_ENTRIES = {0x1001d320: '_D3DXMatrixMultiply@12', 0x10020400: '_D3DXAssembleShader@28',
                0x1002053b: '_D3DXLoadSurfaceFromMemory@40', 0x1002098a: '_D3DXFilterTexture@16'}
D3DX_GAME_DEFS = {0x10001000: '??3@YAXPAX@Z', 0x1000c5b0: '??2@YAPAXI@Z'}


def d3dx_names(outdir):
    """{va: symbol} of the d3dx9.lib members located in the image (cached per library mtime)."""
    import json
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
    import libsyms
    cache = os.path.join(outdir, 'd3dx_names_%d.json' % int(os.path.getmtime(D3DX_LIB)))
    if os.path.exists(cache):
        return {int(k, 16): v for k, v in json.load(open(cache)).items()}
    names = libsyms.locate(D3DX_LIB, IMAGE, X_SECTIONS[0][1], X_SECTIONS[0][2])[0]
    # d3dxmath.obj's CPU-dispatch stubs (_D3DXMatrixMultiply@12: jmp [pointer], 6 bytes, too
    # few unrelocated bytes to locate) sit right before their x87 body ?c_D3DX...@@
    img = open(IMAGE, 'rb').read()
    pe = __import__('pefile').PE(data=img)
    stubs = libsyms.stub_names(D3DX_LIB)
    for va, n in list(names.items()):
        if n.startswith('?c_D3DX'):
            stub = va - 6
            off = pe.get_offset_from_rva(stub - pe.OPTIONAL_HEADER.ImageBase)
            if img[off:off + 2] == b'\xff\x25':
                fn = n[3:n.index('@@')]
                for m in stubs:
                    if m.startswith('_' + fn + '@'):
                        names.setdefault(stub, m)
    json.dump({'%08x' % k: v for k, v in names.items()}, open(cache, 'w'))
    return names


# Phantom imports: loaded by the original link, dropped by /OPT:REF (Rich Import0 117, 93
# kept), so they take part in link's IAT qsort.  (k, DLL): korder references an import of
# that DLL the original does not keep, just before the k-th import of the hint/name load
# order (an unused import name: only the DLL label matters to the qsort).
PHANTOMS = []
if os.environ.get('KERNEL_PHANTOMS') is not None:     # experimentation hook: "k:DLL,k:DLL"
    PHANTOMS = [(int(x.split(':', 1)[0]), x.split(':', 1)[1]) for x in os.environ['KERNEL_PHANTOMS'].split(',') if x]
# MSVCR71 functions some game code calls by their old POSIX names (mkdir, stat, utime,
# strcmpi): OLDNAMES.lib aliases them, so the original loaded them one round later
# (they follow WSOCK32 in the hint/name table).
OLDNAME_IMPORTS = {'__imp___mkdir': '__imp__mkdir', '__imp___stat': '__imp__stat',
                   '__imp___utime': '__imp__utime', '__imp___strcmpi': '__imp__strcmpi'}
# msvcrt.lib static members loaded in the first library round, by their trigger symbol and
# the MSVCR71 import loaded just before them (from the original .text order).
STATIC_TRIGGERS = [('_atexit', '_purecall'), ('__DllMainCRTStartup@12', 'memmove'), ('__fltused', 'memmove'),
                   ('__EH_prolog', '__CxxFrameHandler'), ('__chkstk', 'tolower'), ('__aullshr', '_CIasin'),
                   ('__RTC_Initialize', '_initterm'), ('_DllMain@12', '__CppXcptFilter'),
                   ('__SEH_prolog', '__CppXcptFilter')]

# ---------------------------------------------------------------------------- configuration
SOURCES = {name: cpp for name, lo, hi, cpp in TUS if cpp}
DEFAULT_COMPILED = [name for name, lo, hi, cpp in TUS if cpp]   # every TU with a source


def _compiled_from_env():
    """The TUs to compile from source, in TU order, as KERNEL_COMPILED selects them."""
    v = os.environ.get('KERNEL_COMPILED')
    if v is None:
        return list(DEFAULT_COMPILED)
    if v in ('', 'none'):
        return []
    if v == 'all':
        return [n for n in TU_NAMES if n in SOURCES]
    out = [x.strip() for x in v.split(',') if x.strip()]
    for x in out:
        if x not in SOURCES:
            raise SystemExit('KERNEL_COMPILED: %s has no source' % x)
    return [n for n in TU_NAMES if n in out]


COMPILED = _compiled_from_env()
ALL_COMPILED = all(name in COMPILED for name, lo, hi, cpp in TUS)
USE_ORDER = os.environ.get('KERNEL_ORDER') != '0'
USE_CARVES = os.environ.get('KERNEL_CARVES') != '0'
USE_PAD = os.environ.get('KERNEL_PAD') != '0'


# ---------------------------------------------------------------------------- export data
def _tsv(name):
    with open(os.path.join(EXPORT, name), encoding='latin1') as f:
        return [line.rstrip('\n').split('\t') for line in f]


def exports():
    """[(va, name)] of the original's exports."""
    return [(int(p[1], 16), p[2]) for p in _tsv('exports.tsv') if len(p) > 2]


def base_relocs(img):
    import pefile
    pe = pefile.PE(img.path)
    out = []
    for blk in pe.DIRECTORY_ENTRY_BASERELOC:
        for e in blk.entries:
            if e.type == 3:
                out.append(img.base + e.rva)
    pe.close()
    return sorted(out)


def flow_refs():
    out = []
    for p in _tsv('refs.tsv'):
        if len(p) > 2 and p[2] in ('UNCONDITIONAL_CALL', 'UNCONDITIONAL_JUMP', 'CONDITIONAL_JUMP',
                                   'CONDITIONAL_CALL'):
            out.append((int(p[0], 16), int(p[1], 16)))
    return out


def function_starts():
    out = set()
    with open(os.path.join(EXPORT, 'functions.jsonl')) as f:
        for line in f:
            r = json.loads(line)
            if not r.get('external') and not r.get('thunk'):
                out.add(int(r['entry'], 16))
    return sorted(out)


# ---------------------------------------------------------------------------- import libraries
def import_libs(outdir):
    """{key: path} of the import libraries, with the original hints where the SDK copies differ."""
    d = os.path.join(outdir, 'implib')
    os.makedirs(d, exist_ok=True)
    user32 = os.path.join(d, 'user32.lib')
    patch_hints(os.path.join(PSDK, 'User32.Lib'), user32, collect_hints([IMAGE], 'USER32.dll'))
    d3d9 = os.path.join(d, 'd3d9.lib')
    if not os.path.exists(d3d9):
        deff = os.path.join(d, 'd3d9.def')
        with open(deff, 'w') as f:
            f.write('LIBRARY "d3d9.dll"\nEXPORTS\n    Direct3DCreate9@4\n')
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        p = subprocess.run([os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/machine:ix86', '/def:' + deff,
                            '/out:' + d3d9], capture_output=True, text=True, env=env, cwd=d)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
        # the SDK's d3d9.lib imports the undecorated name (IMPORT_NAME_UNDECORATE)
        from arlib import members
        data = bytearray(open(d3d9, 'rb').read())
        for m in members(d3d9):
            if m.is_short_import:
                off = m.offset + 60 + 18
                flags = struct.unpack_from('<H', data, off)[0]
                struct.pack_into('<H', data, off, (flags & ~0x1c) | (3 << 2))
        with open(d3d9, 'wb') as f:
            f.write(data)
    return {
        'd3d9': d3d9,
        'kernel32': os.path.join(VC, 'lib', 'kernel32.lib'),
        'user32': user32,
        'gdi32': os.path.join(PSDK, 'Gdi32.Lib'),
        'advapi32': os.path.join(PSDK, 'AdvAPI32.Lib'),
        'msvcrt': MSVCRT,
        'wsock32': os.path.join(PSDK, 'WSock32.Lib'),
        'oldnames': os.path.join(VC7LIB, 'oldnames.lib'),
    }


# ---------------------------------------------------------------------------- pieces
class Piece:
    """A blob piece: verbatim original bytes in COFF sections, with relocations.

    sections: [(coff name, start, end, align[, comdat symbol])] -- a 5th element makes the
              section a COMDAT (selection ANY) defined by that symbol (for /ORDER)
    symbols:  {name: va} defined (external); va may be a section's end
    relocs:   {site: (symbol | ('$sec', va), type, target)}; ('$sec', va) binds to the
              containing section's own symbol (internal reference)
    weak:     {weak name: default name}
    """

    def __init__(self, name, sections, comp_id=(96, 3077), feat=1):
        self.name, self.sections, self.comp_id, self.feat = name, list(sections), comp_id, feat
        self.symbols, self.relocs, self.weak, self.refs = {}, {}, {}, []
        self.ballast = 0     # DIR32 relocations in a discarded COMDAT (see RELOC_BALLAST)

    def section_of(self, va, allow_end=False):
        for k, s in enumerate(self.sections):
            if s[1] <= va < s[2] or (allow_end and va == s[2]):
                return k
        return None

    def owns(self, va):
        return self.section_of(va) is not None

    def build(self, img, outdir):
        """Write the piece as <outdir>/<name>.obj: sections with the original bytes, symbols,
        relocations (fields rewritten to the addend that reproduces the original bytes),
        weak aliases, the .reloc ballast COMDAT and the @comp.id / @feat.00 symbols."""
        obj = CoffObject()
        secs = []
        for spec in self.sections:
            name, start, end, align = spec[:4]
            k = kind_of(name)
            chars = SECTION_FLAGS[k] | coff.align_flag(align)
            if len(spec) > 4:
                chars |= coff.SCN_LNK_COMDAT
            sec = Section(name, chars, b'', end - start) if k == 'bss' else Section(name, chars, img.read(start, end - start))
            obj.add_section(sec)
            secs.append(sec)
        secsyms = []
        for spec, sec in zip(self.sections, secs):
            secsyms.append(obj.add_section_symbol(sec, comdat_sel=int(os.environ.get("KERNEL_SEL", "6")) if len(spec) > 4 else 0))
            if len(spec) > 4:
                obj.add_symbol(spec[4], 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        defined = {}
        for sym, va in sorted(self.symbols.items(), key=lambda kv: kv[1]):
            k = self.section_of(va)
            if k is None:
                k = self.section_of(va, allow_end=True)
            if k is None:
                raise ValueError('%s: symbol %s @%#x outside the piece' % (self.name, sym, va))
            spec = self.sections[k]
            if len(spec) > 4 and spec[4] == sym:
                continue
            code = kind_of(spec[0]) == 'code'
            defined[sym] = obj.add_symbol(sym, va - spec[1], secs[k].index, coff.SYM_CLASS_EXTERNAL, 0x20 if code else 0)
        undef = {}

        def ref(sym):
            if sym in defined:
                return defined[sym]
            if sym not in undef:
                undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            return undef[sym]

        for sym in self.refs:
            ref(sym)
        for weak, default in self.weak.items():
            d = ref(default)
            obj.assign_indices()
            undef[weak] = obj.add_symbol(weak, 0, 0, 105, 0, struct.pack('<II10x', d.index, 3))
        for site in sorted(self.relocs):
            sym, rtype, target = self.relocs[site]
            k = self.section_of(site)
            if k is None or self.section_of(site + 3) != k or kind_of(self.sections[k][0]) == 'bss':
                raise ValueError('%s: reloc site %#x outside its data' % (self.name, site))
            sec, start = secs[k], self.sections[k][1]
            if isinstance(sym, tuple):        # internal: the containing section's symbol
                t = self.section_of(sym[1]) if self.section_of(sym[1]) is not None else self.section_of(sym[1], True)
                s, target = secsyms[t], self.sections[t][1]
            else:
                s = ref(sym)
            off = site - start
            field = struct.unpack_from('<I', sec.data, off)[0]
            if rtype == coff.IMAGE_REL_I386_DIR32:
                addend = (field - target) & 0xFFFFFFFF
            else:
                addend = (field - (target - (site + 4))) & 0xFFFFFFFF
            struct.pack_into('<I', sec.data, off, addend)
            sec.relocs.append(coff.Reloc(off, s, rtype))
        if self.ballast:
            bk = getattr(self, 'ballast_kind', 'code')     # 'rdata': kept out of link's code ICF array
            sec = obj.add_section(Section('.text' if bk == 'code' else '.' + bk,
                                          SECTION_FLAGS[bk] | coff.SCN_LNK_COMDAT | coff.align_flag(4),
                                          bytes(4 * self.ballast)))
            ssym = obj.add_section_symbol(sec, comdat_sel=2)
            obj.add_symbol('__kballast_' + self.name.replace('.', '_'), 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
            sec.relocs = [coff.Reloc(4 * i, ssym, coff.IMAGE_REL_I386_DIR32) for i in range(self.ballast)]
        if self.comp_id:
            coff.comp_id_symbol(obj, *self.comp_id)
        if self.feat is not None:
            coff.feat_symbol(obj, self.feat)
        path = os.path.join(outdir, self.name + '.obj')
        obj.save(path)
        return path


class StaticLib(Obj):
    """A static library of pieces (link /lib), searched like the original's libraries."""

    def __init__(self, members, name):
        self.members, self.name = members, name
        Obj.__init__(self, None)

    def build(self, img, outdir):
        objs = [m.build(img, outdir) for m in self.members]
        libp = os.path.join(outdir, self.name + '.lib')
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        if os.path.exists(libp):
            os.remove(libp)
        p = subprocess.run([os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/out:' + libp] + objs,
                           capture_output=True, text=True, env=env)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
        return libp


class Prebuilt(Obj):
    """An object file that already exists (a compiled TU); build() just returns its path."""

    def __init__(self, path):
        Obj.__init__(self, path)

    def build(self, img, outdir):
        return self.path


def phantom_symbols(libs, imports):
    """{DLL upper: [import symbols the image does not use]} in name order."""
    from layoututil import lib_import_symbols
    used = {sym for dll, name, iat, sym, is_code in imports}
    out = {}
    for (dll, name), (sym, is_code) in sorted(lib_import_symbols(libs).items()):
        if sym not in used and not name.startswith('#'):
            out.setdefault(dll, []).append(sym)
    return out


def order_piece(imports, external, libs=()):
    """An object with no contents, first on the command line: its undefined symbols enter
    link's symbol table first, in the original load order of the first library round
    (hint/name table order, iatfit.hint_name_order, with msvcrt.lib's static members at
    their .text positions).  The library search pulls members in that order, which fixes
    the import thunks and CRT members in .text and the IAT order."""
    from iatfit import hint_name_order
    thunked = set(external.values())
    sym_of = {(dll.upper(), name): sym for dll, name, iat, sym, is_code in imports}
    order = hint_name_order(IMAGE)
    last_ws = max(k for k, (dll, name) in enumerate(order) if dll.upper() == 'WSOCK32.DLL')
    refs = []
    phantoms = {}
    spare = phantom_symbols(libs, imports) if PHANTOMS else {}
    for k, dll in PHANTOMS:
        phantoms.setdefault(k, []).append('__imp_' + spare[dll.upper()].pop(0))
    for k, (dll, name) in enumerate(order[:last_ws + 1]):
        refs += phantoms.get(k, [])
        sym = sym_of[(dll.upper(), name)]
        refs.append(sym if sym in thunked else '__imp_' + sym)
        for trig, after in STATIC_TRIGGERS:
            if dll.upper() == 'MSVCR71.DLL' and name == after:
                refs.append(trig)
    # old-name aliases (OLDNAMES), loaded in this order in the second round
    refs += [OLDNAME_IMPORTS[k] for k in ('__imp___mkdir', '__imp___stat', '__imp___utime', '__imp___strcmpi')]
    # the late CRT symbols' aliases, in the original's pass-2 load order (secchk, seccook, ftol2)
    # With every game TU compiled /GL, LTCG code generation itself references them, as in the
    # original: a pass-1 reference would load seccook.obj before the LTCG data (its .data then
    # lands in front of the game's G_DATA: main .data started 0xc late, 2026-11-04)
    if not ALL_COMPILED:
        for sym in ('@__security_check_cookie@4', '___security_cookie', '__ftol2'):
            refs.append('__klate_' + sym.lstrip('_@'))
    p = Piece('korder', [], comp_id=None, feat=None)
    p.refs = refs
    return p


# ---------------------------------------------------------------------------- assembly
IMAGE_RANGE = (0x10000000, 0x1007e000)
GROUPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+([0-9a-f]{8})H\s+(\S+)\s+(?:CODE|DATA)\s*$', re.I)
# Dynamic initializers (.text$yc) by TU, in .CRT$XCU order (= object order, ltcg.md).
YC_TU = {0x10047930: 'Lights', 0x10047940: 'Load', 0x10047970: 'Math', 0x10047980: 'Object',
         0x100479b0: 'OTLENG_dx', 0x100479e0: 'Runtime', 0x10047a30: 'Runtime', 0x10047a40: 'TEXMGR_dx'}


def report_names():
    """{va: [symbol, ...]} from the ltcgmatch reports: the address each MATCH/DIFF annotation is
    bound to, and the targets a MATCH function was proven to reference."""
    import glob
    out = {}
    for path in sorted(glob.glob(os.path.join(REPORTS, '*.ltcg.json'))):
        with open(path) as f:
            rep = json.load(f)
        for r in rep.get('functions', []):
            if r.get('status') in ('MATCH', 'DIFF') and r.get('address') and r.get('symbol'):
                out.setdefault(int(r['address'], 16), []).append(r['symbol'])
                # the ICF aliases of a MATCH function share its address (the controllers' ??_E)
                if r.get('status') == 'MATCH':
                    out[int(r['address'], 16)].extend(r.get('aliases') or [])
            if r.get('status') == 'MATCH':
                for sym, va in (r.get('inferred') or {}).items():
                    v = int(va, 16)
                    if not sym.startswith('<') and IMAGE_RANGE[0] <= v < IMAGE_RANGE[1]:
                        out.setdefault(v, []).append(sym)
    # A name bound to two addresses is a TU-local one (e.g. the initializer `_$E28` of two
    # objects): unusable as a link name.  Before this filter it could come first at a vftable
    # slot's target, and the blob then bound the slot to the other address (2026-10-28: 0x10056290
    # pointed at 0x10010ac0 instead of ??_EsDrawList 0x10010ae0, blob residue 410 -> 411).
    where = {}
    for va, ns in out.items():
        for n in ns:
            where.setdefault(n, set()).add(va)
    # (string-literal ??_C@ names are filtered in Assembly.__init__, see there)
    out = {va: list(dict.fromkeys(n for n in ns if len(where[n]) == 1))
           for va, ns in out.items()}
    return {va: ns for va, ns in out.items() if ns}


def tu_of(va):
    for name, lo, hi, cpp in TUS:
        if lo <= va < hi:
            return name
    return None


def low_align(va, cap=16):
    a = 1
    while a < cap and va % (a * 2) == 0:
        a *= 2
    return a


def compile_plain(cpp, outdir):
    """A non-/GL object compiled with the flags of its build.json as they stand (sh3match's
    compile; cServer.cpp)."""
    import sh3match
    proj_dir, cfg = sh3match.find_build_json(cpp)
    out = os.path.join(outdir, os.path.splitext(os.path.basename(cpp))[0] + '.obj')
    sh3match.compile_tu(cpp, proj_dir, cfg, out)
    return out


def compile_tu(name, outdir):
    """/GL object of a TU, compiled with its build.json (as ltcgmatch does)."""
    import ltcgmatch
    out = os.path.join(outdir, name + '.obj')
    ltcgmatch.compile_gl(os.path.join(PROJECT, SOURCES[name]), out)
    return out


class Assembly:
    """Builds the link inputs for the configuration COMPILED (see the module docstring)."""

    def __init__(self, outdir):
        """Read the image, import libraries, thunks, relocations and the names of every
        original address; split the game code and data into the blob pieces of the
        configuration."""
        self.outdir = outdir
        self.img = img = Image(IMAGE)
        self.libs = import_libs(outdir)
        self.imports = ordered_imports(IMAGE, list(self.libs.values()))
        self.iat_sym = {iat: '__imp_' + sym for dll, name, iat, sym, is_code in self.imports}
        by_iat = {iat: sym for dll, name, iat, sym, is_code in self.imports}
        # external names: import thunks (2-aligned jmp [IAT] outside the pieces), CRT members
        self.thunks = {}
        text = img.section('.text')
        tdata = img.read(text[1], text[2])
        for i in range(0, len(tdata) - 6, 2):
            va = text[1] + i
            if not (va == D3D9_THUNK or CRT_WINDOWS[0][0] <= va < CRT_WINDOWS[0][1]):
                continue
            if tdata[i] == 0xFF and tdata[i + 1] == 0x25:
                slot = struct.unpack_from('<I', tdata, i + 2)[0]
                if slot in by_iat:
                    self.thunks[va] = by_iat[slot]
        self.external = dict(self.thunks)
        crt, _ = place_member_symbols(img, MSVCRT, CRT_MEMBERS, CRT_WINDOWS)
        for va, n in crt.items():
            if any(a <= va < b for a, b in CRT_WINDOWS):
                self.external.setdefault(va, n)
        # what is known about names: exports first, then the match reports
        self.va_names = {}
        for va, n in exports():
            self.va_names.setdefault(va, []).append(n)
        for va, ns in report_names().items():
            for n in ns:
                if n not in self.va_names.get(va, []):
                    self.va_names.setdefault(va, []).append(n)
        # string-literal COMDAT names (??_C@) never label blob data, whatever source supplied them
        # (reports, exports): a CRT member (msvcrt pdblkup.obj's "") may define the same literal,
        # and the blob's plain definition would collide with it (LNK2005)
        for va in list(self.va_names):
            # with every TU compiled the literals are the compiled objects' own COMDATs, and a blob
            # reference (cServer.obj's "rb") must bind to them by name; only the CRT's "" collides
            keep = [n for n in self.va_names[va] if not n.startswith('??_C@')
                    or (ALL_COMPILED and n != '??_C@_00CNPNBAHC@?$AA@')]
            if keep:
                self.va_names[va] = keep
            else:
                del self.va_names[va]
        # the D3DX entry points: only at their own addresses (an ltcgmatch report can infer one at
        # a wrong address after data moves, e.g. _D3DXAssembleShader@28 at 0x10077838)
        for va in list(self.va_names):
            keep = [n for n in self.va_names[va] if D3DX_ENTRIES.get(va) == n or n not in D3DX_ENTRIES.values()]
            if keep:
                self.va_names[va] = keep
            else:
                del self.va_names[va]
        if D3DX_MODE != 'lib':
            # the D3DX entry points compiled D3D TUs call by their SDK names: the blob defines them
            for va, n in D3DX_ENTRIES.items():
                if n not in self.va_names.get(va, []):
                    self.va_names.setdefault(va, []).append(n)
        if D3DX_MODE == 'lib':
            # ??_H / ??_I: compiled objects define them; naming their addresses keeps the layout
            # from carving inert copies
            for va, n in D3DX_SHARED_CODE.items():
                if n not in self.va_names.get(va, []):
                    self.va_names.setdefault(va, []).append(n)
        if D3DX_MODE == 'lib':      # the real library's names first (no f_/d_ blob labels)
            for va, n in d3dx_names(self.outdir).items():
                self.va_names[va] = [n] + [m for m in self.va_names.get(va, []) if m != n]
            # the game's float constants (K.data) keep their own copies: d3dx9.lib's members
            # define the same __real@ COMDATs, so the blob labels them d_<va> instead
            for va in list(self.va_names):
                if not any(s[1] <= va < s[2] for s in X_SECTIONS):
                    keep = [m for m in self.va_names[va] if not m.startswith('__real@')]
                    if keep:
                        self.va_names[va] = keep
                    else:
                        del self.va_names[va]
        self.name_va = {}
        for va, ns in sorted(self.va_names.items()):
            for n in ns:
                self.name_va.setdefault(n, va)
        # operator delete is ICF-folded with EngFree (0x10001000) in the original; when the
        # relink's fold keeps the ??3 section, /ORDER must still place it at EngFree's address
        # (default mode put the pair at 0x100010c0: +4.8 KB of residue, 2026-11-03)
        self.name_va.setdefault('??3@YAXPAX@Z', 0x10001000)
        self.starts = function_starts()
        self.relocs = base_relocs(img)
        self.flows = flow_refs()
        self.data_refs = self._data_refs()
        self.items, self.labels = self._partition_data()
        # state of the trial-link fixpoint
        self.carves = {}             # va -> Piece (functions / data items of compiled TUs)
        self.not_compiled = set()    # names no compiled object defines
        self.renamed = set()         # names a compiled object also defines (blob copy renamed)
        self.split = {}              # va -> name: blob functions offered as their own COMDAT
        if D3DX_MODE == 'lib':
            # COMDATs the game's /GL objects share with d3dx9.lib members: the game's copies won
            # (the /GL objects are loaded first), D3DX calls them (docs/kernel.md)
            self.split.update(D3DX_SHARED_CODE)
        self.stubs = set()           # unresolved names with no known address (stub object)

    # ------------------------------------------------------------ data partition
    def _data_refs(self):
        """[(from, to)] of every data reference (base relocations and Ghidra data refs)."""
        out = [(s, self.img.u32(s)) for s in self.relocs]
        for p in _tsv('refs.tsv'):
            if len(p) > 2 and p[2] in ('READ', 'WRITE', 'DATA', 'PARAM', 'INDIRECTION'):
                try:
                    out.append((int(p[0], 16), int(p[1], 16)))
                except ValueError:
                    pass
        return out

    def code_tu(self, va):
        t = tu_of(va)
        if t:
            return t
        for s in sorted(YC_TU, reverse=True):
            if s <= va < G_YC[1]:
                return YC_TU[s]
        return None

    def _partition_data(self):
        """Game data items (referenced addresses) and their TU: .rdata by the first TU that
        references an item (COMDAT constants and vftables come from the first object that has
        them); .data/.bss monotone in TU order (per-object blocks)."""
        regions = [G_RDATA, G_DATA, G_BSS]
        items = {r: {r[0]} for r in regions}
        ev = {}
        for frm, to in self.data_refs:
            for r in regions:
                if r[0] <= to < r[1]:
                    items[r].add(to)
                    t = self.code_tu(frm)
                    if t is not None:
                        ev.setdefault(to, {}).setdefault(TU_NAMES.index(t), 0)
                        ev[to][TU_NAMES.index(t)] += 1
        for va, n in exports():
            for r in regions:
                if r[0] <= va < r[1]:
                    items[r].add(va)
        labels = {}
        from partition import isotonic_labels
        for r in regions:
            seq = sorted(items[r])
            if r is G_RDATA:
                lab, prev = [], 0
                for a in seq:
                    e = ev.get(a)
                    prev = min(e) if e else prev
                    lab.append(prev)
            else:
                lab = isotonic_labels([ev.get(a, {}) for a in seq], len(TU_NAMES))
            for a, l in zip(seq, lab):
                labels[a] = TU_NAMES[l]
            items[r] = seq
        return items, labels

    def item_extent(self, va):
        for r, seq in self.items.items():
            if r[0] <= va < r[1]:
                i = bisect.bisect_right(seq, va) - 1
                end = seq[i + 1] if i + 1 < len(seq) else r[1]
                return r, seq[i], end
        return None

    # ------------------------------------------------------------ pieces
    def base_pieces(self):
        code = []
        for name, lo, hi, cpp in TUS:
            if name not in COMPILED:
                cuts = sorted(va for va in self.split if lo < va < hi)
                if not self.ordered() and not cuts:
                    specs = [('.text', lo, hi, 16)]
                else:
                    # one COMDAT per run between split functions (functions a compiled object
                    # also defines: the blob's copy is offered under that name, see run())
                    bounds = [lo] + cuts + [hi]
                    specs = [('.text', a, b, low_align(a),
                              self.split.get(a) or ('__ktu_' + name if a == lo else '__ktu_%s_%08x' % (name, a)))
                             for a, b in zip(bounds, bounds[1:])]
                code.append(Piece('K.' + name, specs, comp_id=(100, 3077)))
        self.code_pieces = code
        secs = []
        for r, sec, al in ((G_RDATA, '.rdata', 4), (G_DATA, '.data', 16), (G_BSS, '.bss', 8)):
            seq = self.items[r]
            run = None
            for k, a in enumerate(seq):
                end = seq[k + 1] if k + 1 < len(seq) else r[1]
                if self.labels[a] in COMPILED:
                    continue
                if run and run[1] == a:
                    run[1] = end
                else:
                    run = [a, end]
                    secs.append([sec, run, al if a == r[0] else low_align(a, al)])
        data = [(sec, a, b, al) for sec, (a, b), al in secs]
        # initializers of the TUs that are not compiled (.text$yc), their atexit thunks
        # (.text$yd) and .CRT$XCU slots
        ycs = sorted(YC_TU)
        for k, a in enumerate(ycs):
            if YC_TU[a] not in COMPILED:
                data.append(('.text$yc', a, ycs[k + 1] if k + 1 < len(ycs) else G_YC[1], 16))
        yds = self.yd_starts()
        for k, a in enumerate(yds):
            if self.yd_tu(a) not in COMPILED:
                data.append(('.text$yd', a, yds[k + 1] if k + 1 < len(yds) else G_YD[1], 16))
        for slot in range(G_XCU[0], G_XCU[1], 4):
            if YC_TU.get(self.img.u32(slot)) not in COMPILED:
                data.append(('.CRT$XCU', slot, slot + 4, 4))
        gdata = Piece('K.data', data, comp_id=(100, 3077))
        xp = Piece('d3dx9', X_SECTIONS, comp_id=(29, 9178), feat=None)   # VC6 objects: not SafeSEH
        if D3DX_MODE != 'lib':
            # compiled /GL objects bring the game's own discarded COMDATs (the 214 relocations
            # RELOC_BALLAST_LIB stands for), so the blob then carries only D3DX's share
            xp.ballast = RELOC_BALLAST - RELOC_BALLAST_LIB if COMPILED else RELOC_BALLAST
        else:
            gdata.ballast, gdata.ballast_kind = RELOC_BALLAST_LIB, 'rdata'
        np_ = None if getattr(self, 'cserver_obj', None) else Piece('cServer', N_SECTIONS, comp_id=(96, 3077))
        return code, gdata, xp, np_

    def yd_starts(self):
        """Starts of the .text$yd functions (16-aligned, after int3 padding)."""
        return [a for a in range(G_YD[0], G_YD[1], 16) if a == G_YD[0] or self.img.read(a - 1, 1)[0] == 0xCC]

    def yd_tu(self, a):
        """TU of an atexit thunk (mov ecx, object; jmp dtor / a longer body): the object's TU."""
        yds = self.yd_starts()
        k = yds.index(a)
        end = yds[k + 1] if k + 1 < len(yds) else G_YD[1]
        for frm, to in self.data_refs:
            if a <= frm < end and to in self.labels:
                return self.labels[to]
            if a <= frm < end:
                e = self.item_extent(to)
                if e:
                    return self.labels[e[1]]
        return None

    def ordered(self):
        return bool(COMPILED) and USE_ORDER

    def compiled_range(self, va):
        """True when va lies in code or data a compiled object provides."""
        t = tu_of(va)
        if t is not None:
            return t in COMPILED
        e = self.item_extent(va)
        if e:
            return self.labels[e[1]] in COMPILED
        for s in sorted(YC_TU, reverse=True):
            if s <= va < G_YC[1]:
                return YC_TU[s] in COMPILED
        return False

    def carve_for(self, va):
        """A blob piece for the function / data item of a compiled TU's range containing va."""
        if tu_of(va) is not None:
            i = bisect.bisect_right(self.starts, va) - 1
            lo, hi = next((lo, hi) for n, lo, hi, c in TUS if lo <= va < hi)
            start = max(self.starts[i] if i >= 0 else va, lo)
            end = self.starts[i + 1] if i + 1 < len(self.starts) else hi
            end = min(end, hi)
            if start in self.carves:
                return self.carves[start]
            p = Piece('K.carve_%08x' % start, [('.text', start, end, low_align(start), '__kc_%08x' % start)],
                      comp_id=(100, 3077))
        else:
            e = self.item_extent(va)
            if e is None:
                return None
            r, start, end = e
            if start in self.carves:
                return self.carves[start]
            sec = {G_RDATA: '.rdata', G_DATA: '.data', G_BSS: '.bss'}[r]
            p = Piece('K.dcarve_%08x' % start, [(sec, start, end, low_align(start, 4))], comp_id=(100, 3077))
        self.carves[start] = p
        return p

    def known_name(self, va):
        for n in self.va_names.get(va, []):
            if n not in self.not_compiled:
                return n
        return None

    def build_relocs(self, pieces):
        """Relocations of every blob piece; references into compiled ranges bind by name, or
        create a carve when no compiled object provides the name."""
        img = self.img
        while True:
            allp = pieces + list(self.carves.values())
            ncarves = len(self.carves)
            for p in allp:
                p.relocs, p.symbols = {}, {}
            names = {}
            for va, ns in self.va_names.items():
                names[va] = ns[0]

            def owner(va, allow_end=False):
                for p in allp:
                    if p.section_of(va) is not None:
                        return p
                if allow_end:
                    for p in allp:
                        if p.section_of(va, True) is not None:
                            return p
                return None

            for p in allp:     # exported names (and names a compiled object asked for) are defined
                for va, ns in self.va_names.items():
                    if p.owns(va):
                        for n in ns:
                            if n in self.exported or n in self.not_compiled:
                                if n not in self.renamed:
                                    p.symbols[n] = va
                if D3DX_MODE == 'lib':
                    for va, n in D3DX_GAME_DEFS.items():
                        if p.owns(va) and n not in self.not_compiled:
                            p.symbols[n] = va

            def symbol_for(va):
                # a public name for va in its owning piece (an original name not renamed,
                # else a synthetic f_/d_XXXXXXXX), defined there as a side effect
                o = owner(va, True)
                n = None
                for cand in self.va_names.get(va, []):
                    if cand not in self.renamed:
                        n = cand
                        break
                if n is None:
                    k = o.section_of(va, True)
                    n = ('f_%08x' if kind_of(o.sections[k][0]) == 'code' else 'd_%08x') % va
                o.symbols[n] = va
                return n

            def target(src, t, flow):
                # relocation target of a reference from piece src to t (flow: call/jump):
                # a symbol name, ('$sec', t) for an internal reference, True when no
                # relocation is needed (a jump inside the same section), None when
                # unresolved, False when a new carve was made and the pass must restart
                if t in self.iat_sym and not flow:
                    return self.iat_sym[t]
                if t in self.external:
                    return self.external[t]
                dst = owner(t, not flow)
                if dst is None and self.compiled_range(t):
                    n = self.known_name(t)
                    if n is not None and n not in self.renamed:
                        return n
                    if not USE_CARVES:
                        return None
                    c = self.carve_for(t)
                    if c is None or c.section_of(t, not flow) is None:
                        return None   # nothing to carve (padding, a range no function covers)
                    return False      # retry with the new carve
                if dst is None:
                    return None
                if dst is src:
                    if flow and dst.section_of(t) == src.section_of(cur_site[0]):
                        return True
                    return ('$sec', t)
                return symbol_for(t)

            unresolved, retry = [], False
            cur_site = [0]
            for site in self.relocs:
                src = owner(site)
                if src is None:
                    continue
                t = img.u32(site)
                sym = target(src, t, False)
                if sym is False:
                    retry = True
                    continue
                if sym is None:
                    unresolved.append((site, t))
                    continue
                src.relocs[site] = (sym, coff.IMAGE_REL_I386_DIR32, t)
            for frm, to in self.flows:
                src = owner(frm)
                if src is None:
                    continue
                cur_site[0] = frm
                sym = target(src, to, True)
                if sym is True:
                    continue
                if sym is False:
                    retry = True
                    continue
                site = rel32_field(img, frm, to)
                if sym is None or site is None:
                    if sym is None and owner(to) is None and not self.compiled_range(to):
                        continue
                    unresolved.append((frm, to))
                    continue
                src.relocs[site] = (sym, coff.IMAGE_REL_I386_REL32, to)
            if not retry and len(self.carves) == ncarves:
                break
        late_alias = {sym: '__klate_' + sym.lstrip('_@') for sym in LATE_CRT}
        for p in allp:
            for site, (sym, t, tgt) in list(p.relocs.items()):
                if sym in OLDNAME_IMPORTS:
                    p.relocs[site] = (OLDNAME_IMPORTS[sym], t, tgt)
                elif sym in late_alias:
                    p.relocs[site] = (late_alias[sym], t, tgt)
            seen = []
            for site in sorted(p.relocs):
                s = p.relocs[site][0]
                if isinstance(s, str) and s not in seen and s not in p.symbols:
                    seen.append(s)
            p.refs = seen
        self.unresolved = unresolved
        return allp

    # ------------------------------------------------------------ link inputs
    def inputs(self, objs, code, gdata, xp, np_, order_file=None):
        """The link inputs in command-line order: the import-order piece, blob code, compiled
        objects, carves, stubs and fillers, then the libraries (d3dx9 blob or lib, the
        cServer library, the CRT, the game-data library kgame and the late-CRT aliases)."""
        late_alias = {sym: '__klate_' + sym.lstrip('_@') for sym in LATE_CRT}
        klate = []
        for sym, alias in late_alias.items():
            k = Piece('klate_' + sym.lstrip('_@').replace('@', '_'), [], comp_id=None, feat=None)
            k.weak[alias] = sym
            klate.append(k)
        code_carves = [p for va, p in sorted(self.carves.items()) if kind_of(p.sections[0][0]) == 'code']
        data_carves = [p for va, p in sorted(self.carves.items()) if kind_of(p.sections[0][0]) != 'code']
        out = [order_piece(self.imports, self.thunks, list(self.libs.values()))] + code + [Prebuilt(o) for o in objs] + code_carves
        if self.stubs:
            out.append(StubPiece(sorted(self.stubs)))
        if getattr(self, 'fillers', None) is not None and self.ordered() and USE_PAD:
            out.append(FillerPiece(self.fillers))
        # lib mode: d3dx9.lib, then the Platform SDK's uuid.lib for its IID_IUnknown (the last
        # 16 bytes of the D3DX .rdata run, 0x10055af8)
        d3dx = [Lib(D3DX_LIB), Lib(os.path.join(PSDK, 'Uuid.Lib'))] if D3DX_MODE == 'lib' else [StaticLib([xp], 'd3dx9')]
        out += [Lib(self.libs['d3d9'])] + d3dx + [Lib(self.libs['kernel32']),
                Lib(self.libs['user32']), Lib(self.libs['gdi32']), Lib(self.libs['advapi32']),
                StaticLib([np_ or Prebuilt(self.cserver_obj)], 'cserver'), Lib(self.libs['msvcrt']), Lib(self.libs['oldnames']),
                StaticLib([gdata] + data_carves, 'kgame'), StaticLib(klate, 'klate'), Lib(self.libs['wsock32'])]
        return out

    def flags(self, order_file=None):
        """link.exe flags: /LTCG when anything is compiled, /ORDER, /INCLUDE of the blob TU
        COMDATs and active fillers, and one /EXPORT per original export."""
        img = self.img
        code_lo = img.section('.text')[1]
        code_hi = code_lo + img.section('.text')[2]
        f = ['/nologo', '/DLL', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB', '/OPT:REF', '/BASE:0x10000000']
        if COMPILED:
            f.append('/LTCG')
        if order_file:
            f.append('/ORDER:@' + order_file)
        for p in getattr(self, 'code_pieces', []):
            for spec in p.sections:
                if len(spec) > 4:
                    f.append('/INCLUDE:' + spec[4])
        for key, size in (getattr(self, 'fillers', None) or {}).items():
            if isinstance(key, tuple) and size > 0:
                f.append('/INCLUDE:__kpad_' + key[1])
        for va, n in exports():
            f.append('/EXPORT:%s%s' % (n, '' if code_lo <= va < code_hi else ',DATA'))
        return f

    def trial(self, inputs, flags, tag):
        """Link once (no POST); returns (ok, log, map path)."""
        import relink
        d = os.path.join(self.outdir, 'trial')
        os.makedirs(d, exist_ok=True)
        paths = [p.build(self.img, d) for p in inputs]
        out = os.path.join(d, 'Kernel.dll')
        rc, log = relink.run_link(paths, out, list(flags), d)
        with open(os.path.join(d, 'link_%s.log' % tag), 'w', encoding='latin1', errors='replace') as f:
            f.write(log)
        return rc == 0, log, os.path.splitext(out)[0] + '.map'

    def run(self):
        """Compile the TUs, build the pieces, resolve carves/stubs by trial links and grow
        the fillers; writes kernel_assembly.json and returns (link inputs, link flags)."""
        self.exported = {n for va, n in exports()}
        import shutil
        shutil.rmtree(os.path.join(self.outdir, 'trial'), ignore_errors=True)
        # a TU that does not compile (sources are edited concurrently) falls back to its blob
        objs, self.compile_failed = [], []
        for n in list(COMPILED):
            try:
                objs.append(compile_tu(n, self.outdir))
            except SystemExit:
                sys.stderr.write('kernel layout: %s does not compile; linked as a blob\n' % n)
                COMPILED.remove(n)
                self.compile_failed.append(n)
        # the all-blob configuration (nothing compiled) keeps the cServer blob too: it is the
        # harness check (guarded at 410)
        try:
            self.cserver_obj = compile_plain(CSERVER_SOURCE, self.outdir) if COMPILED else None
        except SystemExit:
            sys.stderr.write('kernel layout: cServer.cpp does not compile; linked as a blob\n')
            self.cserver_obj = None
        code, gdata, xp, np_ = self.base_pieces()
        pieces = code + [gdata, xp] + ([np_] if np_ else [])
        import re
        unres = re.compile(r'(?:LNK2001|LNK2019): unresolved external symbol (?:.*\((\S+)\)|(\S+))')
        dup = re.compile(r'LNK2005: (?:.*\((\S+)\)|(\S+)) already defined in')
        self.trials = 0
        if COMPILED:
            for it in range(8):
                code, gdata, xp, np_ = self.base_pieces()
                pieces = code + [gdata, xp] + ([np_] if np_ else [])
                self.build_relocs(pieces)
                ok, log, mapf = self.trial(self.inputs(objs, code, gdata, xp, np_), self.flags(), str(it))
                self.trials += 1
                if ok:
                    break
                changed = False
                for line in log.splitlines():
                    m = unres.search(line)
                    if m:
                        n = m.group(1) or m.group(2)
                        if n in self.not_compiled or n in self.stubs:
                            continue
                        va = self.name_va.get(n)
                        if va is None:
                            self.stubs.add(n)
                        else:
                            self.not_compiled.add(n)
                            if self.compiled_range(va):
                                self.carve_for(va)
                        changed = True
                        continue
                    m = dup.search(line)
                    if m:
                        n = m.group(1) or m.group(2)
                        va = self.name_va.get(n)
                        if va is not None and tu_of(va) and tu_of(va) not in COMPILED and va in self.starts:
                            # a header inline both a blob TU and a compiled object define: the
                            # blob offers its copy as a COMDAT of that name and comes first on
                            # the command line, so the original's copy is the one kept
                            if va not in self.split:
                                self.split[va] = n
                                changed = True
                            elif n not in self.renamed:
                                # a second (ICF-folded) name, or the compiled definition is
                                # not a COMDAT (the source defines it out of line)
                                self.renamed.add(n)
                                if self.split[va] == n:
                                    del self.split[va]
                                changed = True
                        elif n not in self.renamed:
                            self.renamed.add(n)
                            changed = True
                if not changed:
                    sys.stderr.write(log)
                    raise SystemExit('kernel layout: trial link failed')
            else:
                raise SystemExit('kernel layout: trial links did not converge')
        self.build_relocs(pieces)
        order_file = None
        self.fillers = {} if USE_PAD else None
        if self.ordered():
            self.tu_entries = self.order_entries(mapf)
            order_file = self.write_order()
            if USE_PAD:
                # measurement fillers: every TU starts at its original address, and the data
                # groups keep their original sizes (see the module docstring)
                for it in range(6):
                    ok, log, mapf = self.trial(self.inputs(objs, code, gdata, xp, np_), self.flags(order_file),
                                               'pad%d' % it)
                    if not ok:
                        sys.stderr.write(log)
                        raise SystemExit('kernel layout: padded trial link failed')
                    if not self.adjust_fillers(mapf):
                        break
                    order_file = self.write_order()
                # the TU-start fillers need not converge (they move ICF survivors and LTCG
                # placement); in any case pin the end: the d3d9 thunk, D3DX and everything
                # after it keep their original addresses when the game code ends early
                ok, log, mapf = self.trial(self.inputs(objs, code, gdata, xp, np_), self.flags(order_file), 'padend')
                if ok:
                    end = self.map_symbol(mapf, '_Direct3DCreate9@4')
                    if end is not None and end < D3D9_THUNK:
                        last = TUS[-1][0]
                        self.fillers[('.text', last)] = self.fillers.get(('.text', last), 0) + D3D9_THUNK - end
                        order_file = self.write_order()
                    elif end is not None and end > D3D9_THUNK:
                        # ends late: take the exact excess out of the last fillers (the loop above
                        # only cuts whole 16-byte steps)
                        # functions are 16-aligned, so cut whole 16s from the nearest filler that
                        # has them and give the remainder back to the last TU's filler
                        excess = end - D3D9_THUNK
                        step = (excess + 15) & ~15
                        for name, lo, hi, cpp in reversed(TUS):
                            cur = self.fillers.get(('.text', name), 0)
                            if cur >= step:
                                self.fillers[('.text', name)] = cur - step
                                last = TUS[-1][0]
                                self.fillers[('.text', last)] = self.fillers.get(('.text', last), 0) + step - excess
                                break
                        order_file = self.write_order()
        if self.unresolved:
            sys.stderr.write('kernel layout: %d references not placed: %s\n' % (
                len(self.unresolved), ', '.join('%#x->%#x' % r for r in self.unresolved[:10])))
        summary = {
            'compiled': COMPILED, 'compile_failed': self.compile_failed, 'trials': self.trials,
            'code_carves': sorted('%#x' % va for va, p in self.carves.items() if kind_of(p.sections[0][0]) == 'code'),
            'data_carves': sorted('%#x' % va for va, p in self.carves.items() if kind_of(p.sections[0][0]) != 'code'),
            'split': sorted(self.split.values()), 'renamed': sorted(self.renamed), 'stubs': sorted(self.stubs),
            'unresolved': ['%#x->%#x' % r for r in self.unresolved],
            'fillers': {str(k): v for k, v in (self.fillers or {}).items()},
        }
        with open(os.path.join(self.outdir, 'kernel_assembly.json'), 'w') as f:
            json.dump(summary, f, indent=1)
        return self.inputs(objs, code, gdata, xp, np_), self.flags(order_file)

    def map_symbol(self, mapf, name):
        from kernel_mapcheck import MAPLINE
        with open(mapf) as f:
            for line in f:
                m = MAPLINE.match(line)
                if m and m.group(3) == name:
                    return int(m.group(4), 16)
        return None

    def adjust_fillers(self, mapf):
        """Grow the fillers so that each TU's first ordered unit and each data group land where the
        original has them.  Returns True when a filler changed."""
        from kernel_mapcheck import MAPLINE
        addr, groups, objof = {}, {}, {}
        with open(mapf) as f:
            for line in f:
                m = MAPLINE.match(line)
                if m:
                    addr.setdefault(m.group(3), int(m.group(4), 16))
                    objof.setdefault(m.group(3), os.path.splitext(m.group(7))[0])
                g = GROUPLINE.match(line)
                if g:
                    groups.setdefault(g.group(4), (int(g.group(2), 16), int(g.group(3), 16)))
        objs_at = {}
        for sym, va in addr.items():
            objs_at.setdefault(va, set()).add(objof.get(sym, ''))
        changed = False
        cuts = getattr(self, 'cuts', {})
        self.cuts = cuts
        prev_start = 0
        for k, (name, lo, hi, cpp) in enumerate(TUS[1:], 1):
            # the TU's start: its first ordered unit that the link placed as ordered (defined by
            # the TU's own object or one of its pieces, not before the previous TU)
            start = None
            for key, sym in self.tu_entries.get(name, []):
                o = objof.get(sym, '')
                # skip an address shared with another object's symbol: an ICF fold, whose
                # survivor may be the other TU's copy (Load's cAnswer::CheckVersion folded into
                # Lights' sAmbientLight::Affect sized the Lights filler 0x20a0+ too long)
                if sym in addr and objs_at.get(addr[sym], set()) - {o}:
                    continue
                if sym in addr and addr[sym] >= prev_start and (o == name or o.startswith('K.')):
                    start = addr[sym]
                    break
            if start is None:
                continue
            prev_start = start
            target = lo - sum(cuts.get(t[0], 0) for t in TUS[:k])
            delta = target - start            # > 0: the TU starts early, grow the previous filler
            prev = TUS[k - 1][0]
            cur = self.fillers.get(('.text', prev), 0)
            f = max(0, cur + delta)
            if f != cur:
                self.fillers[('.text', prev)] = f
                changed = True
        if not changed and '_Direct3DCreate9@4' in addr:
            # functions LTCG made static are not ordered and land after every ordered unit,
            # before the d3d9 thunk: take their size out of the last fillers, so that the
            # thunk, D3DX and everything after them keep their original addresses
            excess = addr['_Direct3DCreate9@4'] - D3D9_THUNK
            for name, lo, hi, cpp in reversed(TUS):
                if excess <= 0:
                    break
                cur = self.fillers.get(('.text', name), 0)
                cut = min(cur, excess) & ~15
                if cut:
                    self.fillers[('.text', name)] = cur - cut
                    cuts[name] = cuts.get(name, 0) + cut
                    excess -= cut
                    changed = True
        if os.environ.get('KERNEL_FILLDBG'):
            sys.stderr.write('fill: changed=%s thunk=%s fillers=%s\n' % (
                changed, hex(addr.get('_Direct3DCreate9@4', 0)), self.fillers))
        if not changed and '_Direct3DCreate9@4' in addr and addr['_Direct3DCreate9@4'] < D3D9_THUNK:
            # the game code ends early (the last TU is short): grow its filler so that the
            # thunk, D3DX and everything after them keep their original addresses
            last = TUS[-1][0]
            self.fillers[('.text', last)] = self.fillers.get(('.text', last), 0) + D3D9_THUNK - addr['_Direct3DCreate9@4']
            changed = True
        for sec, (lo, hi) in DATA_GROUPS.items():
            if sec not in groups:
                continue
            start, size = groups[sec]
            cur = self.fillers.get(sec, 0)
            f = max(0, (hi - lo) - size)    # the plain group does not include the filler
            if f != cur:
                self.fillers[sec] = f
                changed = True
        return changed

    def order_entries(self, mapf):
        """{TU: [(key, symbol)]}: the compiled objects' functions in LTCG order (keys keep them
        in that order and place the carves at their original addresses), and the blob TUs."""
        from kernel_mapcheck import MAPLINE
        by_obj = {}
        statics = False
        with open(mapf) as f:
            for line in f:
                if 'Static symbols' in line:
                    statics = True
                m = MAPLINE.match(line)
                if not m or m.group(1) != '0001' or statics:
                    continue
                tu = os.path.splitext(m.group(7))[0]
                if tu in COMPILED:
                    by_obj.setdefault(tu, []).append((int(m.group(4), 16), m.group(3)))
        # a compiled function whose original address lies in another compiled TU's range (an ICF
        # alias of that TU's survivor, e.g. Kernel.obj's ??4sTextureManager = TEXMGR's
        # ??4gliGenericImage at 0x100195e0) is ordered at that address, not with its object
        # The same holds for every member of a group the relink ICF-folded (one map address): when
        # any member's original address is known, the group is ordered there (Runtime's
        # ??_EsBind folds into Load's ??_EsCloneRequest, kept at 0x10007440 in the original).
        group_orig = {}
        for tu in by_obj:
            for va, sym in by_obj[tu]:
                orig = self.name_va.get(sym)
                if orig is not None and tu_of(orig) in COMPILED:
                    group_orig.setdefault(va, orig)
        moved = {}
        for tu in list(by_obj):
            keep = []
            for va, sym in by_obj[tu]:
                orig = self.name_va.get(sym)
                if orig is None or tu_of(orig) not in COMPILED:
                    orig = group_orig.get(va, orig)
                home = tu_of(orig) if orig is not None else None
                if home is not None and home != tu and home in COMPILED:
                    moved.setdefault(home, []).append((orig + 0.5, sym))
                else:
                    keep.append((va, sym))
            by_obj[tu] = keep
        out = {}
        for name, lo, hi, cpp in TUS:
            entries = list(moved.get(name, []))
            if name not in COMPILED:
                piece = next(p for p in self.code_pieces if p.name == 'K.' + name)
                entries += [(spec[1], spec[4]) for spec in piece.sections]
            else:
                key = lo
                # a function with a known original address goes there, even when LTCG emitted
                # it earlier (Object: EngAlloc, VectorMulAdd, then the ??_E group); the others
                # follow the previous known function in our emission order
                for va, sym in sorted(by_obj.get(name, [])):
                    orig = self.name_va.get(sym)
                    if orig is not None and lo <= orig < hi:
                        key = orig
                    entries.append((key + 0.5, sym))
                for va, p in self.carves.items():
                    if lo <= va < hi and kind_of(p.sections[0][0]) == 'code':
                        entries.append((va, p.sections[0][4]))
            entries.sort(key=lambda e: e[0])
            out[name] = entries
        return out

    def write_order(self):
        """/ORDER file: the TUs in link order, each followed by its filler.  Functions LTCG made
        static cannot be ordered (LNK4037): they follow the ordered ones."""
        path = os.path.join(self.outdir, 'kernel.order')
        seen = set()
        with open(path, 'w') as f:
            for name, lo, hi, cpp in TUS:
                syms = [sym for key, sym in self.tu_entries.get(name, [])]
                if (self.fillers or {}).get(('.text', name)):
                    syms.append('__kpad_' + name)
                for sym in syms:
                    if sym not in seen:
                        seen.add(sym)
                        # link prefixes an undecorated (C) name with '_'
                        f.write((sym[1:] if sym.startswith('_') else sym) + '\n')
        return path


class FillerPiece(Piece):
    """Measurement fillers (KERNEL_PAD): int3 COMDATs ordered after a TU whose code is shorter
    than its original range, and zero sections sorting after a data group (<group>$zz)."""

    def __init__(self, fillers, marks=()):
        Piece.__init__(self, 'K.fillers', [], comp_id=None, feat=None)
        self.fillers, self.marks = fillers, list(marks)

    def build(self, img, outdir):
        """Write K.fillers.obj: TU start markers, the int3 filler COMDATs and the data fillers."""
        obj = CoffObject()
        # distinct contents: identical COMDAT functions would be folded by ICF
        for k, name in enumerate(self.marks):      # TU start markers (one byte each)
            sec = obj.add_section(Section('.text', SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT |
                                          coff.align_flag(1), bytes([0x40 + k])))
            obj.add_section_symbol(sec, comdat_sel=2)
            obj.add_symbol('__kmark_' + name, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        for key, size in sorted(self.fillers.items(), key=str):
            if size <= 0:
                continue
            if isinstance(key, tuple):
                sec = obj.add_section(Section('.text', SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT |
                                              coff.align_flag(1),
                                              bytes([0x60 + TU_NAMES.index(key[1])]) + b'\xcc' * (size - 1)))
                obj.add_section_symbol(sec, comdat_sel=2)
                obj.add_symbol('__kpad_' + key[1], 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
            else:
                k = kind_of(key)
                if k == 'bss':
                    sec = obj.add_section(Section(key + '$zz', SECTION_FLAGS[k] | coff.align_flag(1), b'', size))
                else:
                    sec = obj.add_section(Section(key + '$zz', SECTION_FLAGS[k] | coff.align_flag(1), b'\0' * size))
                obj.add_section_symbol(sec)
                obj.add_symbol('__kpad' + key.replace('.', '_'), 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0)
        path = os.path.join(outdir, self.name + '.obj')
        obj.save(path)
        return path


class StubPiece(Piece):
    """Definitions (`ret`) for names compiled code references and no piece can provide."""

    def __init__(self, names):
        Piece.__init__(self, 'K.stubs', [], comp_id=None, feat=None)
        self.names = names

    def build(self, img, outdir):
        obj = CoffObject()
        sec = obj.add_section(Section('.text', SECTION_FLAGS['code'] | coff.align_flag(16),
                                      b'\xc3' * max(1, len(self.names))))
        obj.add_section_symbol(sec)
        for i, n in enumerate(self.names):
            obj.add_symbol(n, i, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        path = os.path.join(outdir, self.name + '.obj')
        obj.save(path)
        return path


ASSEMBLY = Assembly(os.environ.get('KERNEL_OUT', BUILD))
PIECES, LINK_FLAGS = ASSEMBLY.run()


# ---------------------------------------------------------------------------- post-link
# The original link ran on 2005-02-10; the export directory carries a stamp 2 s earlier.
TIMESTAMP = 0x420B9C98
EXPORT_TIMESTAMP = 0x420B9C96
# Rich header of the original (prod, build, count), 17 entries in 20 reserved slots.
RICH_ENTRIES = [(105, 2067, 4), (93, 3077, 2), (95, 3077, 8), (15, 3077, 6), (96, 3077, 3), (95, 2179, 1),
                (93, 2067, 2), (28, 9178, 1), (95, 2067, 9), (18, 8444, 6), (29, 9178, 109), (25, 9210, 3),
                (93, 2179, 8), (1, 0, 117), (100, 3077, 12), (92, 3077, 1), (90, 3077, 1)]
RICH_RESERVED = 20


def _rol(v, n):
    n &= 31
    return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF


def rich_header(dos, entries, reserved):
    """Encode a Rich header ("DanS" .. "Rich" + checksum key) for the DOS stub `dos` and the
    (prod, build, count) entries, zero-padded to `reserved` slots."""
    key = 0x80
    for i in range(0x80):
        if not 0x3c <= i < 0x40:
            key = (key + _rol(dos[i], i)) & 0xFFFFFFFF
    for prod, build, count in entries:
        key = (key + _rol((prod << 16) | build, count)) & 0xFFFFFFFF
    out = struct.pack('<4I', 0x536E6144 ^ key, key, key, key)
    for prod, build, count in entries:
        out += struct.pack('<II', ((prod << 16) | build) ^ key, count ^ key)
    out += b'Rich' + struct.pack('<I', key)
    return out + b'\0' * (8 * (reserved - len(entries)))


def POST(data):
    """Insert the original's Rich header after the DOS stub (moving the PE header), and write
    the original timestamps into the file header and the export directory."""
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', data, lfanew + 6)
    pe_hdr = bytes(data[lfanew:lfanew + 24 + opt + 40 * nsec])
    size_of_headers = struct.unpack_from('<I', data, lfanew + 24 + 60)[0]
    stub = bytes(data[:0x80]) + rich_header(data[:0x80], RICH_ENTRIES, RICH_RESERVED)
    lfanew = len(stub)
    hdr = bytearray(stub + pe_hdr)
    struct.pack_into('<I', hdr, 0x3c, lfanew)
    struct.pack_into('<I', hdr, lfanew + 8, TIMESTAMP)
    data[:size_of_headers] = bytes(hdr) + b'\0' * (size_of_headers - len(hdr))
    # export directory stamp
    opt_off = lfanew + 24
    exp_rva = struct.unpack_from('<I', data, opt_off + 96)[0]
    secs = opt_off + opt
    for i in range(nsec):
        vs, va, rs, raw = struct.unpack_from('<IIII', data, secs + 40 * i + 8)
        if va <= exp_rva < va + vs:
            struct.pack_into('<I', data, raw + exp_rva - va + 4, EXPORT_TIMESTAMP)
    return bytes(data)
