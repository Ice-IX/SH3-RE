"""Verify that the engine public headers reproduce sh3.exe's DLL imports exactly.

For every engine DLL sh3.exe imports from, compile E:\\SH3\\src\\tests\\headers\\test_<dll>.cpp
(which references every imported symbol through the headers, see gen_tests.py) with the
original compiler and flags, and compare the external symbols of the object with the
import table of sh3.exe:

  * import reached from sh3.exe code through `call/jmp/mov [__imp_X]`   -> the object must
    reference __imp_X (the header declares it dllimport);
  * import reached from code only through the jmp thunk (call X)         -> the object must
    reference plain X and must NOT reference __imp_X (not dllimport);
  * import reached only from vtables (thunk address stored in .rdata)    -> either form;
  * every C++ symbol the object references that names an engine DLL must be an export of
    that DLL (a mismatch means a wrong signature/class-key/access/const in a header).

usage: check_imports.py [-v] [dll ...]          exit status 1 on any mismatch

Objects are written to %TEMP%\\sh3_check_imports.  Prints a "TOTAL n/m" line and the vtable slot
test count (header_guard.py parses both).  Verification tool for the shared engine headers.
"""
import os
import struct
import sys

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'layouts'))
from cc import compile_tu  # noqa: E402
from coff import CoffObject, SYM_CLASS_EXTERNAL  # noqa: E402
from iatrefs import iat_sites  # noqa: E402
from image import Image  # noqa: E402

EXE = r'E:\SH3\vanilla\sh3.exe.vanilla'
IMPORTS = r'E:\SH3\re\analysis\sh3exe_imports.tsv'
TESTS = r'E:\SH3\src\tests\headers'
OUT = os.path.join(os.environ.get('TEMP', TESTS), 'sh3_check_imports')
IAT = (0x51d000, 0x51da74)
# jmp [iat] thunk runs (same as layouts/sh3exe.py THUNK_RUNS)
THUNK_RUNS = [
    (0x4d6640, 0x4d68ec), (0x50ecb4, 0x50ed4a), (0x517590, 0x5175d2), (0x5175e0, 0x5175e6),
    (0x51781e, 0x517824), (0x5178de, 0x5178ea), (0x517936, 0x517954), (0x517a44, 0x517a56),
    (0x517ade, 0x517ae4), (0x517b48, 0x517b4e), (0x517c0c, 0x517c18), (0x517f64, 0x5180f6),
    (0x519ff2, 0x51a00a), (0x51a04a, 0x51a050), (0x51a0b6, 0x51a0bc),
]
DLL_FILES = {
    'Kernel.dll': r'E:\SH3\GWX\Kernel.dll',
    'MessageNet.dll': r'E:\SH3\GWX\MessageNet.dll',
    'SimData.dll': r'E:\SH3\GWX\SimData.dll',
    'FileManager.dll': r'E:\SH3\vanilla\steam\FileManager.dll',
    'Utils.dll': r'E:\SH3\GWX\Utils.dll',
    'DrawLib.dll': r'E:\SH3\GWX\DrawLib.dll',
    'StateMachine.dll': r'E:\SH3\GWX\StateMachine.dll',
    'MissionEngine.dll': r'E:\SH3\GWX\MissionEngine.dll',
    'Intro.dll': r'E:\SH3\GWX\Intro.dll',
    'movietex.act': r'E:\SH3\GWX\movietex.act',
}
TEST_STEM = {
    'Kernel.dll': 'kernel', 'MessageNet.dll': 'messagenet', 'SimData.dll': 'simdata',
    'FileManager.dll': 'filemanager', 'Utils.dll': 'utils', 'DrawLib.dll': 'drawlib',
    'StateMachine.dll': 'statemachine', 'MissionEngine.dll': 'missionengine',
    'Intro.dll': 'intro', 'movietex.act': 'movietex',
}
# symbols a test object may legitimately reference that no engine DLL exports
ALLOWED_PREFIXES = ('??2@', '??3@', '??_U@', '??_V@', '??_L@', '??_M@', '?v@?$Tst_Arg', '__purecall', '___security_cookie',
                    '@__security_check_cookie', '___CxxFrameHandler', '__except_list', '___CxxThrow',
                    '__fltused', '___report_rangecheckfailure', '??_7type_info', '?terminate@@',
                    '__imp__purecall', '__RTC', '__chkstk', '__CxxThrowException', '_atexit',
                    '___CppXcptFilter', '__imp__')


