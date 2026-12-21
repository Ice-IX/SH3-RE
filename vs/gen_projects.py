r"""gen_projects.py [--check] [--report]: writes sh3.sln and vs\projects\<Image>\<Image>.vcxproj (+ .filters) for
the stage 3a VS2022 build (docs/BUILDING.md "Visual Studio 2022 build"; docs/modernization/STAGE3A_WORKPLAN.md
section 5) from the data the VC7.1 build uses, so that the two TU lists cannot drift apart:

  * re/tools/dll_recipes.py: the 26 DLL / .act recipes + Kernel (TUs in link order, /GL TUs, recipe defines,
    libraries, base, link flags, resources);
  * re/tools/data/sh3exe_build/recipe.json + build_exe.py's rules: sh3.exe's 159 member TUs, then every .cpp of
    CommunityPatches, Modernization, Stability (mode cp+mod) and ModApi, with CP_ENABLED MOD_ENABLED STAB_EXE
    SH3MOD_ENABLED;
  * the build.json next to (or above) every TU: its flags (/O1 /O2, /Ob1 /Ob2, /MD /MT, /GS), defines, include
    folders and tu_options.

The generated files are committed.  After a change to a recipe, a build.json or this script, run
`python vs\gen_projects.py` and commit the result; `--check` (re/tests/test_vs_projects.py) fails when the
committed files differ from what the data gives.  `--report` prints the table of the byte-matching devices the
VS2022 projects leave out (STAGE3A_WORKPLAN section 5, for WP9).

What is translated, and how:
  * flags: /O1 -> MinSpace, else MaxSpeed; /Ob1 / /Ob2 -> InlineFunctionExpansion; /MT -> MultiThreaded;
    /GS -> BufferSecurityCheck (else /GS-, as the stage-2 build); a tu_options /ObN replaces the project's.
    Everything else (/arch:SSE2 /fp:precise, C++17, /permissive- /Zc:strictStrings-, /EHsc, /W3, no PCH, the
    forced toolchain_check.h and sh3_math.h, the math library sh3libm) is vs\props\sh3.common.props', the same for
    every TU.
  * /GL: the recipe's gl_tus (Kernel, SH3Sim) compile /GL and the image links /LTCG; the other TUs stay plain.
  * includes: a build.json folder relative to its own folder becomes $(SH3GameSrcDir)/$(SH3SrcDir)-relative;
    tp:<pkg>/<dir> becomes $(SH3ThirdParty)<pkg>\<dir>; the VC7.1-era SDK folders (E:/tools/vs2003/atlmfc,
    psdk2003/iesdk, dxsdk_2003) are dropped: VS2022's ATL 14, the Windows SDK and (last) the June 2010 D3DX
    folder replace them.
  * libraries: dll:X -> a ProjectReference (its import library); psdk / dx / Kernel's SDK paths -> the Windows
    SDK library of the same name, d3dx9.lib from <tools>\dxsdk_jun10; the VC7.1 CRT (msvcrt, oldnames, libcmt,
    libcpmt, implib:msvcprt, kernel32 of the toolkit) -> the toolset's own defaults (/MD or /MT);
    bink -> $(SH3BinkImportLib), tp:sound_* -> $(SH3SoundThirdPartyLibs) (WP1 provides both).
  * left out (VC7.1 build devices, --report): precompiled headers (/Yc, /Yu and the tu_options PCH headers;
    the PCH creator sources stay as plain TUs: they hold only #includes), /NODEFAULTLIB, the implibdata import
    libraries.
  * platforms: Release|Win32 (x86) and Release|x64 (stage 3c, X2) in every project and in the solution; the
    per-platform settings are sh3.common.props' and Directory.Build.props' (SH3Arch); the projects only name D3DX's
    Lib\$(SH3Arch) and require binkw32.lib on Win32 alone.
No path in the output is absolute: sources are relative to the project file, folders are MSBuild properties.
"""
import json
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
os.environ['SH3_ROOT'] = REPO                  # dll_recipes / toolpaths resolve the source tree from it
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
import dll_recipes  # noqa: E402

SRC = os.path.join(REPO, 'src')
SRC3 = os.path.join(SRC, 'silenthunter_root', 'silenthunter3', 'src')
PROJ_ROOT = os.path.join(HERE, 'projects')
SLN = os.path.join(REPO, 'sh3.sln')
EXE_RECIPE = os.path.join(REPO, 're', 'tools', 'data', 'sh3exe_build', 'recipe.json')
GUID_NS = uuid.UUID('5d6f3c2e-3a1b-4c55-9b1e-53483362a000')     # fixed: the GUIDs stay stable across runs
VCXPROJ_TYPE = '{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}'
FOLDER_TYPE = '{2150E333-8FDC-42A3-9474-1A3956D46DE8}'

