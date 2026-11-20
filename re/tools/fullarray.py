"""fullarray.py OUT [--drop m1,m2] [--force] [--rc ICONDIR]: the exact-array experiment (docs/sh3exe-link.md, fableL1).

--rc ICONDIR: the resources come from SH3/sh3.rc (rc.exe + cvtres; ICONDIR holds sh3.ico, tools/sh3_icon.py)
instead of the original's `.rsrc` bytes (opus-build1: the link from source with no original byte).
--order FILE [--thunks OBJ]: link with /ORDER:@FILE (tools/fromsource_order.py, a FITTED link device: every
function at sh3.exe's address); static code COMDATs become uniquely named externals (externalize_statics) and a
selection-ANY duplicate of another object's out-of-line function defers to that one.
--rdata-comdat (rdataA): every object's plain `.rdata` becomes a COMDAT the order file can place
(comdat_plain_rdata; tools/fromsource_rdata_order.py writes the data names behind the code order).
--pull-refs JSON (rdataA): undefined names moved / added in the linked copies so that the imports are pulled
in sh3.exe's order (pull_refs; tools/fromsource_pull.py writes the JSON).  Both FITTED link devices, off by
default.

Links sh3.exe from EVERY translation unit's compiled object, whole, in the original link's object order
(the layout's ALL_PIECES: the four command-line objects, then one library per member in address order,
chained as the layout chains them), with the real libraries and no blob of original bytes except
  * the 'gap' members (code no TU covers) and
  * a filler of absolute symbols for data / code names no object defines (each at its original address).
No phantom stub, no early reference, no carve: the import order, the fold survivors and the section sizes
are what the objects give.  Nothing of the hybrid build is touched (private RELINK_BUILD = OUT/build).

Writes OUT/sh3.exe.vanilla, .map, link.log (the last pass; link_passN.log for each pass),
layout_report.txt (the layout's import-time output), members.json (order, object, chain symbol),
orig.json (the original's per-member ranges) and unresolved.json (what the filler had to supply);
OUT/obj holds the linked copies of the objects.  fullarray_report.py reads them.
Objects come from BUILDTUS_OUT (compiled when missing).

Pipeline role: core of the from-source link work (the project's from-source sh3.exe is
`fullarray.py OUT --rc --order --rdata-comdat --pull-refs`; build_sh3exe.py reuses its object rewrites);
--drop M1,M2 links those members' blobs instead of their objects, --force passes /FORCE.
Environment: sets RELINK_BUILD=OUT/build for the layout; BUILDTUS_OUT (buildtus.py) locates the objects.
"""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'layouts'))


def _unresolved(log):
    """The names of link.exe's LNK2001/LNK2019 'unresolved external symbol' lines."""
    return sorted(set(re.findall(r'unresolved external symbol (?:"[^"]*" \()?([^\s)]+)\)?', log)))


import toolpaths  # noqa: E402

RC = toolpaths.RC               # SH3_TOOLS\psdk2003\x86\Bin\RC.Exe
CVTRES = toolpaths.CVTRES       # SH3_TOOLS\psdk2003\bin\win64\cvtres.exe: 7.10.2240 (an i386 binary); the original's is 7.10.3052


