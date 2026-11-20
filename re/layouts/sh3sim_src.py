"""SH3Sim.act, the from-source /LTCG link (docs/sh3sim.md "From-source link").

Unlike layouts/sh3sim.py (the hybrid: the original's bytes with MATCH functions spliced in), every
game byte here is generated: the 36 reconstructed TUs are compiled /GL (build.json flags plus
`ltcg_flags`, as ltcgmatch.py does) and linked /LTCG with the libraries, the import libraries and
the CRT exactly as the hybrid has them.  The link inputs:

  * `es_order.obj` (plain, 96/3077): no code or data of its own.  Its undefined symbols enter
    link's symbol table first, in the original's import load order (hint/name order with the CRT
    statics and the late aliases interleaved, es_actblob's `ref_order`); it carries the 116
    discardable phantom-import stubs (FITTED placeholders: names, placement and the all-phantom
    DrawLib.dll are layouts/sh3sim_phantoms.json's, see sh3sim.md) and the `.reloc` ballast.
  * the /GL objects, in object order (tools/sim8_lm.ORDER without the FITTED SimRefs.cpp, which
    would add code of its own), each one 100/3077 Rich record;
  * `sim13_fill.obj` (plain, 96/3077): FITTED definitions of the names the compiled TUs reference
    and no TU defines yet (unwritten helpers; `ret` stubs padded with int3 to the original
    function's size when its address is known, see PLACEHOLDERS);
  * empty 100/3077 objects up to the Rich record's 38 /GL objects (GL_OBJECTS);
  * the libraries of layouts/sh3sim.py.

`/ORDER` (SH3SIM_ORDER=0 disables it): every function the ltcgmatch reports bind (MATCH, DIFF and
STUB annotations, address -> decorated name) in original address order, so a misplaced function
shows as a size or position error of its own range only; functions without a binding follow in
LTCG order.

The byte residue is positional (kernel.md "Residue"): it measures size and order, not match
quality, which the ltcgmatch reports measure.  Tests: tests/test_relink_sh3sim_src.py.

Usage: python re/tools/relink.py re/layouts/sh3sim_src.py
Environment (experiments; defaults give the standard link):
  SH3SIM_SRC       source tree to compile (default the E:\\ubi_projects build path)
  SH3SIM_TUS       comma list of TU file stems in link order (replaces TUS)
  SH3SIM_PROGRESS  directory of the ltcgmatch reports used for /ORDER (default re/progress/sh3sim/...)
  SH3SIM_ORDER=0   no /ORDER file;  SH3SIM_PAD=0  no measurement fillers
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import coff  # noqa: E402
import es_actblob  # noqa: E402
import sh3sim as hybrid  # noqa: E402

IMAGE = hybrid.IMAGE
EXPORT = hybrid.EXPORT
SRC = r'E:\ubi_projects\silenthunter_root\silenthunter3\src\SH3Sim'
PROGRESS = os.environ.get('SH3SIM_PROGRESS',   # experiments: the reports of a scratch tree's ltcgmatch runs
                          os.path.join(os.path.dirname(HERE), 'progress', 'sh3sim', 'silenthunter3', 'src', 'SH3Sim'))

# Object order (docs/sh3sim.md TU map).  Extensible.cpp holds Extensible, Snorkel, ConningTower
# and Pendulum; see GL_OBJECTS.
TUS = ['Sim', 'Airplane', 'CostalDefense', 'Hydro', 'Ship', 'Submarine', 'BoldsLauncher', 'Cannon',
       'DCRack', 'Hedgehog', 'KGun', 'Searchlight', 'SubTorpedoSys', 'Turret', 'AIAirplane',
       'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'Bold', 'Bomb', 'DepthCharge',
       'Shell', 'Torpedo', 'LuTorpedo', 'FaTorpedo', 'AcousticTorpedo', 'SimNetEx', 'SimMessages', 'SimNet',
       'SimLabel', 'Extensible', 'Funnel', 'Sensor', 'SimUnit']
if os.environ.get('SH3SIM_TUS'):          # experiments: a comma list of TU file stems in link order
    TUS = os.environ['SH3SIM_TUS'].split(',')
SRC_DIR = os.environ.get('SH3SIM_SRC', SRC)   # experiments: a scratch copy of the source tree

# The Rich header counts 38 /GL objects (100/3077).  Objects compiled here count one each; the
# rest are empty 100/3077 objects (FITTED; sh3sim.md "38 /GL objects").
GL_OBJECTS = 38

# Names the compiled TUs reference that no TU defines yet: {decorated name: original address}.
# Each gets a FITTED `ret` stub of the original function's size (sim7_fns sizes); names not
# listed get a 16-byte stub.  Filled from the link's unresolved list.
PLACEHOLDERS = {}

USE_ORDER = os.environ.get('SH3SIM_ORDER', '1') != '0'

LIBS = hybrid.LIBS

# es_actblob's model of the original (imports, thunks, CRT members, phantoms), with no blob
# ranges: only the first object (ref_order, phantom stubs, ballast) is built.
CFG = dict(hybrid.CFG)
CFG['objects'] = [('order', [])]
CFG['extra_objects'] = []
CFG.pop('lib_objects', None)
CFG.pop('ltcg_splice', None)
CFG.pop('splice_fn', None)
# the compiled objects define operator new/delete inline (EngOperators.h): a phantom MSVCR71 import of
# them would load the thunks and collide (LNK2005), so the pool skips them (FITTED, as all phantom names)
CFG['phantom_exclude'] = ['__imp_??2@YAPAXI@Z', '__imp_??3@YAXPAX@Z']
# No hybrid ballast in es_order.obj (sim19 pass): the hybrid's 2,361 reserved DIR32 slots stand for the
# blob pieces' discarded COMDATs and set a floor under this link's .reloc that the written code passed
# (+108 bytes); sim13_fill.obj's own ballast (the `.reloc` pad, grown by the trial links) restores the
# original's .reloc size alone (FITTED, a layout device as before).
CFG['reloc_ballast'] = 0


def _drop_phantoms(gaps, drop):
    """gaps without the last n entries of each DLL in drop {dll: n}."""
    out = list(gaps)
    for dll, n in drop.items():
        for _ in range(n):
            k = max(i for i, g in enumerate(out) if g[1] == dll)
            del out[k]
    return out


# Our IL references three imports that LTCG then drops (Sim.obj: ~sController and the placement
# operator new; SimMessages.obj: IObjectCreator's vftable): link loads them in pass 1, so they are
# Import0 records like the phantoms.  They stand for three of the 116 fitted phantoms (Rich Import0
# 275 = 159 + 116); which three is not known, the last Kernel/MessageNet gaps are dropped (FITTED).
CFG['phantom_gaps'] = _drop_phantoms(hybrid.CFG['phantom_gaps'], {'Kernel.dll': 2, 'MessageNet.dll': 1})


def compile_tus(outdir):
    """Compile every TU /GL (ltcgmatch.compile_gl) into outdir; returns the object paths."""
    import ltcgmatch
    objs = []
    for t in TUS:
        o = os.path.join(outdir, t + '.obj')
        ltcgmatch.compile_gl(os.path.join(SRC_DIR, t + '.cpp'), o)
        objs.append(o)
    return objs


def function_sizes():
    """{va: size} of the original's functions (tools/sim7_fns.py evidence, padding included)."""
    import sim7_fns
    from image import Image
    starts, callers, vft = sim7_fns.scan(Image(IMAGE))
    return {a: b - a for a, b in zip(starts, starts[1:] + [sim7_fns.TEXT[1]])}