# build.json include folders of the VC7.1 toolchain that VS2022 replaces (by a path fragment)
DROPPED_INCLUDES = (('vs2003/atlmfc', "VS2022's ATL 14 (atlmfc\\include of the toolset)"),
                    ('psdk2003/iesdk', "the Windows SDK's shlwapi.h"),
                    ('dxsdk_2003', 'the Windows SDK (d3d9.h, dsound.h) + <tools>\\dxsdk_jun10 after it'))
# VC7.1 libraries the toolset's defaults replace
CRT_LIBS = {'msvcrt.lib', 'oldnames.lib', 'libcmt.lib', 'libcpmt.lib'}
# recipe link flags that are byte-matching devices or VC7.1-only
DROPPED_LINK_FLAGS = {}
# sh3.exe's link (build_exe.py main): what it adds beyond the defaults
EXE_DEFINES = ['CP_ENABLED', 'MOD_ENABLED', 'STAB_EXE', 'SH3MOD_ENABLED']   # STAB_ENABLED: $(SH3CommonDefines); SH3MOD_ENABLED: the mod API (ModApi, MOD_API_STEP1_WORKPLAN.md)
EXE_SYSTEM_LIBS = ['version.lib', 'wsock32.lib', 'kernel32.lib', 'user32.lib', 'advapi32.lib', 'shell32.lib']
# ZC_INLINE_OFF: every project compiles with /Zc:inline- (RemoveUnreferencedCodeData false), VC7.1's rule: a TU
# emits what it defines, even what it does not reference itself.  sh3.exe since WP6: several functions are defined
# `inline` in one TU only and called from others (as VC7.1 emitted them: CNetStream::WriteInt in PageBarracks.cpp,
# SerializeUChar in PageTorpedo.cpp, CMessageFinder's constructor in PageGame.cpp, CMsgList::RemoveAt in
# gameinfo.cpp); under /Zc:inline they are unresolved externals (STAGE3A_WORKPLAN 5.4, WP6).  Every DLL since the
# v2.2 merge: Stability.h's switch readers are static functions that only the C runtime calls, through a static
# pointer in .CRT$XCL; /Zc:inline drops both, and every switch of the DLL then reads 0 (the stage-2 fixes off).

FOLDERS = ('DLLs', 'Plugins', 'Game', 'Third party')
# the platforms of every project and of the solution: Win32 (x86, the build to play) and x64 (stage 3c, step X2 of
# docs/modernization/STAGE3C_WORKPLAN.md).  What differs per platform is in vs\Directory.Build.props (SH3Arch, the
# output folder) and vs\props\sh3.common.props; the projects carry only the configurations and the conditions below.
PLATFORMS = ('Win32', 'x64')
X86_ONLY = "'$(Platform)' == 'Win32'"


def guid(name):
    return '{%s}' % str(uuid.uuid5(GUID_NS, name)).upper()


def rel_src3(p):
    return os.path.relpath(p, SRC3).replace('\\', '/')


# --------------------------------------------------------------------------- build.json
_bj_cache = {}


def find_build_json(cpp):
    d = os.path.dirname(os.path.abspath(cpp))
    while True:
        p = os.path.join(d, 'build.json')
        if os.path.exists(p):
            if p not in _bj_cache:
                with open(p) as f:
                    _bj_cache[p] = (d, json.load(f))
            return _bj_cache[p]
        nd = os.path.dirname(d)
        if nd == d or not d.lower().startswith(SRC3.lower()):
            raise SystemExit('no build.json above %s' % cpp)
        d = nd


def tu_options(cfg, rel):
    r = rel.replace('\\', '/').lower()
    for k, v in (cfg.get('tu_options') or {}).items():
        if k.replace('\\', '/').lower() in (r, os.path.basename(r)):
            return v
    return {}


def include_dirs(bdir, cfg, notes):
    out = []
    for inc in cfg.get('includes') or []:
        norm = inc.replace('\\', '/')
        drop = next((why for frag, why in DROPPED_INCLUDES if frag in norm.lower()), None)
        if drop:
            notes.add(('include', inc, drop))
            continue
        if norm.startswith('tp:'):
            out.append('$(SH3ThirdParty)' + norm[3:].replace('/', '\\'))
            continue
        if os.path.isabs(inc) or (len(norm) > 1 and norm[1] == ':'):
            raise SystemExit('absolute include %r in %s: not translatable' % (inc, bdir))
        p = os.path.normpath(os.path.join(bdir, inc))
        r = os.path.relpath(p, SRC3)
        if r.startswith('..'):
            out.append('$(SH3SrcDir)' + os.path.relpath(p, SRC).rstrip('\\'))
        else:
            out.append('$(SH3GameSrcDir)' + r.rstrip('\\'))
    return out


