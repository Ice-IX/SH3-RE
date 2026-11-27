r"""build_cp.py OUT [--icon ICO | --no-icon] [--mode cp|mod|cp+mod] [--jobs N] [--no-gwx-compat] [--no-laa]:
the community-patch build of sh3.exe (branch SH3-Community-Patches; docs/community-patches/PLAN.md section 1,
docs/BUILDING.md "Community-patch build"), the modernization build (native resolution and UI scaling,
branch SH3-Premodernization; docs/modernization/RESOLUTION_DESIGN.md) or both.

--mode cp (default): CP_ENABLED (+ CP_GWX_COMPAT) and the CommunityPatches TUs, as before.
--mode mod: MOD_ENABLED and the Modernization TUs only (no community patches, no GWX block at 0x63c000:
    use it with the Steam / stock plugins; GWX's patched plugins need the CP layout).
--mode cp+mod: both sets of defines and TUs, with the GWX block (check_cp_compat.py applies).
Every mode keeps the layout below and the reference import table.  In the text below "CP" stands for the
changed build in any mode.

The exe keeps sh3.exe's layout: every function and data unit that the patches do not change stays at the
address the byte-identical build (build_sh3exe.py) gives it, so the fixed addresses the GWX-patched plugins
use stay valid (g_pSim 0x554a88, g_sunDirection 0x541cec, g_pGuiDials 0x5543dc, the return address 0x4d741f,
...; check_cp_compat.py verifies them).  Changed and new code and data go to sections of their own behind
the original ones.

 1. the byte-identical build (build_sh3exe.py into OUT\ref; objects OUT\tus): its sh3.exe must have the
    reference SHA-256 (proves the branch's sources without CP_ENABLED are the vanilla build); its map is the
    layout reference
 2. every member TU compiled again with CP_ENABLED (and CP_GWX_COMPAT unless --no-gwx-compat) into
    OUT\tus_cp, plus the community-patch TUs (src\...\CommunityPatches\*.cpp, image "sh3exe_cp")
 3. per member: an object identical to the vanilla one is used as it is.  Otherwise (cp_object):
      * a COMDAT that is new, or whose bytes / relocations differ, moves to a community-patch section
        (.text* -> .cptext, .rdata -> .cprdata, .data / .bss -> .cpdata; all initialised-data sections,
        .cptext executable, so that link places them behind the original ones: to_cp_section);
      * the object keeps the vanilla object's order of undefined externals (keep_undefined_order: that
        order is the import table's);
      * in its old place a filler COMDAT of the vanilla size and alignment keeps the layout: code = `jmp`
        to the moved function + int3 padding, data = zeros; the order file names the filler instead.  A
        COMDAT the order file does not list (placed by object order) gets the filler in its own section
        slot (in_place_filler); one the vanilla image does not contain (/OPT:REF) gets none; one that
        is gone from the object but defined by another vanilla object too (a __real@ constant) gets none
        either: its order entry stays and places the other copy at the same address;
      * a new COMDAT that another vanilla object defines, or that the order file names, stays where it is
        (the vanilla copy wins: the member libraries come first);
      * plain (non-COMDAT) sections must keep their size: new globals in an existing TU would move the
        original .data / .bss (put them into a community-patch TU instead); anything else is an error.
    The community-patch TUs' sections all get the community-patch names, except .gwx (GwxCompat.cpp) and
    COMDATs that a linked member object still defines or that the order file still places at their
    vanilla address (their copy there wins); a shared constant whose every member user changed therefore
    moves to the CP section with the new TU's copy instead of being placed by object order.
 4. the link of build_sh3exe.py (same objects, libraries, thunks, filler, resources, /ORDER with the
    fillers) plus one library of the community-patch objects at the end, /LARGEADDRESSAWARE (H.sie's
    "4GB patch", a PE header flag; --no-laa leaves it out) and, with the GWX compatibility block
    (TEMPORARY, see GwxCompat.h), a first input object with zeros in .gwx$a sized so that g_gwxBlock
    (.gwx$b) lands at VA 0x63c000 (two link passes).  No post-link steps (timestamp and Rich block are
    link's).  Without the block (--no-gwx-compat) the GWX-patched plugins must not be used.
 5. checks: every symbol of the reference map that is not a moved function lies at the same address; the
    import table is the reference's; .gwx at 0x63c000 (GWX compatibility); the exports (with the
    community patches CP_GetInterface, our plugins' interface, CPInterface.h; in every mode SH3_StabilityEnabled,
    the stage-2 master switch, Stability/Stability.cpp), the export directory at the end of
    .rdata inside the reference slack (link's sh3.exp / sh3.lib are deleted).  Writes OUT\sh3.exe, sh3.map,
    link.log, cp_report.json.

Pipeline role: the branch's build of the community-patch exe.  Environment as build_sh3exe.py (BUILDTUS_OUT
is set to OUT\tus).  The communitypatches.ini next to the built exe is dist\communitypatches.ini (copied in
every mode: the community patches' options and the modernization's [Display] section).
"""
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402

DATA = os.path.join(HERE, 'data', 'sh3exe_build')
CP_DIR = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src', 'CommunityPatches')
MOD_DIR = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src', 'Modernization')
# stage 2: the master switch of the category A fixes (Stability/Stability.h), in every mode
STAB_DIR = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src', 'Stability')
MODES = ('cp', 'mod', 'cp+mod')
DIST_INI = os.path.join(toolpaths.ROOT, 'dist', 'communitypatches.ini')
GWX_BLOCK_VA = 0x63c000
GWX_BLOCK_SIZE = 0x4000
IMAGE_BASE = 0x400000
FILLER_TAG = '$cpfill'

