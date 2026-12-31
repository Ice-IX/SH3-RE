r"""check_dll.py ORIGINAL NEW [--map NEW.map] [--image IMAGE] [--json OUT] [--verbose]:
interface check of a functional from-source DLL against the original (docs/dll-rebuild/KERNEL_ASSESSMENT.md
section 4.2 step 4).  Functional identity at the module boundary, not byte identity:

  header     ImageBase, Machine, the DLL flag, Subsystem; section names, order and characteristics
             (sizes are listed, not compared)
  exports    the same names with the same ordinals, each code or data as in the original; an export the
             original lacks fails unless the image's allow-list (ALLOWED_NEW_EXPORTS, below) names it, and
             an allowed one must be code with an ordinal above every original ordinal (so it moves none)
  imports    no imported DLL the original does not import (a new module dependency fails unless every name
             imported from it is allowed below); names that differ from the original's are reported, not
             failed (cleanup C10, the user's decision of 2026-12-14): the game DLLs of a build import each
             other's names, which are checked where they are exported, and a system DLL's names resolve
             through its own import library.  The allow-lists below label the deliberate ones.
  vftables   every exported ??_7 vftable: the same slot count, and slot by slot the same function.
             A function's identity is its name: ours from NEW's link map, the original's from its
             exports and the re/progress/<IMAGE> reports (annotation symbol + aliases, and the names
             MATCH functions inferred); an import thunk (jmp [IAT]) on either side is named by its
             import.  The slot count runs to the first non-code pointer or the next named address.
  data       every other exported data item: the same initial contents over its extent (the shorter
             of our map extent and the original's next named address, capped at 64 KB); a pointer
             field (a .reloc entry on either side) must point to the same name + offset
Exit status 1 on any failure, 0 otherwise.  The original is read as data only (pefile), nothing of it is
executed or copied.  Generic: any of the game DLLs once its build writes a map (--image selects the
reports that name the original's functions; without it the original is named by its exports only).
Library use: check(original, new, map, image) -> {'failures': [...], 'info': [...], 'counts': {...}}.

Pipeline role: core, called by build_kernel.py after the link; usable alone.
"""
import argparse
import bisect
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$',
                     re.I)
SCN_EXEC = 0x20000000
DATA_CAP = 0x10000

# Deliberate interface additions of a functional build, per image (--image): export name -> why.  Every
# other difference of the export table still fails.  The additions are extern "C" functions whose plain
# names sort after the original's decorated ones, so link numbers them after the original's ordinals.
ALLOWED_NEW_EXPORTS = {
    'kernel': {
        # Kernel/MultiSample.cpp (build_kernel.py defines KERNEL_MSAA): in-game multisample antialiasing,
        # resolved by sh3.exe's modernization build with GetProcAddress (docs/dll-rebuild/KERNEL_ASSESSMENT.md
        # section 11, docs/modernization/RESOLUTION_DESIGN.md "Antialiasing")
        'SetMultiSampling': 'MSAA request (Kernel/MultiSample.cpp)',
        'GetMultiSampling': 'MSAA state (Kernel/MultiSample.cpp)',
        # Kernel/LoadTimes.cpp: communitypatches.ini [Debug] LoadTimeLog / LateBindingCheck, the table sh3.exe and
        # FileManager.dll look up with GetProcAddress (docs/stability/LOAD_TIMES.md)
        'Sh3LoadTimeApi': 'the load-time log table (Kernel/LoadTimes.cpp)',
        # Kernel/TEXMGR_dx.CPP (mod API builds, SH3MOD_DLL): the mod API's UpdateTexture writes a loaded texture's
        # pixels through it (sh3.exe ModGame.cpp GameWriteTexture; docs/modding/MOD_API_GUIDE.md "Textures")
        'SH3ModKernelWriteTexture': 'the mod API texture write (Kernel/TEXMGR_dx.CPP)',
    },
}

# Deliberate import additions, per image: 'dll!name' (dll case-insensitive) -> why.  Every other extra import
# that our code refers to still fails.
_CP_LOOKUP = 'CPInterface.h CPFindInterface: the community-patch interface lookup ' \
             '(docs/community-patches/NATIVE_DLLS.md)'
# stage 2 (docs/stability/STABILITY_FIXES.md): a DLL built with --stability that uses a STAB_ macro asks sh3.exe for
# the master switch (Stability/Stability.h StabOn); allowed in every image
_STAB_LOOKUP = 'Stability.h StabOn: the [Stability] Enabled lookup of the stage-2 fixes (built with --stability)'
STAB_NEW_IMPORTS = {'kernel32.dll!GetModuleHandleA': _STAB_LOOKUP, 'kernel32.dll!GetProcAddress': _STAB_LOOKUP,
                    # Stability/StabFile.h StabCloseAndReplace: a file is replaced only once its new content is
                    # complete (CIniFile::SaveFileAs, GROUNDWORK.md section 4)
                    'kernel32.dll!MoveFileExA': 'StabFile.h StabCloseAndReplace: the atomic replace of a saved file'}
