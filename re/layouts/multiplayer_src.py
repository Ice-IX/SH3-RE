"""Whole-file rebuild of Multiplayer.act from source (docs/multiplayer.md, "Fourteenth pass"): the FROM-SOURCE link.

re/layouts/multiplayer.py is the HYBRID relink (the original bytes + the sh3match MATCH functions spliced
in).  This layout compiles every game TU of silenthunter3/src/Multiplayer as written (DIFF and STUB functions
included, unwritten functions missing) with its project's build.json (the controllers /O2 /Ob1 with the
StdAfx.h PCH for LobbyRemote.cpp and FileTransfer.cpp; the `.\\Source` objects /O2), and links them with the
ubi.com SDK as a FITTED blob of original bytes, the import libraries and the VC7.1 CRT, as
layouts/sound_src.py does.  The residue measures how much is not reconstructed.

Link inputs, in order (the original's object order is its address order, docs/multiplayer.md TU map):
  * es_order.obj (tools/es_actblob.py, FITTED): no code or data.  Its undefined symbols enter link's
    symbol table first, in the original's import load order (the hybrid's `ref_order`), and it carries
    the discardable phantom-import stubs (the dead callers of the phantom imports: names and placement
    are the hybrid's multiplayer_phantoms.json model, 7 of its 93: see below) and the `.reloc` ballast;
  * the 13 controller TUs, Client.cpp ... PageModes.cpp, then StdAfx.obj (the PCH's /Yc object; FITTED
    place: it has no contributions);
  * es_sdk.obj (blob, FITTED, third-party code that stays original bytes): the ubi.com SDK
    0x100100e0-0x100355b8 with the import thunk clusters on either side (Kernel/property 0x10010060-,
    MessageNet 0x100355b8-0x10035660; the original linked the game service from libraries, so link
    placed those thunks there: the blob carries them as bytes, `jmp [__imp_X]`), its .rdata
    0x1004fce4-0x100512e8, its `.CRT$XCU` slot 14 with the initializer 0x1004d980-0x1004dd20 (`.text$yc`),
    its .data 0x10058130-0x100591e0 and .bss 0x1005f988-0x1005facc.  Since the twenty-seventh pass the
    blobs also define the thunk names (FITTED link device, `blob_thunks`), and the import members of those
    names are DATA imports (`DataLib`), so the compiled objects call the original's thunks and link makes
    no copies after the last object;
  * the 32 `.\\Source` TUs, GameClient.cpp ... GSService.cpp, each followed by its mpsrc_fill object;
  * empty 96/3077 objects up to the Rich header's 145 C++ objects;
  * the libraries of the hybrid (Kernel, WS2_32 and WININET with the original's hints, property, KERNEL32,
    MessageNet, FileManager, Utils, MSVCP71, MSVCR71), the SDK's late object es_late.obj
    (0x10046884-0x1004d6e0, .rdata 0x10055464-0x100556bc, .bss 0x1006d070; a library member searched after
    msvcrt.lib, as in the hybrid), the hybrid's LateLib aliases of the pass-2 imports and OLDNAMES.

Names across the blob boundary (computed at link time):
  * names the compiled objects leave undefined (a trial link with /FORCE:UNRESOLVED) and whose address
    lies in a blob are defined by that blob (the address comes from the sh3match reports: the annotated
    functions and the relocation targets of the MATCH functions);
  * a blob reference to a compiled range binds to the name a compiled object defines for that address;
  * mpsrc_alias.obj (FITTED link device): a name one TU's view declares while the defining TU compiles
    another name for the same original address (the view's signature, class or member name differs; or
    the original's ICF folded two bodies) is a weak external of the compiled name;
  * mpsrc_fill<k>.obj (FITTED placeholders, no @comp.id): what is still undefined.  A `ret` stub padded
    with int3 to the original function's size for code (placed after the TU whose range holds the
    address: the unwritten functions of the `.\\Source` library), the original bytes (no relocations)
    or zeros for data (sized to the next named address).  Names without a known address get 16-byte
    stubs after the last TU.
The compiled objects refer to exports the original does not import (COMDATs /OPT:REF drops: the
<string> instantiations of Client.obj and StdAfx.obj, 82 MSVCP71 and 4 MSVCR71): link loads them in pass 1,
so they count in Rich Import0 and stand for as many of the fitted phantoms, of their own DLL first and then
of any DLL (nineteenth pass; MSVCR71's two named OLDNAMES phantoms stay).

Usage: python re/tools/relink.py re/layouts/multiplayer_src.py
Environment:
  MULTIPLAYER_PROJECT  source directory to compile (a scratch copy, e.g. tools/mp14_work.py); the
                       sh3match reports are still read from the live tree
  MPSRC_BALLAST        FITTED .reloc reserve (default 2734)
Tested by re/tests/test_relink_multiplayer_src.py.
"""
import json
import os
import re
import shutil
import struct
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import coff  # noqa: E402
import es_actblob  # noqa: E402
import multiplayer as hyb  # noqa: E402
import sh3match  # noqa: E402

