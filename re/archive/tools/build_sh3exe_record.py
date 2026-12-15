r"""build_sh3exe_record.py LINKDIR [--out DATADIR]: write the committed inputs of the public sh3.exe build.

Maintainer tool (needs this machine's original sh3.exe and re/progress, which the public build does not):
records how the from-source link of sh3.exe is put together, as names and numbers only, so that
tools/build_sh3exe.py can replay it from a clone (docs/BUILDING.md).

LINKDIR is the `link\` folder of a from-source build (docs/sh3exe-link.md, rdataA's recipe; e.g.
E:\SH3\build\fromsource2\link): its order file (sh3.order), pull_refs.json, thunks.obj, unresolved.json
and link.rsp.  The layout (layouts/sh3exe.py) gives the member order, the libraries and the link flags.

DATADIR (default re/tools/data/sh3exe_build) receives
  recipe.json      members (TU per member, link order, library chains), library sequence, flags, aliases
  sh3.order        the /ORDER file (function / data COMDAT names in sh3.exe's address order)
  pull_refs.json   the import pull-order references (fullarray.pull_refs)
  thunks.txt       the import thunks linked as COMDATs (fromsource_order.write_thunks), in order
  implib\*.json    the import libraries (tools/implibdata.py)
Re-run it after a source change that moves symbols (and after regenerating the order / pull files with
fromsource_rdata_order.py / fromsource_pull.py); build_sh3exe.py then reproduces that link.

Pipeline role: from-source build, maintainer side.  Environment: RECORD_TMP, the scratch directory
(default <SH3_ROOT>\build\build_sh3exe_record); RELINK_BUILD is set to RECORD_TMP\build for the layout.
"""
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'layouts'))
import toolpaths  # noqa: E402

DATA = os.path.join(HERE, 'data', 'sh3exe_build')

# import libraries that are a tooling-folder library with hints / @comp.id changed (sh3exe layout:
# comp_id_implib, mkimplib.patch_hints): key -> (base below SH3_TOOLS, comp.id or None)
BASED = {'kernel32': ('vc71/lib/kernel32.lib', (93, 2067)),
         'user32': ('psdk2003/common/Lib/User32.Lib', (25, 9210)),
         'shell32': ('psdk2003/common/Lib/Shell32.Lib', None)}


def rel_tools(p):
    """p relative to SH3_TOOLS with forward slashes, or None when it lies elsewhere."""
    t = os.path.abspath(toolpaths.TOOLS).rstrip('\\') + '\\'
    ap = os.path.abspath(p)
    if ap.lower().startswith(t.lower()):
        return ap[len(t):].replace('\\', '/')
    return None


def thunk_names(path):
    """The external code symbols of thunks.obj, in symbol-table order."""
    import coff
    from coff import CoffObject
    o = CoffObject.load(path)
    out = []
    for s in o.symbols:
        if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL and o.sections[s.secnum - 1].chars & 0x20:
            out.append(s.name)
    return out