CP_NAMES = (('.text', '.cptext'), ('.rdata', '.cprdata'), ('.data', '.cpdata'), ('.bss', '.cpdata'))
KEEP_NAMES = ('.drectve', '.gwx$b')
GWX_SYMBOL = '?g_gwxBlock@@3UGwxBlock@@A'
# TEMPORARY (GWX-DLL compatibility): code addresses a GWX DLL compares with return addresses on the stack
# (INVENTORY "The exe<->DLL interface").  When the community patches change the function, its filler keeps
# the call instruction at the address, followed by `ret`, under the symbol given; the changed function
# makes that call through the symbol (an __asm call with the original's registers / arguments), so the
# return address the DLL sees is unchanged.  {function COFF name: [{va, length, symbol}]}
KEPT_SITES = {
    '?Action@CGameSim@@UAEXM@Z': [
        # SH3Collisions.act (H.sie collision damage) compares [esp+0x1c0] with 0x4d741f, the return address
        # of `call [eax+0x24]` = m_818->Action(dt) (ecx = m_818, the float dt pushed), and [esp+0x1ac] with a
        # stale return address 0x14 below it, so the call must run at the original's stack depth: the kept
        # call is followed by `jmp back` (not `ret`), and SceneActionCall jumps to it with only dt on the
        # stack (CPHsieCore.cpp; KERNEL_ASSESSMENT.md section 12)
        {'va': '0x4d741c', 'length': 3, 'symbol': '_cp_gwx_SceneActionCall', 'back': '_cp_gwx_SceneActionBack'}],
}

# the kept sites of this build: KEPT_SITES with the GWX compatibility, none with --no-gwx-compat (the
# changed function then calls m_818->Action itself, CP_SCENE_COLMGR_ACTION, and nothing defines the sites'
# 'back' symbols); set by main
active_kept_sites = KEPT_SITES


def log(msg):
    print(msg, flush=True)


# ---------------------------------------------------------------- compiling with CP_ENABLED
def compile_cp_one(cpp, obj, defines):
    """Compile one TU as sh3match does, with extra /D names; True on success."""
    import io
    import sh3match
    proj_dir, cfg = sh3match.find_build_json(cpp)
    cfg = dict(cfg, defines=list(cfg.get('defines', [])) + list(defines))
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    if os.path.exists(obj):
        os.remove(obj)
    err = io.StringIO()
    old = sys.stderr
    sys.stderr = err
    try:
        sh3match.compile_tu(cpp, proj_dir, cfg, obj)
    except SystemExit:
        sys.stderr = old
        sys.stderr.write(err.getvalue())
        return False
    finally:
        sys.stderr = old
    return os.path.exists(obj) and os.path.getsize(obj) > 0


def compile_cp(cpps, outdir, defines, jobs, reuse=()):
    """{cpp: object} for the TUs compiled into outdir (relative paths as buildtus); the TUs in `reuse`
    are not compiled again when their object exists (--reuse-cp: iterating on the link)."""
    import buildtus
    objs = {c: os.path.join(outdir, os.path.splitext(os.path.relpath(c, buildtus.SRC))[0] + '.obj') for c in cpps}
    cpps = [c for c in cpps if not (c in reuse and os.path.exists(objs[c]))]
    from concurrent.futures import ThreadPoolExecutor
    script = os.path.abspath(__file__)

    def one(c):
        p = subprocess.run([sys.executable, script, '--compile-cp', c, objs[c], ','.join(defines)],
                           capture_output=True, text=True)
        return c, p.returncode == 0, p.stdout + p.stderr
    failed = []
    with ThreadPoolExecutor(max_workers=max(1, jobs)) as ex:
        for k, (c, ok, out) in enumerate(ex.map(one, cpps), 1):
            if not ok:
                failed.append(c)
                sys.stderr.write(out)
            if k % 20 == 0:
                log('  %d/%d' % (k, len(cpps)))
    if failed:
        raise SystemExit('CP compile failed: %s' % ', '.join(failed))
    return objs


def coffhash(path):
    """SHA-256 of an object without its header timestamp."""
    b = bytearray(open(path, 'rb').read())
    b[4:8] = b'\0\0\0\0'
    return hashlib.sha256(bytes(b)).hexdigest()


# ---------------------------------------------------------------- object analysis
def section_symbols(o):
    """{section index: (section symbol, leader symbol or None)} for every section."""
    import coff
    out = {}
    syms = o.symbols
    for i, s in enumerate(syms):
        if s.sclass == coff.SYM_CLASS_STATIC and s.secnum > 0 and s.value == 0 and len(s.aux) == 18 and \
                s.name == o.sections[s.secnum - 1].name and s.secnum not in out:
            lead = None
            for t in syms[i + 1:]:
                if t.secnum == s.secnum and not (t.sclass == coff.SYM_CLASS_STATIC and t.name == s.name):
                    lead = t
                    break
                if t.secnum != s.secnum and t.sclass != coff.SYM_CLASS_LABEL:
                    break
            out[s.secnum] = (s, lead)
    return out


def section_keys(o):
    """{section index: key}: a COMDAT by its leader's name (an associative one by its parent's key and
    its name), a plain section by its name and ordinal."""
    ss = section_symbols(o)
    keys = {}
    plain = {}
    for sec in o.sections:
        if sec.is_comdat and sec.comdat_sel != 5:
            lead = ss.get(sec.index, (None, None))[1]
            name = lead.name if lead else '?%d' % sec.index
            # a function's static local is named ?var@?<scope>@??<function>...: the scope number counts the
            # blocks in front of it, so a fix that adds a block (STAB_DO's `if (StabOn()) { }`) renumbers it; the
            # key ignores the number, so the unchanged static keeps its vanilla slot
            name = re.sub(r'^(\?[^@?]+@)\?[0-9A-P]+@(\?\?)', r'\1?#@\2', name)
            keys[sec.index] = ('comdat', name)
    for sec in o.sections:
        if sec.is_comdat and sec.comdat_sel == 5:
            parent = keys.get(sec.comdat_assoc, ('?', sec.comdat_assoc))
            n = plain.setdefault(('assoc', parent, sec.name), 0)
            plain[('assoc', parent, sec.name)] = n + 1
            keys[sec.index] = ('assoc', parent, sec.name, n)
        elif not sec.is_comdat:
            n = plain.setdefault(sec.name, 0)
            plain[sec.name] = n + 1
            keys[sec.index] = ('plain', sec.name, n)
    return keys


def signature(o, sec, keys):
    """Bytes, characteristics and relocations of a section with the targets named stably (externals by
    name, statics by their section's key and offset)."""
    import coff
    rel = []
    for r in sec.relocs:
        t = o.symbol_by_index[r.symidx]
        if t.sclass == coff.SYM_CLASS_EXTERNAL or t.secnum <= 0:
            tid = ('x', t.name)
        else:
            tid = ('s', keys.get(t.secnum), t.value)
        rel.append((r.offset, r.type, tid))
    data = bytes(sec.data) if not sec.chars & coff.SCN_CNT_UNINITIALIZED_DATA else sec.size
    return (data, sec.chars, sec.comdat_sel, tuple(rel))


