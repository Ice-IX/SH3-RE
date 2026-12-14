r"""Compile one reconstructed translation unit and verify its annotated functions.

Core matching tool: every MATCH/DIFF count in re/progress comes from this script.

Usage: sh3match.py <path\to\File.cpp> [--show]
  --show   print an aligned diff (ours | original) of every non-matching function and keep
           the compiled object as E:\\SH3\\build\\show_obj\\<TU>.<pid>.obj (swept after 6 h).
The target image is not an argument: it is the "image" key of the TU's build.json (default
sh3exe; IMAGES below maps keys to the original binaries).  Exit status 0 when every
annotated function matches, else 1.

Conventions (see docs/decomp-guide.md):
  * Sources live under E:\\SH3\\src\\silenthunter_root\\..., which is reachable as
    e:\\ubi_projects\\silenthunter_root\\... (junction), the original build path.
  * The nearest build.json above the .cpp gives the project settings:
        {"image": "sh3exe", "flags": "...", "includes": ["../../../lib/include", ...],
         "defines": ["..."], "source_prefix": ".\\\\"}
    The TU is compiled with the project directory as the working directory and
    passed as source_prefix + path relative to it (e.g. ".\\Main.cpp"), so
    __FILE__ strings match the original.
  * Every reconstructed function is preceded by an annotation line:
        // FUNCTION: SH3 0x00401690
    The compiled function that best matches the bytes at that address is bound
    to it, then fully verified (bytes, relocation targets, referenced data).
Results go to E:\\SH3\\re\\progress\\<image>\\<tu>.json (statuses MATCH, DIFF, CONST =
code matches but a referenced constant differs, MISSING = annotation left unbound) plus the
TU's emission-order check ("emission_out_of_order").

Environment:
  SH3MATCH_PROGRESS    root of the progress reports (read for other TUs' bindings, and
                       written unless SH3MATCH_REPORT_DIR is set); default re/progress.
  SH3MATCH_REPORT_DIR  write this run's report below this root instead (A/B runs against a
                       frozen progress snapshot).
  SH3MATCH_TMP         root of the per-process scratch directories (default E:\\SH3\\build\\tmp).
  SH3MATCH_OBJ_DIR     if set, keep the compiled object at <dir>\\<image>\\<tu>.obj.
  SH3_ROOT / SH3_UBI / SH3_TOOLS (via toolpaths.py) relocate the repository and toolchain.
"""
import argparse
import json
import os
import re
import shutil
import struct
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(__file__))
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402
import constcheck  # noqa: E402
from coff import CoffObject, SYM_CLASS_EXTERNAL, SYM_CLASS_STATIC  # noqa: E402
from image import Image  # noqa: E402
from match import match_object, show_diff  # noqa: E402
from symbols import SymbolDB, imports_of  # noqa: E402
import toolpaths  # noqa: E402

SRC_ROOT = toolpaths.SRC                 # SH3_ROOT\src (default E:\SH3\src)
BUILD_ROOT = toolpaths.UBI               # SH3_UBI (default E:\ubi_projects, a junction -> E:\SH3\src)
IMAGES = {
    'sh3exe': os.path.join(toolpaths.VANILLA, 'sh3.exe.vanilla'),
    'missionengine': r'E:\SH3\GWX\MissionEngine.dll',   # == the Steam copy, see docs/missionengine.md
    'drawlib': r'E:\SH3\GWX\DrawLib.dll',
    'utils': r'E:\SH3\GWX\Utils.dll',
    'statemachine': r'E:\SH3\GWX\StateMachine.dll',
    'property': r'E:\SH3\GWX\property.dll',
    'simdata': r'E:\SH3\GWX\SimData.dll',               # == the Steam copy (SimData.dll phase)
    'filemanager': r'E:\SH3\vanilla\steam\FileManager.dll',  # Steam original (GWX copy is patched: 17 bytes)
    'messagenet': r'E:\SH3\GWX\MessageNet.dll',         # docs/messagenet.md
    'bezierwaypoint': r'E:\SH3\vanilla\steam\BezierWaypoint.act',  # == GWX copy, docs/bezierwaypoint.md
    'movietex': r'E:\SH3\vanilla\steam\movietex.act',   # == GWX copy, docs/movietex.md
    'cameramanager': r'E:\SH3\vanilla\steam\CameraManager.act',  # == GWX copy, docs/cameramanager.md
    'eventcamera': r'E:\SH3\vanilla\steam\EventCamera.act',      # == GWX copy, docs/eventcamera.md
    'anim': r'E:\SH3\vanilla\steam\anim.act',           # == GWX copy, docs/anim.md
    'particles': r'E:\SH3\vanilla\steam\Particles.act',  # == GWX copy, docs/particles.md
    'sh3sound': r'E:\SH3\vanilla\steam\SH3Sound.act',   # Steam original (GWX copy is patched), docs/sh3sound.md
    'lipssync': r'E:\SH3\vanilla\steam\LipsSync.act',   # == GWX copy, docs/lipssync.md
    'statemachinectl': r'E:\SH3\vanilla\steam\StateMachineCtl.act',  # == GWX copy, docs/statemachinectl.md
    'effectmanagers': r'E:\SH3\vanilla\steam\EffectManagers.act',    # == GWX copy, docs/effectmanagers.md
    'kernel': r'E:\SH3\GWX\Kernel.dll',                 # == Steam copy; /GL+/LTCG, see docs/kernel.md, ltcgmatch.py
    'envsim': r'E:\SH3\vanilla\steam\EnvSim.act',       # Steam original (GWX copy is patched), docs/envsim.md
    'sh3collisions': r'E:\SH3\vanilla\steam\SH3Collisions.act',  # Steam original (GWX copy is patched), docs/sh3collisions.md
    'sh3sim': r'E:\SH3\vanilla\steam\SH3Sim.act',       # Steam original (GWX copy is patched); /GL+/LTCG, docs/sh3sim.md
    'camerabehavior': r'E:\SH3\vanilla\steam\CameraBehavior.act',  # Steam original (GWX copy is H.sie's), docs/camerabehavior.md
    'sh3controllers': r'E:\SH3\vanilla\steam\SH3Controllers.act',  # == GWX copy, docs/sh3controllers.md
    'sound': r'E:\SH3\vanilla\steam\Sound.act',         # == GWX copy; Vorbis/EAX are VC6 blobs, docs/sound.md
    'multiplayer': r'E:\SH3\vanilla\steam\Multiplayer.act',  # == GWX copy, docs/multiplayer.md
    'intro': r'E:\SH3\vanilla\steam\Intro.dll',         # == GWX copy, docs/intro.md
}
# progress reports: read (other TUs' bindings) and written here.  SH3MATCH_PROGRESS overrides the
# root; SH3MATCH_REPORT_DIR (optional) sends this run's report elsewhere, leaving PROGRESS read-only
# (A/B runs against a frozen snapshot).
PROGRESS = os.environ.get('SH3MATCH_PROGRESS') or toolpaths.PROGRESS
REPORT_DIR = os.environ.get('SH3MATCH_REPORT_DIR') or None
# per-process scratch directories (object file, cl's TMP, any .pdb) live below this root (on E:)
TMP_ROOT = os.environ.get('SH3MATCH_TMP') or os.path.join(toolpaths.BUILD, 'tmp')
DEFAULT_FLAGS = '/nologo /c /O2 /MD /GS /EHsc /W3'
# the tag names the module (SH3 for sh3.exe; any word, e.g. MISSIONENGINE, for a DLL image)
DYN_INIT = re.compile(r'^_\$E\d+$')   # cl's dynamic initializer / atexit thunk names
ANNOT = re.compile(r'^\s*//\s*(FUNCTION|STUB)\s*:\s*(?:SH3|[A-Z][A-Z0-9_]*)\s+0x([0-9a-fA-F]+)')