ALLOWED_NEW_IMPORTS = {
    img: {'kernel32.dll!GetModuleHandleA': _CP_LOOKUP, 'kernel32.dll!GetProcAddress': _CP_LOOKUP}
    for img in ('camerabehavior', 'envsim', 'sh3collisions', 'sh3sim', 'sh3sound', 'filemanager')
}
# stage 2 (STABILITY_FIXES UI-37): movietex releases the AVI stream it opened (the original leaked it)
# stage 2 (audit2 A2-CPK-07): SdMusic's destructor stops waiting once the music loader thread has ended (at process exit
# it is terminated without setting its done flag); polled, never waited on alone (the user allowed it 2026-11-27)
ALLOWED_NEW_IMPORTS['sh3sound']['kernel32.dll!WaitForSingleObject'] = 'A2-CPK-07: the music loader thread has ended (stage 2)'
ALLOWED_NEW_IMPORTS['movietex'] = {'avifil32.dll!AVIStreamRelease': 'UI-37: the AVI stream is released (stage 2)'}
# stage 3a WP8 (communitypatches.ini [Debug] MessageLog, MessageNet/MsgLog.h): the key is read from the ini next to
# sh3.exe and the log is written to MessageNet.log; nothing of it runs with the key off
_MSGLOG = 'MsgLog.h: [Debug] MessageLog (the ini read, MessageNet.log)'
ALLOWED_NEW_IMPORTS['messagenet'] = {'kernel32.dll!GetModuleFileNameA': _MSGLOG,
                                     'kernel32.dll!GetPrivateProfileStringA': _MSGLOG,
                                     'msvcr71.dll!fopen': _MSGLOG, 'msvcr71.dll!fflush': _MSGLOG}
# stage 3a WP8 (the same key, SimData/SimIdLog.h): SimData logs the mission-object IDs CMissObjID registers and
# releases to SimDataIDs.log; nothing of it runs with the key off
_SIMIDLOG = 'SimIdLog.h: [Debug] MessageLog (the ini read, SimDataIDs.log)'
ALLOWED_NEW_IMPORTS['simdata'] = {k: _SIMIDLOG for k in (
    'kernel32.dll!GetModuleFileNameA', 'kernel32.dll!GetPrivateProfileStringA', 'kernel32.dll!IsBadReadPtr',
    'kernel32.dll!VirtualQuery', 'msvcr71.dll!_snprintf', 'msvcr71.dll!fflush', 'msvcr71.dll!fprintf',
    'msvcr71.dll!fopen', 'msvcr71.dll!strrchr', 'msvcr71.dll!atoi')}
# Deliberate code differences of an unnamed vftable target (a compiler-generated ??_E), per image:
# (vftable, slot) -> why.  SimData: ~CMissObjID logs the release, so its deleting destructor is other code.
ALLOWED_VFT_CODE = {'simdata': {('??_7CMissObjID@@6B@', 0): _SIMIDLOG}}
# stage 2 (GAMEPLAY_FIXES KRN-70, FixDeviceResetRetry): Kernel's PresentFrame retries a failed device reset with the
# messages pumped, and puts back a WM_QUIT that arrives while the device is lost (OTLENG_dx.CPP RecoverDevice)
ALLOWED_NEW_IMPORTS.setdefault('kernel', {}).update({
    'kernel32.dll!Sleep': 'KRN-70: the pause between device reset attempts',
    'user32.dll!PeekMessageA': 'KRN-70: the messages pumped between device reset attempts',
    'user32.dll!PostQuitMessage': 'KRN-70: a WM_QUIT taken while the device is lost is put back'})
# stage 3a WP8 ([Debug] RandomLog, Kernel/RandLog.cpp): Random32 / RandomSeed and their callers to RandomLog.log
_RANDLOG = 'RandLog.cpp: [Debug] RandomLog (the ini read, RandomLog.log)'
ALLOWED_NEW_IMPORTS['kernel'].update({k: _RANDLOG for k in (
    'kernel32.dll!GetModuleFileNameA', 'kernel32.dll!GetPrivateProfileStringA', 'kernel32.dll!VirtualQuery',
    'msvcr71.dll!fflush', 'msvcr71.dll!fprintf', 'msvcr71.dll!setvbuf', 'msvcr71.dll!strrchr')})