def exe_usage():
    """{mangled import: (direct_sites, thunk_code_calls, thunk_data_refs)}"""
    img = Image(EXE)
    by_slot = {}
    for ln in open(IMPORTS):
        p = ln.rstrip('\n').split('\t')
        by_slot[int(p[1], 16)] = (p[0], p[2], p[3])
    sites = iat_sites(img, *IAT)
    in_thunk = lambda va: any(a <= va < b for a, b in THUNK_RUNS)
    usage = {v[1]: [0, 0, 0] for v in by_slot.values()}
    thunk_of = {}
    for a, b in THUNK_RUNS:
        for va in range(a, b, 6):
            slot = struct.unpack_from('<I', img.read(va + 2, 4))[0]
            thunk_of[va] = by_slot[slot][1]
    for field, slot in sites.items():
        if not in_thunk(field):
            usage[by_slot[slot][1]][0] += 1
    # code references to thunks: E8/E9 rel32 in .text
    name, va, vs, raw, rs = img.section('.text')
    t = img.raw[raw:raw + min(vs, rs)]
    for i in range(len(t) - 5):
        if t[i] in (0xE8, 0xE9):
            tgt = (va + i + 5 + struct.unpack_from('<i', t, i + 1)[0]) & 0xFFFFFFFF
            if tgt in thunk_of and not in_thunk(va + i):
                usage[thunk_of[tgt]][1] += 1
    # data references (vtables) to thunks
    for sec in img.sections:
        if sec[0] in ('.rdata', '.data'):
            sname, sva, svs, sraw, srs = sec
            d = img.raw[sraw:sraw + min(svs, srs)]
            for i in range(0, len(d) - 3, 4):
                v = struct.unpack_from('<I', d, i)[0]
                if v in thunk_of:
                    usage[thunk_of[v]][2] += 1
    return by_slot, usage


def dll_exports():
    out = {}
    for dll, path in DLL_FILES.items():
        pe = pefile.PE(path, fast_load=True)
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
        out[dll] = set(e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name)
    return out


def obj_externals(path):
    obj = CoffObject.load(path)
    defined = set(s.name for s in obj.symbols if s.secnum > 0)
    return set(s.name for s in obj.symbols
               if s.secnum == 0 and s.sclass == SYM_CLASS_EXTERNAL and s.name not in defined)


def coff_name(mangled, imp):
    # C++ names are used verbatim; C names get the leading underscore.
    base = mangled if mangled.startswith('?') else '_' + mangled
    return ('__imp_' + base) if imp else base


def main(argv):
    verbose = '-v' in argv
    want = [a for a in argv if not a.startswith('-')]
    by_slot, usage = exe_usage()
    exports = dll_exports()
    all_exports = {}
    for dll, names in exports.items():
        for n in names:
            all_exports.setdefault(n, dll)
    os.makedirs(OUT, exist_ok=True)
    total = ok_total = 0
    bad = 0
    for dll in DLL_FILES:
        if want and dll not in want and TEST_STEM[dll] not in want:
            continue
        imports = [(m, d) for (dl, m, d) in by_slot.values() if dl == dll]
        src = os.path.join(TESTS, 'test_%s.cpp' % TEST_STEM[dll])
        obj = os.path.join(OUT, 'test_%s.obj' % TEST_STEM[dll])
        try:
            compile_tu(src, obj)
        except SystemExit as e:
            print('%-18s COMPILE FAILED (%s)' % (dll, e))
            bad += len(imports)
            total += len(imports)
            continue
        ext = obj_externals(obj)
        ok = 0
        problems = []
        for m, d in imports:
            direct, tcalls, tdata = usage[m]
            has_imp = coff_name(m, True) in ext
            has_plain = coff_name(m, False) in ext
            if direct:
                good = has_imp
                why = 'needs __imp_ reference (dllimport)'
            elif tcalls:
                good = has_plain and not has_imp
                why = 'needs plain reference, no __imp_ (not dllimport)'
            else:
                good = has_imp or has_plain
                why = 'not referenced'
            if good:
                ok += 1
            else:
                problems.append('  MISSING %s: %s [direct=%d thunkcalls=%d vtbl=%d imp=%d plain=%d]\n          %s'
                                % (m, why, direct, tcalls, tdata, has_imp, has_plain, d))
        # symbols naming this DLL's classes that the DLL does not export
        imported = set(m for m, d in imports)
        for s in sorted(ext):
            base = s[6:] if s.startswith('__imp_') else s
            name = base if base.startswith('?') else base[1:]
            if s.startswith(ALLOWED_PREFIXES) and not (s.startswith('__imp_') and name in all_exports):
                if not s.startswith('__imp_'):
                    continue
            if name in all_exports:
                if all_exports[name] == dll and name not in imported and verbose:
                    problems.append('  note: references export not imported by sh3.exe: %s' % s)
                continue
            if 'Tst_' in s:
                continue
            if s.startswith('?') or s.startswith('__imp_'):
                problems.append('  UNKNOWN %s (no engine DLL exports it: signature mismatch?)' % s)
        nbad = sum(1 for p in problems if p.startswith('  MISSING') or p.startswith('  UNKNOWN'))
        bad += nbad
        total += len(imports)
        ok_total += ok
        print('%-18s %3d/%3d imports verified%s' % (dll, ok, len(imports), '' if not nbad else '  (%d problems)' % nbad))
        for p in problems:
            print(p)
    print('TOTAL %d/%d engine imports verified' % (ok_total, total))
    if not want or 'vtables' in want:
        bad += check_vtables()
    return 1 if bad else 0