IMAGE = hyb.IMAGE
# MULTIPLAYER_PROJECT: a scratch copy to compile (tools/mp14_work.py); the reports stay the live tree's
PROJECT = os.environ.get('MULTIPLAYER_PROJECT') or hyb.PROJECT

CONTROLLERS = ['Client.cpp', 'FileTransfer.cpp', 'LobbyRemote.cpp', 'LobbyLan.cpp', 'Lobby.cpp', 'Master.cpp',
               'NetworkMonitor.cpp', 'NetworkTester.cpp', 'SessionInfo.cpp', 'Replay.cpp', 'Pages.cpp',
               'PageNetSession.cpp', 'PageModes.cpp']
SOURCE = ['GameClient.cpp', 'GSBitStream.cpp', 'GSLobbySettings.cpp', 'GameLobbyLan.cpp', 'GameLobbyRemote.cpp',
          'GameServer.cpp', 'GSSocket.cpp', 'GSAddress.cpp', 'GSMessage.cpp', 'GSPacker.cpp', 'GSTimer.cpp', 'ClientPlayerList.cpp', 'SimpleCrypt.cpp',
          'GSTrace.cpp', 'GSPlayerList.cpp', 'GSByteOrder.cpp', 'ClientPlayer.cpp', 'GSItem.cpp', 'GSString.cpp',
          'GSLobby.cpp', 'GSTimerBase.cpp', 'GSSession.cpp', 'GSSessionList.cpp', 'GSConnect.cpp', 'GSLinkMsg.cpp', 'GSLinkPack.cpp',
          'GSLobbyMsgs.cpp', 'GSLobbyInfo.cpp', 'GSLink.cpp', 'GSRegistry.cpp', 'GSResult.cpp', 'ServerPlayer.cpp', 'GSSelect.cpp',
          'GSNames.cpp', 'GSService.cpp']
TUS = [os.path.join(PROJECT, t) for t in CONTROLLERS] + \
      [os.path.join(PROJECT, 'GameService', 'Source', t) for t in SOURCE]
# a TU written in the scratch copy but not yet in the live tree is left out of a live link
TUS = [t for t in TUS if os.path.exists(t)]
RICH_CPP_OBJECTS = 145          # Rich 96/3077 x145 (docs/multiplayer.md)

# ---------------------------------------------------------------- the blobs (es_actblob)
LATE_TEXT, LATE_RDATA, LATE_BSS = hyb.LATE_TEXT, hyb.LATE_RDATA, hyb.LATE_BSS
SDK_TEXT = (0x10010060, 0x10035660)          # Kernel/property thunks, the SDK, the MessageNet thunks
SDK_YC = (0x1004d980, 0x1004dd20)            # the initializer of .CRT$XCU slot 14 (reserved IPv4 table)
SDK_RDATA = (0x1004fce4, 0x100512e8)
SDK_XCU = (0x1005803c, 0x10058040)
SDK_DATA = (0x10058130, 0x100591e0)
SDK_BSS = (0x1005f988, 0x1005facc)
BLOB_RANGES = [SDK_TEXT, SDK_YC, SDK_RDATA, SDK_XCU, SDK_DATA, SDK_BSS, LATE_TEXT, LATE_RDATA, LATE_BSS]
# the game's own ranges (compiled objects)
GAME_TEXT = [(0x10001000, SDK_TEXT[0]), (SDK_TEXT[1], 0x100461e6), (0x1004d6e0, SDK_YC[0]), (SDK_YC[1], 0x1004de9a)]
GAME_DATA = [(0x1004e358, SDK_RDATA[0]), (SDK_RDATA[1], 0x10055400), (0x1005578c, 0x10055bf8),
             (0x10058008, SDK_XCU[0]), (SDK_XCU[1], 0x10058048), (0x10058060, SDK_DATA[0]),
             (0x10059208, SDK_BSS[0]), (SDK_BSS[1], 0x1006d068)]