# [Debug] LoadTimeLog / LateBindingCheck (Kernel/LoadTimes.cpp, docs/stability/LOAD_TIMES.md): the records in a private
# heap, LoadTimes.log written with WriteFile; [Stability] FixLateBindingIndex keeps its index in the same heap
_LOADTIMES = 'LoadTimes.cpp: [Debug] LoadTimeLog (the private heap, the clock, LoadTimes.log)'
ALLOWED_NEW_IMPORTS['kernel'].update({k: _LOADTIMES for k in (
    'kernel32.dll!HeapAlloc', 'kernel32.dll!HeapCreate', 'kernel32.dll!HeapReAlloc', 'kernel32.dll!HeapFree',
    'kernel32.dll!QueryPerformanceFrequency', 'kernel32.dll!SetFilePointer', 'kernel32.dll!WriteFile',
    'msvcr71.dll!strncpy')})   # _vsnprintf: the original imports it already
ALLOWED_NEW_IMPORTS['filemanager'].update({
    'kernel32.dll!QueryPerformanceCounter': 'IniFile.cpp / FileManager.cpp: [Debug] LoadTimeLog (the clock)'})

# Deliberate import differences, per image: 'dll!name' the original calls that our build does not import,
# -> why that is the same behaviour.  Every other missing import that the original's code refers to fails.
# (Phantom imports, which no code refers to, are reported and never fail: see check().)
ALLOWED_MISSING_IMPORTS = {
    'sh3collisions': {
        # the original calls MSVCP71's basic_string<char>::c_str in six STL instantiations (the copy
        # constructors of logic_error / length_error / out_of_range, vector<SZoneEffect>::_Xlen, the
        # map<int,int> _Tree::_Insert / erase error paths), as objects that saw <string> through a
        # precompiled header do (Utils, StateMachineCtl); our TUs compile without a PCH and inline c_str,
        # which returns the same pointer (the string's buffer or its SSO array).  s1a, 2026-11-21.
        'msvcp71.dll!?c_str@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBEPBDXZ':
            'c_str inlined by our compile (no PCH), the same value',
    },
    'sound': {
        # the original's libvorbis / libogg were built with VC6, whose float-to-int conversion helper is
        # MSVCR71's _ftol; the same sources compiled with cl 13.10 call the static CRT's __ftol2 (the same
        # truncating conversion).  P11, 2026-11-24 (docs/dll-rebuild/P11.md).
        'msvcr71.dll!_ftol': 'VC6 conversion helper of the original libraries; cl 13.10 emits __ftol2 (same result)',
    },
}