def compile_rc(L, icon_dir, objdir):
    """SH3/sh3.rc -> rc.exe -> .res -> cvtres -> .obj (layouts/utils.py ResObj's recipe; @comp.id set to the
    original's 94/3052).  icon_dir holds sh3.ico (tools/sh3_icon.py)."""
    import struct
    import coff
    import sh3match
    from coff import CoffObject
    src = os.path.join(L.SRC_SH3, 'sh3.rc')
    res, obj = os.path.join(objdir, 'sh3.res'), os.path.join(objdir, 'sh3_res.obj')
    env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES))
    for cmd in ([RC, '/l', '0x409', '/d', 'NDEBUG', '/i', os.path.abspath(icon_dir), '/fo', res, 'sh3.rc'],
                [CVTRES, '/nologo', '/machine:ix86', '/out:' + obj, res]):
        r = subprocess.run(cmd, cwd=os.path.dirname(src), env=env, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
    data = bytearray(open(obj, 'rb').read())
    o = CoffObject.load(obj)
    symtab = struct.unpack_from('<I', data, 8)[0]
    for i, sym in o.symbol_by_index.items():
        if sym.name == '@comp.id':
            struct.pack_into('<I', data, symtab + 18 * i + 8, (94 << 16) | 3052)
    open(obj, 'wb').write(bytes(data))
    return obj


STATIC_TAG = '$s_'


def externalize_statics(path, member, objdir):
    """/ORDER places only external COMDATs (LNK4037 for a static): a linked copy of the object in which every
    static function COMDAT of `.text` is an external named NAME$s_MEMBER (unique, so no other object can bind
    it; the relocations refer to the symbol by index and are unchanged).  The object itself is not touched."""
    import coff
    from coff import CoffObject
    o = CoffObject.load(path)
    n = 0
    for s in o.symbols:
        if s.secnum > 0 and s.sclass == coff.SYM_CLASS_STATIC and s.value == 0 and not s.name.startswith('.'):
            sec = o.sections[s.secnum - 1]
            if sec.name in ('.text', '.text$yc', '.text$yd') and sec.is_comdat and sec.chars & 0x20:
                s.name += STATIC_TAG + member
                s.sclass = coff.SYM_CLASS_EXTERNAL
                n += 1
    if not n:
        return path
    dst = os.path.join(objdir, member + '.ext.obj')
    o.save(dst)
    return dst


PLAIN_TAG = '$r_'


def plain_rdata_leaders(o, member):
    """[(section, section symbol, leader symbol, leader name)] for the plain `.rdata` sections of CoffObject o:
    the leader is the first symbol behind the section symbol that lies in the section (what link takes as a
    COMDAT's symbol); a static one is named NAME$r_MEMBER (comdat_plain_rdata makes it external)."""
    import coff
    out = []
    for sec in o.sections:
        if sec.name != '.rdata' or sec.is_comdat or not sec.size:
            continue
        ss = [i for i, s in enumerate(o.symbols) if s.secnum == sec.index and s.name == sec.name
              and s.sclass == coff.SYM_CLASS_STATIC and len(s.aux) == 18]
        lead = [i for i, s in enumerate(o.symbols) if s.secnum == sec.index and ss and i > ss[0]]
        if len(ss) != 1 or not lead:
            raise SystemExit('comdat_plain_rdata: %s: section %d has no section / leader symbol' % (member, sec.index))
        s = o.symbols[lead[0]]
        nm = s.name if s.sclass == coff.SYM_CLASS_EXTERNAL else s.name + PLAIN_TAG + member
        out.append((sec, o.symbols[ss[0]], s, nm))
    return out


def comdat_plain_rdata(path, member, objdir):
    """--rdata-comdat (rdataA, a FITTED link device): /ORDER places only COMDATs, and an object's plain
    `.rdata` (its namespace-scope consts) is not one.  A linked copy of the object in which that section is a
    COMDAT (selection NODUPLICATES) whose COMDAT symbol is its first symbol (a static one becomes the external
    NAME$r_MEMBER, as externalize_statics does for code), so the order file can put it where sh3.exe has it;
    the caller keeps it with /INCLUDE (a plain section is never discarded, a COMDAT nothing references would
    be).  Bytes, relocations, the symbol table's order and the other symbols are unchanged.
    Returns (path, [leader names])."""
    import coff
    from coff import CoffObject
    o = CoffObject.load(path)
    leaders = plain_rdata_leaders(o, member)
    if not leaders:
        return path, []
    names = []
    for sec, ssym, lsym, nm in leaders:
        aux = bytearray(ssym.aux)
        aux[14] = 1                       # IMAGE_COMDAT_SELECT_NODUPLICATES
        ssym.aux = bytes(aux)
        sec.chars |= coff.SCN_LNK_COMDAT
        if lsym.sclass != coff.SYM_CLASS_EXTERNAL:
            lsym.name = nm
            lsym.sclass = coff.SYM_CLASS_EXTERNAL
        names.append(nm)
    # keep them: /INCLUDE in the object's own directives (on the command line /INCLUDE would load the
    # library member at the start of the link and change the load order: the import order and the
    # place of the unordered code)
    drectve = [s for s in o.sections if s.name == '.drectve']
    if not drectve:
        raise SystemExit('comdat_plain_rdata: %s has no .drectve' % member)
    drectve[0].data += ''.join('/INCLUDE:"%s" ' % n for n in names).encode('latin1')
    drectve[0].size = len(drectve[0].data)
    import struct
    for s in o.symbols:
        if s.name == '.drectve' and s.secnum == drectve[0].index and len(s.aux) == 18:
            s.aux = struct.pack('<I', drectve[0].size) + s.aux[4:]
    dst = os.path.join(objdir, member + '.rd.obj')
    o.save(dst)
    return dst, names


def pull_refs(path, member, refs, objdir):
    """--pull-refs (rdataA, a FITTED link device for the import load order): refs = [[X, Y], ..]: in a linked
    copy of the object the undefined external X stands right in front of Y (an undefined external of the
    object, or an X placed before), moved there if the object references X, else added as a reference
    without relocation.  link inserts the undefined names of an object in symbol-table order and searches
    them in that order (link710-search-order.md), so X is pulled in front of Y: the hint / name table, the IAT
    (the qsort of the pull order) and the import thunks behind the ordered code follow.  Code, data and
    relocations unchanged."""
    import struct
    import coff
    from coff import CoffObject
    o = CoffObject.load(path)
    by_index = dict(o.symbol_by_index)
    for sec in o.sections:
        for r in sec.relocs:
            r.symidx = by_index[r.symidx]
        if sec.name == '.sxdata':
            sec.sxdata_symbols = [by_index[struct.unpack_from('<I', sec.data, k)[0]] for k in range(0, len(sec.data), 4)]
    weak = [(s, by_index[struct.unpack_from('<I', s.aux, 0)[0]]) for s in o.symbols if s.sclass == 105 and s.aux]
    undef = {s.name: s for s in o.symbols if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL}
    for x, y in refs:
        at = undef.get(y)
        if at is None:
            raise SystemExit('pull_refs: %s: %s is not an undefined external' % (member, y))
        if x in undef:
            s = undef[x]
            o.symbols.remove(s)
        else:
            s = undef[x] = coff.Symbol(x, 0, 0, 0, coff.SYM_CLASS_EXTERNAL)
        o.symbols.insert(o.symbols.index(at), s)
    o.assign_indices()
    for s, tag in weak:
        s.aux = struct.pack('<I', tag.index) + s.aux[4:]
    dst = os.path.join(objdir, member + '.pr.obj')
    o.save(dst)
    return dst


def main(argv):
    """Link the exact array (see module doc); iterates link passes, growing the filler of
    absolute/alias symbols until no external is left unresolved."""
    out = os.path.abspath(argv[0])
    drop = set()
    force = '--force' in argv
    if '--drop' in argv:
        drop = set(argv[argv.index('--drop') + 1].split(','))
    rc_dir = argv[argv.index('--rc') + 1] if '--rc' in argv else None
    order_file = os.path.abspath(argv[argv.index('--order') + 1]) if '--order' in argv else None
    defer_any = order_file is not None
    # --thunks OBJ: tools/fromsource_order.py's import thunks as COMDATs (so /ORDER can place them)
    extra_objs = [os.path.abspath(argv[argv.index('--thunks') + 1])] if '--thunks' in argv else []
    # --rdata-comdat: every plain `.rdata` becomes an orderable COMDAT (comdat_plain_rdata)
    rdata_comdat = '--rdata-comdat' in argv
    plain_names = []
    # --pull-refs JSON: {member: [[X, Y], ..]} (pull_refs; tools/fromsource_pull.py writes it)
    pull = json.load(open(argv[argv.index('--pull-refs') + 1])) if '--pull-refs' in argv else {}
    os.makedirs(out, exist_ok=True)
    os.environ['RELINK_BUILD'] = os.path.join(out, 'build')
    import relink
    import coff
    from coff import CoffObject
    import buildtus
    old = sys.stdout
    sys.stdout = open(os.path.join(out, 'layout_report.txt'), 'w')
    try:
        L = relink.load_layout(os.path.join(os.path.dirname(HERE), 'layouts', 'sh3exe.py'))
    finally:
        sys.stdout.close()
        sys.stdout = old
    from image import Image
    img = Image(L.IMAGE)
    objdir = os.path.join(out, 'obj')
    os.makedirs(objdir, exist_ok=True)
    if pull.get('thunks.obj') and extra_objs:          # the --thunks object is read with the command line
        extra_objs[0] = pull_refs(extra_objs[0], 'thunks', pull['thunks.obj'], objdir)

    # ---- members -> objects
    members = []   # (name, kind, path)
    for m in L.ALL_PIECES:
        cpp = None
        if m.startswith('E.'):
            cpp = os.path.join(L.SRC_SH3, m[2:] + '.cpp')
        else:
            try:
                cpp = L.member_cpp(m)
            except ValueError:
                cpp = None
        if cpp and m not in drop:
            obj = buildtus.obj_path(cpp)
            if not (os.path.exists(obj) and os.path.getsize(obj)):
                obj = buildtus.compile_one(cpp)
            if obj and os.path.exists(obj) and os.path.getsize(obj):
                # the layout's FULL_SECTION_ORDER (FITTED link device, MisNet's thunk batch): the linked copy
                path = L.section_ordered(m, obj)
                if order_file:
                    path = externalize_statics(path, m, objdir)
                if rdata_comdat:
                    path, pn = comdat_plain_rdata(path, m, objdir)
                    plain_names += pn
                if pull.get(m):
                    path = pull_refs(path, m, pull[m], objdir)
                members.append((m, 'obj', path))
                continue
            print('fullarray: %s has no object; its blob is linked' % m)
        members.append((m, 'blob', None))

    # ---- chain symbols: member k references a symbol only member k+1 defines
    defined_before = set()
    info = {}
    for m, kind, path in members:
        if kind != 'obj':
            continue
        o = CoffObject.load(path)
        sel = {}
        for sec in o.sections:
            if sec.is_comdat:
                sel[sec.index] = sec.comdat_sel
        cands = [s for s in o.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL
                 and sel.get(s.secnum, 1) == 1 and s.name not in defined_before]
        code = [s for s in cands if o.sections[s.secnum - 1].chars & 0x20]
        info[m] = (code or cands or [None])[0]
        if info[m] is None:
            any_ = [s for s in o.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL
                    and s.name not in defined_before]
            info[m] = any_[0] if any_ else None
        defined_before.update(s.name for s in o.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL)

    pieces = {}
    for m, kind, path in members:
        if kind == 'obj':
            pieces[m] = relink.FullObj(path, m, [])
        else:
            pieces[m] = L.BLOBS[m]
            if isinstance(pieces[m], relink.Obj):      # a default full member that was dropped here
                raise SystemExit('fullarray: %s is a full member of the layout; cannot link its blob' % m)
    chain = {}
    for piece, mem in L.LIB_MEMBERS.items():
        for cur, nxt in zip(mem, mem[1:]):
            if isinstance(pieces[nxt], relink.FullObj):
                if info.get(nxt) is None:
                    raise SystemExit('fullarray: no chain symbol in %s' % nxt)
                sym = info[nxt].name
            else:
                sym = '__sh3_chain_' + nxt.replace('.', '_')
                a = L.TEXT[nxt][0][0] if L.TEXT[nxt] else min(s for sec, s, e, al in L.piece_sections(nxt))
                pieces[nxt].symbols[sym] = a
            chain[cur] = sym
            if isinstance(pieces[cur], relink.FullObj):
                pieces[cur].extra_refs.append(sym)
            else:
                # the layout's own chain reference names the layout's next piece; replace it
                pieces[cur].refs = [r for r in pieces[cur].refs if not r.startswith('__sh3_chain_')] + [sym]
    json.dump([{'member': m, 'kind': k, 'obj': p, 'chain_to_next': chain.get(m)} for m, k, p in members],
              open(os.path.join(out, 'members.json'), 'w'), indent=0)

    # the original's per-member ranges (the layout's partition), for fullarray_report.py
    rng = {}
    for m, kind, path in members:
        rng[m] = {'.text': [list(r) for r in L.TEXT[m]]}
        for sec, part in L.PART.items():
            if m in part and part[m][1] > part[m][0]:
                rng[m][sec] = [list(part[m])]
    secs = {k: list(v) for k, v in L.P.SECTIONS.items()}
    secs['.text'] = [0x401000, L.P.SECTIONS['.text$x'][0]]
    json.dump({'ranges': rng, 'sections': secs, 'image': L.IMAGE,
               'cpp': {m: (os.path.join(L.SRC_SH3, m[2:] + '.cpp') if m.startswith('E.') else L.member_cpp(m))
                       for m, k, p in members}},
              open(os.path.join(out, 'orig.json'), 'w'), indent=0)

    def link(extra_inputs, tag):
        # one link.exe run over the whole array (command-line objects, one library per member,
        # import libs, resources); the log is kept as link_<tag>.log
        inputs = [pieces[n].build(img, objdir) for n in L.CMDLINE]
        for k in L.LIB_ORDER:
            if k in L.LIB_MEMBERS:
                for m in L.LIB_MEMBERS[k]:
                    inputs.append(L.StaticLib([pieces[m]], m).build(img, objdir))
            elif k in L.BLOBS:
                inputs.append(L.StaticLib([L.BLOBS[k]], k).build(img, objdir))
            else:
                inputs.append(L.IMPORT_LIBS[k])
        inputs += extra_inputs + extra_objs
        if rc_dir:
            inputs.append(compile_rc(L, rc_dir, objdir))
        else:
            inputs.append(relink.Blob('rsrc', [('.rsrc$01', 0x632000, 0x632c98)], comp_id=(94, 3052),
                                      feat=None).build(img, objdir))
        exe = os.path.join(out, os.path.basename(L.IMAGE))
        flags = list(L.LINK_FLAGS) + ['/VERBOSE'] + (['/FORCE'] if force else []) + \
            (['/ORDER:@' + order_file] if order_file else []) + \
            (['/FORCE:MULTIPLE'] if extra_objs else [])     # the import members' own thunk symbols (LNK2005)
        rc, log = relink.run_link(inputs, exe, flags, out)
        with open(os.path.join(out, 'link_%s.log' % tag), 'w', encoding='latin1', errors='replace') as f:
            f.write(log)
        return rc, log

    # ---- what every name is in the original: {external name: original VA} from the relocations of the
    # functions whose bytes equal sh3.exe's (hybrid.reloc_targets), and each object's own functions from
    # its report; def_at = {VA: [names an object defines there]}
    import hybrid
    import sh3match
    ext_va, def_at, definers = {}, {}, {}
    for m, kind, path in members:
        if kind != 'obj':
            continue
        cpp = os.path.join(L.SRC_SH3, m[2:] + '.cpp') if m.startswith('E.') else L.member_cpp(m)
        tu = os.path.relpath(os.path.abspath(cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        try:
            fs = json.load(open(os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(tu)[0] + '.json')))['functions']
        except (OSError, ValueError):
            fs = []
        funcs = {r['symbol']: int(r['address'], 16) for r in fs if r.get('symbol') and r.get('address')}
        o = CoffObject.load(path)
        defined = {x.name for x in o.symbols if x.secnum > 0 and x.sclass == coff.SYM_CLASS_EXTERNAL}
        for nm in defined:
            definers.setdefault(nm, []).append(m)
        for nm, va in funcs.items():
            if nm in defined:
                ext_va.setdefault(nm, va)
                def_at.setdefault(va, [])
                if nm not in def_at[va]:
                    def_at[va].append(nm)
        sps, rejected = hybrid.matched_sections(img, path, funcs, 'full')
        for sp in sps:
            for r, ts, t in hybrid.reloc_targets(img, sp):
                if ts.sclass == coff.SYM_CLASS_EXTERNAL and not ts.name.startswith('__imp_'):
                    ext_va.setdefault(ts.name, t)
                    if ts.secnum > 0:
                        def_at.setdefault(t, [])
                        if ts.name not in def_at[t]:
                            def_at[t].append(ts.name)
    for nm, va in list(ext_va.items()):      # a name some object defines, placed by another object's reference
        if nm in definers:
            def_at.setdefault(va, [])
            if nm not in def_at[va]:
                def_at[va].append(nm)
    names = dict(L._all_report_addr())
    names.update({s_: va for va, s_ in L.MANUAL_NAMES.items()})
    text_lo, text_hi = 0x401000, L.P.SECTIONS['.text$yd'][1]

    rep = {'alias': {}, 'absolute': {}, 'unknown': [], 'renamed': [], 'passes': [], 'referenced_in': {}}
    fillers = {}          # name -> ('alias', target) | ('abs', va)
    fp = os.path.join(objdir, '_filler.obj')

    def write_filler():
        # _filler.obj: aliases (weak externals) and absolute symbols for every name in `fillers`
        fo = CoffObject()
        targets = {}
        for nm, (kind, x) in sorted(fillers.items()):
            if kind == 'alias' and x not in targets:
                targets[x] = fo.add_symbol(x, 0, 0, coff.SYM_CLASS_EXTERNAL, 0x20 if text_lo <= ext_va.get(x, 0) < text_hi else 0)
        weak = []
        for nm, (kind, x) in sorted(fillers.items()):
            if kind == 'alias':
                # a weak external with the ALIAS search (what oldnames.lib's members are)
                w = fo.add_symbol(nm, 0, 0, 105, 0, bytes(18))
                weak.append((w, targets[x]))
            else:
                fo.add_symbol(nm, x, -1, coff.SYM_CLASS_EXTERNAL, 0)
        coff.comp_id_symbol(fo, 96, 3077)
        fo.assign_indices()
        import struct
        for w, t in weak:
            w.aux = struct.pack('<II', t.index, 3) + bytes(10)
        fo.save(fp)

    rc, log = link([], 'pass1')
    for n in range(1, 7):
        unres = _unresolved(log)
        dups = sorted(set(re.findall(r'^(\S+?)(?:\.lib)?\(\S+\) : error LNK2005: (?:"[^"]*" \()?([^\s)]+)\)? already defined in (\S+?)(?:\.lib)?\(',
                                     log, re.M)))
        print('pass %d: rc %s, %d unresolved names, %d LNK2005' % (n, rc, len(unres), len(dups)))
        rep['passes'].append({'rc': rc, 'unresolved': len(unres), 'lnk2005': len(dups)})
        if not unres and not dups:
            break
        for obj_, sym_ in re.findall(r'^(\S+?)(?:\.lib)?(?:\(\S+\))? : error LNK20(?:19|01): unresolved external symbol '
                                    r'(?:"[^"]*" \()?([^\s)]+)\)?', log, re.M):
            who = obj_ if obj_[1:2] == '.' else 'E.' + os.path.splitext(os.path.basename(obj_))[0]
            if who not in rep['referenced_in'].setdefault(sym_, []):
                rep['referenced_in'][sym_].append(who)
        for later, sym, first_ in dups:
            # two different functions under one name (a TU-local helper): the later object's copy gets a name
            # of its own, which is what the source rename would give
            new_name = sym + '$' + later.split('_')[-1]
            src = pieces[later].path
            o = CoffObject.load(src)
            for x in list(o.symbols):
                if x.name == sym:
                    x.name = new_name
                    sec = o.sections[x.secnum - 1] if x.secnum > 0 else None
                    if defer_any and sec is not None and sec.is_comdat and sec.comdat_sel == 2:
                        # --order: a selection-ANY copy (an in-TU FITTED copy of another object's out-of-line
                        # function) is not the one sh3.exe calls: the later object's references go to the first
                        # definer (a new undefined external), its own copy is left unreferenced and dropped
                        old = x.index
                        u = coff.Symbol(sym, 0, 0, 0x20 if sec.chars & 0x20 else 0, coff.SYM_CLASS_EXTERNAL, b'',
                                   o.assign_indices())
                        o.symbols.append(u)
                        for s_ in o.sections:
                            for r in s_.relocs:
                                if r.symidx == old:
                                    r.symidx = u.index
                        rep.setdefault('deferred', []).append([later, sym, first_])
            dst = os.path.join(objdir, later + '.renamed.obj')
            o.save(dst)
            pieces[later].path = dst
            rep['renamed'].append([later, sym, first_])
        for u in unres:
            va = ext_va.get(u, names.get(u))
            if va is None:
                for nm, b in L.BLOBS.items():
                    if hasattr(b, 'symbols') and u in getattr(b, 'symbols', {}):
                        va = b.symbols[u]
                        break
            tgt = [d for d in def_at.get(va, []) if d != u and d in definers] if va is not None else []
            if tgt:
                fillers[u] = ('alias', tgt[0])
                rep['alias'][u] = [tgt[0], va, definers[tgt[0]][0]]
            elif va is not None:
                fillers[u] = ('abs', va)
                rep['absolute'][u] = va
            else:
                fillers[u] = ('abs', 0x400000)
                rep['unknown'].append(u)
        write_filler()
        rc, log = link([fp] if fillers else [], 'pass%d' % (n + 1))
    with open(os.path.join(out, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
        f.write(log)
    json.dump(rep, open(os.path.join(out, 'unresolved.json'), 'w'), indent=0)
    for line in log.splitlines():
        if ' error ' in line or 'fatal' in line:
            print(line[:300])
    print('filler: %d aliases, %d absolute (no object defines them), %d of unknown address; %d renamed'
          % (len(rep['alias']), len(rep['absolute']), len(rep['unknown']), len(rep['renamed'])))
    return rc


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