def tu_settings(cpp, extra_defines, notes):
    """The effective compile settings of one TU (its build.json + tu_options + the recipe's defines)."""
    bdir, cfg = find_build_json(cpp)
    rel = os.path.relpath(cpp, bdir)
    opts = tu_options(cfg, rel)
    flags = (cfg.get('flags') or '/nologo /c /O2 /MD /W3').split()
    of = (opts.get('flags') or '').split()
    if any(f[:3].lower() == '/ob' for f in of):
        flags = [f for f in flags if f[:3].lower() != '/ob']
    flags += of
    if opts.get('pch') or (cfg.get('pch') and os.path.basename(rel).lower() in
                           {u.lower() for u in cfg['pch'].get('users', ())}):
        notes.add(('pch', rel_src3(cpp), 'compiled without its precompiled header'))
    s = {'optimization': 'MinSpace' if '/O1' in flags else 'MaxSpeed',
         'inline': {'/Ob1': 'OnlyExplicitInline', '/Ob2': 'AnySuitable'}.get(
             next((f for f in flags if f[:3].lower() == '/ob'), ''), 'Default'),
         'runtime': 'MultiThreaded' if '/MT' in flags else 'MultiThreadedDLL',
         'gs': '/GS' in flags,
         'defines': [d for d in list(cfg.get('defines') or []) + list(opts.get('defines') or [])],
         'includes': include_dirs(bdir, cfg, notes),
         'bdir': bdir}
    s['defines'] += [d for d in extra_defines if d not in s['defines']]
    return s


# --------------------------------------------------------------------------- the 27 images
def lib_name(tok):
    """A recipe library token -> ('ref', dll) | ('sys', lib) | ('crt', name) | ('hook', property) | ..."""
    if os.path.isabs(tok):
        base = os.path.basename(tok).lower()
        if base in CRT_LIBS:
            return ('crt', base)
        if base == 'atls.lib':
            return ('sys', 'atls.lib')
        return ('sys', base)
    kind, _, name = tok.partition(':')
    if kind == 'dll':
        return ('ref', name)
    if kind == 'implib':
        return ('crt', 'implib:' + name)
    if kind in ('vc7', 'vc71'):
        return ('sys', 'kernel32.lib') if name.lower() == 'kernel32.lib' else ('crt', name.lower())
    if kind in ('psdk', 'dx'):
        return ('sys', name.lower())
    if kind == 'bink':
        return ('hook', '$(SH3BinkImportLib)')
    if kind == 'tp':
        return ('hook', '$(SH3SoundThirdPartyLibs)')
    raise SystemExit('unknown library token %r' % tok)