class PE:
    """Read-only view of one image: sections, exports, imports, relocations, a name table."""

    def __init__(self, path):
        import pefile
        self.path = path
        pe = pefile.PE(path)
        self.pe = pe
        self.base = pe.OPTIONAL_HEADER.ImageBase
        self.sections = [(s.Name.rstrip(b'\0').decode('latin1'), self.base + s.VirtualAddress,
                          max(s.Misc_VirtualSize, s.SizeOfRawData), s.Characteristics,
                          s.PointerToRawData, s.SizeOfRawData) for s in pe.sections]
        self.raw = open(path, 'rb').read()
        self.exports = {}                       # name -> (ordinal, va)
        exp = getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None)
        for e in (exp.symbols if exp else []):
            name = e.name.decode('latin1') if e.name else '#%d' % e.ordinal
            self.exports[name] = (e.ordinal, self.base + e.address)
        self.imports = {}                       # dll (lower) -> set of names / '#ord'
        self.iat = {}                           # IAT slot va -> 'dll!name'
        for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
            dll = d.dll.decode('latin1').lower()
            s = self.imports.setdefault(dll, set())
            for imp in d.imports:
                n = imp.name.decode('latin1') if imp.name else '#%d' % imp.ordinal
                s.add(n)
                self.iat[imp.address] = '%s!%s' % (dll, n)
        self.relocs = set()
        for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(self.base + e.rva)
        self.names = {}                          # va -> set of names
        for n, (o, va) in self.exports.items():
            self.names.setdefault(va, set()).add(n)
        self._sorted = None
        pe.close()

    def code_data_refs(self):
        """{va}: the vftable starts the code stores: the relocated immediates of `mov dword ptr [mem],
        imm32` (C7 /0) instructions, which is how a constructor / destructor sets a vptr.  (Any other
        relocated operand may point into a table: a loop's end pointer, a folded constant.)"""
        if getattr(self, '_cdr', None) is None:
            out = set()
            for r in self.relocs:
                if not self.is_code(r):
                    continue
                for k in (2, 3, 4, 6, 7):
                    b = self.read(r - k, k)
                    if not b or b[0] != 0xc7 or len(b) < 2 or (b[1] >> 3) & 7:
                        continue
                    mod, rm = b[1] >> 6, b[1] & 7
                    if mod == 3:
                        continue
                    n = 2 + (1 if rm == 4 else 0)
                    if mod == 1:
                        n += 1
                    elif mod == 2 or (mod == 0 and (rm == 5 or (rm == 4 and len(b) > 2 and b[2] & 7 == 5))):
                        n += 4
                    if n == k:
                        v = self.u32(r)
                        if v is not None and not self.is_code(v):
                            out.add(v)
                        break
            self._cdr = out
        return self._cdr

    def referenced_imports(self):
        """{'dll!name'} of the imports whose IAT slot some relocated dword of the image points to (a call
        [slot], an import thunk's jmp [slot], a data import's load)."""
        if getattr(self, '_refimp', None) is None:
            out = set()
            for r in self.relocs:
                v = self.u32(r)
                if v in self.iat:
                    out.add(self.iat[v])
            self._refimp = out
        return self._refimp

    def add_name(self, va, name):
        self.names.setdefault(va, set()).add(name)
        self._sorted = None

    def section_of(self, va):
        for s in self.sections:
            if s[1] <= va < s[1] + s[2]:
                return s
        return None

    def is_code(self, va):
        s = self.section_of(va)
        return bool(s and s[3] & SCN_EXEC)

    def read(self, va, n):
        """n bytes at va; zeros past a section's raw data (.bss); None outside every section."""
        s = self.section_of(va)
        if s is None:
            return None
        # (by runs between section boundaries, where section_of() is the same for every byte; the bytes as the
        # former byte-by-byte loop gave them: the first section containing an address, its raw byte below its raw
        # size, else 0; an IndexError past the file's end as before)
        end = va + n
        cuts = sorted({c for sec in self.sections for c in (sec[1], sec[1] + sec[2]) if va < c < end} | {end})
        out = bytearray()
        a = va
        for c in cuts:
            s = self.section_of(a)
            if s is None:
                out += bytes(c - a)
            else:
                off, offe = a - s[1], c - s[1]
                rawe = min(offe, s[5])
                if off < rawe:
                    if s[4] + rawe > len(self.raw):
                        raise IndexError('index out of range')
                    out += self.raw[s[4] + off:s[4] + rawe]
                    out += bytes(offe - rawe)
                else:
                    out += bytes(offe - off)
            a = c
        return bytes(out)

    def u32(self, va):
        b = self.read(va, 4)
        return struct.unpack('<I', b)[0] if b and len(b) == 4 else None

    def thunk_import(self, va):
        """'imp:dll!name' when va is an import thunk (jmp dword ptr [IAT slot]), else None."""
        b = self.read(va, 6)
        if b and b[:2] == b'\xff\x25':
            slot = struct.unpack('<I', b[2:])[0]
            if slot in self.iat:
                return 'imp:' + self.iat[slot]
        return None

    def identity(self, va):
        """The set of names of the function at va (an import thunk counts as its import)."""
        t = self.thunk_import(va)
        if t:
            return {t}
        return set(self.names.get(va, ()))

    def sorted_named(self):
        if self._sorted is None:
            self._sorted = sorted(self.names)
        return self._sorted

    def next_named(self, va):
        s = self.sorted_named()
        i = bisect.bisect_right(s, va)
        return s[i] if i < len(s) else None

    def containing(self, va):
        """(names, delta) of the nearest named address at or below va."""
        s = self.sorted_named()
        i = bisect.bisect_right(s, va) - 1
        if i < 0:
            return set(), 0
        return self.names[s[i]], va - s[i]


def read_map(path):
    """[(va, name)] of a link map's public and static symbols (section > 0)."""
    out = []
    for line in open(path, encoding='latin1'):
        m = MAPLINE.match(line)
        if m and int(m.group(1), 16) > 0:
            out.append((int(m.group(4), 16), m.group(3)))
    return out


REF_DATA = os.path.join(HERE, 'data', 'dll_check')


def reference_data(image):
    """The committed reference data of `image` (re/tools/data/dll_check/<image>.json, written by
    dll_check_data.py: the reports' names the check needs, the original's vftable slot counts and data
    extents; names and numbers only), or None."""
    p = os.path.join(REF_DATA, (image or '') + '.json')
    if not image or not os.path.exists(p):
        return None
    with open(p) as f:
        return json.load(f)


def original_names(img, image):
    """Name the original for check(): from the committed reference data first (a clone has no
    re/progress), else from the reports.  Returns (number of names, source, reference data or None).
    Raises SystemExit with a clear message when an image is given and neither exists."""
    ref = reference_data(image)
    if ref:
        n = 0
        ren = _renames(image)
        for va, names in ref['names'].items():
            for name in names + [ren[x] for x in names if x in ren and ren[x] not in names]:
                img.add_name(int(va, 16), name)
                n += 1
        return n, 'data/dll_check/%s.json' % image, ref
    n = name_original(img, image)
    if image and not n:
        raise SystemExit('check_dll: no reference names for image %s: neither re/tools/data/dll_check/%s.json '
                         '(committed; dll_check_data.py writes it) nor re/progress/%s reports exist' % (
                             image, image, image))
    return n, 're/progress/%s' % image if image else 'exports only', None