def find_build_json(cpp):
    d = os.path.dirname(os.path.abspath(cpp))
    while True:
        p = os.path.join(d, 'build.json')
        if os.path.exists(p):
            return d, json.load(open(p))
        nd = os.path.dirname(d)
        if nd == d:
            raise SystemExit('no build.json above %s' % cpp)
        d = nd


def to_build_path(path):
    """E:\\SH3\\src\\x -> E:\\ubi_projects\\x (the path the original compiler saw)."""
    ap = os.path.abspath(path)
    # only through an alias of THIS tree (a worktree's src must not be compiled through the main checkout's alias)
    if ap.lower().startswith(SRC_ROOT.lower()) and os.path.realpath(BUILD_ROOT).lower() == os.path.realpath(SRC_ROOT).lower():
        return BUILD_ROOT + ap[len(SRC_ROOT):]
    return ap


def make_workdir(tag='sh3match'):
    """A fresh per-process scratch directory below TMP_ROOT (the caller removes it).

    cl's TMP no longer comes from here but from cltmp (fixed length 34, whatever the tag or root).
    The name still has a fixed length (pid printed as exactly 5 digits): it used to be cl's TMP, and the
    length of TMP changes c1xx's heap layout (one more 64 KB PCH block at some lengths) and with
    it the order of pointer-ordered generated functions -- SimData's adjustor thunks flipped
    whenever the pid had 3 digits (TMP 32 instead of 34 characters: docs/simdata.md "Tenth
    pass", the flaky test_relink_simdata).  Uniqueness comes from mkdtemp's random suffix."""
    os.makedirs(TMP_ROOT, exist_ok=True)
    return tempfile.mkdtemp(prefix='%s.%05d.' % (tag, os.getpid() % 100000), dir=TMP_ROOT)


def _retry(fn, tries=60, delay=0.05):
    """Run fn(), retrying PermissionError: on Windows a report that another process is
    os.replace'ing (or has open while this one replaces it) is briefly inaccessible."""
    for i in range(tries):
        try:
            return fn()
        except PermissionError:
            if i == tries - 1:
                raise
            time.sleep(delay)


def load_json(path):
    def rd():
        with open(path) as f:
            return json.load(f)
    return _retry(rd)


def write_json_atomic(path, obj, **kw):
    """Write via a unique temp file in the same directory + os.replace (retried), so concurrent
    writers and readers never see a partial file or collide on the temp name."""
    d = os.path.dirname(path) or '.'
    fd, tmp = tempfile.mkstemp(prefix=os.path.basename(path) + '.', suffix='.%d.tmp' % os.getpid(), dir=d)
    try:
        with os.fdopen(fd, 'w') as f:
            json.dump(obj, f, **kw)
        _retry(lambda: os.replace(tmp, path))
    except BaseException:
        try:
            os.remove(tmp)
        except OSError:
            pass
        raise


def compile_tu(cpp, proj_dir, cfg, out_obj, workdir=None):
    """Compile with the .pdb (should the flags ask for /Zi) in a per-process scratch directory:
    `workdir` if given, else a private one removed afterwards; cl's TMP/TEMP always comes from
    cltmp (fixed length).  Concurrent compiles then share nothing but the source tree (cl runs in the project directory so that
    __FILE__ matches; without /Zi, /FA or /Yc it writes nothing there)."""
    own = workdir is None
    if own:
        workdir = make_workdir('cl')
    try:
        return _compile_tu(cpp, proj_dir, cfg, out_obj, workdir)
    finally:
        if own:
            shutil.rmtree(workdir, ignore_errors=True)


def tu_options(cfg, rel):
    """The build.json "tu_options" entry of one TU (key: its path below the project, '/' or '\\',
    or its basename), else {}.  Per-TU compile options (2026-11-10, network pages):
      "flags":   flags appended after the project's (a /ObN replaces the project's /ObN);
      "defines": extra /D names;
      "pch":     {"header": .., "source": ..}: the TU is /Yu with its own precompiled header (the
                 project's "pch" users list does not apply to it); false/null: no PCH at all.
    TUs without an entry compile exactly as before."""
    opts = cfg.get('tu_options') or {}
    r = rel.replace('\\', '/').lower()
    for k, v in opts.items():
        if k.replace('\\', '/').lower() in (r, os.path.basename(r)):
            return v
    return {}