def cp_name(name):
    """The community-patch section name for an original section name (.text$yc -> .cptext$yc)."""
    base, sep, suffix = name.partition('$')
    for a, b in CP_NAMES:
        if base == a:
            return b + sep + suffix
    return None


def rename_section(o, sec, new):
    for s in o.symbols:
        if s.secnum == sec.index and s.name == sec.name and len(s.aux) == 18:
            s.name = new
    sec.name = new


def to_cp_section(o, sec):
    """Move a section to its community-patch section.  link 7.10 orders the image's sections: code
    sections first, then uninitialised ones, then .rdata / .data, then the other initialised ones by first
    appearance, .rsrc last (probed with toy objects; docs/community-patches/PLAN.md section 1).  A new code or .bss section would land in
    front of .rdata and move it, so the CP sections are all initialised data: code keeps execute
    permission (IMAGE_SCN_MEM_EXECUTE) without the CNT_CODE flag, .bss becomes zero-filled .cpdata.
    Returns False when the section has no community-patch name."""
    import coff
    new = cp_name(sec.name)
    if new is None:
        return False
    if sec.chars & coff.SCN_CNT_UNINITIALIZED_DATA:
        sec.data = bytearray(sec.size)
        sec.chars = (sec.chars & ~coff.SCN_CNT_UNINITIALIZED_DATA) | coff.SCN_CNT_INITIALIZED_DATA
    if sec.chars & coff.SCN_CNT_CODE:
        sec.chars = (sec.chars & ~coff.SCN_CNT_CODE) | coff.SCN_CNT_INITIALIZED_DATA | coff.SCN_MEM_EXECUTE
    rename_section(o, sec, new)
    return True


def add_directive(o, text):
    """Append text to the object's .drectve (comdat_plain_rdata's way; the section symbol's size too)."""
    import coff
    dr = [s for s in o.sections if s.name == '.drectve']
    if not dr:
        dr = [o.add_section(coff.Section('.drectve', coff.SCN_LNK_INFO | coff.SCN_LNK_REMOVE | coff.align_flag(1),
                                         b''))]
        o.add_section_symbol(dr[0])
    dr[0].data += text.encode('latin1')
    dr[0].size = len(dr[0].data)
    for s in o.symbols:
        if s.name == '.drectve' and s.secnum == dr[0].index and len(s.aux) == 18:
            s.aux = struct.pack('<I', dr[0].size) + s.aux[4:]


def icf_order_inserts(text, order_lines):
    """From link's /VERBOSE output: [(selected, replaced)] for every identical-code fold whose selected symbol the
    order list does not name while one of the symbols it replaced is named (the first such)."""
    import re
    named = set(order_lines)
    out, sel, rep, state = [], None, [], None
    for line in text.splitlines() + ['']:
        t = line.strip()
        if t == 'Selected symbol:':
            sel, rep, state = None, [], 'sel'
            continue
        if t == 'Replaced symbol(s):':
            state = 'rep'
            continue
        m = re.search(r'\((\S+)\) from ', t)
        if m and state == 'sel':
            sel = m.group(1)
            continue
        if m and state == 'rep':
            rep.append(m.group(1))
            continue
        if state == 'rep':
            if sel and sel not in named:
                r = next((x for x in rep if x in named), None)
                if r:
                    out.append((sel, r))
                    named.add(sel)
            state = None
    return out


def keep_undefined_order(a, b):
    """Give b's undefined externals a's order (then b's new ones), adding a's that b no longer references
    as references without relocation.  link inserts an object's undefined names in symbol-table order and
    searches them in that order (docs/sh3exe-link.md, link710-search-order.md): that order is the import
    table's, so a CP object that calls LoadLibraryA through a helper instead of directly would otherwise
    reorder the IAT.  Relocations, .sxdata and weak-external tags are turned into symbol references
    first (pull_refs' method)."""
    import coff
    by_index = dict(b.symbol_by_index)
    for sec in b.sections:
        for r in sec.relocs:
            if not isinstance(r.symidx, coff.Symbol):
                r.symidx = by_index[r.symidx]
        if sec.name == '.sxdata' and getattr(sec, 'sxdata_symbols', None) is None:
            sec.sxdata_symbols = [by_index[struct.unpack_from('<I', sec.data, k)[0]] for k in range(0, len(sec.data), 4)]
    weak = [(s, by_index[struct.unpack_from('<I', s.aux, 0)[0]]) for s in b.symbols if s.sclass == 105 and s.aux]

    def undef(o):
        return [s for s in o.symbols if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL]
    ub = undef(b)
    byname = {s.name: s for s in ub}
    want = [byname.get(s.name) or coff.Symbol(s.name, 0, 0, 0, coff.SYM_CLASS_EXTERNAL) for s in undef(a)]
    names = {s.name for s in want}
    want += [s for s in ub if s.name not in names]
    slots = [i for i, s in enumerate(b.symbols) if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL]
    for i, s in zip(slots, want):
        b.symbols[i] = s
    b.symbols.extend(want[len(slots):])
    b.assign_indices()
    for s, tag in weak:
        s.aux = struct.pack('<I', tag.index) + s.aux[4:]
    b.cp_weak = weak                                   # refreshed again before saving (fix_weak)
    return [s.name for s in want if s.name not in byname]


def fix_weak(b):
    """Weak-external tags hold symbol-table indices: renumber them after symbols were inserted."""
    b.assign_indices()
    for s, tag in getattr(b, 'cp_weak', ()):
        s.aux = struct.pack('<I', tag.index) + s.aux[4:]