PROGRESS = None     # the reports' root (None: toolpaths.PROGRESS; the tests point it at an empty folder)


def select_reports(image):
    """[(path, report)] of the reconstruction's match reports of `image` (re/progress/<image>, if this
    checkout has them; the matching tools that write them are in re/archive): a report whose TU no longer
    exists is skipped, and a TU with an .ltcg.json report counts by that one."""
    import glob
    import toolpaths
    root = PROGRESS or toolpaths.PROGRESS
    src = os.path.join(toolpaths.SRC, 'silenthunter_root')
    paths = sorted(glob.glob(os.path.join(root, image, '**', '*.json'), recursive=True))
    have = {p.lower() for p in paths}
    out = []
    for p in paths:
        try:
            rep = json.load(open(p))
        except ValueError:
            continue
        if not isinstance(rep, dict) or 'functions' not in rep or 'tu' not in rep:
            continue
        if not os.path.exists(os.path.join(src, rep['tu'])):
            continue
        if not p.lower().endswith('.ltcg.json') and (p[:-len('.json')] + '.ltcg.json').lower() in have:
            continue
        _add_renames(rep, image)
        out.append((p, rep))
    return out


_RENAMES = {}


def _renames(image):
    """{old mangled symbol: new} of `image` (data/symbol_renames.json; the committed reference data and the reports
    both know the old names)."""
    if image not in _RENAMES:
        try:
            _RENAMES[image] = json.load(open(os.path.join(HERE, 'data', 'symbol_renames.json'))).get(image) or {}
        except (OSError, ValueError):
            _RENAMES[image] = {}
    return _RENAMES[image]


def _add_renames(rep, image):
    """data/symbol_renames.json: a symbol renamed in the source after the report was written gets its new name as
    an alias, and an inferred callee name the new one beside it."""
    ren = _renames(image)
    if not ren:
        return
    for f in rep['functions']:
        names = [f.get('symbol')] + list(f.get('aliases') or [])
        extra = [ren[n] for n in names if n in ren and ren[n] not in names]
        if extra:
            f['aliases'] = list(f.get('aliases') or []) + extra
        inf = f.get('inferred') or {}
        for n in [n for n in inf if n in ren and ren[n] not in inf]:
            inf[ren[n]] = inf[n]


def name_original(img, image):
    """Add the names the re/progress/<image> reports give the original's addresses (all of them: the
    emulator uses this; check() uses original_names, which prefers the committed reference data)."""
    if not image:
        return 0
    n = 0
    for p, rep in select_reports(image):
        for f in rep['functions']:
            try:
                va = int(f.get('address') or '', 16)
            except ValueError:
                continue
            for name in [f.get('symbol')] + list(f.get('aliases') or []):
                if name:
                    img.add_name(va, name)
                    n += 1
            if f.get('status') == 'MATCH':      # inferred targets of non-matching code are not trusted
                for name, a in (f.get('inferred') or {}).items():
                    if name.startswith(('_$', '$', '<')):
                        continue
                    try:
                        img.add_name(int(a, 16), name)
                        n += 1
                    except (TypeError, ValueError):
                        pass
    return n


def vft_slots(img, va):
    """[slot target va] of the vftable at va: code pointers up to the next named address or the next
    address code refers to (the start of the next vftable, which a constructor stores: the original names
    only its exported vftables, so without this an unexported neighbour would count as more slots)."""
    stop = img.next_named(va)
    refs = img.code_data_refs()
    out = []
    a = va
    while stop is None or a < stop:
        if a != va and a in refs:
            break
        t = img.u32(a)
        if t is None or a not in img.relocs or not img.is_code(t):
            break
        out.append(t)
        a += 4
    return out