def dll_images():
    out = []
    for key in dll_recipes.build_order():
        r = dll_recipes.RECIPES[key]
        stem, ext = os.path.splitext(r['dll'])
        img = {'key': key, 'name': stem, 'ext': ext, 'type': 'DynamicLibrary', 'base': r['base'],
               'project_dir': r['project'], 'tus': [], 'left_out': [], 'notes': set(), 'refs': [], 'libs': [],
               'link_options': [], 'icf': False, 'ltcg': bool(r.get('gl_tus')), 'rc': None,
               'folder': 'Plugins' if ext.lower() == '.act' else 'DLLs', 'require': [], 'props': {}}
        recipe_defines = list(r.get('defines') or [])
        for e, gl in dll_recipes.tu_entries(r):
            cpp = os.path.normpath(os.path.join(r['project'], e['cpp']))
            if e['pch'] == 'create':
                img['notes'].add(('pch-create', rel_src3(cpp), 'the PCH source, compiled as a plain TU'))
            elif e['pch'] == 'use':
                img['notes'].add(('pch', rel_src3(cpp), 'compiled without its precompiled header'))
            img['tus'].append({'cpp': cpp, 'gl': gl,
                               'settings': tu_settings(cpp, recipe_defines + list(e['defines']), img['notes'])})
        # the instrumented build's TUs (TEST_PLAN.md T2: build_vs.cmd -ArgLog sets SH3ArgLog): compiled only then
        for t in r.get('arglog_tus') or []:
            cpp = os.path.normpath(os.path.join(r['project'], t))
            img['tus'].append({'cpp': cpp, 'gl': False, 'condition': "'$(SH3ArgLog)' == 'true'",
                               'settings': tu_settings(cpp, recipe_defines, img['notes'])})
        for tok in r.get('libs') or []:
            kind, val = lib_name(tok)
            if kind == 'ref':
                img['refs'].append(os.path.splitext(val)[0])
            elif kind == 'sys':
                if val not in img['libs']:
                    img['libs'].append(val)
            elif kind == 'hook':
                if val not in img['libs']:
                    img['libs'].append(val)
            else:
                img['left_out'].append(('VC7.1 library', val if not val.startswith('implib:') else
                                        val + ' (implibdata import library)'))
        for fl in r.get('flags') or []:
            if fl.upper() == '/OPT:ICF':
                img['icf'] = True
            elif fl.upper() in DROPPED_LINK_FLAGS:
                img['left_out'].append(('link flag', '%s: %s' % (fl, DROPPED_LINK_FLAGS[fl.upper()])))
            else:
                img['link_options'].append(fl)
        if r.get('rc'):
            img['rc'] = os.path.join(r['project'], r['rc'])
        if key == 'kernel':
            img['require'] += [('$(SH3DxSdk)Include\\d3dx9.h', 'D3DX', ),
                               ('$(SH3DxSdk)Lib\\$(SH3Arch)\\d3dx9.lib', 'D3DX')]
        if key == 'intro':
            img['props']['SH3UsesAtl'] = 'true'
        if key == 'sound':
            img['require'] += [('$(SH3ThirdParty)libvorbis-1.3.7\\libvorbis-1.3.7\\include\\vorbis\\vorbisfile.h', 'THIRDPARTY'),
                               ('$(SH3ThirdParty)libogg-1.3.6\\libogg-1.3.6\\include\\ogg\\ogg.h', 'THIRDPARTY'),
                               ('$(SH3ThirdParty)dr_mp3-0.7.4\\dr_mp3\\dr_mp3.h', 'THIRDPARTY'),
                               ('$(SH3ThirdPartyLibDir)sound_vorbis.lib', 'TPLIBS'),
                               ('$(SH3ThirdPartyLibDir)sound_ogg.lib', 'TPLIBS')]
        if key == 'movietex':
            # RAD's binkw32.dll is 32-bit: x86 only (x64's menu movie is X3's FFmpeg loader, STAGE3C_WORKPLAN 2)
            img['require'] += [('$(SH3BinkImportLib)', 'BINK', X86_ONLY)]
        out.append(img)
    return out


def exe_image():
    with open(EXE_RECIPE) as f:
        recipe = json.load(f)
    img = {'key': 'sh3exe', 'name': 'sh3', 'ext': '.exe', 'type': 'Application', 'base': 0x400000,
           'project_dir': os.path.join(SRC3, 'SH3'), 'tus': [], 'left_out': [], 'notes': set(), 'refs': [],
           'libs': list(EXE_SYSTEM_LIBS), 'link_options': ['/SECTION:.rsrc,R'], 'icf': True, 'ltcg': False,
           'rc': os.path.join(SRC3, 'SH3', 'sh3.rc'), 'folder': 'Game', 'require': [],
           'props': {'SH3UsesAtl': 'true', 'SH3CopyIni': 'true'}, 'laa': True}
    cpps = [os.path.normpath(os.path.join(SRC, 'silenthunter_root', *m['cpp'].split('/'))) for m in recipe['members']]
    for d in ('CommunityPatches', 'Modernization', 'Stability', 'ModApi'):
        p = os.path.join(SRC3, d)
        cpps += sorted(os.path.join(p, f) for f in os.listdir(p) if f.lower().endswith('.cpp'))
    for cpp in cpps:
        if not os.path.exists(cpp):
            raise SystemExit('sh3.exe TU missing: %s' % cpp)
        img['tus'].append({'cpp': cpp, 'gl': False, 'settings': tu_settings(cpp, EXE_DEFINES, img['notes'])})
    for lib in recipe['libs']:
        if 'members' in lib:
            continue
        name = lib.get('implib') or os.path.basename(lib['tool'])
        if lib.get('implib') and lib['implib'].lower() not in ('kernel32', 'user32', 'shell32', 'msvcprt'):
            img['refs'].append(lib['implib'])
            img['left_out'].append(('implibdata import library', '%s.json (name-only %s; the project\'s own import '
                                    'library instead)' % (lib['implib'], lib['file'])))
        elif lib.get('implib'):
            img['left_out'].append(('implibdata import library', '%s.json (the Windows SDK / toolset library '
                                    'instead)' % lib['implib']))
        elif os.path.basename(lib['tool']).lower() in ('msvcrt.lib', 'oldnames.lib'):
            img['left_out'].append(('VC7.1 library', name))
    return img


def all_images():
    return dll_images() + [exe_image()]


# --------------------------------------------------------------------------- XML
def esc(s):
    return s.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;').replace('"', '&quot;')


