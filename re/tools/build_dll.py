r"""build_dll.py IMAGE OUT [--jobs N] [--audit] [--no-check] [--original DLL] [--keep-objs] [--implib-dir DIR ...]
             [--no-gwx-collision] [--json F]:
build one game DLL / plugin from source alone (the functional build, docs/dll-rebuild/DLL_OVERVIEW.md
"Build tooling"; Kernel.dll: KERNEL_ASSESSMENT.md section 4.2 / 8).  IMAGE is a recipe key of
dll_recipes.py (kernel, drawlib, sh3sim, ...; `--list` prints them).

Inputs: the committed sources, the toolchain and the SDK libraries only (toolpaths.py: SH3_TOOLS, default
E:\tools; SH3_UBI for the original build path the compiler must see).  No byte of any original image is
linked; the original is read (as data) only by the check step.

 1. compile: every TU of the recipe, /GL TUs (`gl_tus`) exactly as ltcgmatch.py compiles them (build.json
    `flags` + `ltcg_flags`), the others (`plain_tus`) with their build.json exactly as sh3match.py does,
    a precompiled header's /Yc TU first, then its /Yu users (`pch`); the recipe's `defines` are added to
    every TU (the functional-build switches the byte-level tools leave off).  --jobs N (default 2).
    A resource script (`rc`) goes through rc.exe and cvtres.exe.
 2. libraries: `dll:NAME` is the import library of OUR build of that game DLL: found in an --implib-dir
    (DIR\NAME.lib or DIR\<image>\NAME.lib, e.g. build_all_dlls.py's OUT), else that image is built first
    into OUT\deps\<image> (no check; reused while its .lib exists).  `implib:` libraries come from the
    committed name data (implibdata.py), `bink` from RAD's binkw32.dll export names; the rest are the
    toolkit's / SDKs' libraries as shipped (no hint patching: Q6).
 3. link 7.10: /DLL /OPT:REF /BASE:0x10000000 /NODEFAULTLIB (+ /LTCG for an image with /GL TUs, + the
    recipe's flags), the objects in the recipe's (= the layout's) order.  Exports come from
    __declspec(dllexport); link numbers them in name order, which gives the original's ordinals.  Free
    layout, no POST step (TimeDateStamp / Rich header as link writes them, QUESTIONS.md Q6).  Kernel only:
    the TEMPORARY (GWX-DLL compatibility) layout device `gwx_collision` (an int3 filler first in .text so
    sObject::Action ends in 0xe7e0, KERNEL_ASSESSMENT.md section 12; --no-gwx-collision: without it).
 4. unless --no-check: check_dll.py against the recipe's original (exports + ordinals, imports, exported
    vftables slot by slot, exported data, sections, base; allow-lists check_dll.ALLOWED_NEW_EXPORTS);
    Kernel's GWX layout also check_gwx_collision.py; --audit runs the recipe's audit tool (Kernel:
    kernel_audit.py) on the result.

An image the recipe marks `missing` (Sound.act's third-party libraries, Multiplayer.act's ubi.com SDK,
Intro.dll) is not built: its existing TUs are compiled, a trial link (/FORCE:UNRESOLVED, into
OUT\trial, never used) lists the names nothing defines, and the build fails with the recipe's list of what
is missing and those names (exit 3).  No blob is ever linked.

Writes OUT\<dll>, <stem>.map, <stem>.lib (import library for the other images), link.rsp, link.log,
check.json (+ build.json: the result summary); objects in OUT\obj (recreated every run; --keep-objs
reuses them).  Exit status: 0 = built, 0 unresolved, every check passed; 1 = a check failed; 2 = compile /
link failed; 3 = not buildable from source yet (recipe `missing`).

Library use: build(out, image, jobs, reuse, gwx, implib_dirs) -> (dll path, unresolved count, link rc);
check_built(image, dll, original) -> check_dll result.  build_kernel.py is this tool for IMAGE kernel.
Pipeline role: core, the functional from-source builds of the game DLLs (build_all_dlls.py runs every one).
Environment: SH3MATCH_TMP (default OUT\tmp) is set if unset; SH3_TOOLS / SH3_VC71 / SH3_UBI / SH3_ROOT via
toolpaths.py.
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402
import dll_recipes  # noqa: E402
from dll_recipes import RECIPES, SRC3, DXSDK_LIB, PSDK_LIB  # noqa: E402,F401

UNRESOLVED = re.compile(r'(LNK2001|LNK2019)')
UNRESOLVED_NAME = re.compile(r'unresolved external symbol (?:"[^"]*" \((\S+)\)|(\S+))')
IMPLIB_DATA = os.path.join(HERE, 'data', 'sh3exe_build', 'implib')
BINK_DLL = os.path.join(toolpaths.VANILLA, 'steam', 'binkw32.dll')     # RAD's DLL (third party), names only


class NotBuildable(Exception):
    """The recipe lists what is missing (`missing`); .missing / .unresolved carry the details."""

    def __init__(self, image, missing, unresolved):
        Exception.__init__(self, '%s is not buildable from source yet' % image)
        self.missing, self.unresolved = list(missing), list(unresolved)


def log(msg):
    print(msg, flush=True)


# --------------------------------------------------------------------------- compile
def compile_one(cpp, out_obj, gl, defines=(), pch=None, pch_file=None):
    """One TU: /GL as ltcgmatch compiles it, or the project's flags as they stand (sh3match); `defines`
    (the recipe's functional-build switches and the entry's own) are added to the project's; `pch`
    'create' / 'use' with (header, pch_file) adds /Yc / /Yu as the layouts do."""
    import sh3match
    if gl:
        import ltcgmatch
        ltcgmatch.compile_gl(cpp, out_obj, defines)
    else:
        proj_dir, cfg = sh3match.find_build_json(cpp)
        cfg = dict(cfg)
        if defines:
            cfg['defines'] = list(cfg.get('defines') or []) + list(defines)
        if pch:
            mode, header = pch
            cfg['flags'] = cfg.get('flags', sh3match.DEFAULT_FLAGS) + ' %s%s /Fp%s' % (
                '/Yc' if mode == 'create' else '/Yu', header, pch_file)
        sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    return out_obj


def compile_all(recipe, objdir, jobs, reuse=False):
    """[object path] in link order (PCH creators compiled first, then the rest, `jobs` at a time)."""
    entries = dll_recipes.tu_entries(recipe)
    # a build.json include `tp:<package>/<folder>` (third_party.py's derived files, e.g. Sound's LAME mpglib
    # excerpts): the package must verify first, else a clear error instead of a missing-header compile error
    import sh3match
    tp_pkgs = set()
    for e, gl in entries:
        for inc in sh3match.find_build_json(os.path.join(recipe['project'], e['cpp']))[1].get('includes', []):
            if inc.startswith('tp:'):
                tp_pkgs.add(inc[3:].split('/', 1)[0])
    if tp_pkgs:
        import third_party
        bad = third_party.verify(sorted(tp_pkgs))
        if bad:
            raise RuntimeError('third-party sources do not verify (%s): %s; run re\\tools\\third_party.py extract'
                               % (third_party.root_dir(), '; '.join('%s: %s' % b for b in bad[:5])))
    stem = os.path.splitext(recipe['dll'])[0]
    pch_file = os.path.join(objdir, stem + '.pch')
    objs, first, rest = [], [], []
    for e, gl in entries:
        cpp = os.path.join(recipe['project'], e['cpp'])
        obj = os.path.join(objdir, e['obj'] + '.obj')
        objs.append(obj)
        if reuse and os.path.exists(obj) and os.path.getsize(obj):
            continue
        item = (cpp, obj, gl, list(recipe.get('defines', ())) + list(e['defines']),
                (e['pch'], e['header']) if e['pch'] else None)
        (first if e['pch'] == 'create' else rest).append(item)
    if reuse and any(e['pch'] == 'use' for e, gl in entries) and not os.path.exists(pch_file):
        # a /Yu user to recompile needs the .pch: compile its creator again too
        for e, gl in entries:
            if e['pch'] == 'create' and not any(x[1].endswith(e['obj'] + '.obj') for x in first):
                first.append((os.path.join(recipe['project'], e['cpp']), os.path.join(objdir, e['obj'] + '.obj'),
                              gl, list(recipe.get('defines', ())) + list(e['defines']), ('create', e['header'])))
    log('compile: %d TUs (%d reused), %d job(s)' % (len(objs), len(objs) - len(first) - len(rest), jobs))
    t0 = time.time()

    def one(item):
        cpp, obj, gl, defines, pch = item
        try:
            compile_one(cpp, obj, gl, defines, pch, pch_file)
            return cpp, None
        except BaseException as e:      # sh3match raises SystemExit on a compile error
            return cpp, str(e) or e.__class__.__name__
    results = [one(x) for x in first]
    if jobs <= 1 or len(rest) <= 1:
        results += [one(x) for x in rest]
    else:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=jobs) as ex:
            results += list(ex.map(one, rest))
    failed = ['%s (%s)' % (os.path.relpath(cpp, recipe['project']), err) for cpp, err in results if err]
    if failed:
        raise RuntimeError('compile failed: ' + '; '.join(failed))
    log('  compiled in %.0f s' % (time.time() - t0))
    if recipe.get('rc'):
        objs.append(compile_rc(os.path.join(recipe['project'], recipe['rc']), objdir))
    return objs


def compile_rc(rc, objdir):
    """rc.exe + cvtres.exe -> a COFF resource object (no @comp.id patch: Q6)."""
    import sh3match
    base = os.path.join(objdir, os.path.splitext(os.path.basename(rc))[0])
    env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES))
    for cmd in ([toolpaths.RC, '/l', '0x409', '/d', 'NDEBUG', '/fo', base + '.res', os.path.basename(rc)],
                [toolpaths.CVTRES, '/nologo', '/machine:ix86', '/out:' + base + '_res.obj', base + '.res']):
        r = subprocess.run(cmd, cwd=os.path.dirname(rc), env=env, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('resource compile failed: %s' % (r.stdout + r.stderr))
    return base + '_res.obj'


# --------------------------------------------------------------------------- libraries
def find_implib(dll, dirs):
    """DIR\\<stem>.lib or DIR\\<image>\\<stem>.lib of our build of `dll` in one of `dirs`, or None."""
    stem = os.path.splitext(dll)[0] + '.lib'
    key = dll_recipes.by_dll(dll)
    for d in dirs:
        for p in (os.path.join(d, stem), os.path.join(d, key or '', stem)):
            if os.path.isfile(p):
                return p
    return None


def resolve_lib(token, ctx):
    """The path of one recipe library token (dll_recipes docstring)."""
    if os.path.isabs(token):
        return token
    kind, _, name = token.partition(':')
    if kind == 'dll':
        p = find_implib(name, ctx['implib_dirs'])
        if p:
            return p
        key = dll_recipes.by_dll(name)
        dep_out = os.path.join(ctx['deps_root'], key)
        log('  dependency %s: building our %s into %s' % (key, name, dep_out))
        dll, n_unres, rc = build(dep_out, key, ctx['jobs'], gwx=False, implib_dirs=ctx['implib_dirs'],
                                 deps_root=ctx['deps_root'])
        lib = os.path.splitext(dll)[0] + '.lib'
        if rc or n_unres or not os.path.exists(lib):
            raise RuntimeError('dependency %s failed (link rc %d, %d unresolved)' % (key, rc, n_unres))
        return lib
    if kind == 'implib':
        out = os.path.join(ctx['libdir'], name + '.lib')
        if not os.path.exists(out):
            import implibdata
            spec = json.load(open(os.path.join(IMPLIB_DATA, name + '.json')))
            implibdata.make(spec, out)
        return out
    if kind == 'tp':
        # a public third-party library compiled from its verified release sources (third_party.py manifest)
        out = os.path.join(ctx['libdir'], name + '.lib')
        if not os.path.exists(out):
            import third_party
            third_party.build_lib(name, os.path.join(ctx['libdir'], 'tp_' + name), out, log=log)
        return out
    if kind == 'bink':
        out = os.path.join(ctx['libdir'], 'binkw32.lib')
        if not os.path.exists(out):
            import mt_implib
            # RAD's DLL from the game folder (next to the original), else this machine's vanilla copy
            cands = [os.path.join(ctx.get('original_dir') or '', 'binkw32.dll'), BINK_DLL]
            bink = next((c for c in cands if os.path.isfile(c)), None)
            if not bink and os.path.isfile(os.path.join(HERE, 'data', 'binkw32_exports.json')):
                # no binkw32.dll at hand (a build without the game folder): its export names, committed as data
                names = json.load(open(os.path.join(HERE, 'data', 'binkw32_exports.json')))['exports']
                mt_implib.build(out, 'binkw32.dll', hint_images=(), exports=[tuple(x) for x in names])
                return out
            if not bink:
                raise RuntimeError('binkw32.lib needs RAD\'s binkw32.dll (its export names): put it next to the '
                                   'original (--original <game folder>\\movietex.act)')
            mt_implib.build(out, bink, hint_images=())
        return out
    base = {'vc7': toolpaths.VC7LIB, 'vc71': os.path.join(toolpaths.VC71, 'lib'), 'psdk': PSDK_LIB,
            'dx': DXSDK_LIB}.get(kind)
    if base is None:
        raise RuntimeError('unknown library token %r' % token)
    return os.path.join(base, name)


# --------------------------------------------------------------------------- link
def link_flags(recipe, dll, extra=()):
    flags = ['/nologo', '/DLL', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB']
    if recipe.get('gl_tus'):
        flags.append('/LTCG')
    else:
        flags.append('/SUBSYSTEM:WINDOWS')
    flags += ['/OPT:REF', '/BASE:0x%08X' % recipe['base'], '/IMPLIB:' + os.path.splitext(dll)[0] + '.lib']
    return flags + list(recipe.get('flags', [])) + list(extra)


def link(recipe, objs, out_dir, extra=(), libs=None, dll_name=None):
    """Run link 7.10; returns (rc, log text, dll path).  `libs`: resolved library paths (default: the
    recipe's `libs`, which must then be paths, as Kernel's are)."""
    import relink
    dll = os.path.join(out_dir, dll_name or recipe['dll'])
    libs = list(recipe['libs']) if libs is None else list(libs)
    for lib in libs:
        if not os.path.exists(lib):
            raise RuntimeError('library missing: %s' % lib)
    extra = list(extra)
    if recipe.get('def_name'):
        deff = os.path.join(out_dir, os.path.splitext(recipe['dll'])[0] + '.def')
        with open(deff, 'w') as f:
            f.write('LIBRARY "%s"\n' % recipe['dll'])
        extra.append('/DEF:' + deff)
    rc, text = relink.run_link(objs + libs, dll, link_flags(recipe, dll, extra), out_dir)
    with open(os.path.join(out_dir, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
        f.write(text)
    return rc, text, dll


def unresolved_names(text):
    out = []
    for ln in text.splitlines():
        if UNRESOLVED.search(ln):
            m = UNRESOLVED_NAME.search(ln)
            if m:
                n = m.group(1) or m.group(2)
                if n not in out:
                    out.append(n)
    return out


PAD_SYMBOL = '_GwxCollisionPad'


def write_pad_obj(path, size):
    """TEMPORARY (GWX-DLL compatibility): a COFF object with one COMDAT .text section of `size` int3 bytes
    (16-byte aligned) defining the code symbol PAD_SYMBOL, which nothing calls.  The link keeps it with
    /INCLUDE and puts it at the start of .text with /ORDER (link places native code after the LTCG code
    otherwise), so every function behind it moves by `size`.  Written by the build, not compiled."""
    raw = b'\xcc' * size
    name = PAD_SYMBOL.encode() + b'\0'
    sym_off = 20 + 40 + size
    hdr = struct.pack('<HHIIIHH', 0x14c, 1, 0, sym_off, 3, 0, 0)
    # CODE | LNK_COMDAT | ALIGN_16BYTES | EXECUTE | READ
    sec = struct.pack('<8sIIIIIIHHI', b'.text', 0, 0, size, 60, 0, 0, 0, 0, 0x60501020)
    sym = struct.pack('<8sIhHBB', b'.text', 0, 1, 0, 3, 1)
    aux = struct.pack('<IHHIHB3s', size, 0, 0, 0, 0, 1, b'')          # selection 1 = NODUPLICATES
    ext = struct.pack('<IIIhHBB', 0, 4, 0, 1, 0x20, 2, 0)              # name at string offset 4, EXTERNAL
    with open(path, 'wb') as f:
        f.write(hdr + sec + raw + sym + aux + ext + struct.pack('<I', 4 + len(name)) + name)


def map_address(map_path, symbol):
    """The Rva+Base of a public symbol in a link map, or None."""
    with open(map_path, encoding='latin1') as f:
        for ln in f:
            p = ln.split()
            if len(p) >= 3 and p[1] == symbol:
                return int(p[2], 16)
    return None


def gwx_layout(recipe, objs, out, objdir, scan_max=0x1000, libs=None):
    """TEMPORARY (GWX-DLL compatibility): place the recipe's `gwx_collision` function at an address whose
    low 16 bits are `low16`.  Tries, in order: the free layout; the filler (an int3 COMDAT put first in
    .text by /ORDER) of 0x10, 0x20, ... scan_max bytes, the smallest that lands; else the filler and the
    function itself both by /ORDER (the function then sits at .text + filler: exact, but a filler of up
    to 64 KB).  The filler's effect is not a plain shift: with /ORDER link also orders the other COMDATs
    (ICF survivors, inline copies) somewhat differently, by the filler's size; the code of every function
    is unchanged (KERNEL_ASSESSMENT.md section 12.3).  Deterministic for given inputs.
    Returns (rc, link text, dll, filler size, layout name)."""
    g = recipe['gwx_collision']
    pad_obj = os.path.join(objdir, g['pad'])
    order = os.path.join(out, 'gwx_order.txt')

    def attempt(pad, with_fn=False):
        if not pad:
            rc, text, dll = link(recipe, objs, out, libs=libs)
        else:
            write_pad_obj(pad_obj, pad)
            with open(order, 'w') as f:
                f.write(PAD_SYMBOL[1:] + '\n')       # /ORDER names take the C name (link adds the '_')
                if with_fn:
                    f.write(g['symbol'] + '\n')
            rc, text, dll = link(recipe, [pad_obj] + objs, out, ['/INCLUDE:' + PAD_SYMBOL, '/ORDER:@' + order],
                                 libs=libs)
        addr = map_address(os.path.splitext(dll)[0] + '.map', g['symbol']) if not rc else None
        if not rc and addr is None:
            raise RuntimeError('gwx layout: %s not in the map' % g['symbol'])
        return rc, text, dll, addr

    rc, text, dll, addr = attempt(0)
    if rc or addr & 0xffff == g['low16']:
        return rc, text, dll, 0, 'free'
    log('  gwx layout: %s at 0x%08x in the free layout; scanning fillers' % (g['symbol'], addr))
    for pad in range(0x10, scan_max + 1, 0x10):
        rc, text, dll, addr = attempt(pad)
        if rc or addr & 0xffff == g['low16']:
            return rc, text, dll, pad, 'filler'
    text_start = recipe['base'] + 0x1000
    pad = (g['low16'] - text_start) & 0xffff
    log('  gwx layout: no filler up to %#x lands; ordering the function behind a %#x filler' % (scan_max, pad))
    rc, text, dll, addr = attempt(pad, True)
    if rc or addr & 0xffff == g['low16']:
        return rc, text, dll, pad, 'filler+order'
    raise RuntimeError('gwx layout: %s at 0x%08x, not at 0x....%04x' % (g['symbol'], addr, g['low16']))


# --------------------------------------------------------------------------- build
def build(out, recipe_name='kernel', jobs=2, reuse=False, gwx=True, implib_dirs=(), deps_root=None,
          original=None):
    """Compile and link; returns (dll path, number of unresolved symbols, link rc).  gwx: the TEMPORARY
    GWX-compatibility layout of the recipe (`gwx_collision`), else the free layout.  Raises NotBuildable
    for a recipe with `missing` (after the trial link), RuntimeError on a compile / dependency failure."""
    recipe = RECIPES[recipe_name]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    os.environ.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    objdir = os.path.join(out, 'obj')
    if not reuse and os.path.isdir(objdir):
        shutil.rmtree(objdir)
    os.makedirs(objdir, exist_ok=True)
    libdir = os.path.join(out, 'lib')
    os.makedirs(libdir, exist_ok=True)
    deps_root = deps_root or os.path.join(out, 'deps')
    ctx = {'implib_dirs': [os.path.abspath(d) for d in implib_dirs] + [deps_root], 'deps_root': deps_root, 'jobs': jobs,
           'libdir': libdir, 'original_dir': os.path.dirname(os.path.abspath(original or recipe['original']))}
    libs = [resolve_lib(t, ctx) for t in recipe['libs']]
    if recipe.get('missing'):
        return _trial(recipe_name, recipe, out, objdir, jobs, reuse, libs)
    objs = compile_all(recipe, objdir, max(1, jobs), reuse)
    log('link: %d objects + %d libraries' % (len(objs), len(libs)))
    if gwx and recipe.get('gwx_collision'):
        rc, text, dll, pad, how = gwx_layout(recipe, objs, out, objdir, libs=libs)
        log('  gwx layout (%s): filler %#x bytes at the start of .text, %s at 0x%08x'
            % (how, pad, recipe['gwx_collision']['symbol'],
               map_address(os.path.splitext(dll)[0] + '.map', recipe['gwx_collision']['symbol']) or 0))
    else:
        rc, text, dll = link(recipe, objs, out, libs=libs)
    unres = [ln for ln in text.splitlines() if UNRESOLVED.search(ln)]
    for ln in unres[:20]:
        log('  ' + ln.strip())
    if rc:
        sys.stderr.write(text[-4000:])
    log('  link rc %d, %d unresolved' % (rc, len(unres)))
    return dll, len(unres), rc


def _trial(name, recipe, out, objdir, jobs, reuse, libs):
    """A recipe with `missing`: compile what exists, link /FORCE:UNRESOLVED into OUT\\trial (never used)
    and raise NotBuildable with the recipe's list and the names nothing defines."""
    unresolved = []
    if dll_recipes.tu_entries(recipe):
        try:
            objs = compile_all(recipe, objdir, max(1, jobs), reuse)
        except RuntimeError as e:
            raise NotBuildable(name, list(recipe['missing']) + ['(the existing TUs do not compile: %s)' % e], [])
        trial = os.path.join(out, 'trial')
        os.makedirs(trial, exist_ok=True)
        rc, text, dll = link(recipe, objs, trial, ['/FORCE:UNRESOLVED'], libs=libs)
        unresolved = unresolved_names(text)
        # the trial image is not a build: remove it so nothing can pick it up
        for ext in ('.dll', '.act', '.lib', '.exp'):
            p = os.path.splitext(dll)[0] + ext
            if os.path.exists(p):
                os.remove(p)
    raise NotBuildable(name, recipe['missing'], unresolved)