def same_code(A, ta, B, tb, limit=0x800):
    """True when the function at ta (A) and at tb (B) are the same instructions: equal bytes except
    relocated operands and rel32 call / jmp targets, which must name the same function or datum where
    both sides have a name (else they are accepted).  The extent is ours (B's next named address).
    Names the original's compiler-generated functions (??_E vector deleting destructors, thunks) that no
    report binds, for the vftable comparison (s1a, 2026-11-21)."""
    import capstone
    nxt = B.next_named(tb)
    n = min((nxt - tb) if nxt else limit, limit)
    ca, cb = A.read(ta, n), B.read(tb, n)
    if not ca or not cb:
        return False
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    ia, ib = list(md.disasm(ca, ta)), list(md.disasm(cb, tb))
    # trailing padding of ours is not code
    while ib and ib[-1].mnemonic in ('int3', 'nop'):
        ib.pop()
    if not ib or len(ia) < len(ib):
        return False
    for x, y in zip(ia, ib):
        if x.size != y.size or x.mnemonic != y.mnemonic:
            return False
        bx, by = bytearray(x.bytes), bytearray(y.bytes)
        for i in range(x.size):
            if x.address + i in A.relocs or y.address + i in B.relocs:
                ra, rb = x.address + i in A.relocs, y.address + i in B.relocs
                if ra != rb:
                    return False
                va_, vb_ = A.u32(x.address + i), B.u32(y.address + i)
                na = {'imp:' + A.iat[va_]} if va_ in A.iat else A.identity(va_)
                nb = {'imp:' + B.iat[vb_]} if vb_ in B.iat else B.identity(vb_)
                if na and nb and not (set(na) & set(nb)):
                    return False
                bx[i:i + 4] = by[i:i + 4] = b'\0\0\0\0'
        if (x.mnemonic == 'call' or x.mnemonic.startswith('j')) and re.fullmatch(r'0x[0-9a-f]+', x.op_str):
            t1, t2 = int(x.op_str, 16), int(y.op_str, 16)
            if ta <= t1 < ta + n and tb <= t2 < tb + n:
                if t1 - ta != t2 - tb:
                    return False
            else:
                na, nb = A.identity(t1), B.identity(t2)
                if na and nb and not (na & nb):
                    return False
            continue
        if bytes(bx) != bytes(by):
            return False
    return True


