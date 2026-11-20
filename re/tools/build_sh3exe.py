r"""build_sh3exe.py OUT [--icon ICO | --no-icon] [--jobs N] [--keep-timestamp] [--no-rich] [--rsrc-writable]
                [--compare EXE]:
build sh3.exe from source, from the committed inputs only (docs/BUILDING.md).

Needs the toolchain (toolpaths.py: SH3_TOOLS, default E:\tools) and the source tree reachable as
SH3_UBI\silenthunter_root (default E:\ubi_projects; the original build path, which `__FILE__` strings of
some headers spell out: the junction / subst build.ps1 makes).  No original game file is read: the link
recipe is re/tools/data/sh3exe_build (tools/build_sh3exe_record.py wrote it from the project's from-source
link, docs/sh3exe-link.md "rdataA"):

 1. every TU of every member is compiled as sh3match.py compiles it (buildtus; objects in OUT\tus)
 2. the linked copies: the layout's section order (MisNet), static code COMDATs as externals, plain .rdata
    as COMDATs, the import pull-order references (fullarray.py --order --rdata-comdat --pull-refs: FITTED
    link devices, every byte of code and data is the compiled object's)
 3. one static library per member, each referencing the next member of its project library (link /lib)
 4. the import libraries from recipe data (implibdata.py), thunks.obj, the alias filler, the resources
    (SH3/sh3.rc; the icon is the game's art and comes from the user's own sh3.exe: --icon, or --no-icon)
 5. link 7.10 with /ORDER:@sh3.order (every function and data unit at sh3.exe's address) and
    /SECTION:.rsrc,R (sh3.exe's read-only .rsrc; the PSDK's cvtres marks it writable; --rsrc-writable
    leaves the flag out, which is the E:\SH3\build\fromsource2 build)
 6. post-link: the PE TimeDateStamp is set to sh3.exe's 0x42ae9b3e (link 7.10 always writes the current
    time; --keep-timestamp leaves it), and (FITTED, --no-rich leaves it out) the Rich block is written from
    the recipe's recovered entries (set_rich: link derives it from our inputs, which are not the original
    link's object list)

Writes OUT\sh3.exe (+ sh3.map, link.rsp, link.log) and prints its SHA-256.  --compare EXE prints the
differing bytes against another build (e.g. E:\SH3\build\fromsource2\sh3.exe) by header / section;
`build_sh3exe.py --diff A.exe B.exe` does only that.

Pipeline role: core, the public from-source build of sh3.exe.  --jobs N (default 2) compiles with N
processes (each `build_sh3exe.py --compile-one CPP`, an internal mode).  Environment: BUILDTUS_OUT
(default OUT\tus) and SH3MATCH_TMP (default OUT\tmp) are set if unset; SH3_TOOLS / SH3_VC71 / SH3_UBI
via toolpaths.py.  OUT\obj is deleted and recreated on every run.
"""
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402

DATA = os.path.join(HERE, 'data', 'sh3exe_build')


def log(msg):
    print(msg, flush=True)


def compile_all(recipe, jobs):
    """{member: object path}, compiling with up to `jobs` processes (buildtus.compile_one each)."""
    import buildtus
    src_root = buildtus.SRC
    cpps = {m['member']: os.path.join(src_root, *m['cpp'].split('/')) for m in recipe['members']}
    todo = [c for c in cpps.values() if not (os.path.exists(buildtus.obj_path(c)) and
                                              os.path.getsize(buildtus.obj_path(c)))]
    log('compile: %d TUs (%d already compiled in %s)' % (len(cpps), len(cpps) - len(todo), buildtus.OUT))
    failed = []
    if jobs <= 1:
        for k, c in enumerate(todo, 1):
            if not buildtus.compile_one(c):
                failed.append(c)
            if k % 20 == 0:
                log('  %d/%d' % (k, len(todo)))
    else:
        from concurrent.futures import ThreadPoolExecutor
        script = os.path.join(HERE, 'build_sh3exe.py')

        def one(c):
            p = subprocess.run([sys.executable, script, '--compile-one', c], capture_output=True, text=True)
            return c, p.returncode == 0, p.stdout + p.stderr
        with ThreadPoolExecutor(max_workers=jobs) as ex:
            for k, (c, ok, out) in enumerate(ex.map(one, todo), 1):
                if not ok:
                    failed.append(c)
                    sys.stderr.write(out)
                if k % 20 == 0:
                    log('  %d/%d' % (k, len(todo)))
    if failed:
        raise SystemExit('compile failed: %s' % ', '.join(os.path.relpath(c, src_root) for c in failed))
    return {m: buildtus.obj_path(c) for m, c in cpps.items()}