def tu_flags(cfg, rel):
    """(cl flags without the PCH switches, the PCH config that applies to this TU or None)."""
    opts = tu_options(cfg, rel)
    flags = cfg.get('flags', DEFAULT_FLAGS).split()
    extra = opts.get('flags', '').split()
    if any(f[:3].lower() == '/ob' for f in extra):
        flags = [f for f in flags if f[:3].lower() != '/ob']
    flags += extra
    for d in list(cfg.get('defines', [])) + list(opts.get('defines', [])):
        flags.append('/D' + d)
    if 'pch' in opts:
        pch = dict(opts['pch'], users=[os.path.basename(rel)]) if opts['pch'] else None
    else:
        pch = cfg.get('pch')
        if pch and os.path.basename(rel).lower() not in {u.lower() for u in pch.get('users', ())}:
            pch = None
    return flags, pch


def _compile_tu(cpp, proj_dir, cfg, out_obj, workdir):
    """Run cl on one TU (and its /Yc PCH first, if any) from the original build path; return cl's stdout."""
    cwd = to_build_path(proj_dir)
    rel = os.path.relpath(os.path.abspath(cpp), proj_dir)
    src = cfg.get('source_prefix', '.\\') + rel
    flags, pch = tu_flags(cfg, rel)
    for inc in cfg.get('includes', []):
        flags += ['/I', toolpaths.tool_path(inc)]     # E:/tools/.. -> SH3_TOOLS (unchanged by default)
    if any(f[:3].upper() == '/ZI' for f in flags) and not any(f[:3].lower() == '/fd' for f in flags):
        flags.append('/Fd' + os.path.join(workdir, 'vc70.pdb'))   # else cl writes vc70.pdb into cwd
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    # Optional precompiled header (build.json "pch": {"header": "StdAfx.h", "source": "StdAfx.cpp",
    # "users": ["A.cpp", ...]}): for a listed TU the PCH source is first compiled /Yc into `workdir`,
    # then the TU /Yu with it (docs/multiplayer.md, seventh pass).  Projects without "pch" unchanged.
    # (tu_flags: a "tu_options" entry may give the TU its own PCH or none.)
    if pch:
        pfile = os.path.join(workdir, 'sh3match_pch.pch')
        psrc = cfg.get('source_prefix', '.\\') + pch.get('source', 'StdAfx.cpp')
        r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe')] + flags +
                      ['/Yc' + pch.get('header', 'StdAfx.h'), '/Fp' + pfile,
                       '/Fo' + os.path.join(workdir, 'sh3match_pch.obj'), psrc],
                      cwd=cwd, env=env, capture_output=True, text=True)
        if r.returncode:
            sys.stderr.write(r.stdout + r.stderr)
            raise SystemExit('PCH compile failed')
        flags += ['/Yu' + pch.get('header', 'StdAfx.h'), '/Fp' + pfile]
    # cl's TMP/TEMP: a private directory of the fixed length cltmp.TMP_LEN (not `workdir`, whose
    # length depends on the caller's tag and root): the length moves c1xx's output (cltmp.py).
    # For /Yc, cltmp.run deletes the exact /Fp target first: a stale .pch keeps its old order.
    r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe')] + flags + ['/Fo' + out_obj, src], cwd=cwd, env=env,
                  capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit('compile failed')
    return r.stdout


def annotations(cpp):
    """[(kind 'FUNCTION'|'STUB', address, line number)] of the annotation lines of a source file."""
    out = []
    with open(cpp, encoding='latin1') as f:
        for n, line in enumerate(f, 1):
            m = ANNOT.match(line)
            if m:
                out.append((m.group(1), int(m.group(2), 16), n))
    return out


def compiled_functions(obj):
    """[(symbol name, section)] for code COMDATs/sections that start with a function symbol."""
    out = []
    for sec in obj.sections:
        if not sec.chars & 0x20 or not sec.data:
            continue
        for s in obj.symbols:
            if s.secnum == sec.index and s.value == 0 and s.is_function and not (
                    s.sclass == SYM_CLASS_STATIC and s.name == sec.name):
                out.append((s.name, sec))
                break
    return out


def function_lines(cpp, obj, funcs):
    """Best-effort {symbol: source line} from cl's .debug$S line info is not
    available without /Zi, so approximate: the line of the first source line that
    contains the function's undecorated name followed by '('."""
    import re as _re
    text = open(cpp, encoding='latin1').read().splitlines()
    out = {}
    for name, sec in funcs:
        m = _re.match(r'\?{1,2}([A-Za-z_0-9]+)@(?:([A-Za-z_0-9]+)@)?', name)
        if not m:
            continue
        member = m.group(1)
        cls = m.group(2)
        if name.startswith('??0') or name.startswith('??1'):
            member = ('~' if name.startswith('??1') else '') + member
            if name.startswith('??1'):
                # '??1X@@...': the regex above took the '1' into the name.  (Only destructors
                # are fixed: constructor overloads would all bind to the first ctor's line,
                # which changes established tie-breaks.)
                member = '~' + name[3:].split('@')[0]
            pat = _re.compile(r'\b%s::%s\s*\(' % (_re.escape(member.lstrip('~')), _re.escape(member)))
        else:
            pat = _re.compile(r'(\b%s::)?\b%s\s*\(' % (_re.escape(cls) if cls else '', _re.escape(member)))
        for n, line in enumerate(text, 1):
            if pat.search(line) and not line.strip().startswith('//'):
                out[name] = n
                break
    return out


def definition_lines(cpp, funcs, lines):
    """{symbol: set of candidate definition lines}, for the "defined directly below an annotation"
    binding phase only (function_lines stays as it is for the established line-distance
    tie-breaks).  Members: every line with `Class::member(` (ctors `X::X(`, dtors `X::~X(`), so an
    in-class declaration or an earlier call does not hide the out-of-line definition; overloads
    share the set.  Other functions: function_lines' first occurrence."""
    import re as _re
    text = open(cpp, encoding='latin1').read().splitlines()
    out = {}
    for name, sec in funcs:
        pat = None
        m = _re.match(r'\?\?([01])([A-Za-z_0-9]+)@', name)
        if m:
            cls = m.group(2)
            pat = r'\b%s::%s%s\s*\(' % (_re.escape(cls), '~' if m.group(1) == '1' else '', _re.escape(cls))
        else:
            m = _re.match(r'\?([A-Za-z_0-9]+)@([A-Za-z_0-9]+)@', name)
            if m:
                pat = r'\b%s::%s\s*\(' % (_re.escape(m.group(2)), _re.escape(m.group(1)))
        found = set()
        if pat:
            rx = _re.compile(pat)
            found = {n for n, line in enumerate(text, 1)
                     if rx.search(line) and not line.strip().startswith('//')}
        elif _re.match(r'\?[A-Za-z_0-9]+@@', name) and name in lines:
            # free function: function_lines' first occurrence, if it starts a line (a definition,
            # not a call; a member's or a template member's `x->Name(` call must never count:
            # SdMusic's GetState body calls IsKindOf 3 lines below its annotation)
            ln = lines[name]
            if not text[ln - 1][:1].isspace():
                found = {ln}
        out[name] = found
    return out


