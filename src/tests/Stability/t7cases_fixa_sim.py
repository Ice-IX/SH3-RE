r"""t7cases_fixa_sim.py: emulator cases (run_t7_fixa.py) of round 2's slice "fix_a", part SIM (SH3Sim.act, sh3.exe's
game/*, A2-SIM, GW-*): the category A fixes whose check sits inside one function, run as run_t7.py's shape (off =
1.4b, Enabled=1 normal = 1.4b, the FIX_STATUS trigger: no fault and the fallback).
Globals are given to both sides as the case's data ((1.4b address, our symbol, bytes)); the off check verifies the
addresses against 1.4b.
"""
import struct

from t7emu import written
from t7cases import regs, returned
from t7cases_fixa import args

# =========================================================================== game/scene.cpp: SIM-215
G_LOADING, G_ERRORS = 0x005661b8, 0x00566238       # 1.4b: char g_szLoading[0x80], g_szLoadErrors[0x400]
S_LOADING, S_ERRORS = '?g_szLoading@@3PADA', '?g_szLoadErrors@@3PADA'


# cdecl strstr(hay, needle) for the emulator (msvcr71's is an import: stubbed otherwise)
STRSTR = bytes.fromhex('565753' '8B742410' '8B7C2414' '803F00' '741E' '89F3' '89F9' '8A01' '84C0' '7410' '3A03' '7504'
                       '43' '41' 'EBF2' '803E00' '740B' '46' 'EBE6' '89F0' 'EB06' '89F0' 'EB02' '31C0' '5B5F5E' 'C3')


def _intrinsics():
    import emucheck
    emucheck.INTRINSICS.setdefault('imp:msvcr71.dll!strstr', STRSTR)


def _load_data(loading, errors):
    return [(G_LOADING, S_LOADING, loading.ljust(0x80, b'\0')[:0x80]),
            (G_ERRORS, S_ERRORS, errors.ljust(0x400, b'\0')[:0x400])]


ADD_NORMAL = [(b'data/a.dat', b''), (b'data/a.dat', b'data/b.dat,'), (b'data/a.dat', b'data/b.dat,data/a.dat,'),
              (b'x' * 0x70, b'y' * 0x300)]


def _add_cases(sets):
    _intrinsics()
    return [(regs(), args(), {}, {}, _load_data(l, e)) for l, e in sets]


def _with_data(pair, data, fn):
    pair.data = data
    try:
        return fn()
    finally:
        pair.data = ()


def _new_va(pair, sym):
    return pair.new.by_name[sym]


def _add_trigger(pair, f):
    _intrinsics()
    out = []
    # a name of 0x7f characters: 1.4b's strcat(g_szLoading, ",") puts its NUL at g_szLoading[0x80] = g_szLoadErrors[0]
    data = _load_data(b'n' * 0x7f, b'')
    ro = _with_data(pair, data, lambda: pair.run_orig(f, regs(), args(), {}))
    rn = _with_data(pair, data, lambda: pair.run_new(f, regs(), args(), {}, (), True))
    lo, er = _new_va(pair, S_LOADING), _new_va(pair, S_ERRORS)
    out.append(('a 0x7f-character name: not appended, nothing written past g_szLoading (1.4b: %s, writes %s)' % (
        ro['outcome'], 'g_szLoadErrors[0]' if G_ERRORS in ro['writes'] else 'no list byte'),
        returned(rn) and not any(lo <= a < lo + 0x80 or er <= a < er + 0x400 for a in rn['writes'])
        and G_LOADING + 0x7f in ro['writes'] and G_ERRORS in ro['writes']))
    # a list of 0x3f0 characters and a 20-character name: 1.4b writes past the 1 KB list
    data = _load_data(b'm' * 20, b'e' * 0x3f0)
    ro = _with_data(pair, data, lambda: pair.run_orig(f, regs(), args(), {}))
    rn = _with_data(pair, data, lambda: pair.run_new(f, regs(), args(), {}, (), True))
    out.append(('a 20-character name to a list of 0x3f0: not appended (1.4b writes past g_szLoadErrors[0x3ff]: %s)' % (
        any(a >= G_ERRORS + 0x400 for a in ro['writes'] if a < G_ERRORS + 0x500)),
        returned(rn) and not any(er <= a < er + 0x500 for a in rn['writes'])
        and any(G_ERRORS + 0x400 <= a < G_ERRORS + 0x500 for a in ro['writes'])))
    return out