def check_built(image, dll, original=None):
    """check_dll.py of our build against the recipe's original (+ Kernel's GWX layout check)."""
    import check_dll
    recipe = RECIPES[image]
    orig = original or recipe['original']
    res = check_dll.check(orig, dll, os.path.splitext(dll)[0] + '.map', image=recipe['image'])
    return res


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('image', nargs='?', help='recipe key (dll_recipes.py)')
    ap.add_argument('out', nargs='?')
    ap.add_argument('--list', action='store_true', help='print the recipes and exit')
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--audit', action='store_true', help='also run the recipe\'s logic audit on the result')
    ap.add_argument('--no-check', action='store_true', help='build only, no comparison with the original')
    ap.add_argument('--original', help='the original DLL to check against (default: the recipe\'s)')
    ap.add_argument('--keep-objs', action='store_true', help='keep AND REUSE the objects already in OUT\\obj (any non-empty .obj is reused; the sources are '
                         'NOT checked, so build into a fresh OUT after a source change)')
    ap.add_argument('--implib-dir', action='append', default=[],
                    help='directory with our builds\' import libraries (DIR\\X.lib or DIR\\<image>\\X.lib)')
    ap.add_argument('--no-gwx-collision', action='store_true',
                    help='TEMPORARY (GWX-DLL compatibility) switch: no layout filler for GWX\'s SH3Collisions '
                         'collision-damage fix (free layout; the fix then does not apply)')
    ap.add_argument('--stability', action='store_true',
                    help='stage 2: compile with STAB_ENABLED (the category A fixes of Stability/Stability.h, '
                         'switched by communitypatches.ini [Stability] Enabled); without it the original code')
    ap.add_argument('--json', help='write the build + check summary here (default OUT\\build.json)')
    # since 2026-11-27 (native only, docs/stability/WRITING_FIXES.md): the free layout and the stage-2 fixes are
    # the defaults; --gwx-collision / --no-stability give the v1.3 behaviour
    ap.add_argument('--gwx-collision', action='store_true', help='v1.3: the TEMPORARY GWX collision layout')
    ap.add_argument('--no-stability', action='store_true', help='without STAB_ENABLED (the original code)')
    a = ap.parse_args(argv)
    a.no_gwx_collision = not a.gwx_collision
    a.stability = not a.no_stability
    if a.list:
        for k in RECIPES:
            r = RECIPES[k]
            log('%-16s %-20s %s' % (k, r['dll'], 'MISSING: %d item(s)' % len(r['missing']) if r.get('missing')
                                    else '%d TUs%s' % (len(dll_recipes.tu_entries(r)),
                                                       ', /LTCG' if r.get('gl_tus') else '')))
        return 0
    if not a.image or not a.out:
        ap.error('IMAGE and OUT are required')
    if a.image not in RECIPES:
        ap.error('unknown image %s (one of %s)' % (a.image, ', '.join(sorted(RECIPES))))
    if a.stability:
        # every recipe, not only the image: a dependency built here (its import library) compiles the same
        # sources, which may call StabOn() directly since the rules were relaxed (2026-11-27)
        for k in list(RECIPES):
            RECIPES[k] = dict(RECIPES[k], defines=list(RECIPES[k].get('defines') or []) + ['STAB_ENABLED'])
    recipe = RECIPES[a.image]
    gwx = bool(recipe.get('gwx_collision')) and not a.no_gwx_collision
    summary = {'image': a.image, 'dll': recipe['dll'], 'built': False, 'check': None, 'missing': None,
               'stability': bool(a.stability)}
    out = os.path.abspath(a.out)
    jpath = a.json or os.path.join(out, 'build.json')

    def write_summary():
        os.makedirs(os.path.dirname(jpath), exist_ok=True)
        with open(jpath, 'w') as f:
            json.dump(summary, f, indent=1)
    try:
        dll, n_unres, rc = build(a.out, a.image, a.jobs, a.keep_objs, gwx, a.implib_dir, original=a.original)
    except NotBuildable as e:
        log('NOT BUILDABLE FROM SOURCE YET: %s (%s)' % (recipe['dll'], a.image))
        for m in e.missing:
            log('  missing: ' + m)
        if e.unresolved:
            log('  the trial link leaves %d name(s) undefined:' % len(e.unresolved))
            for n in e.unresolved[:60]:
                log('    ' + n)
            if len(e.unresolved) > 60:
                log('    ... %d more' % (len(e.unresolved) - 60))
        summary.update(missing=e.missing, unresolved=e.unresolved)
        write_summary()
        return 3
    except RuntimeError as e:
        log(str(e))
        summary['error'] = str(e)
        write_summary()
        return 2
    summary.update(link_rc=rc, unresolved=n_unres)
    if rc or n_unres or not os.path.exists(dll):
        write_summary()
        return 2
    summary['built'] = True
    log('built %s' % dll)
    status = 0
    if not a.no_check:
        import check_dll
        orig = a.original or recipe['original']
        res = check_built(a.image, dll, orig)
        check_dll.print_result(res)
        if gwx:
            # TEMPORARY (GWX-DLL compatibility): the return address and frames GWX's SH3Collisions relies on
            import check_gwx_collision
            g = check_gwx_collision.check(orig, dll, os.path.splitext(dll)[0] + '.map')
            check_gwx_collision.print_result(g)
            res['gwx_collision'] = g
            res['failures'] = list(res['failures']) + ['gwx_collision: ' + x for x in g['failures']]
        with open(os.path.join(os.path.dirname(dll), 'check.json'), 'w') as f:
            json.dump(res, f, indent=1)
        summary['check'] = 'PASS' if not res['failures'] else 'FAIL'
        summary['failures'] = res['failures']
        summary['counts'] = res['counts']
        if res['failures']:
            status = 1
    if a.audit and recipe.get('audit'):
        log('audit: %s' % os.path.basename(recipe['audit']))
        r = subprocess.run([sys.executable, recipe['audit'], dll])
        if r.returncode:
            log('  audit exit %d' % r.returncode)
    write_summary()
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