# Real sh3.exe functions reconstructed in test_vtables.cpp (must match byte for byte).
VTABLE_MATCHES = [
    ('?InstantSave@TstMsgE@@UAEHPAVIMessenger@MsgNet@@QBD1@Z', 0x40a660),
    ('?Reset@TstNetObj@@QAEXXZ', 0x40abd0),
    ('?TstTimeCompr@@YAXXZ', 0x402900),
    ('?Shutdown@TstInit@@QAEXXZ', 0x401650),
    ('?Load@TstTimeComprCfg@@QAEXPAVCIniFile@@@Z', 0x4d7620),
]


def check_vtables():
    """Compile test_vtables.cpp; check the displacement of the virtual call in every
    Tst_V_<class>_<method>_<hexoffset> function and match the reconstructed sh3.exe
    functions.  Returns the number of failures."""
    import capstone
    from match import match_object
    from symbols import SymbolDB, imports_of
    src = os.path.join(TESTS, 'test_vtables.cpp')
    obj = os.path.join(OUT, 'test_vtables.obj')
    try:
        compile_tu(src, obj)
    except SystemExit as e:
        print('test_vtables.cpp COMPILE FAILED (%s)' % e)
        return 1
    co = CoffObject.load(obj)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    fails = n = 0
    for s in co.symbols:
        if not s.name.startswith('?Tst_V_') or s.secnum <= 0:
            continue
        label = s.name[1:s.name.index('@')]
        want = int(label.rsplit('_', 1)[1], 16)
        data = bytes(co.sections[s.secnum - 1].data)[s.value:]
        disp = None
        for ins in md.disasm(data, 0):
            if ins.mnemonic == 'call' and ins.op_str.startswith('dword ptr [e') and ins.op_str[11:14] != 'ip ':
                op = ins.op_str[11:-1]
                disp = int(op.split('+')[1].strip(), 16) if '+' in op else 0
                break
            if ins.mnemonic == 'jmp' and ins.op_str.startswith('dword ptr [e'):
                op = ins.op_str[11:-1]
                disp = int(op.split('+')[1].strip(), 16) if '+' in op else 0
                break
            if ins.mnemonic == 'ret':
                break
        n += 1
        if disp != want:
            fails += 1
            print('  VTABLE %s: virtual call at +%s, expected +%#x' % (label[7:], 'none' if disp is None else '%#x' % disp, want))
    print('vtable slot tests: %d/%d ok' % (n - fails, n))
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(EXE))
    for name, addr in VTABLE_MATCHES:
        db.bind(name, addr, source='check_vtables')
    img = Image(EXE)
    want_names = set(name for name, addr in VTABLE_MATCHES)
    m = 0
    for r in match_object(obj, img, db):
        if r.name in want_names:
            print('  %s %08x %s' % ('MATCH' if r.ok else 'DIFF ', r.address, r.name))
            m += r.ok
    print('sh3.exe functions with engine virtual calls matched: %d/%d' % (m, len(VTABLE_MATCHES)))
    return fails + (len(VTABLE_MATCHES) - m)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