def report_bindings():
    """[(va, decorated name)] of every annotation the ltcgmatch reports bind (any status)."""
    out = []
    for root, dirs, files in os.walk(PROGRESS):
        for f in files:
            if not f.endswith('.ltcg.json') or f.startswith('SimRefs'):
                continue
            with open(os.path.join(root, f)) as fh:
                for r in json.load(fh)['functions']:
                    if r.get('symbol') and r.get('address'):
                        out.append((int(r['address'], 16), r['symbol']))
    return sorted(set(out))


class Compiled:
    """relink.py piece: the k-th compiled /GL object (all compiled on the first build)."""
    _built = {}

    def __init__(self, k):
        self.k = k

    def build(self, img, outdir):
        if outdir not in Compiled._built:
            Compiled._built[outdir] = compile_tus(outdir)
        return Compiled._built[outdir][self.k]


class EmptyGL:
    """relink.py piece: an empty object with a 100/3077 @comp.id (a /GL object without one of
    our sources; FITTED)."""

    def __init__(self, k):
        self.k = k

    def build(self, img, outdir):
        obj = coff.CoffObject()
        coff.comp_id_symbol(obj, 100, 3077)
        coff.feat_symbol(obj, 1)
        p = os.path.join(outdir, 'sim13_gl%d.obj' % self.k)
        obj.save(p)
        return p