CFG = dict(hyb.CFG)
for k in ('splice', 'match_image', 'sxdata', 'symbols', 'lib_objects'):
    CFG.pop(k, None)
CFG.update({
    'text': [('.text', SDK_TEXT[0], SDK_TEXT[1], 16), ('.text', LATE_TEXT[0], LATE_TEXT[1], 4)],
    'text_tail': [('.text$yc', SDK_YC[0], SDK_YC[1], 16)],
    'rdata': [('.rdata', SDK_RDATA[0], SDK_RDATA[1], 4), ('.rdata', LATE_RDATA[0], LATE_RDATA[1], 4)],
    'xcu': [('.CRT$XCU', SDK_XCU[0], SDK_XCU[1], 4)],
    'data': [('.data', SDK_DATA[0], SDK_DATA[1], 8)],
    'bss': [('.bss', SDK_BSS[0], SDK_BSS[1], 8), ('.bss', LATE_BSS[0], LATE_BSS[1], 8)],
    'objects': [('order', []),
                ('sdk', [(0x10010000, LATE_TEXT[0]), (LATE_TEXT[1], LATE_RDATA[0]), (LATE_RDATA[1], LATE_BSS[0]),
                         (LATE_BSS[1], 0x10080000)]),
                ('late', [LATE_TEXT, LATE_RDATA, LATE_BSS])],
    'extra_objects': 0,
    # twenty-seventh pass: the compiled ranges hold no link thunks.  Their `jmp [IAT]` sites are dllimport
    # tail calls and Client.obj's operator delete 0x100014d0 (`jmp [EngFree]`); taken for thunks, they bound
    # the SDK's five operator delete calls to a link-generated ?EngFree thunk (6 bytes the original lacks)
    'compiled_text': GAME_TEXT,
    'symbols': {},                 # filled at link time (names the blobs define)
    'crt_symbols': dict(hyb.CFG['crt_symbols']),   # + the compiled names the blobs refer to
    # .reloc reserve (FITTED): DIR32 relocations of the original's discarded COMDATs that the compiled
    # objects do not bring themselves (tuned to the original's .reloc size; twenty-eighth pass 2738 -> 2734:
    # the ping streams' XCU slots 3/4 and their `$E` bring four DIR32 relocations of their own)
    'reloc_ballast': int(os.environ.get('MPSRC_BALLAST', '2734')),
})
_SH = es_actblob._Shared(CFG, hyb.LIBS)


# ---------------------------------------------------------------- compiling
_STATE = {}


def _state(outdir):
    return _STATE.setdefault(outdir, {})


def compile_all(outdir):
    """Compile every TU (8 in parallel, each in its own work dir) into <outdir>/mpsrc_obj once per
    outdir and keep the PCH user's /Yc object as StdAfx.obj; returns {cpp: obj path}."""
    st = _state(outdir)
    if 'objs' in st:
        return st['objs']
    objdir = os.path.join(outdir, 'mpsrc_obj')
    os.makedirs(objdir, exist_ok=True)

    def one(cpp):
        proj, cfg = sh3match.find_build_json(cpp)
        stem = os.path.splitext(os.path.basename(cpp))[0]
        out = os.path.join(objdir, stem + '.obj')
        wd = os.path.join(objdir, stem + '_wd')
        os.makedirs(wd, exist_ok=True)
        sh3match.compile_tu(cpp, proj, cfg, out, workdir=wd)
        return out
    with ThreadPoolExecutor(max_workers=8) as ex:
        paths = list(ex.map(one, TUS))
    # StdAfx.obj: the /Yc object a PCH user's compile made (sh3match.compile_tu)
    pch = os.path.join(objdir, 'FileTransfer_wd', 'sh3match_pch.obj')
    std = os.path.join(objdir, 'StdAfx.obj')
    shutil.copyfile(pch, std)
    for cpp in TUS:
        shutil.rmtree(os.path.join(objdir, os.path.splitext(os.path.basename(cpp))[0] + '_wd'), ignore_errors=True)
    st['objs'] = dict(zip(TUS, paths))
    st['stdafx'] = std
    return st['objs']