def in_place_filler(b, sec, old, cname, errors, member, ref_map):
    """Filler for a changed COMDAT that the order file does not place (link puts it by object order: the
    member's section order).  The moved code / data leaves section `sec` (already a CP section) for a new
    section appended to the object; `sec` itself, at its original index, becomes the filler with the
    vanilla section's name, characteristics and size (`jmp` to the moved function + int3, or zeros), so
    the sections around it keep their places.  Needs b's relocations as Symbol references
    (keep_undefined_order ran).  Returns the filler's name (for /INCLUDE) or None."""
    import coff
    secsym, lead = section_symbols(b).get(sec.index, (None, None))
    if secsym is None or lead is None:
        errors.append('%s: %s: no section / leader symbol' % (member, cname))
        return None
    # the moved copy: a new section with sec's current content
    new = b.add_section(coff.Section(sec.name, sec.chars, bytes(sec.data), sec.size))
    new.relocs = sec.relocs
    new.comdat_sel = sec.comdat_sel
    nsym = coff.Symbol(sec.name, 0, new.index, 0, coff.SYM_CLASS_STATIC, bytes(secsym.aux))
    nsym.section_def = new
    # leader, labels and other symbols of the section move behind the new section symbol (link wants the
    # section symbol with its aux record first, then the COMDAT symbol)
    rest = [s for s in b.symbols if s.secnum == sec.index and s is not secsym and s is not lead]
    for s in [lead] + rest:
        b.symbols.remove(s)
        s.secnum = new.index
    b.symbols.extend([nsym, lead] + rest)
    for t in b.sections:                               # moved associative sections follow the moved copy
        if t.is_comdat and t.comdat_sel == 5 and t.comdat_assoc == sec.index and t.name.startswith('.cp'):
            t.comdat_assoc = new.index
            for s in b.symbols:
                if s.secnum == t.index and s.name == t.name and len(s.aux) == 18:
                    s.aux = s.aux[:12] + struct.pack('<H', new.index) + s.aux[14:]
    # the filler in the old slot
    is_code = bool(old.chars & coff.SCN_CNT_CODE)
    sec.name, sec.chars = old.name, old.chars
    secsym.name = old.name
    if old.chars & coff.SCN_CNT_UNINITIALIZED_DATA:
        sec.data, sec.size = bytearray(), old.size
    else:
        sec.data = bytearray(b'\xcc' * old.size if is_code else old.size)
        sec.size = old.size
    sec.relocs = []
    if is_code and old.size >= 5:
        sec.data[0:5] = b'\xe9\0\0\0\0'                # jmp rel32 to the moved function (addend 0)
        sec.relocs.append(coff.Reloc(1, lead, 0x14))
    secsym.section_def = sec                           # size / relocation count refreshed on save
    fname = cname + FILLER_TAG
    fsym = coff.Symbol(fname, 0, sec.index, 0x20 if is_code else 0, coff.SYM_CLASS_EXTERNAL)
    b.symbols.insert(b.symbols.index(secsym) + 1, fsym)
    if active_kept_sites.get(cname):
        errors.append('%s: kept site in the unordered COMDAT %s: not supported' % (member, cname))
    return fname


def order_name(sym, sec, member):
    """The name the order file uses for a COMDAT leader (externalize_statics' NAME$s_MEMBER for a static
    code COMDAT)."""
    import coff
    import fullarray
    if sym.sclass == coff.SYM_CLASS_STATIC and sec.name in ('.text', '.text$yc', '.text$yd') and sec.chars & 0x20:
        return sym.name + fullarray.STATIC_TAG + member
    return sym.name