def _unresolved(outdir):
    """Names the compiled objects leave undefined: a trial link without the fill object."""
    import re
    import relink
    p = os.path.join(outdir, 'sim13_unresolved.txt')
    if os.path.exists(p):
        return [l.strip() for l in open(p) if l.strip()]
    objs = Compiled._built[outdir]
    order = PIECES[0].build(None, outdir)
    libs = [l.build(None, outdir) for l in LIBS]
    exe = os.path.join(outdir, 'sim13_trial.dll')
    rc, log = relink.run_link([order] + objs + libs, exe, LINK_FLAGS + ['/FORCE:UNRESOLVED'], outdir)
    unused = []
    if os.path.exists(exe):
        # the original's imports no compiled code uses: kept by the fill object's table (see Fill)
        import pefile
        pe = pefile.PE(exe)
        have = {(d.dll.decode().upper(), i.name.decode()) for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', [])
                for i in d.imports if i.name}
        pe.close()
        unused = sorted((d, n) for d, n, va in PIECES[0].shared.model.m.imports if (d.upper(), n) not in have)
    with open(os.path.join(outdir, 'sim13_unused_imports.json'), 'w') as f:
        json.dump(unused, f, indent=0)
    names = set()
    for line in log.splitlines():
        if 'LNK2001' in line or 'LNK2019' in line:
            m = re.search(r'unresolved external symbol (?:"[^"]*" \()?(\S+?)\)?(?: referenced in function .*)?$', line)
            if m:
                names.add(m.group(1))
    for f in (exe, os.path.splitext(exe)[0] + '.map', os.path.splitext(exe)[0] + '.exp',
              os.path.splitext(exe)[0] + '.lib'):
        if os.path.exists(f):
            os.remove(f)
    names = sorted(names)
    with open(p, 'w') as f:
        f.write('\n'.join(names) + '\n')
    return names


# Original start of each TU's range (docs/sh3sim.md TU map), for the measurement fillers.
TU_START = {'Sim': 0x10001000, 'Airplane': 0x10002c70, 'CostalDefense': 0x10004420, 'Hydro': 0x10004750,
            'Ship': 0x10006570, 'Submarine': 0x10008530, 'BoldsLauncher': 0x1000bac0, 'Cannon': 0x1000c0b0,
            'DCRack': 0x1000e960, 'Hedgehog': 0x1000f440, 'KGun': 0x10010220, 'Searchlight': 0x10010da0,
            'SubTorpedoSys': 0x10011450, 'Turret': 0x10013b10, 'AIAirplane': 0x10015710,
            'AICostalDefense': 0x10016320, 'AIFight': 0x10016600, 'AIHumanSub': 0x10018d40, 'AIShip': 0x10018f60,
            'AIUnit': 0x1001ddc0, 'Bold': 0x1001e700, 'Bomb': 0x1001ee20, 'DepthCharge': 0x1001f2d0,
            'Shell': 0x100202a0, 'Torpedo': 0x10020b10, 'LuTorpedo': 0x10022ec0, 'FaTorpedo': 0x100232b0,
            'AcousticTorpedo': 0x10023580, 'SimNetEx': 0x100236b0, 'SimMessages': 0x10025770,
            'SimNet': 0x10027170, 'SimLabel': 0x1002dda0, 'Extensible': 0x1002e730, 'Funnel': 0x1002f670,
            'Sensor': 0x1002fab0, 'SimUnit': 0x10030030}
TEXT_END = 0x1003168e
# Measurement fillers (kernel.py's KERNEL_PAD): an int3 COMDAT ordered after the last bound function
# of each TU's range, grown until the next range's first bound function sits at its original
# address.  They only help where a TU is shorter than its range.  SH3SIM_PAD=0 disables them.
USE_PAD = USE_ORDER and os.environ.get('SH3SIM_PAD', '1') != '0'