def main(argv):
    linkdir = os.path.abspath(argv[0])
    out = os.path.abspath(argv[argv.index('--out') + 1]) if '--out' in argv else DATA
    scratch = os.environ.get('RECORD_TMP') or os.path.join(toolpaths.BUILD, 'build_sh3exe_record')
    os.makedirs(scratch, exist_ok=True)
    os.environ['RELINK_BUILD'] = os.path.join(scratch, 'build')
    import relink
    import implibdata
    import fromsource_order
    old = sys.stdout
    sys.stdout = open(os.path.join(scratch, 'layout_report.txt'), 'w')
    try:
        L = relink.load_layout(os.path.join(os.path.dirname(HERE), 'layouts', 'sh3exe.py'))
    finally:
        sys.stdout.close()
        sys.stdout = old
    src_root = os.path.join(toolpaths.SRC, 'silenthunter_root')

    def cpp_of(m):
        cpp = os.path.join(L.SRC_SH3, m[2:] + '.cpp') if m.startswith('E.') else L.member_cpp(m)
        return os.path.relpath(cpp, src_root).replace('\\', '/')

    members = [{'member': m, 'cpp': cpp_of(m)} for m in L.ALL_PIECES]
    libs = []
    os.makedirs(os.path.join(out, 'implib'), exist_ok=True)
    for k in L.LIB_ORDER:
        if k in L.LIB_MEMBERS:
            libs.append({'members': list(L.LIB_MEMBERS[k]), 'piece': k})
            continue
        if k in L.BLOBS:
            raise SystemExit('%s is a blob piece: not a from-source link' % k)
        p = L.IMPORT_LIBS[k]
        r = rel_tools(p)
        if r and k not in BASED:
            libs.append({'tool': r})
            continue
        base, cid = BASED.get(k, (None, None))
        spec = implibdata.dump(p, base, cid)
        jp = os.path.join(out, 'implib', k + '.json')
        with open(jp, 'w', newline='\n') as f:
            f.write(implibdata.dumps(spec))
        import tempfile
        with tempfile.TemporaryDirectory(dir=scratch) as tmp:
            bad = implibdata.compare(p, implibdata.make(spec, os.path.join(tmp, k + '.lib')))
        if bad:
            raise SystemExit('%s: the recorded import library differs: %s' % (k, '; '.join(bad)))
        libs.append({'implib': k, 'file': os.path.basename(p)})
    unres = json.load(open(os.path.join(linkdir, 'unresolved.json')))
    if unres.get('absolute') or unres.get('unknown') or unres.get('renamed'):
        raise SystemExit('the link needed absolute fillers / renames: not a clean from-source link')
    text_lo, text_hi = 0x401000, L.P.SECTIONS['.text$yd'][1]
    aliases = [[nm, tgt, text_lo <= va < text_hi] for nm, (tgt, va, who) in sorted(unres['alias'].items())]
    flags = [x.strip() for x in open(os.path.join(linkdir, 'link.rsp')) if x.startswith('/')]
    flags = [f for f in flags if not f.upper().startswith(('/ORDER:', '/OUT:', '/MAP:'))]
    # FITTED link device (buildA): sh3.exe's .rsrc is read-only (0x40000040; its cvtres 7.10.3052 wrote it
    # so), the PSDK's cvtres 7.10.2240 marks it writable (0xc0000040).  /SECTION:.rsrc,R changes that one
    # header byte and nothing else (measured); build_sh3exe.py --rsrc-writable leaves it out.
    if '/SECTION:.rsrc,R' not in flags:
        flags.append('/SECTION:.rsrc,R')
    recipe = {
        'note': 'written by tools/build_sh3exe_record.py; replayed by tools/build_sh3exe.py (docs/BUILDING.md)',
        'members': members,
        'cmdline': list(L.CMDLINE),
        'libs': libs,
        'section_order': {m: list(v) for m, v in L.FULL_SECTION_ORDER.items()},
        'aliases': aliases,
        'link_flags': flags,
        'timestamp': '0x%08x' % L.TIMESTAMP,
        # the layout's recovered Rich entries (prod, build, count) and slot count: build_sh3exe.py's FITTED
        # post-link step writes the Rich block from them (numbers, not bytes of sh3.exe)
        'rich': {'entries': [list(e) for e in L.RICH_ENTRIES], 'reserved': L.RICH_RESERVED},
    }
    with open(os.path.join(out, 'recipe.json'), 'w', newline='\n') as f:
        json.dump(recipe, f, indent=1)
        f.write('\n')
    shutil.copyfile(os.path.join(linkdir, 'sh3.order'), os.path.join(out, 'sh3.order'))
    pull = json.load(open(os.path.join(linkdir, 'pull_refs.json')))
    with open(os.path.join(out, 'pull_refs.json'), 'w', newline='\n') as f:
        json.dump(pull, f, indent=0)
        f.write('\n')
    names = thunk_names(os.path.join(linkdir, 'thunks.obj'))
    chk = os.path.join(scratch, 'thunks.obj')
    fromsource_order.write_thunks(chk, names)
    if open(chk, 'rb').read() != open(os.path.join(linkdir, 'thunks.obj'), 'rb').read():
        raise SystemExit('thunks.obj is not write_thunks(names): not recorded')
    with open(os.path.join(out, 'thunks.txt'), 'w', newline='\n') as f:
        f.write(''.join(n + '\n' for n in names))
    shutil.rmtree(scratch, ignore_errors=True)
    print('recorded: %d members, %d libraries, %d aliases, %d order lines, %d thunks -> %s'
          % (len(members), len(libs), len(aliases), sum(1 for _ in open(os.path.join(out, 'sh3.order'))),
             len(names), out))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
