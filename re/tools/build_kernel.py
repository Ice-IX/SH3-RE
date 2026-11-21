r"""build_kernel.py OUT [--jobs N] [--audit] [--no-check] [--original DLL] [--keep-objs] [--no-gwx-collision]:
build Kernel.dll from source alone (functional build; docs/dll-rebuild/KERNEL_ASSESSMENT.md section 4.2).

Inputs: the committed sources, the toolchain and the SDK libraries only (toolpaths.py: SH3_TOOLS, default
E:\tools; SH3_UBI for the original build path the compiler must see, as for every other build tool).  No
byte of the original DLL is used; the original is read only by the check step.

 1. the ten game TUs are compiled exactly as ltcgmatch.py compiles them (the project's build.json `flags`
    + `ltcg_flags` = /GL, defines, the DirectX 9.0a SDK include path); cServer/cServer.cpp with its own
    build.json as it stands (non-/GL, /Gy), ActionOrder.cpp and MultiSample.cpp with Kernel/build.json's
    flags (non-/GL).  The recipe's `defines` (KERNEL_K1_ACTION_ORDER, KERNEL_MSAA) are added to every TU:
    the functional build's
    switches, which the byte-level tools leave off.  --jobs N (default 2) compiles N at once.
 2. link 7.10: /DLL /LTCG /OPT:REF /OPT:ICF /BASE:0x10000000 /NODEFAULTLIB, the objects in the original's
    TU order, then the libraries the original linked: the SDK's d3d9.lib and d3dx9.lib (the original's
    static D3DX is that library), the VC7.1 msvcrt.lib / oldnames.lib (-> MSVCR71.dll, the default
    _DllMainCRTStartup) and the PSDK kernel32/user32/gdi32/advapi32/wsock32/uuid.  The exports come from
    `__declspec(dllexport)` in Kernel.h (KERNEL_EXPORTS), no .def; link numbers them in name order, which
    gives the original's ordinals.  Free layout (user decision 2026-11-20, QUESTIONS.md Q4) except one
    TEMPORARY (GWX-DLL compatibility) device, on by default since 2026-11-21 (Q4): an int3 filler put
    first in .text by /ORDER, its size the smallest that puts sObject::Action at an address ending in
    0xe7e0, so the return address GWX's patched SH3Collisions.act tests (0x....e8a0) is the original's
    (recipe `gwx_collision`, KERNEL_ASSESSMENT.md section 12; --no-gwx-collision: without it).  Remove
    when our own SH3Collisions applies CollisionDamageFactor in ColisionableObject::HitDamage.
    No POST step (TimeDateStamp / Rich header as link writes them, Q6).
 3. unless --no-check: check_dll.py against the original (exports + ordinals, imports, exported vftables
    slot by slot, exported data contents, sections, base; the deliberate new exports of the image's
    allow-list, check_dll.ALLOWED_NEW_EXPORTS, are accepted); with the GWX layout also
    check_gwx_collision.py (the return address, sObject::Action's code and call depths); --audit also runs
    kernel_audit.py (the logic fingerprints of the DIFF functions) on the result.

Writes OUT\Kernel.dll, Kernel.map, Kernel.lib (import library for the other projects), link.rsp,
link.log, check.json; objects in OUT\obj (recreated every run; --keep-objs reuses existing ones).
Exit status: 0 = built, 0 unresolved, every check passed; 1 = a check failed; 2 = compile/link failed.

The image-specific part is the RECIPES entry (TUs, plain TUs, libraries, base, original): a later /LTCG
image (SH3Sim.act, QUESTIONS.md Q11) is one more recipe (`--recipe NAME`).
Pipeline role: core, the functional from-source build of Kernel.dll.  Environment: SH3MATCH_TMP
(default OUT\tmp) is set if unset; SH3_TOOLS / SH3_VC71 / SH3_UBI / SH3_ROOT via toolpaths.py.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402

SRC3 = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src')
DXSDK_LIB = os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Lib')     # DirectX 9.0a SDK (read-only)
PSDK_LIB = os.path.join(toolpaths.PSDK, 'Lib')


def _original(*cands):
    for c in cands:
        if os.path.exists(c):
            return c
    return cands[0]


RECIPES = {
    'kernel': {
        'dll': 'Kernel.dll',
        'image': 'kernel',                     # re/progress/<image> (names of the original's functions)
        'project': os.path.join(SRC3, 'Kernel'),
        # the original's object (= link) order (re/layouts/kernel.py TUS)
        'gl_tus': ['Kernel.cpp', 'UserInput.cpp', 'Lights.cpp', 'Load.cpp', 'Math.cpp', 'Object.cpp',
                   'OTLENG_dx.CPP', 'Runtime.cpp', 'TEXMGR_dx.CPP', 'tga.cpp'],
        'plain_tus': [os.path.join('cServer', 'cServer.cpp'), 'ActionOrder.cpp', 'MultiSample.cpp'],
        # functional-build switches, defined for every TU of this build only (ltcgmatch and the hybrid
        # relink compile without them): KERNEL_K1_ACTION_ORDER = sTransform3DController::Action calls
        # ActionOrder.cpp (the original's summation order; Kernel.cpp, KERNEL_ASSESSMENT.md section 9);
        # KERNEL_MSAA = the multisample-antialiasing hooks of KernelImpl_D3D.h, implemented by the plain
        # object MultiSample.cpp, which adds the two exports SetMultiSampling / GetMultiSampling
        # (check_dll.py ALLOWED_NEW_EXPORTS; KERNEL_ASSESSMENT.md section 11)
        'defines': ['KERNEL_K1_ACTION_ORDER', 'KERNEL_MSAA'],
        'libs': [os.path.join(DXSDK_LIB, 'd3d9.lib'), os.path.join(DXSDK_LIB, 'd3dx9.lib'),
                 os.path.join(toolpaths.VC7LIB, 'msvcrt.lib'), os.path.join(toolpaths.VC7LIB, 'oldnames.lib'),
                 os.path.join(toolpaths.VC71, 'lib', 'kernel32.lib')] +
                [os.path.join(PSDK_LIB, n) for n in ('User32.Lib', 'Gdi32.Lib', 'AdvAPI32.Lib',
                                                    'WSock32.Lib', 'Uuid.Lib')],
        'base': 0x10000000,
        'flags': ['/OPT:ICF'],
        'original': _original(os.path.join(toolpaths.VANILLA, 'steam', 'Kernel.dll'),
                              os.path.join(toolpaths.GWX, 'Kernel.dll')),
        'audit': os.path.join(HERE, 'kernel_audit.py'),
        # TEMPORARY (GWX-DLL compatibility): remove when our own SH3Collisions applies CollisionDamageFactor
        # in ColisionableObject::HitDamage.  GWX's SH3Collisions.act (H.sie "Collision Damages Fix") scales
        # collision damage only when a stack slot holds a return address ending in 0xe8a0: the one
        # sObject::Action (MATCH) leaves when it calls a child (+0xc0 into the function; original 0x1000e8a0).
        # A filler object of int3 bytes linked before Object.obj moves the function to an address ending in
        # 0xe7e0 (mod 0x10000); its size is measured from a first link.  --no-gwx-collision: no filler (free
        # layout).  Checked by check_gwx_collision.py (KERNEL_ASSESSMENT.md section 12).
        'gwx_collision': {'symbol': '?Action@sObject@@UAEXM@Z', 'low16': 0xe7e0,
                          'pad': 'GwxCollisionPad.obj'},
    },
}

UNRESOLVED = re.compile(r'(LNK2001|LNK2019)')


def log(msg):
    print(msg, flush=True)


def compile_one(cpp, out_obj, gl, defines=()):
    """One TU: /GL as ltcgmatch compiles it, or the project's flags as they stand (sh3match); `defines`
    (the recipe's functional-build switches) are added to the project's."""
    import sh3match
    if gl:
        import ltcgmatch
        ltcgmatch.compile_gl(cpp, out_obj, defines)
    else:
        proj_dir, cfg = sh3match.find_build_json(cpp)
        if defines:
            cfg = dict(cfg)
            cfg['defines'] = list(cfg.get('defines') or []) + list(defines)
        sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    return out_obj


def compile_all(recipe, objdir, jobs, reuse=False):
    """[object path] in link order."""
    todo = []
    objs = []
    for rel, gl in [(t, True) for t in recipe['gl_tus']] + [(t, False) for t in recipe['plain_tus']]:
        cpp = os.path.join(recipe['project'], rel)
        obj = os.path.join(objdir, os.path.splitext(os.path.basename(rel))[0] + '.obj')
        objs.append(obj)
        if not (reuse and os.path.exists(obj) and os.path.getsize(obj)):
            todo.append((cpp, obj, gl))
    log('compile: %d TUs (%d reused), %d job(s)' % (len(objs), len(objs) - len(todo), jobs))
    failed = []
    t0 = time.time()

    def one(item):
        cpp, obj, gl = item
        try:
            compile_one(cpp, obj, gl, recipe.get('defines', ()))
            return cpp, None
        except BaseException as e:      # sh3match raises SystemExit on a compile error
            return cpp, str(e) or e.__class__.__name__
    if jobs <= 1:
        results = [one(x) for x in todo]
    else:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=jobs) as ex:
            results = list(ex.map(one, todo))
    for cpp, err in results:
        if err:
            failed.append('%s (%s)' % (os.path.relpath(cpp, recipe['project']), err))
    if failed:
        raise RuntimeError('compile failed: ' + '; '.join(failed))
    log('  compiled in %.0f s' % (time.time() - t0))
    return objs


def link(recipe, objs, out_dir, extra=()):
    """Run link 7.10 /LTCG; returns (rc, log text, dll path)."""
    import relink
    dll = os.path.join(out_dir, recipe['dll'])
    flags = ['/nologo', '/DLL', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB', '/LTCG', '/OPT:REF',
             '/BASE:0x%08X' % recipe['base'],
             '/IMPLIB:' + os.path.splitext(dll)[0] + '.lib'] + list(recipe.get('flags', [])) + list(extra)
    for lib in recipe['libs']:
        if not os.path.exists(lib):
            raise RuntimeError('library missing: %s' % lib)
    rc, text = relink.run_link(objs + list(recipe['libs']), dll, flags, out_dir)
    with open(os.path.join(out_dir, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
        f.write(text)
    return rc, text, dll


PAD_SYMBOL = '_GwxCollisionPad'


def write_pad_obj(path, size):
    """TEMPORARY (GWX-DLL compatibility): a COFF object with one COMDAT .text section of `size` int3 bytes
    (16-byte aligned) defining the code symbol PAD_SYMBOL, which nothing calls.  The link keeps it with
    /INCLUDE and puts it at the start of .text with /ORDER (link places native code after the LTCG code
    otherwise), so every function behind it moves by `size`.  Written by the build, not compiled."""
    import struct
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


def gwx_layout(recipe, objs, out, objdir, scan_max=0x1000):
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
            rc, text, dll = link(recipe, objs, out)
        else:
            write_pad_obj(pad_obj, pad)
            with open(order, 'w') as f:
                f.write(PAD_SYMBOL[1:] + '\n')       # /ORDER names take the C name (link adds the '_')
                if with_fn:
                    f.write(g['symbol'] + '\n')
            rc, text, dll = link(recipe, [pad_obj] + objs, out, ['/INCLUDE:' + PAD_SYMBOL, '/ORDER:@' + order])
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


def build(out, recipe_name='kernel', jobs=2, reuse=False, gwx=True):
    """Compile and link; returns (dll path, number of unresolved symbols, link rc).  gwx: the TEMPORARY
    GWX-compatibility layout of the recipe (`gwx_collision`), else the free layout."""
    recipe = RECIPES[recipe_name]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    os.environ.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    objdir = os.path.join(out, 'obj')
    if not reuse and os.path.isdir(objdir):
        shutil.rmtree(objdir)
    os.makedirs(objdir, exist_ok=True)
    objs = compile_all(recipe, objdir, max(1, jobs), reuse)
    log('link: %d objects + %d libraries' % (len(objs), len(recipe['libs'])))
    if gwx and recipe.get('gwx_collision'):
        rc, text, dll, pad, how = gwx_layout(recipe, objs, out, objdir)
        log('  gwx layout (%s): filler %#x bytes at the start of .text, %s at 0x%08x'
            % (how, pad, recipe['gwx_collision']['symbol'],
               map_address(os.path.splitext(dll)[0] + '.map', recipe['gwx_collision']['symbol']) or 0))
    else:
        rc, text, dll = link(recipe, objs, out)
    unres = [ln for ln in text.splitlines() if UNRESOLVED.search(ln)]
    for ln in unres[:20]:
        log('  ' + ln.strip())
    if rc:
        sys.stderr.write(text)
    log('  link rc %d, %d unresolved' % (rc, len(unres)))
    return dll, len(unres), rc


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('out')
    ap.add_argument('--recipe', default='kernel', choices=sorted(RECIPES))
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--audit', action='store_true', help='also run the logic audit on the result')
    ap.add_argument('--no-check', action='store_true', help='build only, no comparison with the original')
    ap.add_argument('--original', help='the original DLL to check against (default: the recipe\'s)')
    ap.add_argument('--keep-objs', action='store_true', help='reuse objects already in OUT\\obj')
    ap.add_argument('--no-gwx-collision', action='store_true',
                    help='TEMPORARY (GWX-DLL compatibility) switch: no layout filler for GWX\'s SH3Collisions '
                         'collision-damage fix (free layout; the fix then does not apply)')
    a = ap.parse_args(argv)
    recipe = RECIPES[a.recipe]
    gwx = bool(recipe.get('gwx_collision')) and not a.no_gwx_collision
    try:
        dll, n_unres, rc = build(a.out, a.recipe, a.jobs, a.keep_objs, gwx)
    except RuntimeError as e:
        log(str(e))
        return 2
    if rc or n_unres or not os.path.exists(dll):
        return 2
    log('built %s' % dll)
    status = 0
    if not a.no_check:
        import check_dll
        orig = a.original or recipe['original']
        res = check_dll.check(orig, dll, os.path.splitext(dll)[0] + '.map', image=recipe['image'])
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
        if res['failures']:
            status = 1
    if a.audit and recipe.get('audit'):
        log('audit: %s' % os.path.basename(recipe['audit']))
        r = subprocess.run([sys.executable, recipe['audit'], dll])
        if r.returncode:
            log('  audit exit %d' % r.returncode)
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