def _keep_symbols(outdir):
    """The symbols es_order.obj references for the unused imports (sim13_unused_imports.json)."""
    p = os.path.join(outdir, 'sim13_unused_imports.json')
    if not os.path.exists(p):
        return []
    model = getattr(PIECES[0].shared, "model", None)
    out = []
    for dll, name in json.load(open(p)):
        code = model.code_sym[(dll, name)]
        sym = code if code in model.outside_thunk.values() else '__imp_' + code
        out.append(model.late.get(sym, sym))
    return out


def _bounds():
    return sorted((v, t) for t, v in TU_START.items() if t in TUS)


def _fill_object(outdir, names, pads):
    """sim13_fill.obj: the placeholders for `names` and the fillers {tu: size}."""
    sizes = function_sizes() if names else {}
    obj = coff.CoffObject()
    for n in names:
        if '@@3' in n:          # a variable: zero-filled .bss
            sec = obj.add_section(coff.Section('.bss', es_actblob.SECTION_FLAGS['bss'] | coff.align_flag(4), b'', 4))
            obj.add_section_symbol(sec)
            obj.add_symbol(n, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0)
            continue
        va = PLACEHOLDERS.get(n)
        size = max(16, sizes.get(va, 16)) if va else 16
        body = b'\xc3' + bytes([0xcc]) * (size - 2) + bytes([len(n) & 0xff])   # distinct: no ICF between stubs
        sec = obj.add_section(coff.Section('.text', es_actblob.SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT |
                                           coff.align_flag(16), body))
        obj.add_section_symbol(sec, comdat_sel=2)
        obj.add_symbol(n, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
    for name, kind in (('.rdata$zz', 'rdata'), ('.bss$zz', 'bss')):
        # data-group fillers: they restore the .rdata and .data section sizes (sorted after every
        # other contribution of the group, so nothing before them moves)
        n = pads.get(name, 0)
        if n > 0:
            sec = obj.add_section(coff.Section(name, es_actblob.SECTION_FLAGS[kind] | coff.align_flag(4),
                                               b'' if kind == 'bss' else bytes(n), n if kind == 'bss' else None))
            obj.add_section_symbol(sec)
    if pads.get('.reloc', 0) > 0:
        # .reloc reserve (es_actblob's ballast): link reserves 2 bytes per DIR32 relocation of its
        # inputs, discarded COMDATs included; one unreferenced COMDAT carries the difference
        n = pads['.reloc']
        bsec = obj.add_section(coff.Section('.rdata', es_actblob.SECTION_FLAGS['rdata'] | coff.SCN_LNK_COMDAT |
                                            coff.align_flag(4), bytes(4 * n)))
        bsym = obj.add_section_symbol(bsec, comdat_sel=2)
        obj.add_symbol('$sim13_ballast', 0, bsec.index, coff.SYM_CLASS_EXTERNAL, 0)
        bsec.relocs = [coff.Reloc(4 * i, bsym, coff.IMAGE_REL_I386_DIR32) for i in range(n)]
    for k, (tu, size) in enumerate(sorted(pads.items())):
        if size <= 0 or tu.startswith('.'):
            continue
        body = bytes([k + 1]) + bytes([0xcc]) * (size - 1)     # distinct first byte: no ICF between fillers
        sec = obj.add_section(coff.Section('.text', es_actblob.SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT |
                                           coff.align_flag(1), body))
        obj.add_section_symbol(sec, comdat_sel=2)
        obj.add_symbol('_sim13_pad_' + tu, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
    keep = _keep_symbols(outdir)
    if keep:
        # FITTED: a pointer per original import that no compiled function uses yet (their users are
        # STUBs or unwritten), so the import directory, IAT and Import0 count keep the original's
        # imports.  The symbols are es_order.obj's (already in link's table, so the load order stays).
        sec = obj.add_section(coff.Section('.rdata', es_actblob.SECTION_FLAGS['rdata'] | coff.align_flag(4),
                                           bytes(4 * len(keep))))
        obj.add_section_symbol(sec)
        for k, sym in enumerate(keep):
            u = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            sec.relocs.append(coff.Reloc(4 * k, u, coff.IMAGE_REL_I386_DIR32))
    coff.comp_id_symbol(obj, 96, 3077)
    coff.feat_symbol(obj, 1)
    p = os.path.join(outdir, 'sim13_fill.obj')
    obj.save(p)
    return p


def order_entries(pads):
    """[(original va or None, name)]: the bound functions in original address order, each TU's
    filler after the last bound function of its range."""
    out, seen = [], set()
    for va, name in report_bindings():
        if name not in seen:
            seen.add(name)
            out.append((va, name))
    al = _EXTRA['alias']
    out = [e for va, n in out for e in [(va, n)] + [(None, a) for a in al.get(n, ())]]
    bounds = _bounds()
    res = [(va, n) for va, n in out if va is not None and va < bounds[0][0]]
    cur = None
    for va, n in out:                       # aliases follow their ordered name
        if va is None and cur is not None:
            res.append((None, n))
        elif va is not None and va < bounds[0][0]:
            cur = va
    for k, (b, tu) in enumerate(bounds):
        nxt = bounds[k + 1][0] if k + 1 < len(bounds) else TEXT_END
        inside = False
        for va, n in out:
            if va is not None:
                inside = b <= va < nxt
            if inside:
                res.append((va, n))
        res += [(None, n) for n in _EXTRA['tail'].get(tu, ())]
        if pads.get(tu, 0) > 0:
            res.append((None, '_sim13_pad_' + tu))
    return res + [(va, n) for va, n in out if va is not None and va >= TEXT_END]


# Learnt from the first trial link's map (Fill.build): 'alias' {ordered name: [ICF aliases]} (the
# survivor of an ICF fold may be a name the order file does not list: all are listed together), and
# 'tail' {tu: [names]} the functions of a TU's object that no annotation binds, ordered at the end
# of the TU's range (before its filler) instead of after all ordered code.
_EXTRA = {'alias': {}, 'tail': {}}


def _learn(mapf):
    """Fill _EXTRA from a trial link's map: ICF aliases of ordered names, and each TU's
    functions no annotation binds (ordered at the end of the TU's range)."""
    import ltcgmatch
    ordered = {n for va, n in report_bindings()}
    groups = {}
    for va, name, sec, objname in ltcgmatch.read_map(mapf):
        if sec == 1 and not name.startswith(('_sim13_pad_', '$', '_$E')):
            groups.setdefault(va, []).append((name, objname[:-4] if objname.lower().endswith('.obj') else objname))
    alias, tail = {}, {}
    for va in sorted(groups):
        g = groups[va]
        hit = [n for n, o in g if n in ordered]
        if hit:
            rest = [n for n, o in g if n not in ordered]
            if rest:
                alias.setdefault(hit[0], []).extend(rest)
            continue
        tus = [o for n, o in g if o in TUS]
        if tus:
            tail.setdefault(tus[0], []).extend(n for n, o in g)
    _EXTRA['alias'], _EXTRA['tail'] = alias, tail


def _write_order(outdir, pads):
    p = os.path.join(outdir, 'sim13.order')
    with open(p, 'w') as f:
        for va, n in order_entries(pads):
            # link prefixes an undecorated order-file name with `_` (ltcg.md section 5)
            f.write((n[1:] if n.startswith('_') else n) + '\n')
    return p


def tu_deltas(mapf, pads):
    """{tu: original - linked address} of each TU's first bound function found in the map."""
    import ltcgmatch
    at = {}
    for va, name, sec, objname in ltcgmatch.read_map(mapf):
        at.setdefault(name, va)
    ents = order_entries(pads)
    bounds = _bounds()
    out = {}
    for k, (b, tu) in enumerate(bounds):
        nxt = bounds[k + 1][0] if k + 1 < len(bounds) else TEXT_END
        ds = [va - at[n] for va, n in ents if va is not None and b <= va < nxt and n in at][:5]
        if ds:
            # the most common offset of the range's first five bound functions: a single one can sit
            # elsewhere (an ICF alias, a function LTCG left unordered)
            out[tu] = max(ds, key=lambda x: (ds.count(x), -ds.index(x)))
    # 'END': the first import thunk after the game code (the last TU's filler keeps it in place)
    model = getattr(PIECES[0].shared, "model", None)
    va = min(model.outside_thunk) if model else None
    if model and model.outside_thunk[va] in at:
        out['END'] = va - at[model.outside_thunk[va]]
    return out


ORIG_VSIZE = {'.rdata': 0x8848, '.data': 0x9e64, '.reloc': 0x6172}      # the original's section sizes


def _keep(pads):
    """/INCLUDE options that keep the fillers (unreferenced COMDATs) from /OPT:REF."""
    return ['/INCLUDE:_sim13_pad_' + tu for tu, n in sorted(pads.items()) if n > 0 and not tu.startswith('.')]


class Fill:
    """relink.py piece: `sim13_fill.obj` (the FITTED placeholders, see PLACEHOLDERS, and the
    measurement fillers); it also writes the /ORDER file into the output directory."""

    def build(self, img, outdir):
        # with USE_PAD: up to 10 trial links that grow the TU fillers until every TU range starts
        # at its original address and the .rdata/.data/.reloc sizes match the original's
        import relink
        names = _unresolved(outdir)
        pads = {}
        tus = [t for v, t in _bounds()] + ['END']
        if USE_PAD:
            head = [p.build(img, outdir) for p in PIECES[:1 + len(TUS)]]
            tail = [p.build(img, outdir) for p in PIECES[2 + len(TUS):]]
            exe = os.path.join(outdir, 'sim13_pad.dll')
            for it in range(10):
                fill = _fill_object(outdir, names, pads)
                order = _write_order(outdir, pads)
                rc, log = relink.run_link(head + [fill] + tail, exe, LINK_FLAGS + _keep(pads) + ['/ORDER:@' + order],
                                          outdir)
                if rc:
                    break
                if it == 0:
                    _learn(os.path.splitext(exe)[0] + '.map')
                    with open(os.path.join(outdir, 'sim13_extra.json'), 'w') as f:
                        json.dump(_EXTRA, f, indent=0, sort_keys=True)
                    continue
                d = tu_deltas(os.path.splitext(exe)[0] + '.map', pads)
                changed, prev = False, 0
                for k, tu in enumerate(tus[:-1]):
                    want = d.get(tus[k + 1], prev) - prev     # what this TU's filler still has to add
                    new = max(0, pads.get(tu, 0) + want)
                    changed |= new != pads.get(tu, 0)
                    prev += new - pads.get(tu, 0)
                    pads[tu] = new
                import pefile
                pe = pefile.PE(exe)
                vs = {x.Name.rstrip(b'\x00').decode(): x.Misc_VirtualSize for x in pe.sections}
                pe.close()
                for sec, key in (('.rdata', '.rdata$zz'), ('.data', '.bss$zz'), ('.reloc', '.reloc')):
                    want = ORIG_VSIZE[sec] - vs[sec]
                    if sec == '.reloc':
                        want = want // 2 if want > 0 else -((-want + 1) // 2)
                    if want:
                        pads[key] = max(0, pads.get(key, 0) + want) & (~0 if sec == '.reloc' else ~3)
                        changed = True
                if not changed:
                    break
            for f in os.listdir(outdir):
                if f.startswith('sim13_pad.'):
                    os.remove(os.path.join(outdir, f))
            with open(os.path.join(outdir, 'sim13_pads.json'), 'w') as f:
                json.dump(pads, f, indent=1, sort_keys=True)
        p = _fill_object(outdir, names, pads)
        # relink.py reads LINK_FLAGS after building every piece: the order file joins here
        LINK_FLAGS[:] = [f for f in LINK_FLAGS if not f.upper().startswith(('/ORDER', '/INCLUDE:_SIM13'))]
        if USE_ORDER:
            LINK_FLAGS.extend(_keep(pads) + ['/ORDER:@' + _write_order(outdir, pads)])
        return p


PIECES = (es_actblob.pieces(CFG, LIBS)[:1] + [Compiled(k) for k in range(len(TUS))] + [Fill()] +
          [EmptyGL(k) for k in range(max(0, GL_OBJECTS - len(TUS)))] + list(LIBS))

LINK_FLAGS = hybrid.LINK_FLAGS + ['/LTCG']

TIMESTAMP = hybrid.TIMESTAMP


def POST(data):
    return hybrid.POST(data)