def binding_candidates(obj, funcs, lines, annot_lines):
    """Drop inline-function copies that cannot exist in the linked image.

    cl emits out-of-line COMDAT copies (selection ANY) of inline functions even
    when only .debug$F refers to them; /OPT:REF discards those at link time, so
    they must not compete for annotated addresses.  A copy is kept when code or
    data in this object references it, or when an annotation sits directly above
    its definition (an inline helper the original really emitted here).
    """
    referenced = set()
    for sec in obj.sections:
        if sec.name.startswith('.debug') or sec.name == '.drectve':
            continue
        for r in sec.relocs:
            referenced.add(obj.symbol_by_index[r.symidx].name)
    keep = []
    for name, sec in funcs:
        # EH funclets/handlers (.text$x: __unwindfunclet$..., __ehhandler$..., __catch$...)
        # are compiler-generated companions of their function, never what an annotation means
        if sec.name.startswith('.text$x') or name.startswith(('__unwindfunclet$', '__ehhandler$', '__catch$')):
            continue
        is_any_comdat = sec.is_comdat and sec.comdat_sel == 2
        if is_any_comdat and name not in referenced:
            fl = lines.get(name)
            if fl is None or not any(0 < fl - al <= 3 for al in annot_lines):
                continue
        keep.append((name, sec))
    return keep


_STARTS = {}


INIT_TABLES = {'sh3exe': (0x53b000, 0x53b2b0)}   # .CRT$XC*/XI* initializer pointer tables


def known_function_starts(image_key, img=None):
    """Function entry points known for an image: Ghidra's functions, every address
    annotated in any TU's progress report, and the CRT initializer table entries
    (Ghidra misses many small functions and the .text$yc/$yd stubs)."""
    if image_key not in _STARTS:
        import glob
        s = set()
        analysis = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'analysis', image_key)
        p = os.path.join(analysis, 'functions.jsonl')
        if os.path.exists(p):
            with open(p) as f:
                for line in f:
                    s.add(int(json.loads(line)['entry'], 16))
        # Ghidra function starts that lie inside another function (tools/data/bogus_starts/<image>.json,
        # each with its evidence): dropped from Ghidra's set only (a report annotation still counts)
        p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'bogus_starts', image_key + '.json')
        if os.path.exists(p):
            with open(p) as f:
                s.difference_update(int(k, 16) for k in json.load(f))
        for rep in glob.glob(os.path.join(PROGRESS, image_key, '**', '*.json'), recursive=True):
            try:
                for fn in load_json(rep)['functions']:
                    s.add(int(fn['address'], 16))
            except (ValueError, KeyError, TypeError, OSError):
                pass
        # function starts Ghidra missed that follow a compiled function without int3 padding
        # (library members are not 16-aligned), recorded by hand with their evidence
        # (tracked in git, unlike re/analysis: tools/data/extra_starts/<image>.json)
        p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'extra_starts', image_key + '.json')
        if os.path.exists(p):
            with open(p) as f:
                s.update(int(k, 16) for k in json.load(f))
        if img is not None and image_key in INIT_TABLES:
            lo, hi = INIT_TABLES[image_key]
            for va in range(lo, hi, 4):
                v = img.u32(va)
                if v:
                    s.add(v)
        _STARTS[image_key] = s
    return _STARTS[image_key]


_IMAGE_ANNOTS = {}


def image_annotations(image_key):
    """{normcase(tu): {address}} for every TU of an image: all .cpp below silenthunter_root whose
    nearest build.json names `image_key` (work folders starting with '_' are skipped)."""
    if image_key not in _IMAGE_ANNOTS:
        root = os.path.join(SRC_ROOT, 'silenthunter_root')
        image_of = {}
        out = {}
        for d, dirs, files in os.walk(root):
            dirs[:] = sorted(x for x in dirs if not x.startswith('_'))
            img = image_of.get(os.path.dirname(d))
            if 'build.json' in files:
                try:
                    with open(os.path.join(d, 'build.json')) as f:
                        img = json.load(f).get('image', 'sh3exe')
                except ValueError:
                    pass
            image_of[d] = img
            if img != image_key:
                continue
            for f in files:
                if f.endswith('.cpp'):
                    p = os.path.join(d, f)
                    addrs = {ad for k, ad, ln in annotations(p)}
                    if addrs:
                        out[os.path.normcase(os.path.relpath(p, root))] = addrs
        _IMAGE_ANNOTS[image_key] = out
    return _IMAGE_ANNOTS[image_key]


def foreign_owners(image_key, tu, annots_by_tu=None, progress_dir=None):
    """{symbol: {address}} owned by the image's OTHER TUs: a function another TU binds with a
    MATCH (its progress report) to an address that TU still annotates.  An external COMDAT exists
    once in a linked image, so this TU's copy of such a symbol can only be at that address: it
    must never be bound to one of this TU's annotations by similarity (e.g. game\\Locations.cpp's
    compiled ??1logic_error, whose surviving copy 0x480ff0 is annotated in PageNetLobby.cpp,
    must not take Locations' STUB 0x50c6c0), and calls to it resolve to the owner's address."""
    import glob
    if annots_by_tu is None:
        annots_by_tu = image_annotations(image_key)
    me = os.path.normcase(tu)
    out = {}
    for rep in glob.glob(os.path.join(progress_dir or PROGRESS, image_key, '**', '*.json'), recursive=True):
        try:
            r = load_json(rep)
            other = os.path.normcase(r['tu'])
            fns = r['functions']
        except (ValueError, KeyError, TypeError, OSError):
            continue
        if other == me or other not in annots_by_tu:
            continue
        for fn in fns:
            sym = fn.get('symbol')
            if fn.get('status') != 'MATCH' or not sym or sym.startswith(('_$', '$')):
                continue
            try:
                ad = int(fn['address'], 16)
            except (KeyError, ValueError, TypeError):
                continue
            if ad in annots_by_tu[other]:
                out.setdefault(sym, set()).add(ad)
    return out