def linked_copy(member, obj, recipe, pull, objdir):
    """The object the link takes for `member` (fullarray.py's --order --rdata-comdat --pull-refs path)."""
    import fullarray
    path = obj
    names = recipe['section_order'].get(member)
    if names:
        import permsec
        data = open(obj, 'rb').read()
        perm = permsec.permute(data, names)
        bad = permsec.check(data, perm, names)
        if bad:
            raise SystemExit('section order %s: %s' % (member, '; '.join(bad[:5])))
        path = os.path.join(objdir, member + '.secorder.obj')
        with open(path, 'wb') as f:
            f.write(perm)
    path = fullarray.externalize_statics(path, member, objdir)
    path, _ = fullarray.comdat_plain_rdata(path, member, objdir)
    if pull.get(member):
        path = fullarray.pull_refs(path, member, pull[member], objdir)
    return path


def chain_symbols(recipe, paths):
    """fullarray.py's chain: member k of a project library references the first suitable external
    symbol member k+1 defines (defined by no member before it in the layout's piece order)."""
    import coff
    from coff import CoffObject
    defined_before = set()
    first = {}
    for m in [x['member'] for x in recipe['members']]:
        o = CoffObject.load(paths[m])
        sel = {sec.index: sec.comdat_sel for sec in o.sections if sec.is_comdat}
        cands = [s for s in o.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL
                 and sel.get(s.secnum, 1) == 1 and s.name not in defined_before]
        code = [s for s in cands if o.sections[s.secnum - 1].chars & 0x20]
        first[m] = (code or cands or [None])[0]
        if first[m] is None:
            any_ = [s for s in o.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL
                    and s.name not in defined_before]
            first[m] = any_[0] if any_ else None
        defined_before.update(s.name for s in o.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL)
    chain = {}
    for lib in recipe['libs']:
        mem = lib.get('members') or []
        for cur, nxt in zip(mem, mem[1:]):
            if first.get(nxt) is None:
                raise SystemExit('no chain symbol in %s' % nxt)
            chain[cur] = first[nxt].name
    return chain


def write_filler(path, aliases):
    """fullarray.py's filler for names no object defines: weak externals (ALIAS search) to the definition
    at the same sh3.exe address (alias-decisions.md)."""
    import coff
    from coff import CoffObject
    fo = CoffObject()
    targets = {}
    for nm, tgt, is_code in sorted(aliases):
        if tgt not in targets:
            targets[tgt] = fo.add_symbol(tgt, 0, 0, coff.SYM_CLASS_EXTERNAL, 0x20 if is_code else 0)
    weak = []
    for nm, tgt, is_code in sorted(aliases):
        w = fo.add_symbol(nm, 0, 0, 105, 0, bytes(18))
        weak.append((w, targets[tgt]))
    coff.comp_id_symbol(fo, 96, 3077)
    fo.assign_indices()
    for w, t in weak:
        w.aux = struct.pack('<II', t.index, 3) + bytes(10)
    fo.save(path)
    return path


def static_lib(objs, libp):
    """`link /lib` the objects into the library libp (one member library of step 3)."""
    vc = os.path.join(toolpaths.VC71, 'bin')
    rsp = libp + '.rsp'
    with open(rsp, 'w') as f:
        for o in objs:
            f.write('"%s"\n' % o)
    p = subprocess.run([os.path.join(vc, 'link.exe'), '/lib', '/nologo', '/out:' + libp, '@' + rsp],
                       capture_output=True, text=True, env=dict(os.environ, PATH=vc + os.pathsep + os.environ['PATH']))
    if p.returncode:
        raise SystemExit(p.stdout + p.stderr)
    return libp