def common_settings(img):
    """The project-level settings: those of the project folder's own build.json (or the first TU's)."""
    main = [t for t in img['tus'] if os.path.normcase(t['settings']['bdir']) == os.path.normcase(img['project_dir'])]
    base = (main or img['tus'])[0]['settings']
    bdir, cfg = find_build_json(base['bdir'] + os.sep + 'x.cpp')
    s = dict(base)
    s['defines'] = list(cfg.get('defines') or [])
    # the recipe's own defines (every TU of the image has them): those all TUs share, in order
    shared = None
    for t in img['tus']:
        extra = [d for d in t['settings']['defines'] if d not in s['defines']]
        shared = extra if shared is None else [d for d in shared if d in extra]
    s['defines'] += shared or []
    return s


def tu_metadata(t, proj, objdir):
    st, md = t['settings'], []
    if objdir:
        md.append(('ObjectFileName', objdir))
    if st['optimization'] != proj['optimization']:
        md.append(('Optimization', st['optimization']))
    if st['inline'] != proj['inline']:
        md.append(('InlineFunctionExpansion', st['inline']))
    if st['gs'] != proj['gs']:
        md.append(('BufferSecurityCheck', 'true' if st['gs'] else 'false'))
    if st['runtime'] != proj['runtime']:
        raise SystemExit('%s: runtime %s differs from the project\'s %s' % (t['cpp'], st['runtime'], proj['runtime']))
    if st['defines'] != proj['defines']:
        n = len(proj['defines'])
        if st['defines'][:n] == proj['defines']:
            md.append(('PreprocessorDefinitions', ';'.join(st['defines'][n:] + ['%(PreprocessorDefinitions)'])))
        else:
            md.append(('PreprocessorDefinitions', ';'.join(st['defines'] + ['$(SH3CommonDefines)'])))
    if st['includes'] != proj['includes']:
        md.append(('AdditionalIncludeDirectories', ';'.join(st['includes']) or ''))
    if t['gl']:
        md.append(('WholeProgramOptimization', 'true'))
    return md


def object_dirs(img):
    """{cpp: ObjectFileName} for TUs whose file names collide within the image (else MSBuild overwrites)."""
    seen = {}
    for t in img['tus']:
        seen.setdefault(os.path.splitext(os.path.basename(t['cpp']))[0].lower(), []).append(t['cpp'])
    out = {}
    for stem, lst in seen.items():
        if len(lst) > 1:
            for c in lst:
                out[c] = '$(IntDir)%s\\' % os.path.dirname(rel_src3(c)).replace('/', '\\')
    return out


REQUIRE_HINTS = {
    'D3DX': 'The June 2010 D3DX headers and import library (decision 2): run the setup step, build_vs.cmd -Setup '
            '(vs\\setup\\dxsdk_jun10.py, which extracts them from DXSDK_Jun10.exe into &lt;tools&gt;\\dxsdk_jun10), '
            'or pass -Tools with the folder that has them.',
    'THIRDPARTY': 'Sound.act\'s verified third-party sources: python re\\tools\\third_party.py extract (docs/BUILDING.md '
                  '"Third-party source archives"), or pass -ThirdParty.',
    'TPLIBS': 'libvorbis 1.3.7 / libogg 1.3.6 built by VS2022: the setup step of build_vs.cmd (python '
              'vs\\thirdparty\\build_third_party.py --out &lt;Out&gt;\\obj\\thirdparty --root &lt;third_party&gt;).',
    'BINK': 'binkw32.lib: the setup step of build_vs.cmd (python vs\\thirdparty\\binkw32\\make_binkw32_lib.py --out '
            '&lt;Out&gt;\\obj\\thirdparty\\binkw32.lib).',
}