def foreign_twins(funcs, names, img, foreign_addrs):
    """{name: {address}}: compiled functions (restricted to `names`) whose bytes, relocation
    fields aside, are identical to the original at an address another TU annotates.  That copy
    (or a twin differing only in relocation targets) is the one the original kept, so such a
    function is no candidate for a merely similar annotation of this TU (game\\Locations.cpp's
    ??1length_error, identical to ~logic_error 0x480ff0 annotated in PageNetLobby.cpp, would
    otherwise take the CNets::Load STUB 0x50c6c0)."""
    heads = {}
    out = {}
    for name, sec in funcs:
        if name not in names or not sec.data:
            continue
        covered = set()
        for r in sec.relocs:
            covered.update(range(r.offset, r.offset + 4))
        probe = [i for i in range(min(len(sec.data), 16)) if i not in covered]
        for b in foreign_addrs:
            h = heads.get(b)
            if h is None:
                h = heads[b] = read_upto(img, b, 16)
            if any(i >= len(h) or h[i] != sec.data[i] for i in probe):
                continue
            orig = read_upto(img, b, len(sec.data))
            if len(orig) == len(sec.data) and similarity(sec, orig) == 1.0:
                out.setdefault(name, set()).add(b)
    return out


_VFT = {}


def exported_vftables(image_key):
    """{'??_7X@@6B@': va} from the image's export table (empty for an EXE without exports)."""
    if image_key not in _VFT:
        out = {}
        try:
            import pefile
            pe = pefile.PE(IMAGES[image_key], fast_load=True)
            pe.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
            base = pe.OPTIONAL_HEADER.ImageBase
            for s in getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None).symbols if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else []:
                if s.name and s.name.startswith(b'??_7'):
                    out[s.name.decode()] = base + s.address
        except Exception:
            out = {}
        _VFT[image_key] = out
    return _VFT[image_key]


def read_upto(img, addr, n):
    """img.read clipped at the end of the mapped section (a long candidate tried near the end
    of a small DLL's .text would otherwise run into the unmapped gap before .rdata)."""
    sec = img.section_of(addr)
    if sec is not None:
        n = min(n, sec[1] + max(sec[2], sec[4]) - addr)
    return img.read(addr, n)


def implied_addresses(obj, funcs, exact, img):
    """{function name: {address}} that the relocations of exactly matching bindings
    [(address, index into funcs)] encode for calls/references to this object's functions."""
    names = {n for n, s in funcs}
    out = {}
    for addr, fi in exact:
        sec = funcs[fi][1]
        orig = read_upto(img, addr, len(sec.data))
        for r in sec.relocs:
            sym = obj.symbol_by_index[r.symidx]
            if sym.name not in names or sym.name == funcs[fi][0] or r.offset + 4 > len(orig):
                continue
            field = struct.unpack_from('<i', sec.data, r.offset)[0]
            o = struct.unpack_from('<i', orig, r.offset)[0]
            if r.type == 0x06:
                found = (o - field) & 0xFFFFFFFF
            elif r.type == 0x14:
                found = (addr + r.offset + 4 + o - field) & 0xFFFFFFFF
            else:
                continue
            out.setdefault(sym.name, set()).add(found)
    return out


def reloc_targets(obj, sec, addr, img):
    """[(symbol name, address)] that the original bytes at `addr` encode for the DIR32/REL32
    relocations of `sec`."""
    orig = read_upto(img, addr, len(sec.data))
    out = []
    for r in sec.relocs:
        if r.offset + 4 > len(orig) or r.type not in (0x06, 0x14):
            continue
        sym = obj.symbol_by_index[r.symidx]
        field = struct.unpack_from('<i', sec.data, r.offset)[0]
        o = struct.unpack_from('<i', orig, r.offset)[0]
        if r.type == 0x06:
            found = (o - field) & 0xFFFFFFFF
        else:
            found = (addr + r.offset + 4 + o - field) & 0xFFFFFFFF
        out.append((sym.name, found))
    return out


def data_mismatches(obj, sec, addr, img):
    """Number of relocations of `sec` into this TU's own string literals (.rdata, no external
    name) whose contents differ from the original bytes at the address the original encodes.
    Breaks ties between byte-identical candidates such as TObjectCreator's GetName (returns a
    literal) and GetCreator (returns the creator): EnvSim SEnvMgr 0x1000b300-0x1000b370."""
    bad = 0
    for r in sec.relocs:
        if r.type != 0x06:
            continue
        sym = obj.symbol_by_index[r.symidx]
        if sym.secnum <= 0:
            continue
        tsec = obj.section(sym.secnum)
        if tsec.chars & 0x20 or tsec.chars & 0x80 or not tsec.name.startswith('.rdata') or tsec.relocs:
            continue
        orig = read_upto(img, addr, len(sec.data))
        if r.offset + 4 > len(orig):
            continue
        field = struct.unpack_from('<i', sec.data, r.offset)[0]
        found = (struct.unpack_from('<i', orig, r.offset)[0] - field) & 0xFFFFFFFF
        want = bytes(tsec.data[sym.value + field:])     # found = the symbol's address
        if not want:
            continue
        try:
            got = read_upto(img, found + field, len(want))
        except Exception:
            got = b''
        bad += got != want
    return bad


def reloc_consistency(obj, sec, addr, img, bound, db):
    """Number of relocations whose target is known (bound function or import) and
    agrees with what the original bytes at `addr` encode."""
    ok = 0
    for name, found in reloc_targets(obj, sec, addr, img):
        tgt = bound.get(name)
        if tgt is None:
            tgt = db.address_of(name)
        ok += tgt is not None and found == tgt
    return ok


def assign_pairs(pair_list):
    """Greedy best-first assignment over sorted pair tuples (..., annotation index, function
    index), element 1 = -similarity: {annotation index: (function index, similarity)}."""
    ta, tf = {}, set()
    for p in pair_list:
        ai, fi = p[-2], p[-1]
        if ai in ta or fi in tf:
            continue
        ta[ai] = (fi, -p[1])
        tf.add(fi)
    return ta