def compile_rc(icon, objdir):
    """SH3/sh3.rc -> rc.exe -> cvtres (fullarray.compile_rc); without an icon a copy of sh3.rc without its
    ICON statement."""
    import fullarray
    import buildtus

    class L:
        SRC_SH3 = os.path.join(buildtus.SRC, 'silenthunter3', 'src', 'SH3')
    if icon:
        d = os.path.join(objdir, 'icon')
        os.makedirs(d, exist_ok=True)
        shutil.copyfile(icon, os.path.join(d, 'sh3.ico'))
        return fullarray.compile_rc(L, d, objdir)
    d = os.path.join(objdir, 'noicon')
    os.makedirs(d, exist_ok=True)
    src = open(os.path.join(L.SRC_SH3, 'sh3.rc'), 'rb').read()
    lines = [x for x in src.split(b'\n') if not x.lstrip().startswith(b'101 ICON')]
    with open(os.path.join(d, 'sh3.rc'), 'wb') as f:
        f.write(b'\n'.join(lines))
    L.SRC_SH3 = d
    return fullarray.compile_rc(L, d, objdir)


def _rol(v, n):
    n &= 31
    return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF


def rich_header(dos, entries, reserved):
    """DanS..Rich block for `entries` [(prod, build, count)] padded to `reserved` slots, keyed with
    link's checksum over the DOS stub and the entries (layouts/sh3exe.py rich_header, the relink's POST)."""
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


def set_rich(exe, rich):
    """FITTED post-link step (--no-rich leaves it out): the Rich block (between the DOS stub and the PE
    header) is rewritten from the recipe's entries, the layout's RICH_ENTRIES: link 7.10 derives it from the
    link's own inputs, and ours differ from the original link's (fewer cl objects by TU split, a generated
    thunks.obj without @comp.id, one import fewer loaded).  Only the Rich block (and e_lfanew, if the
    block's size changed) is written; the PE headers behind it are moved unchanged."""
    data = bytearray(open(exe, 'rb').read())
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', data, lfanew + 6)
    pe_hdr = bytes(data[lfanew:lfanew + 24 + opt + 40 * nsec])
    size_of_headers = struct.unpack_from('<I', data, lfanew + 24 + 60)[0]
    stub = bytes(data[:0x80]) + rich_header(data[:0x80], rich['entries'], rich['reserved'])
    hdr = bytearray(stub + pe_hdr)
    struct.pack_into('<I', hdr, 0x3c, len(stub))
    if len(hdr) > size_of_headers:
        raise SystemExit('the Rich block does not fit in the headers')
    data[:size_of_headers] = bytes(hdr) + b'\0' * (size_of_headers - len(hdr))
    with open(exe, 'wb') as f:
        f.write(data)


def set_timestamp(exe, ts):
    """Write the PE file header's TimeDateStamp in place."""
    data = bytearray(open(exe, 'rb').read())
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, ts)
    with open(exe, 'wb') as f:
        f.write(data)