def vcxproj(img, names):
    pdir = os.path.join(PROJ_ROOT, img['name'])
    proj = common_settings(img)
    objdirs = object_dirs(img)
    L = []
    a = L.append
    a('<?xml version="1.0" encoding="utf-8"?>')
    a('<!-- GENERATED by vs\\gen_projects.py from %s and the build.json files: do not edit by hand.' %
      ('re/tools/data/sh3exe_build/recipe.json (+ build_exe.py\'s rules)' if img['key'] == 'sh3exe'
       else 're/tools/dll_recipes.py RECIPES[\'%s\']' % img['key']))
    a('     Change the recipe / build.json / generator, then run: python vs\\gen_projects.py -->')
    a('<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">')
    a('  <ItemGroup Label="ProjectConfigurations">')
    for plat in PLATFORMS:
        a('    <ProjectConfiguration Include="Release|%s">' % plat)
        a('      <Configuration>Release</Configuration>')
        a('      <Platform>%s</Platform>' % plat)
        a('    </ProjectConfiguration>')
    a('  </ItemGroup>')
    a('  <PropertyGroup Label="Globals">')
    a('    <VCProjectVersion>17.0</VCProjectVersion>')
    a('    <ProjectGuid>%s</ProjectGuid>' % guid(img['name']))
    a('    <RootNamespace>%s</RootNamespace>' % img['name'])
    a('    <Keyword>Win32Proj</Keyword>')
    a('  </PropertyGroup>')
    a('  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.Default.props" />')
    a('  <PropertyGroup Label="Configuration">')
    a('    <ConfigurationType>%s</ConfigurationType>' % img['type'])
    a('    <PlatformToolset>$(SH3PinPlatformToolset)</PlatformToolset>')
    a('    <CharacterSet>NotSet</CharacterSet>')
    a('    <WholeProgramOptimization>false</WholeProgramOptimization>')
    a('  </PropertyGroup>')
    a('  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.props" />')
    a('  <Import Project="..\\..\\props\\sh3.common.props" />')
    a('  <PropertyGroup>')
    a('    <TargetName>%s</TargetName>' % img['name'])
    a('    <TargetExt>%s</TargetExt>' % img['ext'])
    for k, v in sorted(img['props'].items()):
        a('    <%s>%s</%s>' % (k, v, k))
    a('  </PropertyGroup>')
    a('  <ItemDefinitionGroup>')
    a('    <ClCompile>')
    a('      <Optimization>%s</Optimization>' % proj['optimization'])
    a('      <InlineFunctionExpansion>%s</InlineFunctionExpansion>' % proj['inline'])
    a('      <RuntimeLibrary>%s</RuntimeLibrary>' % proj['runtime'])
    a('      <BufferSecurityCheck>%s</BufferSecurityCheck>' % ('true' if proj['gs'] else 'false'))
    a('      <PreprocessorDefinitions>%s</PreprocessorDefinitions>' %
      esc(';'.join(proj['defines'] + ['%(PreprocessorDefinitions)'])))
    a('      <AdditionalIncludeDirectories>%s</AdditionalIncludeDirectories>' %
      esc(';'.join(proj['includes'] + ['%(AdditionalIncludeDirectories)'])))
    a('      <RemoveUnreferencedCodeData>false</RemoveUnreferencedCodeData>')     # /Zc:inline-: ZC_INLINE_OFF
    a('    </ClCompile>')
    a('    <Link>')
    # (x86's fixed base; x64's is sh3.common.props' (D15: above 4 GB, ASLR))
    a('      <BaseAddress Condition="\'$(Platform)\' != \'x64\'">0x%08X</BaseAddress>' % img['base'])
    if img['icf']:
        a('      <EnableCOMDATFolding>true</EnableCOMDATFolding>')
    if img['ltcg']:
        a('      <LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>')
    if img.get('laa'):
        a('      <LargeAddressAware>true</LargeAddressAware>')
    a('      <AdditionalDependencies>%s</AdditionalDependencies>' % esc(';'.join(img['libs'] or ['kernel32.lib'])))
    if img['link_options']:
        a('      <AdditionalOptions>%s %%(AdditionalOptions)</AdditionalOptions>' % ' '.join(img['link_options']))
    a('    </Link>')
    a('  </ItemDefinitionGroup>')
    if img['require']:
        a('  <ItemGroup>')
        for req in img['require']:
            path, hint = req[:2]
            cond = ' Condition="%s"' % esc(req[2]) if len(req) > 2 else ''
            a('    <SH3Require Include="%s"%s>' % (esc(path), cond))
            a('      <Hint>%s</Hint>' % REQUIRE_HINTS[hint])
            a('    </SH3Require>')
        a('  </ItemGroup>')
    a('  <ItemGroup>')
    for t in img['tus']:
        relp = os.path.relpath(t['cpp'], pdir)
        md = tu_metadata(t, proj, objdirs.get(t['cpp']))
        cond = ' Condition="%s"' % esc(t['condition']) if t.get('condition') else ''
        if not md:
            a('    <ClCompile Include="%s"%s />' % (esc(relp), cond))
            continue
        a('    <ClCompile Include="%s"%s>' % (esc(relp), cond))
        for k, v in md:
            a('      <%s>%s</%s>' % (k, esc(v), k))
        a('    </ClCompile>')
    a('  </ItemGroup>')
    if img['rc']:
        a('  <ItemGroup>')
        if img['key'] == 'sh3exe':
            # sh3.rc names "sh3.ico", game art that is not in the repository: SH3PrepareRc (below) writes a copy of
            # sh3.rc into $(IntDir)rc\ next to $(SH3IconFile), or without its ICON line when no icon is given
            a('    <ResourceCompile Include="$(IntDir)rc\\sh3.rc" />')
            a('    <None Include="%s" />' % esc(os.path.relpath(img['rc'], pdir)))
        else:
            a('    <ResourceCompile Include="%s" />' % esc(os.path.relpath(img['rc'], pdir)))
        a('  </ItemGroup>')
    if img['refs']:
        a('  <ItemGroup>')
        for r in img['refs']:
            if r not in names:
                raise SystemExit('%s references unknown image %s' % (img['name'], r))
            a('    <ProjectReference Include="..\\%s\\%s.vcxproj">' % (r, r))
            a('      <Project>%s</Project>' % guid(r))
            a('    </ProjectReference>')
        a('  </ItemGroup>')
    a('  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />')
    if img['key'] == 'sh3exe':
        src_rc = '$(MSBuildThisFileDirectory)' + os.path.relpath(img['rc'], pdir)
        a('  <Target Name="SH3PrepareRc" BeforeTargets="ResourceCompile">')
        a('    <ReadLinesFromFile File="%s">' % esc(src_rc))
        a('      <Output TaskParameter="Lines" ItemName="_SH3RcLine" />')
        a('    </ReadLinesFromFile>')
        a('    <ItemGroup Condition="\'$(SH3IconFile)\' == \'\'">')
        a('      <_SH3RcLine Remove="@(_SH3RcLine)" Condition="$([System.String]::Copy(\'%(Identity)\').Trim()'
          '.StartsWith(\'101 ICON\'))" />')
        a('    </ItemGroup>')
        a('    <MakeDir Directories="$(IntDir)rc" />')
        a('    <WriteLinesToFile File="$(IntDir)rc\\sh3.rc" Lines="@(_SH3RcLine)" Overwrite="true" '
          'WriteOnlyWhenDifferent="true" />')
        a('    <Copy Condition="\'$(SH3IconFile)\' != \'\'" SourceFiles="$(SH3IconFile)" '
          'DestinationFiles="$(IntDir)rc\\sh3.ico" SkipUnchangedFiles="true" />')
        a('    <Message Importance="high" Condition="\'$(SH3IconFile)\' == \'\'" '
          'Text="SH3: sh3.exe without the icon (no -Icon / SH3IconFile given)" />')
        a('  </Target>')
    a('</Project>')
    return '\r\n'.join(L) + '\r\n'