REPORT_NORMAL = [(b'data/a.dat', b'data/a.dat,'), (b'', b'data/b.dat,data/a.dat,'), (b'z', b'q,')]


IAT_WRITEMESSAGE = 0x0051d470     # 1.4b: the IAT slot of Kernel's data export WriteMessage (a function pointer)
WHAT = 0x00680000


CALLBACK = 0x00690000
IMP_WRITEMESSAGE = 'kernel.dll!?WriteMessage@@3P6AXPAD@ZA'


def _report_ov():
    """The argument "what" ("Scene") and the callback variable: its IAT slot (data, below) points to CALLBACK,
    which holds a non-NULL function pointer (the call through it is a stub)."""
    return {WHAT: b'Scene\0', CALLBACK: struct.pack('<I', CALLBACK + 0x10)}


def _report_data(pair, loading, errors):
    """g_szLoading / g_szLoadErrors, and both sides' IAT slot of Kernel's WriteMessage (emucheck fills IAT slots
    with zero-filled fake targets, which overlays do not reach) set to CALLBACK."""
    nslot = next(a for a, n in pair.new.pe.iat.items() if n.lower() == IMP_WRITEMESSAGE.lower())
    return _load_data(loading, errors) + [(IAT_WRITEMESSAGE, nslot, struct.pack('<I', CALLBACK))]


def _report_cases(pair, sets):
    return [(regs(), args(WHAT), _report_ov(), {}, _report_data(pair, l, e)) for l, e in sets]


def _report_trigger(pair, f):
    # an empty list (ReportLoadErrors without an AddLoadError): 1.4b writes '.' at g_szLoadErrors[-1]
    # (= g_szLoading[0x7f]); ours makes the list "." and clears it
    data = _report_data(pair, b'', b'')
    ov = _report_ov()
    ro = _with_data(pair, data, lambda: pair.run_orig(f, regs(), args(WHAT), ov))
    rn = _with_data(pair, data, lambda: pair.run_new(f, regs(), args(WHAT), ov, (), True))
    lo, er = _new_va(pair, S_LOADING), _new_va(pair, S_ERRORS)
    return [('an empty list: no write in front of g_szLoadErrors (1.4b writes %r at its [-1])' % (
        written(ro, G_ERRORS - 1, 1)),
        returned(rn) and lo + 0x7f not in rn['writes'] and written(ro, G_ERRORS - 1, 1) == b'.'
        and written(rn, er, 1) == b'\0')]


CASES = [
    {'name': 'AddLoadError (SIM-215)', 'image': 'sh3exe', 'ova': 0x004d6a30, 'sym': '?AddLoadError@@YAXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-215'], 'entry': 'SIM-215',
     'off': lambda: _add_cases(ADD_NORMAL), 'trigger': _add_trigger,
     'fix_spec': 'trigger: a name of 0x7f characters, or a list that cannot take the name: nothing appended, no '
                 'write past g_szLoading / g_szLoadErrors'},
    {'name': 'ReportLoadErrors (SIM-215)', 'image': 'sh3exe', 'ova': 0x004d6aa0, 'sym': '?ReportLoadErrors@@YAXPAD@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-215'], 'entry': 'SIM-215',
     'off': lambda pair: _report_cases(pair, REPORT_NORMAL), 'trigger': _report_trigger,
     'fix_spec': 'trigger: an empty list: no write at g_szLoadErrors[-1]'},
]