def cp_object(member, a_path, b_path, objdir, ordered, base_defined, ref_map=None):
    """The linked object of a member whose CP compile differs from the vanilla one (module doc, step 3).
    Returns (path, {order name: filler name}, report dict)."""
    import coff
    from coff import CoffObject
    a, b = CoffObject.load(a_path), CoffObject.load(b_path)
    ka, kb = section_keys(a), section_keys(b)
    sa = {ka[s.index]: s for s in a.sections}
    sb = {kb[s.index]: s for s in b.sections}
    lead_a = {i: v[1] for i, v in section_symbols(a).items()}
    lead_b = {i: v[1] for i, v in section_symbols(b).items()}
    errors, moved, kept_new, fillers = [], [], [], {}
    changed = set()
    for key, sec in sb.items():
        if sec.name.startswith('.debug$') or sec.name == '.drectve':
            continue
        old = sa.get(key)
        if old is not None and signature(a, old, ka) == signature(b, sec, kb):
            continue
        changed.add(key)
    # plain sections: same size or the original data would move
    for key in set(sa) | set(sb):
        if key[0] != 'plain' or key[1].startswith('.debug$') or key[1] == '.drectve':
            continue
        x, y = sa.get(key), sb.get(key)
        if y is not None and (y.name.startswith('.cp') or y.name in KEEP_NAMES):
            continue
        if x is None or y is None or x.size != y.size:
            errors.append('%s: plain section %s %s (%s -> %s bytes): new globals / literals in an existing TU '
                          'move the original data; define them in a CommunityPatches TU'
                          % (member, key[1], key[2], x.size if x else 'none', y.size if y else 'none'))
    # B side: move changed / new COMDATs (and their associative sections) to the CP sections
    move_idx = set()
    for key in changed:
        sec = sb[key]
        if key[0] == 'plain':
            continue                                   # same size, content changed: stays in place
        if key[0] == 'comdat':
            lead = lead_b.get(sec.index)
            nm = lead.name if lead else None
            on = order_name(lead, sec, member) if nm is not None else None
            if key not in sa and nm is not None and (nm in base_defined or on in ordered or
                                                       (on.startswith('_') and on[1:] in ordered)):
                kept_new.append(nm)                    # the vanilla copy elsewhere wins / the order places it
                continue
            move_idx.add(sec.index)
    for sec in b.sections:                             # associative sections follow their parent
        if sec.is_comdat and sec.comdat_sel == 5 and sec.comdat_assoc in move_idx and \
                not sec.name.startswith('.debug$'):
            # ...except unchanged DATA: a moved function's static locals (e.g. DrawMuseum's s_statsBack) keep
            # their vanilla slot (the moved code refers to them by symbol, the parent section still exists);
            # moving them would close the slot (associative sections get no filler) and shift what follows
            key = kb.get(sec.index)
            if key in sa and key not in changed and not (sec.chars & coff.SCN_CNT_CODE):
                continue
            move_idx.add(sec.index)
    for sec in b.sections:
        if sec.index in move_idx:
            key = kb[sec.index]
            if not to_cp_section(b, sec):
                errors.append('%s: no community-patch section for %s (%s)' % (member, sec.name, key))
                continue
            moved.append(key[1] if key[0] == 'comdat' else str(key))
    added_refs = keep_undefined_order(a, b)
    # A side: a filler for every vanilla COMDAT that changed or is gone (keeps the layout)
    includes = []
    unlinked = []                                      # changed vanilla COMDATs the vanilla image does not contain
    in_place = []                                      # unordered COMDATs whose filler took the section's slot
    shared_kept = []                                   # gone here, another vanilla object's copy keeps the slot
    for key, old in sa.items():
        if key[0] != 'comdat' or (key in sb and key not in changed) or old.name.startswith('.debug$'):
            continue
        if key in sb and sb[key].index not in move_idx:
            continue                                   # kept in place (shared copy)
        lead = lead_a.get(old.index)
        if lead is None:
            errors.append('%s: vanilla COMDAT %s without a leader' % (member, key))
            continue
        oname = order_name(lead, old, member)
        cname = oname                                  # the COFF name; the order file writes C names
        if oname not in ordered and oname.startswith('_') and oname[1:] in ordered:
            oname = oname[1:]                          # without the leading underscore (WinMain@16)
        if key not in sb and oname in ordered and lead.sclass == coff.SYM_CLASS_EXTERNAL and \
                base_defined.get(lead.name, set()) - {member}:
            # gone from this object, but another vanilla object defines the same COMDAT (e.g. a __real@
            # constant): no filler; the order entry stays and places the other copy at the same address
            # (/INCLUDE keeps it should nothing reference it any more)
            shared_kept.append(lead.name)
            includes.append(lead.name)
            continue
        if oname not in ordered:
            if ref_map is not None and cname not in ref_map and oname not in ref_map:
                # not in the vanilla image at all (e.g. a __forceinline helper's out-of-line copy that
                # /OPT:REF discards): it has no place to keep, so no filler is needed
                unlinked.append(cname)
                continue
            if key not in sb:
                errors.append('%s: COMDAT %s is gone, and its place is not fixed by the order file (link places '
                              'it by object order): keep the function' % (member, oname))
                continue
            # placed by object order (no order-file entry): the filler takes the moved section's slot
            fname = in_place_filler(b, sb[key], old, cname, errors, member, ref_map)
            if fname:
                in_place.append(cname)
                includes.append(fname)
            continue
        fname = cname + FILLER_TAG
        forder = oname + FILLER_TAG
        is_code = bool(old.chars & coff.SCN_CNT_CODE)
        if is_code:
            data = bytearray(b'\xcc' * old.size)
        else:
            data = bytearray(old.size)
        sec = b.add_section(coff.Section(old.name, old.chars, bytes(data)))
        if old.chars & coff.SCN_CNT_UNINITIALIZED_DATA:
            sec.data, sec.size = bytearray(), old.size
        b.add_section_symbol(sec, comdat_sel=2)
        b.add_symbol(fname, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20 if is_code else 0)
        if is_code and old.size >= 5 and key in sb:
            target = lead_b.get(sb[key].index)
            sec.data[0] = 0xe9                         # jmp rel32 to the moved function
            sec.data[1:5] = b'\0\0\0\0'                # REL32 addend 0 (the int3 fill would add 0xcccccccc)
            sec.relocs.append(coff.Reloc(1, target, 0x14))   # IMAGE_REL_I386_REL32
        for site in active_kept_sites.get(cname, ()):
            # TEMPORARY (GWX-DLL compatibility): an instruction whose return address a GWX DLL compares
            # stays at its address inside the filler, followed by `ret`, or by `jmp <back>` (rel32 to the
            # site's 'back' symbol) when the site has one; the moved function reaches it from its own code
            va = int(site['va'], 16)
            fva = (ref_map or {}).get(cname, (None,))[0]
            off = va - fva if fva is not None else -1
            n = site['length']
            tail = 5 if site.get('back') else 1
            if not 5 <= off <= old.size - n - tail or any(off - 4 < r.offset < off + n for r in old.relocs):
                errors.append('%s: kept site %#x does not fit the filler of %s' % (member, va, cname))
                continue
            sec.data[off:off + n] = old.data[off:off + n]
            if site.get('back'):
                sec.data[off + n] = 0xe9                     # jmp rel32 back (addend 0)
                sec.data[off + n + 1:off + n + 5] = b'\0\0\0\0'
                back = b.add_symbol(site['back'], 0, 0, coff.SYM_CLASS_EXTERNAL, 0x20)
                sec.relocs.append(coff.Reloc(off + n + 1, back, 0x14))   # IMAGE_REL_I386_REL32
            else:
                sec.data[off + n] = 0xc3
            b.add_symbol(site['symbol'], off, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        fillers[oname] = forder
        includes.append(fname)
    if includes:
        add_directive(b, ''.join('/INCLUDE:"%s" ' % n for n in includes))
    if errors:
        raise SystemExit('\n'.join(errors))
    if not moved and not fillers and not in_place and not shared_kept and \
            not any(k[0] == 'plain' for k in changed):
        return a_path, {}, None                        # nothing that links differently: the vanilla object
    path = os.path.join(objdir, member + '.cp.obj')
    fix_weak(b)
    b.save(path)
    return path, fillers, {'moved': sorted(moved), 'fillers': sorted(fillers), 'kept_new': sorted(kept_new),
                           'kept_references': added_refs, 'unlinked': sorted(unlinked),
                           'in_place_fillers': sorted(in_place), 'shared_copy_kept': sorted(shared_kept)}


def cp_new_object(name, path, objdir, base_defined):
    """A community-patch TU: every section to the CP sections (except .drectve, .gwx), except COMDATs a
    vanilla object defines (its copy wins: the CP library is searched last)."""
    import coff
    from coff import CoffObject
    o = CoffObject.load(path)
    leads = {i: v[1] for i, v in section_symbols(o).items()}
    moved = []
    renames = []
    for sec in o.sections:
        if sec.name in KEEP_NAMES or sec.name.startswith('.debug$'):
            continue
        if sec.is_comdat and sec.comdat_sel != 5:
            lead = leads.get(sec.index)
            if lead is not None and lead.name in base_defined:
                continue
        if cp_name(sec.name) is None:
            if sec.size:
                raise SystemExit('%s: section %s has no community-patch name' % (name, sec.name))
            continue
        renames.append(sec)
    keep = {s.index for s in renames}
    for sec in o.sections:                             # associative sections of a kept COMDAT stay too
        if sec.is_comdat and sec.comdat_sel == 5 and sec.comdat_assoc not in keep:
            renames = [s for s in renames if s is not sec]
    for sec in renames:
        to_cp_section(o, sec)
        moved.append(sec.name)
    dst = os.path.join(objdir, name + '.cpnew.obj')
    o.save(dst)
    return dst


def write_pad(path, size):
    """The first input of the link: `size` zero bytes in section .gwx$a.  It makes .gwx the first
    non-standard data section of the image (link orders those by first appearance) and, sorted in front
    of GwxCompat.cpp's .gwx$b, moves g_gwxBlock to 0x63c000.  No external symbol, no reference: the
    symbol search (import order) is unchanged."""
    import coff
    o = coff.CoffObject()
    sec = o.add_section(coff.Section('.gwx$a', coff.SCN_CNT_INITIALIZED_DATA | coff.SCN_MEM_READ |
                                     coff.SCN_MEM_WRITE | coff.align_flag(4), bytes(size)))
    o.add_section_symbol(sec)
    o.add_symbol('@feat.00', 1, -1, coff.SYM_CLASS_STATIC)
    o.save(path)
    return path


# ---------------------------------------------------------------- maps and images
MAP_LINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(f\s+)?(?:i\s+)?(\S+)?', re.I)


def read_map(path):
    """{name: (VA, object)} from a link map (publics and statics)."""
    out = {}
    for line in open(path, encoding='latin1'):
        m = MAP_LINE.match(line)
        if m and m.group(1) != '0000':
            out.setdefault(m.group(3), (int(m.group(4), 16), m.group(6) or ''))
    return out


def pe_sections(exe):
    """[(name, VA, virtual size, raw size, characteristics)]."""
    d = open(exe, 'rb').read()
    lfanew = struct.unpack_from('<I', d, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', d, lfanew + 6)
    base = struct.unpack_from('<I', d, lfanew + 24 + 28)[0]
    out = []
    for i in range(nsec):
        name, vs, va, rs, raw = struct.unpack_from('<8sIIII', d, lfanew + 24 + opt + 40 * i)
        ch = struct.unpack_from('<I', d, lfanew + 24 + opt + 40 * i + 36)[0]
        out.append((name.rstrip(b'\0').decode(), base + va, vs, rs, ch))
    return out


def pe_exports(exe):
    """(export directory VA, size, {name: VA}) of an image; (None, 0, {}) without one."""
    d = open(exe, 'rb').read()
    lfanew = struct.unpack_from('<I', d, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', d, lfanew + 6)
    base = struct.unpack_from('<I', d, lfanew + 24 + 28)[0]
    rva, size = struct.unpack_from('<II', d, lfanew + 24 + 96)
    if not rva:
        return None, 0, {}
    secs = [struct.unpack_from('<8sIIII', d, lfanew + 24 + opt + 40 * i) for i in range(nsec)]

    def off(r):
        for name, vs, va, rs, raw in secs:
            if va <= r < va + max(vs, rs):
                return raw + r - va
        raise SystemExit('export RVA %#x outside the sections' % r)
    nfun, nnames, afun, anames, aords = struct.unpack_from('<IIIII', d, off(rva) + 20)
    out = {}
    for i in range(nnames):
        p = off(struct.unpack_from('<I', d, off(anames) + 4 * i)[0])
        name = d[p:d.index(b'\0', p)].decode('latin1')
        o = struct.unpack_from('<H', d, off(aords) + 2 * i)[0]
        out[name] = base + struct.unpack_from('<I', d, off(afun) + 4 * o)[0]
    return base + rva, size, out


def has_laa(exe):
    """IMAGE_FILE_LARGE_ADDRESS_AWARE in the file header's characteristics."""
    d = open(exe, 'rb').read()
    lfanew = struct.unpack_from('<I', d, 0x3c)[0]
    return bool(struct.unpack_from('<H', d, lfanew + 22)[0] & 0x20)


# ---------------------------------------------------------------- main
def main(argv):
    if argv and argv[0] == '--compile-cp':
        return 0 if compile_cp_one(argv[1], argv[2], [x for x in argv[3].split(',') if x]) else 1
    if not argv or argv[0].startswith('-'):
        print(__doc__)
        return 1
    out = os.path.abspath(argv[0])
    jobs = int(argv[argv.index('--jobs') + 1]) if '--jobs' in argv else 2
    mode = argv[argv.index('--mode') + 1] if '--mode' in argv else 'cp'
    if mode not in MODES:
        raise SystemExit('--mode must be one of %s' % ', '.join(MODES))
    with_cp = 'cp' in mode.split('+')
    with_mod = 'mod' in mode.split('+')
    compat = with_cp and '--no-gwx-compat' not in argv
    global active_kept_sites
    active_kept_sites = KEPT_SITES if compat else {}
    laa = '--no-laa' not in argv
    icon_args = []
    if '--icon' in argv:
        icon_args = ['--icon', os.path.abspath(argv[argv.index('--icon') + 1])]
    elif '--no-icon' in argv:
        icon_args = ['--no-icon']
    else:
        raise SystemExit('give --icon sh3.ico (tools/sh3_icon.py from your sh3.exe) or --no-icon')
    os.makedirs(out, exist_ok=True)
    os.environ['BUILDTUS_OUT'] = os.path.join(out, 'tus')
    os.environ.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    import build_sh3exe
    import buildtus
    import relink

    # 1. the byte-identical build (vanilla objects + reference map)
    ref = os.path.join(out, 'ref')
    log('== step 1: byte-identical build (CP_ENABLED undefined) -> %s' % ref)
    if build_sh3exe.main([ref, '--jobs', str(jobs)] + icon_args):
        raise SystemExit('byte-identical build failed')
    ref_hash = hashlib.sha256(open(os.path.join(ref, 'sh3.exe'), 'rb').read()).hexdigest()
    exp = json.load(open(os.path.join(DATA, 'expected.json')))
    want = exp['sha256' if icon_args[0] == '--icon' else 'sha256_no_icon']
    log('reference build %s %s' % (ref_hash, 'IDENTICAL to the recorded reference' if ref_hash == want else
                                   'DIFFERS from the recorded reference %s' % want))

    # 2. the CP compile
    recipe = json.load(open(os.path.join(DATA, 'recipe.json')))
    pull = json.load(open(os.path.join(DATA, 'pull_refs.json')))
    defines = (['CP_ENABLED'] + (['CP_GWX_COMPAT'] if compat else []) if with_cp else []) + \
        (['MOD_ENABLED'] if with_mod else []) + ['STAB_ENABLED', 'STAB_EXE']
    members = {m['member']: os.path.join(buildtus.SRC, *m['cpp'].split('/')) for m in recipe['members']}
    cp_tus = sorted(os.path.join(CP_DIR, f) for f in os.listdir(CP_DIR) if f.endswith('.cpp')) if with_cp else []
    mod_tus = sorted(os.path.join(MOD_DIR, f) for f in os.listdir(MOD_DIR) if f.endswith('.cpp')) if with_mod else []
    log('== step 2: %s compile (%s): %d members + %d community-patch + %d modernization TUs'
        % (mode, ' '.join(defines), len(members), len(cp_tus), len(mod_tus)))
    stab_tus = sorted(os.path.join(STAB_DIR, f) for f in os.listdir(STAB_DIR) if f.endswith('.cpp'))
    cp_tus = cp_tus + mod_tus + stab_tus
    reuse = set(members.values()) if '--reuse-cp' in argv else ()
    cp_objs = compile_cp(list(members.values()) + cp_tus, os.path.join(out, 'tus_cp'), defines, jobs, reuse)

    # 3. linked objects
    objdir = os.path.join(out, 'obj_cp')
    if os.path.isdir(objdir):
        shutil.rmtree(objdir)
    os.makedirs(objdir)
    import coff
    from coff import CoffObject
    base_defined = {}                                  # external name -> the vanilla members defining it
    for m, cpp in members.items():
        o = CoffObject.load(buildtus.obj_path(cpp))
        for s in o.symbols:
            if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL:
                base_defined.setdefault(s.name, set()).add(m)
    ordered = set(x.strip() for x in open(os.path.join(DATA, 'sh3.order')) if x.strip())
    ref_map = read_map(os.path.join(ref, 'sh3.map'))
    report = {'mode': mode, 'defines': defines, 'reference_sha256': ref_hash, 'members': {}}
    fillers = {}
    objs = {}
    for m, cpp in members.items():
        a, b = buildtus.obj_path(cpp), cp_objs[cpp]
        if coffhash(a) == coffhash(b):
            objs[m] = a
            continue
        objs[m], fl, rep = cp_object(m, a, b, objdir, ordered, base_defined, ref_map)
        if rep is None:
            continue
        fillers.update(fl)
        report['members'][m] = rep
        log('  %s: %d moved, %d fillers, %d shared kept' % (m, len(rep['moved']), len(rep['fillers']),
                                                            len(rep['kept_new'])))
    paths = {m: build_sh3exe.linked_copy(m, o, recipe, pull, objdir) for m, o in objs.items()}
    chain = build_sh3exe.chain_symbols(recipe, paths)
    built = {}
    for m, p in paths.items():
        fo = relink.FullObj(p, m, [])
        if m in chain:
            fo.extra_refs.append(chain[m])
        built[m] = fo.build(None, objdir)
    inputs = [built[m] for m in recipe['cmdline']]
    for lib in recipe['libs']:
        if 'members' in lib:
            for m in lib['members']:
                inputs.append(build_sh3exe.static_lib([built[m]], os.path.join(objdir, m + '.lib')))
        elif 'tool' in lib:
            inputs.append(os.path.join(toolpaths.TOOLS, *lib['tool'].split('/')))
        else:
            import implibdata
            spec = json.load(open(os.path.join(DATA, 'implib', lib['implib'] + '.json')))
            d = os.path.join(objdir, 'implib')
            os.makedirs(d, exist_ok=True)
            inputs.append(implibdata.make(spec, os.path.join(d, lib['file'])))
    inputs.append(build_sh3exe.write_filler(os.path.join(objdir, '_filler.obj'), recipe['aliases']))
    import fromsource_order
    thunks = os.path.join(objdir, 'thunks.obj')
    fromsource_order.write_thunks(thunks, [x.strip() for x in open(os.path.join(DATA, 'thunks.txt')) if x.strip()])
    if pull.get('thunks.obj'):
        import fullarray
        thunks = fullarray.pull_refs(thunks, 'thunks', pull['thunks.obj'], objdir)
    inputs.append(thunks)
    inputs.append(build_sh3exe.compile_rc(icon_args[1] if icon_args[0] == '--icon' else None, objdir))
    # the externals the linked member objects still define: a COMDAT of a new TU stays in its original
    # section only if one of them keeps a copy (a constant whose every vanilla user changed would otherwise
    # be placed by object order and move what follows it), or if the order file (with the fillers) still
    # places it at its vanilla address
    final_defined = {}
    for m, p in objs.items():
        for s in CoffObject.load(p).symbols:
            if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL:
                final_defined.setdefault(s.name, set()).add(m)
    for x in ordered:
        if x not in fillers:
            final_defined.setdefault(x, set()).add('order')
            final_defined.setdefault('_' + x, set()).add('order')
    new_objs = [cp_new_object(os.path.splitext(os.path.basename(c))[0], cp_objs[c], objdir, final_defined)
                for c in cp_tus]
    inputs.append(build_sh3exe.static_lib(new_objs, os.path.join(objdir, 'communitypatches.lib' if with_cp else
                                                                 'modernization.lib')))
    order = os.path.join(objdir, 'sh3cp.order')
    order_lines = [fillers.get(x.strip(), x.strip()) for x in open(os.path.join(DATA, 'sh3.order')) if x.strip()]

    def write_order():
        with open(order, 'w') as f:
            for x in order_lines:
                f.write(x + '\n')
    write_order()
    flags =list(recipe['link_flags']) + ['/ORDER:@' + order]
    if laa:
        flags.append('/LARGEADDRESSAWARE')

    # 4. link (twice with the GWX block: the second pass sizes the pad)
    exe = os.path.join(out, 'sh3.exe')
    pad = 0
    pad = 4
    for npass in (1, 2, 3):
        link_inputs = list(inputs)
        if compat:
            link_inputs.insert(0, write_pad(os.path.join(objdir, '_gwxpad.obj'), pad))
        log('== link pass %d: %d inputs%s' % (npass, len(link_inputs), ', pad %#x' % pad if compat else ''))
        for refold in range(6):
            rc, text = relink.run_link(link_inputs, exe, flags, out)
            with open(os.path.join(out, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
                f.write(text)
            errors = [x for x in text.splitlines() if ' error ' in x or 'fatal' in x]
            if rc or errors:
                for x in errors[:20]:
                    print(x)
                raise SystemExit('link failed (rc %s), see %s' % (rc, os.path.join(out, 'link.log')))
            # an identical-code fold (/OPT:ICF) can keep a copy the order file does not name (a COMDAT that only a
            # changed function references now, e.g. an inline helper a grown function no longer inlines): it is
            # then placed behind the ordered code and the reference name it replaced moves.  Name the selected
            # copy right in front of the reference name it replaced, and link again.
            ins = icf_order_inserts(text, order_lines)
            if not ins:
                break
            for sel, rep in ins:
                order_lines.insert(order_lines.index(rep), sel)
            write_order()
            log('  ICF: %d folded cop%s placed at the reference name: %s' % (
                len(ins), 'y' if len(ins) == 1 else 'ies', ', '.join('%s (for %s)' % x for x in ins[:4])))
        if not compat:
            break
        gva = read_map(os.path.join(out, 'sh3.map')).get(GWX_SYMBOL, (None,))[0]
        if gva is None:
            raise SystemExit('%s not in the map' % GWX_SYMBOL)
        if gva == GWX_BLOCK_VA:
            break
        pad += GWX_BLOCK_VA - gva
        if pad < 0:
            raise SystemExit('g_gwxBlock would be at %#x, behind %#x: the sections in front grew' % (gva, GWX_BLOCK_VA))
    else:
        raise SystemExit('g_gwxBlock not at %#x after 3 passes' % GWX_BLOCK_VA)

    # 5. checks
    ref_map = read_map(os.path.join(ref, 'sh3.map'))
    cp_map = read_map(os.path.join(out, 'sh3.map'))
    moved = set()
    for rep in report['members'].values():
        moved.update(rep['moved'])
    for oname in fillers:
        moved.update((oname, '_' + oname))
        if '$s_' in oname:
            moved.add(oname.split('$s_')[0])
    # an identical-code fold (/OPT:ICF) of a moved function moves with it: in the reference build both names
    # share one address (e.g. ??_E / ??_G of a class), but only the name the object file defines is in `moved`.
    # Such a name is accepted when it is still folded with the moved copy (same new address); anything else
    # at a changed address still fails.
    moved_new = {}                                     # reference address -> new addresses of moved names
    for n in moved:
        if n in ref_map and n in cp_map:
            moved_new.setdefault(ref_map[n][0], set()).add(cp_map[n][0])
    moved_off, missing = [], []
    for name, (va, obj) in ref_map.items():
        if name in moved:
            continue
        if va in moved_new and cp_map.get(name, (None,))[0] in moved_new[va]:
            continue
        got = cp_map.get(name)
        if got is None:
            missing.append(name)
        elif got[0] != va:
            moved_off.append((name, va, got[0]))
    imp_ref = sorted((n, v[0]) for n, v in ref_map.items() if n.startswith('__imp_'))
    imp_cp = sorted((n, v[0]) for n, v in cp_map.items() if n.startswith('__imp_'))
    # the exports: with the community patches CP_GetInterface (our plugins' interface, CPInterface.h,
    # CPInterface.cpp; docs/community-patches/NATIVE_DLLS.md), in every mode SH3_StabilityEnabled (the stage-2
    # master switch for our DLLs, Stability/Stability.cpp), each at its map address and nothing else.  link writes
    # the export directory at the end of .rdata, which must stay inside the section's reference slack (the next
    # section does not move: also covered by the symbol check) and behind every byte the reference .rdata holds
    exp_va, exp_size, exports = pe_exports(exe)
    exp_errors = []
    want_exp = (['CP_GetInterface'] if with_cp else []) + ['SH3_StabilityEnabled']
    want_va = {n: cp_map.get('_' + n, (None,))[0] for n in want_exp}
    if set(exports) != set(want_exp) or any(exports.get(n) != want_va[n] for n in want_exp):
        exp_errors.append('exports %s, want %s' % ({k: hex(v) for k, v in exports.items()},
                                                   {k: v and hex(v) for k, v in want_va.items()}))
    if exports:
        rsec = {n: (va, vs) for n, va, vs, rs, ch in pe_sections(os.path.join(ref, 'sh3.exe'))}
        csec = {n: (va, vs) for n, va, vs, rs, ch in pe_sections(exe)}
        r_va, r_vs = rsec['.rdata']
        after = min(va for va, vs in csec.values() if va > r_va)
        if exp_va is None or not (r_va + r_vs <= exp_va and exp_va + exp_size <= r_va + csec['.rdata'][1] <= after):
            exp_errors.append('export directory %s+%#x not between the reference .rdata end %#x and the next '
                              'section %#x' % (exp_va and hex(exp_va), exp_size, r_va + r_vs, after))
        for x in ('sh3.exp', 'sh3.lib'):              # link's by-products of the export (no one links against sh3.exe)
            if os.path.exists(os.path.join(out, x)):
                os.remove(os.path.join(out, x))
    report.update(sections=[(n, '%#x' % va, '%#x' % vs) for n, va, vs, rs, ch in pe_sections(exe)],
                  exports={k: '%#x' % v for k, v in exports.items()},
                  export_directory=exp_va and ('%#x' % exp_va, '%#x' % exp_size), export_errors=exp_errors,
                  fillers=fillers, shifted=[(n, '%#x' % a, '%#x' % b) for n, a, b in moved_off[:200]],
                  shifted_count=len(moved_off), missing=sorted(missing)[:200], missing_count=len(missing),
                  imports_identical=imp_ref == imp_cp, gwx_compat=compat, laa=laa, gwxpad=pad)
    json.dump(report, open(os.path.join(out, 'cp_report.json'), 'w'), indent=1)
    if os.path.exists(DIST_INI):                       # the patches' options and / or [Display] (modernization)
        shutil.copyfile(DIST_INI, os.path.join(out, 'communitypatches.ini'))
    h = hashlib.sha256(open(exe, 'rb').read()).hexdigest()
    log('sections: ' + ', '.join('%s %s+%s' % s for s in report['sections']))
    log('%s: %d bytes, SHA-256 %s' % (exe, os.path.getsize(exe), h))
    log('reference symbols at a different address: %d, missing: %d, import table %s' %
        (len(moved_off), len(missing), 'identical' if imp_ref == imp_cp else 'DIFFERENT'))
    for n, a, b in moved_off[:10]:
        log('  shifted %s %#x -> %#x' % (n, a, b))
    if exports or exp_errors:
        log('exports: %s, export directory %s+%#x%s' % (', '.join('%s %#x' % kv for kv in sorted(exports.items())),
                                                        exp_va and hex(exp_va), exp_size,
                                                        ''.join('\n  ERROR ' + e for e in exp_errors)))
    ok = not moved_off and imp_ref == imp_cp and ref_hash == want and not exp_errors
    return 0 if ok else 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