def resolve_ties(pairs, annots, funcs, obj, img, db, vftables, known_foreign, max_rounds=8,
                 defined_here=frozenset()):
    """Bind annotations to compiled functions from the scored `pairs` [(phase, -similarity,
    line distance, annotation index, function index)] (sorted), returning (bindings, the last
    rescored pair list).

    First pass: phase, similarity, line distance.  Then ties between byte-identical candidates
    (e.g. ??_G deleting dtors that differ only in which dtor/vtable they reference) are broken by
    checking their relocations against the current bindings, the import table (db), the exported
    vftables and the functions other TUs own (known_foreign {name: address}), repeated with each
    pass's bindings until they stop changing: a tie can depend on a binding that is itself only
    made by a reloc-consistency pass (SimData RandomUnits' `sub ecx,0x38; jmp 0x100108c0` thunks
    need ??_ECRandomUnitGroup bound to 0x100108c0, itself a tie between `??_E` twins).
    Among candidates still tied on reloc consistency, one whose external copy another TU owns at
    a different address ranks last (StdAfx's ??_ECAirGroup is byte-identical, relocations
    included, to ??_ECUnitGroup at 0x100156f0, but the real one is Equipment's 0x100060f0).  It
    must not outrank reloc consistency: two TUs that both claim a symbol (a CONFLICT) would each
    demote their own correct, reloc-consistent binding (OrdnanceUnit's ?Save@COrdnanceUnit@@WCA).
    Last tie-break before the indices (fableL17): among exact candidates equal in everything above,
    one whose class-qualified definition (`Class::member(`, definition_lines) stands 1-3 lines below
    the annotation (`defined_here`, {(annotation index, function index)}) wins over one that only
    shares the member name: gameinfo's out-of-line `CGameInfo::OnEvent2` 0x4e1a10 against the
    byte-identical base `CGameEventListener::OnEvent2`, which has the same first source line by
    function_lines' pattern and a lower COMDAT index.  Measured over all 169 TUs: no other binding moves."""
    taken_a = assign_pairs(pairs)
    # an ANY-selection COMDAT nothing in the object references is dropped by /OPT:REF; among
    # otherwise tied candidates it ranks after a referenced twin (NetResults 0x48dae0: the leaf
    # `_Copy_backward_opt` kept by binding_candidates' annotation-line rule vs the referenced,
    # byte-identical `copy_backward` that link keeps)
    referenced = set()
    secs = getattr(obj, 'sections', None)
    for sec in (secs if secs is not None else [s for n, s in funcs]):
        if getattr(sec, 'name', '').startswith('.debug') or getattr(sec, 'name', '') == '.drectve':
            continue
        for r in sec.relocs:
            referenced.add(obj.symbol_by_index[r.symidx].name)
    unref = {fi for fi, (n, sec) in enumerate(funcs)
             if getattr(sec, 'is_comdat', False) and getattr(sec, 'comdat_sel', 0) == 2 and n not in referenced}
    # relocation targets each pair's original bytes encode, computed once (only ties use them)
    encoded = {}
    baddata = {}
    for phase, neg, dist, ai, fi in pairs:
        key = (annots[ai][1], fi)
        if key not in encoded:
            encoded[key] = reloc_targets(obj, funcs[fi][1], annots[ai][1], img)
            if neg == -1.0:
                baddata[key] = data_mismatches(obj, funcs[fi][1], annots[ai][1], img)

    def known_targets(taken):
        # {symbol: address} the relocations may be checked against: the current bindings, then
        # exported vftables and foreign-owned functions (setdefault: a binding wins)
        t = {funcs[fi][0]: annots[ai][1] for ai, (fi, s) in taken.items()}
        for vname, vaddr in vftables.items():
            t.setdefault(vname, vaddr)
        for fname, faddr in known_foreign.items():
            t.setdefault(fname, faddr)
        # vftables the exactly matching non-deleting functions encode (a constructor's or
        # destructor's vptr store): breaks ties between ??_G twins that differ only in their
        # vftable (Multiplayer GSMessage.cpp, 2026-11 tenth pass: SByteFifo/CStaticMessage)
        for ai, (fi, s) in taken.items():
            if s != 1.0 or funcs[fi][0].startswith(('??_G', '??_E')):
                continue
            for sname, found in encoded.get((annots[ai][1], fi), ()):
                if sname.startswith('??_7'):
                    t.setdefault(sname, found)
        return t

    def rescore(targets):
        # re-sort the pairs with the tie-break keys inserted after (phase, -similarity): reloc
        # consistency, bad referenced data, foreign-owned elsewhere, unreferenced COMDAT, line
        # distance, class-qualified definition below the annotation
        out = []
        for phase, neg, dist, ai, fi in pairs:
            addr = annots[ai][1]
            rc = 0
            for sname, found in encoded[(addr, fi)]:
                tgt = targets.get(sname)
                if tgt is None:
                    tgt = db.address_of(sname)
                rc += tgt is not None and found == tgt
            misplaced = int(funcs[fi][0] in known_foreign and known_foreign[funcs[fi][0]] != addr)
            out.append((phase, neg, -rc, baddata.get((addr, fi), 0), misplaced, int(fi in unref), dist,
                        int(neg == -1.0 and (ai, fi) not in defined_here), ai, fi))
        out.sort()
        return out

    seen = [taken_a]
    rescored = None
    for _ in range(max_rounds):
        rescored = rescore(known_targets(taken_a))
        nxt = assign_pairs(rescored)
        if nxt == taken_a:
            break
        taken_a = nxt
        if nxt in seen:   # oscillation: stop with this pass's result
            break
        seen.append(nxt)
    return taken_a, rescored