def _live(cpp):
    return os.path.join(hyb.PROJECT, os.path.relpath(cpp, PROJECT))


def _report(cpp):
    tu = os.path.relpath(os.path.abspath(_live(cpp)), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    p = os.path.join(sh3match.PROGRESS, 'multiplayer', os.path.splitext(tu)[0] + '.json')
    if not os.path.exists(p):
        return []
    with open(p) as f:
        return json.load(f)['functions']


def _inr(va, ranges, allow_end=False):
    return any(a <= va < b or (allow_end and va == b) for a, b in ranges)


def harvest(img, objs):
    """({va: set(names)}, defined, undefined, {tu: first va}): names of original addresses from the
    sh3match reports (every annotated function; every relocation target of the MATCH functions)."""
    import hybrid
    import splice_fresh
    splice_fresh.ensure_sh3match('multiplayer', [_live(c) for c in TUS])
    names, defined, undefined, start, weak = {}, set(), set(), {}, {}
    fstarts = set(_function_starts())
    for cpp, path in objs.items():
        o = coff.CoffObject.load(path)
        own = set()
        for s in o.symbols:
            if s.sclass == coff.SYM_CLASS_EXTERNAL:
                if s.secnum > 0:
                    own.add(s.name)
                elif s.secnum == 0 and s.value == 0:
                    undefined.add(s.name)
        defined |= own
        funcs = _report(cpp)
        vas = [int(r['address'], 16) for r in funcs if _inr(int(r['address'], 16), GAME_TEXT)]
        if vas:
            start[cpp] = min(vas)
        match = {}
        for r in funcs:
            va = int(r['address'], 16)
            if r.get('symbol'):
                names.setdefault(va, set()).add(r['symbol'])
                if r.get('status') == 'MATCH':
                    match[r['symbol']] = va
            for s, a in (r.get('inferred') or {}).items():
                a = int(a, 16)
                if r.get('status') == 'MATCH':
                    names.setdefault(a, set()).add(s)
                elif a in fstarts or (0x1004e000 <= a < 0x1006e000):
                    # a DIFF/STUB report's inference: kept when it is a function start or data
                    # (wrong ones are garbage addresses); used after the MATCH evidence
                    weak.setdefault(s, a)
        sps, _ = hybrid.matched_sections(img, path, match, os.path.basename(cpp))
        for sp in sps:
            for r, ts, t in hybrid.reloc_targets(img, sp):
                if ts.sclass == coff.SYM_CLASS_EXTERNAL:
                    field = struct.unpack_from('<i', sp.sec.data, r.offset)[0]
                    if field == 0 or r.type == coff.IMAGE_REL_I386_REL32:
                        names.setdefault(t, set()).add(ts.name)
    return names, defined, undefined, start, weak


def trial_unresolved(outdir, objs):
    """Names the compiled objects leave undefined (a trial link with the libraries, no blobs)."""
    import relink
    libs = [l.build(None, outdir) for l in hyb.LIBS]
    exe = os.path.join(outdir, 'mpsrc_trial.dll')
    rc, log = relink.run_link(list(objs.values()) + libs, exe, list(hyb.LINK_FLAGS) + ['/FORCE:UNRESOLVED'], outdir)
    out = set()
    for line in log.splitlines():
        if 'LNK2001' in line or 'LNK2019' in line:
            m = re.search(r'unresolved external symbol (?:"[^"]*" \()?(\S+?)\)?(?: referenced in function .*)?$', line)
            if m:
                out.add(m.group(1))
    for ext in ('.dll', '.map', '.exp', '.lib'):
        p = os.path.splitext(exe)[0] + ext
        if os.path.exists(p):
            os.remove(p)
    return out


def _function_starts():
    p = os.path.join(hyb.EXPORT, 'functions.jsonl')
    out = set()
    with open(p) as f:
        for line in f:
            out.add(int(json.loads(line)['entry'], 16))
    return sorted(out)


def _blob_refs(img):
    """Original addresses outside the blobs that blob bytes refer to (DIR32 and call/jump targets)."""
    pe = img_pe()
    base = pe.OPTIONAL_HEADER.ImageBase
    out = set()
    mem = pe.get_memory_mapped_image()
    for blk in pe.DIRECTORY_ENTRY_BASERELOC:
        for e in blk.entries:
            s = base + e.rva
            if e.type == 3 and _inr(s, BLOB_RANGES):
                t = struct.unpack_from('<I', mem, s - base)[0]
                if _inr(t, GAME_TEXT + GAME_DATA):
                    out.add(t)
    for src, dst in es_actblob.load_flow_refs(hyb.EXPORT):
        if _inr(src, BLOB_RANGES) and _inr(dst, GAME_TEXT):
            out.add(dst)
    return out


_PE = []


def img_pe():
    if not _PE:
        import pefile
        _PE.append(pefile.PE(IMAGE))
    return _PE[0]


def plan(img, outdir):
    """Decide the blob names and the placeholders (once per output directory)."""
    st = _state(outdir)
    if 'plan' in st:
        return st['plan']
    objs = compile_all(outdir)
    names, defined, undefined, start, weak = harvest(img, objs)
    need = trial_unresolved(outdir, objs)
    by_name = {}
    for va, ns in names.items():
        for n in ns:
            by_name.setdefault(n, va)
    for n, va in weak.items():
        by_name.setdefault(n, va)
    blob_defs, fill, alias = {}, {}, {}      # {name: va}; {name: va or None}; {name: compiled name}
    for n in sorted(need):
        va = by_name.get(n)
        have = sorted(x for x in names.get(va, ()) if x in defined) if va is not None else []
        if va is not None and _inr(va, BLOB_RANGES):
            blob_defs[n] = va
        elif have:
            alias[n] = have[0]
        else:
            fill[n] = va
    # blob references to compiled ranges
    ext = {}
    for t in sorted(_blob_refs(img)):
        cand = sorted(n for n in names.get(t, ()) if n in defined)
        cand += sorted(n for n, v in fill.items() if v == t)
        if cand:
            ext[t] = cand[0]
        else:
            n = '_mpsrc_fill_%08x' % t
            fill[n] = t
            ext[t] = n
    st['plan'] = (blob_defs, fill, ext, start, alias)
    st['phantoms'] = compiled_phantoms(outdir, undefined)
    # data placeholders extend to the next address anything names (FITTED sizes)
    st['known'] = sorted(set(names) | set(v for v in fill.values() if v is not None) | set(ext) |
                         set(v for v in weak.values()))
    return st['plan']


def compiled_phantoms(outdir, undefined):
    """{DLL: [import symbol]}: exports the compiled objects refer to (their COMDATs that /OPT:REF
    drops included) that the original does not import.  Link loads them in pass 1, so they count in
    Rich Import0 as the original's discarded callers did: they stand for as many of the fitted phantoms."""
    model = _SH_model(outdir)
    used = {(d.upper(), n) for d, n, va in model.m.imports}
    # nineteenth pass: StdAfx.obj's own references too (its <string> COMDATs: size, width, fill, ...)
    undefined = set(undefined)
    for s in coff.CoffObject.load(_state(outdir)['stdafx']).symbols:
        if s.sclass == coff.SYM_CLASS_EXTERNAL and s.secnum == 0 and s.value == 0:
            undefined.add(s.name)
    out = {}
    for (dll, name), (sym, is_code) in sorted(model.syms.items()):
        if (dll, name) in used:
            continue
        if '__imp_' + sym in undefined or (is_code and sym in undefined):
            out.setdefault(dll, []).append('__imp_' + sym)
    return out


def _drop_phantoms(gaps, drop):
    """gaps without the last n entries of each DLL in drop {dll: n} (layouts/sh3sim_src.py)."""
    out = list(gaps)
    for dll, n in drop.items():
        for _ in range(n):
            ks = [i for i, g in enumerate(out) if g[1].upper() == dll.upper()]
            if not ks:
                break
            del out[ks[-1]]
    return out


def _SH_model(outdir):
    lib_paths = [p.build(None, outdir) for p in hyb.LIBS]
    return es_actblob.Model(CFG, lib_paths)


# ---------------------------------------------------------------- pieces
class Order:
    """es_order.obj (built with the other blob objects once the names are known)."""

    def build(self, img, outdir):
        # configure the shared blob builder from the plan (blob-defined names, thunks, the
        # compiled objects' phantoms standing in for fitted ones), write mpsrc_plan.json and
        # build all blob objects; returns es_order.obj
        blob_defs, fill, ext, start, alias = plan(img, outdir)
        _SH.cfg['symbols'] = dict(blob_defs)
        _SH.cfg['symbols'].update(blob_thunks(outdir))
        cs = dict(hyb.CFG['crt_symbols'])
        cs.update(ext)
        _SH.cfg['crt_symbols'] = cs
        ph = _state(outdir)['phantoms']
        named = {d.upper(): len(v) for d, v in hyb.CFG.get('phantom_names', {}).items()}
        have = {}
        for g, d in hyb.CFG['phantom_gaps']:
            have[d.upper()] = have.get(d.upper(), 0) + 1
        # the named phantoms (MSVCR71's OLDNAMES aliases: the 105/2067 records) stay
        drop = {d: min(len(v), have.get(d, 0) - named.get(d, 0)) for d, v in ph.items()}
        gaps = _drop_phantoms(hyb.CFG['phantom_gaps'], drop)
        # nineteenth pass: the rest of the compiled phantoms (StdAfx.obj's/Client.obj's <string> COMDATs, 51
        # MSVCP71) stand for fitted phantoms of other DLLs.  The IAT order does not fix the phantoms' DLLs
        # (tools/mp19_iatfit.py: 52 MSVCP71 + 4 MSVCR71 fixed fit as well as a free fit, 129 mismatches), and
        # the original's <string> is attested (the imported operator<), so its COMDATs were there too.
        rest = sum(len(v) for v in ph.values()) - sum(drop.values())
        keep = set(d.upper() for d in named)
        for i in range(len(gaps) - 1, -1, -1):
            if rest <= 0:
                break
            if gaps[i][1].upper() not in keep:
                del gaps[i]
                rest -= 1
        _SH.cfg['phantom_gaps'] = gaps
        _SH.cfg['phantom_exclude'] = [s for v in ph.values() for s in v]
        with open(os.path.join(outdir, 'mpsrc_plan.json'), 'w') as f:
            json.dump({'blob_defines': {n: '%08x' % v for n, v in sorted(blob_defs.items())},
                       'fill': {n: (None if v is None else '%08x' % v) for n, v in sorted(fill.items())},
                       'alias': alias,
                       'compiled_phantoms': _state(outdir)['phantoms'],
                       'blob_refs': {'%08x' % t: n for t, n in sorted(ext.items())}}, f, indent=0)
        return _SH.paths(img, outdir)[0]


# twenty-seventh pass: the import thunks the blobs carry as bytes (FITTED link device).  The original linked
# the SDK and the game service from libraries, so link placed these thunks between their members and the
# controllers' and `.\Source` objects' calls go to them.  The blobs define the thunk names at those bytes,
# and the import members of the same names are DATA imports (only __imp_X; same members, same load order,
# same IAT), so link generates no second copy after the last object (48 thunks, 0x120 bytes, until now).
THUNK_CLUSTERS = [(0x10010060, 0x100100d2), (0x100355b8, 0x10035660), (0x10046884, 0x1004688a)]
# es_late (WS2_32's __WSAFDIsSet thunk) is a library member searched after the import libraries, so the
# import library must not offer the thunk's name either: its archive symbol table entry is renamed in place
# (last character + 1: same length, same sort position)
LATE_THUNKS = (0x10046884, 0x1004688a)


def blob_thunks(outdir):
    """{thunk name: va} of the import thunks inside THUNK_CLUSTERS (cached per outdir)."""
    st = _state(outdir)
    if 'thunks' not in st:
        m = _SH_model(outdir)
        st['thunks'] = {s: va for va, s in m.thunk.items() if any(a <= va < b for a, b in THUNK_CLUSTERS)}
    return st['thunks']


class DataLib:
    """A copy of an import library whose members for the blob thunks' names are DATA imports."""

    def __init__(self, inner):
        self.inner = inner

    def build(self, img, outdir):
        # rename the late thunk names in the archive symbol tables, mark the thunk names' short
        # import members as DATA; returns the patched copy (or the original when nothing applies)
        from arlib import members
        src = self.inner.build(img, outdir)
        thunks = blob_thunks(outdir)
        names = set(thunks)
        data = bytearray(open(src, 'rb').read())
        n = 0
        mems = members(src)
        for mem in mems:
            if mem.name in ('/', '//') or not mem.is_short_import:
                continue
            _, sym, typ, _, _ = mem.short_import()
            if sym in names and typ == 0 and LATE_THUNKS[0] <= thunks[sym] < LATE_THUNKS[1]:
                key = sym.encode('latin1') + b'\0'
                for lm in mems[:2]:          # the two linker members
                    if lm.name != '/':
                        continue
                    lo = lm.offset + 60
                    hi = lo + len(lm.data)
                    i = data.find(key, lo, hi)
                    while i >= 0:
                        if i == lo or data[i - 1] == 0:
                            data[i + len(key) - 2] += 1
                        i = data.find(key, i + 1, hi)
        for mem in mems:
            if mem.is_short_import:
                _, sym, typ, _, _ = mem.short_import()
                if sym in names and typ == 0:
                    o = mem.offset + 60 + 18
                    struct.pack_into('<H', data, o, (struct.unpack_from('<H', data, o)[0] & ~3) | 1)
                    n += 1
        if not n:
            return src
        out = os.path.join(outdir, os.path.splitext(os.path.basename(src))[0] + '_mpsrc.lib')
        open(out, 'wb').write(data)
        return out


class BlobObj:
    """The k-th blob object of the shared es_actblob builder (0 es_order, 1 es_sdk, 2 es_late)."""

    def __init__(self, k):
        self.k = k

    def build(self, img, outdir):
        return _SH.paths(img, outdir)[self.k]


class BlobLibObj(BlobObj):
    """A blob object wrapped in a static library (link /lib), so it is searched as a library member."""

    def build(self, img, outdir):
        import subprocess
        from relink import VC
        obj = _SH.paths(img, outdir)[self.k]
        libp = os.path.splitext(obj)[0] + '.lib'
        if os.path.exists(libp):
            os.remove(libp)
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        r = subprocess.run([os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/out:' + libp, obj],
                           capture_output=True, text=True, env=env)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        return libp


class Compiled:
    """A compiled game TU (compile_all builds all of them at once)."""

    def __init__(self, cpp):
        self.cpp = cpp

    def build(self, img, outdir):
        return compile_all(outdir)[self.cpp]


class StdAfx:
    """StdAfx.obj, the PCH's /Yc object (see compile_all)."""

    def build(self, img, outdir):
        compile_all(outdir)
        return _state(outdir)['stdafx']


class Empty:
    """An empty object with @comp.id 96/3077 (fills the Rich header's C++ object count)."""

    def __init__(self, k):
        self.k = k

    def build(self, img, outdir):
        obj = coff.CoffObject()
        coff.comp_id_symbol(obj, 96, 3077)
        coff.feat_symbol(obj, 1)
        p = os.path.join(outdir, 'mpsrc_empty%d.obj' % self.k)
        obj.save(p)
        return p


def _section_of(va):
    pe = img_pe()
    base = pe.OPTIONAL_HEADER.ImageBase
    for s in pe.sections:
        a = base + s.VirtualAddress
        if a <= va < a + s.Misc_VirtualSize:
            return s.Name.rstrip(b'\0').decode(), a + s.SizeOfRawData
    return None, None


class Fill:
    """mpsrc_fill<k>.obj: the FITTED placeholders whose original address follows TU k's start (k = -1:
    the names without an address).  No @comp.id (the post-link drops the prodid-0 Rich record)."""

    def __init__(self, k):
        self.k = k

    def build(self, img, outdir):
        # placeholders of this TU slot: `ret` + int3 padding up to the next original function
        # start for code; original bytes (data/rdata) or zeros (.bss) up to the next known address
        blob_defs, fill, ext, start, alias = plan(img, outdir)
        starts = sorted((v, cpp) for cpp, v in start.items())
        mine = []
        for n, va in sorted(fill.items(), key=lambda kv: (kv[1] or 0, kv[0])):
            if va is None:
                owner = -1
            else:
                prev = [cpp for v, cpp in starts if v <= va]
                owner = TUS.index(prev[-1]) if prev else 0
            if owner == self.k:
                mine.append((n, va))
        fstarts = _function_starts()
        pe = img_pe()
        base = pe.OPTIONAL_HEADER.ImageBase
        mem = pe.get_memory_mapped_image()
        known = _state(outdir)['known']
        groups = []                      # [(va, [names])]: one placeholder per address
        for n, va in mine:
            if va is not None and groups and groups[-1][0] == va:
                groups[-1][1].append(n)
            else:
                groups.append((va, [n]))
        obj = coff.CoffObject()
        for va, ns in groups:
            sname, _ = _section_of(va) if va else ('.text', None)
            if sname == '.text':
                nxt = [a for a in fstarts if a > va] if va else []
                size = min(nxt[0] - va, 0x4000) if nxt else 16
                size = max(size, 2)
                body = bytes([0xc3]) + bytes([0xcc]) * (size - 2) + bytes([len(ns[0]) & 0xff])
                sec = obj.add_section(coff.Section('.text', es_actblob.SECTION_FLAGS['code'] |
                                                   coff.align_flag(16 if va is None or va % 16 == 0 else 1), body))
                obj.add_section_symbol(sec)
                for n in ns:
                    obj.add_symbol(n, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
                continue
            nxt = [a for a in known if a > va]
            size = min(nxt[0] - va, 0x10000) if nxt else 4
            if sname == '.data' and va >= 0x10059208:       # .bss part of .data
                sec = obj.add_section(coff.Section('.bss', es_actblob.SECTION_FLAGS['bss'] | coff.align_flag(4),
                                                   b'', size))
            else:
                kind = 'rdata' if sname == '.rdata' else 'data'
                sec = obj.add_section(coff.Section('.' + kind, es_actblob.SECTION_FLAGS[kind] | coff.align_flag(4),
                                                   bytes(mem[va - base:va - base + size])))
            obj.add_section_symbol(sec)
            for n in ns:
                obj.add_symbol(n, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0)
        coff.feat_symbol(obj, 1)         # SafeSEH-clean (else link drops the load config)
        p = os.path.join(outdir, 'mpsrc_fill%d.obj' % (self.k if self.k >= 0 else 99))
        obj.save(p)
        return p


class Alias:
    """mpsrc_alias.obj (FITTED link device, no contributions, no @comp.id): weak externals that bind a
    name one TU's view declares to the name the defining TU compiles for the same original address (the
    views' declarations differ: signature, class or member name; or ICF folded two bodies in the
    original).  Each one marks a view to unify with its definition."""

    def build(self, img, outdir):
        alias = plan(img, outdir)[4]
        obj = coff.CoffObject()
        targets = {}
        for n, t in sorted(alias.items()):
            if t not in targets:
                targets[t] = obj.add_symbol(t, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
        obj.assign_indices()
        for n, t in sorted(alias.items()):
            obj.add_symbol(n, 0, 0, 105, 0, struct.pack('<II10x', targets[t].index, 3))
        p = os.path.join(outdir, 'mpsrc_alias.obj')
        obj.save(p)
        return p


_N_COMPILED = len(TUS) + 1                      # + StdAfx.obj
CRT_CPP_OBJECTS = 3                             # msvcrt.lib's C++ members (as in the hybrid: 140 + 2 + 3)
_EMPTY = RICH_CPP_OBJECTS - CRT_CPP_OBJECTS - _N_COMPILED - 3     # - es_order, es_sdk, es_late
_LIBS = [DataLib(l) for l in hyb.LIBS]
_LIBS.insert(10, BlobLibObj(2))                # es_late.obj after msvcrt.lib (hybrid lib_objects)
PIECES = ([Order(), Alias()] +
          [x for k in range(len(CONTROLLERS)) for x in (Compiled(TUS[k]), Fill(k))] + [StdAfx(), BlobObj(1)] +
          [x for k in range(len(CONTROLLERS), len(TUS)) for x in (Compiled(TUS[k]), Fill(k))] + [Fill(-1)] +
          [Empty(k) for k in range(_EMPTY)] + _LIBS)

LINK_FLAGS = hyb.LINK_FLAGS
TIMESTAMP = hyb.TIMESTAMP
POST = hyb.POST