def filters(img):
    pdir = os.path.join(PROJ_ROOT, img['name'])
    groups = {}
    for t in img['tus']:
        r = os.path.relpath(os.path.dirname(t['cpp']), SRC3)
        groups.setdefault(r, []).append(t['cpp'])
    L = ['<?xml version="1.0" encoding="utf-8"?>',
         '<!-- GENERATED by vs\\gen_projects.py: do not edit by hand -->',
         '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
         '  <ItemGroup>']
    for g in sorted(groups):
        L += ['    <Filter Include="%s">' % esc(g), '      <UniqueIdentifier>%s</UniqueIdentifier>' %
              guid(img['name'] + '/filter/' + g), '    </Filter>']
    L.append('  </ItemGroup>')
    L.append('  <ItemGroup>')
    for g in sorted(groups):
        for c in groups[g]:
            L += ['    <ClCompile Include="%s">' % esc(os.path.relpath(c, pdir)),
                  '      <Filter>%s</Filter>' % esc(g), '    </ClCompile>']
    L.append('  </ItemGroup>')
    L.append('</Project>')
    return '\r\n'.join(L) + '\r\n'


def third_party_projects():
    """[(name, relative path, guid)] of WP1's vs\\thirdparty\\**\\*.vcxproj (added to the solution as found)."""
    import re
    out = []
    root = os.path.join(HERE, 'thirdparty')
    for d, _dirs, files in os.walk(root):
        for f in sorted(files):
            if f.lower().endswith('.vcxproj'):
                p = os.path.join(d, f)
                with open(p, encoding='utf-8-sig') as fh:
                    m = re.search(r'<ProjectGuid>\s*(\{[0-9A-Fa-f-]+\})\s*</ProjectGuid>', fh.read())
                if not m:
                    raise SystemExit('%s has no ProjectGuid' % p)
                out.append((os.path.splitext(f)[0], os.path.relpath(p, REPO), m.group(1).upper()))
    return sorted(out)