def compare(a_path, b_path):
    """Differing bytes of two images by region (headers / section)."""
    a, b = open(a_path, 'rb').read(), open(b_path, 'rb').read()
    lfanew = struct.unpack_from('<I', a, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', a, lfanew + 6)
    secs = []
    for i in range(nsec):
        name, vs, va, rs, raw = struct.unpack_from('<8sIIII', a, lfanew + 24 + opt + 40 * i)
        secs.append((name.rstrip(b'\0').decode(), raw, rs))
    regions = {}
    for i in range(min(len(a), len(b))):
        if a[i] != b[i]:
            where = 'headers'
            for n, raw, rs in secs:
                if raw <= i < raw + rs:
                    where = n
            regions[where] = regions.get(where, 0) + 1
    if len(a) != len(b):
        regions['size'] = abs(len(a) - len(b))
    return regions


def main(argv):
    """Steps 1-6 of the module doc; also the --compile-one and --diff modes."""
    if argv and argv[0] == '--compile-one':
        import buildtus
        return 0 if buildtus.compile_one(argv[1]) else 1
    if argv and argv[0] == '--diff':                    # build_sh3exe.py --diff A.exe B.exe
        r = compare(argv[1], argv[2])
        print(', '.join('%s %d' % kv for kv in sorted(r.items())) or 'identical')
        return 0 if not r else 2
    if not argv or argv[0].startswith('-'):
        print(__doc__)
        return 1
    out = os.path.abspath(argv[0])
    jobs = int(argv[argv.index('--jobs') + 1]) if '--jobs' in argv else 2
    icon = os.path.abspath(argv[argv.index('--icon') + 1]) if '--icon' in argv else None
    if not icon and '--no-icon' not in argv:
        raise SystemExit('give --icon sh3.ico (tools/sh3_icon.py from your sh3.exe) or --no-icon')
    recipe = json.load(open(os.path.join(DATA, 'recipe.json')))
    pull = json.load(open(os.path.join(DATA, 'pull_refs.json')))
    os.makedirs(out, exist_ok=True)
    os.environ.setdefault('BUILDTUS_OUT', os.path.join(out, 'tus'))
    os.environ.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    objdir = os.path.join(out, 'obj')
    if os.path.isdir(objdir):
        shutil.rmtree(objdir)
    os.makedirs(objdir)
    ubi = os.path.join(toolpaths.UBI, 'silenthunter_root')
    if not os.path.isdir(ubi):
        raise SystemExit('%s does not exist: the source tree must be reachable there (build.ps1 makes the '
                         'junction / subst; docs/BUILDING.md)' % ubi)

    objs = compile_all(recipe, jobs)
    paths = {m: linked_copy(m, o, recipe, pull, objdir) for m, o in objs.items()}
    chain = chain_symbols(recipe, paths)
    import relink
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
                inputs.append(static_lib([built[m]], os.path.join(objdir, m + '.lib')))
        elif 'tool' in lib:
            inputs.append(os.path.join(toolpaths.TOOLS, *lib['tool'].split('/')))
        else:
            import implibdata
            spec = json.load(open(os.path.join(DATA, 'implib', lib['implib'] + '.json')))
            d = os.path.join(objdir, 'implib')
            os.makedirs(d, exist_ok=True)
            inputs.append(implibdata.make(spec, os.path.join(d, lib['file'])))
    inputs.append(write_filler(os.path.join(objdir, '_filler.obj'), recipe['aliases']))
    import fromsource_order
    thunks = os.path.join(objdir, 'thunks.obj')
    fromsource_order.write_thunks(thunks, [x.strip() for x in open(os.path.join(DATA, 'thunks.txt')) if x.strip()])
    if pull.get('thunks.obj'):
        import fullarray
        thunks = fullarray.pull_refs(thunks, 'thunks', pull['thunks.obj'], objdir)
    inputs.append(thunks)
    inputs.append(compile_rc(icon, objdir))
    exe = os.path.join(out, 'sh3.exe')
    flags = list(recipe['link_flags']) + ['/ORDER:@' + os.path.join(DATA, 'sh3.order')]
    if '--rsrc-writable' in argv:          # leave cvtres' writable .rsrc (what fromsource2 has)
        flags = [f for f in flags if f.upper() != '/SECTION:.RSRC,R']
    log('link: %d inputs' % len(inputs))
    rc, text = relink.run_link(inputs, exe, flags, out)
    with open(os.path.join(out, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
        f.write(text)
    errors = [x for x in text.splitlines() if ' error ' in x or 'fatal' in x]
    if rc or errors:
        for x in errors[:20]:
            print(x)
        raise SystemExit('link failed (rc %s), see %s' % (rc, os.path.join(out, 'link.log')))
    if '--no-rich' not in argv:
        set_rich(exe, recipe['rich'])
    if '--keep-timestamp' not in argv:
        set_timestamp(exe, int(recipe['timestamp'], 16))
    h = hashlib.sha256(open(exe, 'rb').read()).hexdigest()
    log('%s: %d bytes, SHA-256 %s' % (exe, os.path.getsize(exe), h))
    try:
        exp = json.load(open(os.path.join(DATA, 'expected.json')))
        want = exp['sha256_no_icon' if not icon else 'sha256']
        if '--keep-timestamp' in argv or '--rsrc-writable' in argv or '--no-rich' in argv:
            pass
        elif h == want:
            log('identical to the reference build (%s)' % exp['note'])
        else:
            log('differs from the reference build %s (expected if the sources changed since the recipe was '
                'recorded, or with another icon)' % want)
    except (OSError, ValueError, KeyError):
        pass
    if '--compare' in argv:
        other = argv[argv.index('--compare') + 1]
        r = compare(other, exe)
        log('compare with %s: %s' % (other, ', '.join('%s %d' % kv for kv in sorted(r.items())) or 'identical'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