def check(original, new, new_map=None, image=None, verbose=False):
    A, B = PE(original), PE(new)
    new_map = new_map or os.path.splitext(new)[0] + '.map'
    fails, info = [], []
    counts = {}
    for va, name in read_map(new_map):
        B.add_name(va, name)
    counts['original_names'], counts['original_names_from'], ref = original_names(A, image)
    if ref:
        import hashlib
        h = hashlib.sha256(A.raw).hexdigest()
        if h != ref['original']['sha256']:
            info.append('import WARNING: %s is not the original the reference data was made from (SHA-256 %s, '
                        'expected %s); the check may fail' % (original, h[:16], ref['original']['sha256'][:16]))

    # header
    ha, hb = A.pe, B.pe
    for what, x, y in [('ImageBase', A.base, B.base),
                       ('Machine', ha.FILE_HEADER.Machine, hb.FILE_HEADER.Machine),
                       ('DLL flag', ha.FILE_HEADER.Characteristics & 0x2000, hb.FILE_HEADER.Characteristics & 0x2000),
                       ('Subsystem', ha.OPTIONAL_HEADER.Subsystem, hb.OPTIONAL_HEADER.Subsystem)]:
        if x != y:
            fails.append('header %s: original 0x%x, new 0x%x' % (what, x, y))
    sa = [(s[0], s[3]) for s in A.sections]
    sb = [(s[0], s[3]) for s in B.sections]
    if [s[0] for s in sa] != [s[0] for s in sb]:
        fails.append('sections: original %s, new %s' % ([s[0] for s in sa], [s[0] for s in sb]))
    else:
        for (n, ca), (_, cb) in zip(sa, sb):
            if ca != cb:
                fails.append('section %s characteristics: original 0x%08x, new 0x%08x' % (n, ca, cb))
    for s, t in zip(A.sections, B.sections):
        info.append('section %-8s original 0x%06x bytes, new 0x%06x' % (s[0], s[2], t[2]))

    # exports
    ea, eb = A.exports, B.exports
    counts['exports'] = (len(ea), len(eb))
    for n in sorted(set(ea) - set(eb)):
        fails.append('export missing: %s (ordinal %d)' % (n, ea[n][0]))
    allowed = ALLOWED_NEW_EXPORTS.get(image or '', {})
    max_ord = max([o for o, _ in ea.values()] or [0])
    nallowed = 0
    for n in sorted(set(eb) - set(ea)):
        if n not in allowed:
            fails.append('export extra: %s (ordinal %d)' % (n, eb[n][0]))
        elif not B.is_code(eb[n][1]):
            fails.append('export %s (allowed addition): not code' % n)
        elif eb[n][0] <= max_ord:
            fails.append('export %s (allowed addition): ordinal %d is not above the original\'s %d' % (
                n, eb[n][0], max_ord))
        else:
            nallowed += 1
            info.append('export %s (ordinal %d): allowed addition: %s' % (n, eb[n][0], allowed[n]))
    counts['allowed_new_exports'] = nallowed
    for n in sorted(set(ea) & set(eb)):
        if ea[n][0] != eb[n][0]:
            fails.append('export %s: ordinal %d, new %d' % (n, ea[n][0], eb[n][0]))
        if A.is_code(ea[n][1]) != B.is_code(eb[n][1]):
            fails.append('export %s: code/data kind differs' % n)

    # imports.  A phantom import (an IAT slot no relocated operand of the image refers to: the original's
    # import of a name only discarded code referenced, e.g. a COMDAT /OPT:REF dropped) has no function
    # (s1a, 2026-11-21).  Every name difference is reported, not failed (cleanup C10, 2026-12-14: the import
    # sets of our own builds drift with the source, e.g. an inline member that is now imported, or no longer;
    # what links them is checked at the exports); a new imported DLL fails (DLL load and init order).
    counts['imports'] = (sum(len(v) for v in A.imports.values()), sum(len(v) for v in B.imports.values()))
    ref_a, ref_b = A.referenced_imports(), B.referenced_imports()
    nph = [0, 0]
    ndiff = [0, 0]
    low_a = {d.lower() for d in A.imports}
    for dll in sorted(B.imports):
        if dll.lower() in low_a:
            continue
        names = ['%s!%s' % (dll.lower(), n) for n in sorted(B.imports[dll])]
        if all(ALLOWED_NEW_IMPORTS.get(image or '', {}).get(k) or STAB_NEW_IMPORTS.get(k) for k in names):
            info.append('imported DLL %s: new, every name allowed (%s)' % (dll, ', '.join(names)))
        else:
            fails.append('imported DLL %s: the original does not import it (%s)' % (dll, ', '.join(names[:8])))
    for dll in sorted(set(A.imports) | set(B.imports)):
        x, y = A.imports.get(dll, set()), B.imports.get(dll, set())
        for n in sorted(x - y):
            why = ALLOWED_MISSING_IMPORTS.get(image or '', {}).get('%s!%s' % (dll, n))
            if why:
                info.append('import missing: %s!%s (allowed: %s)' % (dll, n, why))
            elif '%s!%s' % (dll, n) in ref_a:
                ndiff[0] += 1
                info.append('import missing: %s!%s (differs from the original)' % (dll, n))
            else:
                nph[0] += 1
                info.append('import missing: %s!%s (a phantom import of the original: no code refers to it)' % (
                    dll, n))
        for n in sorted(y - x):
            key = '%s!%s' % (dll.lower(), n)
            why = ALLOWED_NEW_IMPORTS.get(image or '', {}).get(key) or STAB_NEW_IMPORTS.get(key)
            if why:
                info.append('import extra: %s!%s (allowed: %s)' % (dll, n, why))
            elif '%s!%s' % (dll, n) in ref_b:
                ndiff[1] += 1
                info.append('import extra: %s!%s (differs from the original)' % (dll, n))
            else:
                nph[1] += 1
                info.append('import extra: %s!%s (a phantom import of ours: no code refers to it)' % (dll, n))
    counts['phantom_imports'] = tuple(nph)
    counts['import_diffs'] = tuple(ndiff)

    # vftables and exported data
    nvft = nslots = ndata = ndbytes = nbycode = 0
    for n in sorted(set(ea) & set(eb)):
        va, vb = ea[n][1], eb[n][1]
        if A.is_code(va):
            continue
        if n.startswith('??_7'):
            nvft += 1
            xa, xb = vft_slots(A, va), vft_slots(B, vb)
            if ref and n in ref['vftables']:        # the original's slot count as measured with full names
                xa = [A.u32(va + 4 * k) for k in range(ref['vftables'][n])]
            if len(xa) != len(xb):
                fails.append('vftable %s: %d slots, new %d' % (n, len(xa), len(xb)))
            for i, (ta, tb) in enumerate(zip(xa, xb)):
                nslots += 1
                ia, ib = A.identity(ta), B.identity(tb)
                if not ia and same_code(A, ta, B, tb):
                    # an unnamed compiler-generated function (??_E, a thunk): the same instructions
                    nbycode += 1
                    info.append('vftable %s slot %d: original 0x%08x unnamed, the same code as our %s' % (
                        n, i, ta, ', '.join(sorted(ib)) or '0x%08x' % tb))
                elif not ia and ALLOWED_VFT_CODE.get(image or '', {}).get((n, i)):
                    info.append('vftable %s slot %d: original 0x%08x unnamed, other code: allowed (%s)' % (
                        n, i, ta, ALLOWED_VFT_CODE[image][(n, i)]))
                elif not ia:
                    fails.append('vftable %s slot %d: original target 0x%08x has no known name and other code '
                                 'than ours (new: %s)' % (n, i, ta, ', '.join(sorted(ib)) or '?'))
                elif not ia & ib:
                    fails.append('vftable %s slot %d: original %s, new %s' % (
                        n, i, ', '.join(sorted(ia)), ', '.join(sorted(ib)) or '0x%08x' % tb))
            continue
        ndata += 1
        stops = [x for x in (A.next_named(va), ) if x] or [va + DATA_CAP]
        size_a = min(stops[0] - va, DATA_CAP)
        if ref and n in ref['data']:                # the original's extent as measured with full names
            size_a = ref['data'][n]
        nb = B.next_named(vb)
        size_b = min((nb - vb) if nb else DATA_CAP, DATA_CAP)
        size = min(size_a, size_b)
        sa_, sb_ = A.section_of(va), B.section_of(vb)
        if not sa_ or not sb_ or sa_[0] != sb_[0]:
            fails.append('data %s: section %s, new %s' % (n, sa_ and sa_[0], sb_ and sb_[0]))
            continue
        if size_a != size_b:
            info.append('data %s: extent original %d, new %d (compared %d)' % (n, size_a, size_b, size))
        ndbytes += size
        da, db = A.read(va, size), B.read(vb, size)
        off = 0
        bad = []
        while off < size:
            ra = (va + off) in A.relocs
            rb = (vb + off) in B.relocs
            if (ra or rb) and off + 4 <= size:
                if ra != rb:
                    bad.append('+%d pointer only in %s' % (off, 'original' if ra else 'new'))
                else:
                    ta, tb = struct.unpack_from('<I', da, off)[0], struct.unpack_from('<I', db, off)[0]
                    (na, da_), (nb_, db_) = A.containing(ta), B.containing(tb)
                    ia = A.identity(ta) or na
                    ib = B.identity(tb) or nb_
                    same = (A.identity(ta) and A.identity(ta) & B.identity(tb)) or (na & nb_ and da_ == db_)
                    if not same:
                        bad.append('+%d pointer: original 0x%08x (%s+%d), new 0x%08x (%s+%d)' % (
                            off, ta, ','.join(sorted(ia)) or '?', da_, tb, ','.join(sorted(ib)) or '?', db_))
                off += 4
                continue
            if da[off] != db[off]:
                bad.append('+%d: 0x%02x vs 0x%02x' % (off, da[off], db[off]))
            off += 1
        if bad:
            fails.append('data %s (%d bytes): %s%s' % (n, size, '; '.join(bad[:4]),
                                                        ' (+%d more)' % (len(bad) - 4) if len(bad) > 4 else ''))
    counts['vftables'] = nvft
    counts['vftable_slots'] = nslots
    counts['vftable_slots_by_code'] = nbycode
    counts['data_items'] = ndata
    counts['data_bytes'] = ndbytes
    return {'original': original, 'new': new, 'failures': fails, 'info': info if verbose else
            [i for i in info if i.startswith(('section', 'export ', 'import '))], 'counts': counts}