def solution(imgs):
    L = ['', 'Microsoft Visual Studio Solution File, Format Version 12.00', '# Visual Studio Version 17',
         'VisualStudioVersion = 17.14.36000.0', 'MinimumVisualStudioVersion = 10.0.40219.1']
    projs = [(i['name'], os.path.relpath(os.path.join(PROJ_ROOT, i['name'], i['name'] + '.vcxproj'), REPO),
              guid(i['name']), i['folder']) for i in imgs]
    projs += [(n, p, g, 'Third party') for n, p, g in third_party_projects()]
    used = [f for f in FOLDERS if any(p[3] == f for p in projs)]
    for n, p, g, _f in projs:
        L += ['Project("%s") = "%s", "%s", "%s"' % (VCXPROJ_TYPE, n, p, g), 'EndProject']
    for f in used:
        L += ['Project("%s") = "%s", "%s", "%s"' % (FOLDER_TYPE, f, f, guid('folder/' + f)), 'EndProject']
    L += ['Global', '\tGlobalSection(SolutionConfigurationPlatforms) = preSolution']
    L += ['\t\tRelease|%s = Release|%s' % (p, p) for p in PLATFORMS]
    L += ['\tEndGlobalSection', '\tGlobalSection(ProjectConfigurationPlatforms) = postSolution']
    for _n, _p, g, _f in projs:
        for p in PLATFORMS:
            L += ['\t\t%s.Release|%s.ActiveCfg = Release|%s' % (g, p, p),
                  '\t\t%s.Release|%s.Build.0 = Release|%s' % (g, p, p)]
    L += ['\tEndGlobalSection', '\tGlobalSection(SolutionProperties) = preSolution', '\t\tHideSolutionNode = FALSE',
          '\tEndGlobalSection', '\tGlobalSection(NestedProjects) = preSolution']
    for _n, _p, g, f in projs:
        L.append('\t\t%s = %s' % (g, guid('folder/' + f)))
    L += ['\tEndGlobalSection', '\tGlobalSection(ExtensibilityGlobals) = postSolution',
          '\t\tSolutionGuid = %s' % guid('sh3.sln'), '\tEndGlobalSection', 'EndGlobal']
    return '\ufeff' + '\r\n'.join(L) + '\r\n'


def outputs():
    imgs = all_images()
    names = {i['name'] for i in imgs}
    out = {SLN: solution(imgs)}
    for i in imgs:
        base = os.path.join(PROJ_ROOT, i['name'], i['name'])
        out[base + '.vcxproj'] = '\ufeff' + vcxproj(i, names)
        out[base + '.vcxproj.filters'] = '\ufeff' + filters(i)
    return imgs, out


def report(imgs):
    groups = {}
    for i in imgs:
        for kind, what in i['left_out']:
            groups.setdefault((kind, what), []).append(i['name'] + i['ext'])
    pch = sorted({(i['name'] + i['ext'], n[1]) for i in imgs for n in i['notes'] if n[0] == 'pch'})
    inc = sorted({(n[1], n[2]) for i in imgs for n in i['notes'] if n[0] == 'include'})
    print('| Device left out | What | Images |')
    print('|---|---|---|')
    for (kind, what), names in sorted(groups.items()):
        print('| %s | %s | %s |' % (kind, what, ', '.join(names)))
    print()
    print('Precompiled-header users compiled without the PCH: %d TUs' % len(pch))
    print('Dropped include folders: ' + '; '.join('%s -> %s' % x for x in inc))
    print('TUs: ' + ', '.join('%s %d' % (i['name'], len(i['tus'])) for i in imgs) +
          ' = %d' % sum(len(i['tus']) for i in imgs))


def main(argv):
    imgs, out = outputs()
    if '--report' in argv:
        report(imgs)
        return 0
    stale = []
    for p, text in sorted(out.items()):
        data = text.encode('utf-8')
        old = open(p, 'rb').read() if os.path.exists(p) else None
        if old != data:
            stale.append(p)
            if '--check' not in argv:
                os.makedirs(os.path.dirname(p), exist_ok=True)
                with open(p, 'wb') as f:
                    f.write(data)
    # project folders no image has any more
    extra = [d for d in os.listdir(PROJ_ROOT) if d not in {i['name'] for i in imgs}] if os.path.isdir(PROJ_ROOT) else []
    if '--check' in argv:
        for p in stale:
            print('out of date: %s' % os.path.relpath(p, REPO))
        for d in extra:
            print('no image for: vs\\projects\\%s' % d)
        if stale or extra:
            print('run: python vs\\gen_projects.py')
            return 1
        print('sh3.sln and the %d projects are up to date' % len(imgs))
        return 0
    for d in extra:
        print('WARNING: vs\\projects\\%s belongs to no image (remove it)' % d)
    print('%d files written, %d unchanged (%d projects, %d TUs)' % (len(stale), len(out) - len(stale), len(imgs),
                                                                    sum(len(i['tus']) for i in imgs)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
