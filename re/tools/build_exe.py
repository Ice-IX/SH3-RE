r"""build_exe.py OUT [--icon ICO | --no-icon] [--mode cp|mod|cp+mod] [--jobs N] [--no-laa] [--reuse]:
the functional build of sh3.exe (stage 2 onwards, docs/BUILDING.md): every TU compiled from source with the
build's defines, then one plain link.  No byte-identical reference, no fixed layout: functions and data go
where link puts them.  This replaced build_cp.py's layout-keeping link when the vanilla and GWX-compatible
builds were dropped (2026-11-27; the last commit that builds both is tag v1.3, the reconstruction line
continues on SH3-Premodernization-Precrashfix).

 1. compile: the recipe's 159 member TUs (re/tools/data/sh3exe_build/recipe.json) plus every .cpp of
    CommunityPatches (--mode cp / cp+mod), Modernization (mod / cp+mod) and Stability, with CP_ENABLED /
    MOD_ENABLED, STAB_ENABLED and STAB_EXE (buildlib.compile_many, objects in OUT\tus_cp)
 2. link inputs: the objects; the resources (SH3/sh3.rc, buildlib.compile_rc); import libraries: the toolchain's for
    Windows and the C/C++ runtime (so a fix may call any API), the recipe's (implibdata) for the game DLLs,
    whose exports re/tools/check_dll.py keeps stable
 3. link 7.10: /OPT:REF /OPT:ICF /LARGEADDRESSAWARE (H.sie's "4GB patch"; --no-laa leaves it out) and
    /SECTION:.rsrc,R
 4. checks: the exports are CP_GetInterface (with the community patches), SH3_StabilityEnabled and
    SH3_StabilitySwitch; the imported DLLs are the original's; imports the original lacks are listed (allowed, not an error)
Writes OUT\sh3.exe, sh3.map, link.rsp, link.log and copies of dist\communitypatches.ini and
dist\THIRD_PARTY_NOTICES.txt.  Environment: SH3_TOOLS,
SH3_UBI (toolpaths.py); SH3MATCH_TMP is set to OUT\tmp if unset.  --reuse keeps existing objects (link iteration).
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402

DATA = os.path.join(HERE, 'data', 'sh3exe_build')
MODES = ('cp', 'mod', 'cp+mod')
SRC3 = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'src', 'silenthunter_root', 'silenthunter3', 'src')
# the toolchain's import libraries for the system DLLs (the recipe's implib entries for these carry only the
# original's imports).  Every path must be one the setup provides (re/tools/data/sh3exe_build/tools.sha256;
# re/tests/test_build_exe_tools.py checks it): msvcprt (MSVCP71) stays the recipe's import library.
SYSTEM_LIBS = {
    'kernel32': 'psdk2003/common/Lib/Kernel32.Lib',
    'user32': 'psdk2003/common/Lib/User32.Lib',
    'shell32': 'psdk2003/common/Lib/Shell32.Lib',
}
ORIGINAL_DLLS = {'kernel.dll', 'wsock32.dll', 'intro.dll', 'kernel32.dll', 'user32.dll', 'messagenet.dll',
                 'missionengine.dll', 'simdata.dll', 'filemanager.dll', 'movietex.act', 'utils.dll', 'drawlib.dll',
                 'msvcr71.dll', 'msvcp71.dll', 'statemachine.dll', 'version.dll', 'advapi32.dll', 'shell32.dll'}


def log(msg):
    print('[build_exe] ' + msg)
    sys.stdout.flush()


def tus(mode):
    recipe = json.load(open(os.path.join(DATA, 'recipe.json')))
    import buildlib
    members = [os.path.join(buildlib.SRC, *m['cpp'].split('/')) for m in recipe['members']]
    extra = []
    for d, on in (('CommunityPatches', 'cp' in mode.split('+')), ('Modernization', 'mod' in mode.split('+')),
                  ('Stability', True)):
        if on:
            p = os.path.join(SRC3, d)
            extra += sorted(os.path.join(p, f) for f in os.listdir(p) if f.lower().endswith('.cpp'))
    return recipe, members + extra


def compile_rc(icon, objdir):
    """SH3/sh3.rc as a resource object: with sh3.ico from `icon`, or without an icon (a copy of sh3.rc without its
    ICON statement)."""
    import buildlib
    import shutil
    rc = os.path.join(SRC3, 'SH3', 'sh3.rc')
    if icon:
        d = os.path.join(objdir, 'icon')
        os.makedirs(d, exist_ok=True)
        shutil.copyfile(icon, os.path.join(d, 'sh3.ico'))
        return buildlib.compile_rc(rc, objdir, [d])
    d = os.path.join(objdir, 'noicon')
    os.makedirs(d, exist_ok=True)
    src = open(rc, 'rb').read()
    with open(os.path.join(d, 'sh3.rc'), 'wb') as f:
        f.write(b'\n'.join(x for x in src.split(b'\n') if not x.lstrip().startswith(b'101 ICON')))
    return buildlib.compile_rc(os.path.join(d, 'sh3.rc'), objdir)


def main(argv):
    if not argv or argv[0].startswith('-'):
        print(__doc__)
        return 1
    out = os.path.abspath(argv[0])
    jobs = int(argv[argv.index('--jobs') + 1]) if '--jobs' in argv else 2
    mode = argv[argv.index('--mode') + 1] if '--mode' in argv else 'cp+mod'
    if mode not in MODES:
        raise SystemExit('--mode must be one of %s' % ', '.join(MODES))
    if '--icon' in argv:
        icon = os.path.abspath(argv[argv.index('--icon') + 1])
    elif '--no-icon' in argv:
        icon = None
    else:
        raise SystemExit('give --icon sh3.ico (tools/sh3_icon.py from your sh3.exe) or --no-icon')
    os.makedirs(out, exist_ok=True)
    os.environ.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    import buildlib
    import implibdata

    defines = (['CP_ENABLED'] if 'cp' in mode.split('+') else []) + \
        (['MOD_ENABLED'] if 'mod' in mode.split('+') else []) + ['STAB_ENABLED', 'STAB_EXE']
    recipe, cpps = tus(mode)
    log('== compile (%s): %d TUs' % (' '.join(defines), len(cpps)))
    reuse = set(cpps) if '--reuse' in argv else ()
    objs = buildlib.compile_many(cpps, os.path.join(out, 'tus_cp'), defines, jobs, reuse)

    objdir = os.path.join(out, 'obj')
    os.makedirs(objdir, exist_ok=True)
    inputs = [objs[c] for c in cpps]
    inputs.append(compile_rc(icon, objdir))
    impdir = os.path.join(objdir, 'implib')
    os.makedirs(impdir, exist_ok=True)
    for lib in recipe['libs']:
        if 'members' in lib:
            continue
        if 'tool' in lib:
            inputs.append(os.path.join(toolpaths.TOOLS, *lib['tool'].split('/')))
        elif lib['implib'].lower() in SYSTEM_LIBS:
            inputs.append(os.path.join(toolpaths.TOOLS, *SYSTEM_LIBS[lib['implib'].lower()].split('/')))
        else:
            spec = json.load(open(os.path.join(DATA, 'implib', lib['implib'] + '.json')))
            inputs.append(implibdata.make(spec, os.path.join(impdir, lib['file'])))
    exe = os.path.join(out, 'sh3.exe')
    flags = ['/nologo', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB', '/OPT:REF',
             '/OPT:ICF', '/SECTION:.rsrc,R']
    if '--no-laa' not in argv:
        flags.append('/LARGEADDRESSAWARE')
    log('== link: %d inputs' % len(inputs))
    rc, text = buildlib.run_link(inputs, exe, flags, out)
    with open(os.path.join(out, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
        f.write(text)
    errors = [x for x in text.splitlines() if (' error ' in x or 'fatal' in x)]
    if rc or errors or not os.path.exists(exe):
        for x in errors[:30]:
            print(x)
        raise SystemExit('link failed (%s)' % os.path.join(out, 'link.log'))
    import shutil
    shutil.copyfile(os.path.join(os.path.dirname(os.path.dirname(HERE)), 'dist', 'communitypatches.ini'),
                    os.path.join(out, 'communitypatches.ini'))   # the options (dist\communitypatches.ini)
    shutil.copyfile(os.path.join(os.path.dirname(os.path.dirname(HERE)), 'dist', 'THIRD_PARTY_NOTICES.txt'),
                    os.path.join(out, 'THIRD_PARTY_NOTICES.txt'))   # the third-party licence notices (ship with it)
    for x in ('sh3.lib', 'sh3.exp'):
        if os.path.exists(os.path.join(out, x)):
            os.remove(os.path.join(out, x))

    # checks
    import pefile
    pe = pefile.PE(exe)
    bad = []
    exports = sorted(e.name.decode() for e in getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None).symbols) \
        if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else []
    want = sorted((['CP_GetInterface'] if 'cp' in mode.split('+') else []) + ['SH3_StabilityEnabled', 'SH3_StabilitySwitch'])
    if exports != want:
        bad.append('exports %s, expected %s' % (exports, want))
    dlls = {e.dll.decode().lower() for e in pe.DIRECTORY_ENTRY_IMPORT}
    if dlls - ORIGINAL_DLLS:
        bad.append('new imported DLLs: %s' % ', '.join(sorted(dlls - ORIGINAL_DLLS)))
    imps = {(e.dll.decode().lower(), (i.name.decode() if i.name else '#%d' % i.ordinal))
            for e in pe.DIRECTORY_ENTRY_IMPORT for i in e.imports}
    pe.close()
    log('exports: %s; %d imports from %d DLLs' % (', '.join(exports), len(imps), len(dlls)))
    # the buffers SSE code accesses with movaps (game/SeaFFT.cpp) must be 16-aligned: a free link places them
    # anywhere their declaration allows (a crash in mission load, 2026-11-27, when g_seaHeight_a7 sat at ...8)
    with open(os.path.join(out, 'sh3.map'), encoding='latin1', errors='replace') as f:
        mapped = {}
        for x in f:
            p = x.split()
            if len(p) >= 3 and ':' in p[0] and len(p[2]) == 8:
                try:
                    mapped.setdefault(p[1], int(p[2], 16))
                except ValueError:      # a section line (".text$yc ...")
                    pass
    for name in ('g_seaDisp', 'g_seaSlope_b2', 'g_seaHeight_a7', 'g_seaTmp0_g7', 'g_seaTmp1_m2', 'g_seaTwiddle_p0',
                 'g_sseSign', 'g_sseLast'):
        hits = [(s, a) for s, a in mapped.items() if s.startswith('?%s@@' % name)]
        if not hits:
            bad.append('sh3.map has no %s (the movaps alignment check)' % name)
        for s, a in hits:
            if a % 16:
                bad.append('%s at %#x is not 16-aligned (SeaFFT.cpp uses movaps on it)' % (name, a))
    ref = {tuple(x) for x in json.load(open(os.path.join(DATA, 'imports.json')))['imports']}
    new = sorted(imps - ref)
    if new:
        log('imports the original lacks (allowed): %s' % ', '.join('%s!%s' % x for x in new))
    for b in bad:
        print('FAIL ' + b)
    if bad:
        return 1
    log('%s: %d bytes' % (exe, os.path.getsize(exe)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