def print_result(res, out=sys.stdout):
    c = res['counts']
    out.write('check %s against %s\n' % (res['new'], res['original']))
    out.write('  exports %d / %d, imports %d / %d, %d exported vftables (%d slots), %d exported data items '
              '(%d bytes); %d names for the original (%s)\n' % (
                  c['exports'][0], c['exports'][1], c['imports'][0], c['imports'][1], c['vftables'],
                  c['vftable_slots'], c['data_items'], c['data_bytes'], c['original_names'],
                  c.get('original_names_from', '')))
    if any(c.get('phantom_imports') or ()):
        out.write('  phantom imports (no code refers to them): %d of the original\'s missing here, %d of ours '
                  'extra\n' % tuple(c['phantom_imports']))
    if any(c.get('import_diffs') or ()):
        out.write('  imports that differ from the original (reported): %d of the original\'s missing here, %d of ours '
                  'extra\n' % tuple(c['import_diffs']))
    if c.get('allowed_new_exports'):
        out.write('  %d allowed new export(s) (ALLOWED_NEW_EXPORTS)\n' % c['allowed_new_exports'])
    for line in res['info']:
        out.write('  ' + line + '\n')
    for line in res['failures']:
        out.write('FAIL ' + line + '\n')
    out.write('%s: %d failure(s)\n' % ('PASS' if not res['failures'] else 'FAILED', len(res['failures'])))
    out.flush()


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('original')
    ap.add_argument('new')
    ap.add_argument('--map', help='NEW\'s link map (default: next to NEW)')
    ap.add_argument('--image', help='re/progress image whose reports name the original (e.g. kernel)')
    ap.add_argument('--json', help='write the result here')
    ap.add_argument('--verbose', action='store_true')
    a = ap.parse_args(argv)
    res = check(a.original, a.new, a.map, a.image, a.verbose)
    print_result(res)
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(res, f, indent=1)
    return 1 if res['failures'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