def similarity(sec, orig):
    """Fraction of the section's bytes equal to the original at the same offset (relocation fields count as equal)."""
    covered = set()
    for r in sec.relocs:
        covered.update(range(r.offset, r.offset + 4))
    n = len(sec.data)
    same = sum(1 for i in range(min(n, len(orig))) if i in covered or sec.data[i] == orig[i])
    return same / max(n, 1)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('--show', action='store_true')
    a = ap.parse_args(argv)
    proj_dir, cfg = find_build_json(a.cpp)
    image_key = cfg.get('image', 'sh3exe')
    img = Image(IMAGES[image_key])
    base = os.path.join(SRC_ROOT, 'silenthunter_root')
    try:
        tu = os.path.relpath(os.path.abspath(a.cpp), base)
    except ValueError:          # another drive
        tu = os.path.abspath(a.cpp)
    # the report goes to <report tree>\<image>\<tu dir>: a source outside the tree (another checkout, a copy)
    # would give a '..' path that leaves the report tree and lands next to someone's sources
    if os.path.isabs(tu) or tu == os.pardir or tu.startswith(os.pardir + os.sep):
        raise SystemExit('sh3match: %s is not below %s; set SH3_ROOT to the checkout it belongs to'
                         % (os.path.abspath(a.cpp), base))
    out_dir = os.path.join(REPORT_DIR or PROGRESS, image_key, os.path.dirname(tu))
    os.makedirs(out_dir, exist_ok=True)
    # per-process scratch directory (object, cl's TMP): several processes may run at once,
    # on the same or different TUs
    work = make_workdir()
    try:
        return _main(a, proj_dir, cfg, image_key, img, tu, out_dir, work)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def _main(a, proj_dir, cfg, image_key, img, tu, out_dir, work):
    """Compile, bind annotations to compiled functions, verify each, print and write the report."""
    out_obj = os.path.join(work, '%s.obj' % os.path.splitext(os.path.basename(tu))[0])
    compile_tu(a.cpp, proj_dir, cfg, out_obj, workdir=work)
    obj = CoffObject.load(out_obj)
    funcs = compiled_functions(obj)
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(IMAGES[image_key]))
    report = {'tu': tu, 'image': image_key, 'functions': []}
    # Global assignment of annotations to compiled functions: score every pair, then
    # take pairs best-first (ties prefer the function defined closest after the
    # annotation line).  Greedy per-annotation binding let small functions (e.g. an
    # out-of-line operator delete) steal the address of a not-yet-matching one.
    annots = annotations(a.cpp)
    lines = function_lines(a.cpp, obj, funcs)
    likely = {n for n, s in binding_candidates(obj, funcs, lines, [ln for k, ad, ln in annots])}
    deflines = definition_lines(a.cpp, funcs, lines)
    # external functions another TU of the image already owns (see foreign_owners) are never
    # bound to this TU's annotations by similarity (only exactly, or at the owner's address)
    external = {s.name for s in obj.symbols if s.sclass == SYM_CLASS_EXTERNAL and s.secnum > 0}
    owners = foreign_owners(image_key, tu)
    foreign = {name: owners[name] for name, sec in funcs if name in external and name in owners}
    # ... nor are external functions identical to the original at another TU's annotated
    # address (see foreign_twins)
    mine = {os.path.normcase(tu)}
    own_addrs = {ad for k, ad, ln in annots}
    foreign_addrs = sorted({ad for t, ads in image_annotations(image_key).items() if t not in mine
                            for ad in ads} - own_addrs)
    # (this TU's own annotations count too: a copy identical to one of them was folded into it
    # by /OPT:ICF, e.g. Locations' NetMap _Buynode into MineMap's)
    twins = foreign_twins(funcs, external - set(foreign), img, foreign_addrs + sorted(own_addrs))
    pairs = []
    for ai, (kind, addr, line) in enumerate(annots):
        head = img.read(addr, 10)
        ehstub_site = head[0] == 0xB8 and head[5] == 0xE9   # mov eax, FuncInfo; jmp handler
        for fi, (name, sec) in enumerate(funcs):
            score = similarity(sec, read_upto(img, addr, len(sec.data)))
            if score < 1.0 and (name in twins or (name in foreign and addr not in foreign[name])):
                continue
            # EH funclets/handlers (.text$x) only bind exactly, or to an EH-stub-shaped site;
            # otherwise they would steal ordinary functions' (STUB) annotations
            is_eh = sec.name.startswith('.text$x') or name.startswith(('__unwindfunclet$', '__ehhandler$', '__catch$'))
            if is_eh and score < 1.0 and not ehstub_site:
                continue
            # compiler-generated array ctor/dtor iterators (??_H ??_I ??_L ??_M) bind only
            # exactly; otherwise they steal the annotations of not-yet-matching functions
            if name.startswith(('??_H', '??_I', '??_L', '??_M')) and score < 1.0:
                continue
            # ... and so do the dynamic initializers / atexit thunks (_$E<n>): about 11 bytes, mostly
            # relocations, so they score ~73% at almost any address and stole the annotations of
            # bigger, not-yet-matching functions (SH3Sound, EffectManagers, Particles, ...)
            if DYN_INIT.match(name) and score < 1.0:
                continue
            fl = lines.get(name)
            dist = (fl - line) if fl is not None and fl >= line else 10 ** 6
            # phase 0: exact matches from any candidate; phase 1: likely-real functions defined
            # directly below the annotation (1-3 lines: the annotation convention); phase 2: other
            # likely-real functions; phase 3: unreferenced inline copies (see binding_candidates).
            # Phase 1 exists because similarity is positional: one size change early in a big
            # function drops it below ~20%, under a tiny unrelated function's prologue-plus-relocs
            # ~30% (SH3Sound's Gust::Get lost its annotation to a TRuntime Clone).
            if score == 1.0:
                phase = 0
            elif name in likely:
                phase = 1 if any(0 < d - line <= 3 for d in deflines.get(name, ())) else 2
            else:
                phase = 3
            pairs.append((phase, -score, dist, ai, fi))
    pairs.sort()
    # functions owned by another TU: their single surviving copy is a known target
    known_foreign = {n: next(iter(a)) for n, a in foreign.items() if len(a) == 1}
    # exported vftables of a DLL image are known targets too: they separate byte-identical
    # twins that differ only in which vftable they store (e.g. ~CTypeID / ~CMissEngineObj)
    defined_here = {(ai, fi) for ai, (kind, addr, line) in enumerate(annots) for fi, (name, sec) in enumerate(funcs)
                    if any(0 < d - line <= 3 for d in deflines.get(name, ()))}
    taken_a, rescored = resolve_ties(pairs, annots, funcs, obj, img, db, exported_vftables(image_key),
                                     known_foreign, defined_here=defined_here)
    # Third pass: a function whose address the exactly bound functions' relocations imply
    # (a call from a 100% candidate) is not bound by similarity anywhere else.  Without this,
    # a candidate excluded above leaves its STUB annotation to e.g. a callee the TU defines,
    # and the binding then breaks the exact caller's relocation.
    implied = implied_addresses(obj, funcs, [(annots[ai][1], fi) for ai, (fi, s) in taken_a.items() if s == 1.0],
                                img)
    if implied:
        rescored = [p for p in rescored if p[1] == -1.0 or len(implied.get(funcs[p[-1]][0], ())) != 1
                    or annots[p[-2]][1] in implied[funcs[p[-1]][0]]]
        taken_a = assign_pairs(rescored)
    bound = []
    for ai, (kind, addr, line) in enumerate(annots):
        if ai not in taken_a:
            report['functions'].append({'address': '%08x' % addr, 'line': line, 'status': 'MISSING'})
            continue
        fi, score = taken_a[ai]
        name = funcs[fi][0]
        db.bind(name, addr, source='annotation')
        bound.append((kind, addr, line, name, score))
    # place this TU's copies of foreign-owned functions at the owner's address, so relocations
    # to them are checked against it (they are not reported: the owning TU verifies them)
    bound_names = {b[3] for b in bound}
    for fname, faddr in known_foreign.items():
        if fname not in bound_names and db.address_of(fname) is None:
            db.bind(fname, faddr, source='foreign')
    results = {r.name: r for r in match_object(out_obj, img, db)}
    # A compiled function that reproduces only a prefix of the original must not
    # pass: the original has to end where the compiled code ends (int3 padding,
    # a known function start, or the end of the section).
    starts = known_function_starts(image_key, img) | {ad for k, ad, ln in annots}
    for kind, addr, line, name, score in bound:
        r = results.get(name)
        if r is None or not r.ok:
            continue
        end = addr + r.size
        sec = img.section_of(end - 1)
        at_section_end = sec is not None and end >= sec[1] + sec[2]
        if not (at_section_end or end in starts or img.read(end, 1) == b'\xcc'):
            r.size_mismatch = (r.size, -1)   # original continues past the compiled code
    ok = 0
    sec_of = dict(compiled_functions(obj))
    for kind, addr, line, name, score in bound:
        r = results.get(name)
        status = 'MATCH' if r and r.ok else 'DIFF'
        # referenced constants (relocation fields are masked above): a MATCH that loads a different
        # __real@ / string literal / const object than the original is reported as CONST
        consts = []
        if status == 'MATCH' and name in sec_of:
            consts = constcheck.const_mismatches(obj, sec_of[name], addr, img)
            if consts:
                status = 'CONST'
        ok += status == 'MATCH'
        entry = {'address': '%08x' % addr, 'line': line, 'symbol': name, 'kind': kind, 'status': status,
                 'size': len(r.byte_diffs) if False else None, 'similarity': round(score, 3)}
        if r:
            entry['size'] = r.size
            entry['inferred'] = {k: '%08x' % v for k, v in r.inferred.items() if not k.startswith('<')}
            entry['byte_diffs'] = len(r.byte_diffs)
            entry['reloc_errors'] = [[o, s, str(e), str(f)] for o, s, e, f in r.reloc_errors]
        if consts:
            entry['const_mismatches'] = [constcheck.describe(m) for m in consts]
        report['functions'].append(entry)
        if status == 'CONST':
            print('%-5s %08x line %-5d %s (code matches; referenced constant differs: %s)' % (
                status, addr, line, name, '; '.join(constcheck.describe(m) for m in consts)))
        else:
            print('%-5s %08x line %-5d %s %s' % (status, addr, line, name,
                                                  '' if status == 'MATCH' else '(similarity %.0f%%, %d byte diffs, %d reloc errors)' % (
                                                      score * 100, len(r.byte_diffs) if r else -1,
                                                      len(r.reloc_errors) if r else -1)))
        if a.show and r and not r.ok:
            show_diff(out_obj, img, r)
            for o, s, e, f in r.reloc_errors:
                print('      reloc @+%#x %s expected %s found %s' % (o, s, e, f))
    # Emission order: a pure source build lays COMDATs out in object order, so the
    # bound functions must appear in the .obj in ascending original address order.
    # (Hybrid builds splice by address and do not depend on this.)  Report, not fail
    # (saved in the report: layouts/sh3exe full members need it).
    sec_order = {name: k for k, (name, sec) in enumerate(compiled_functions(obj))}
    seq = [addr for kind, addr, line, name, score in sorted(bound, key=lambda b: sec_order.get(b[3], 1 << 30))]
    out_of_order = [hex(b) for a, b in zip(seq, seq[1:]) if b < a]
    report['emission_out_of_order'] = out_of_order
    # write the report atomically (concurrent runs of the same TU must not interleave)
    rep_path = os.path.join(out_dir, os.path.splitext(os.path.basename(tu))[0] + '.json')
    write_json_atomic(rep_path, report, indent=1)
    # SH3MATCH_OBJ_DIR (optional): keep the compiled object at <dir>\<tu>.obj for checks that need
    # the object beside the report (build/sh3recheck.py's binding check, tools/bindcheck.py)
    if os.environ.get('SH3MATCH_OBJ_DIR'):
        keep = os.path.join(os.environ['SH3MATCH_OBJ_DIR'], image_key, os.path.splitext(tu)[0] + '.obj')
        os.makedirs(os.path.dirname(keep), exist_ok=True)
        _retry(lambda: shutil.copyfile(out_obj, keep))
    if a.show:   # keep the object only when a diff was requested (the work dir is removed)
        # outside re\progress (reports only); copies older than 6 h are swept here
        keep = os.path.join(r'E:\SH3\build', 'show_obj')
        try:
            os.makedirs(keep, exist_ok=True)
            cutoff = time.time() - 6 * 3600
            for old in os.listdir(keep):
                p = os.path.join(keep, old)
                if os.path.getmtime(p) < cutoff:
                    os.remove(p)
            shutil.copyfile(out_obj, os.path.join(keep, '%s.%d.obj' % (
                os.path.splitext(os.path.basename(tu))[0], os.getpid())))
        except OSError:
            pass
    total = len(report['functions'])
    print('%s: %d/%d annotated functions match' % (tu, ok, total))
    if out_of_order:
        print('  note: %d function(s) emitted before a lower-addressed one (pure source build needs address order): %s'
              % (len(out_of_order), ', '.join(out_of_order[:8])))
    return 0 if ok == total else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
