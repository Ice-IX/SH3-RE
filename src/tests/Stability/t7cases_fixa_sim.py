r"""t7cases_fixa_sim.py: emulator cases (run_t7_fixa.py) of round 2's slice "fix_a", part SIM (SH3Sim.act, sh3.exe's
game/*, A2-SIM, GW-*): the category A fixes whose check sits inside one function, run as run_t7.py's shape (off =
1.4b, Enabled=1 normal = 1.4b, the FIX_STATUS trigger: no fault and the fallback).
Globals are given to both sides as the case's data ((1.4b address, our symbol, bytes)); the off check verifies the
addresses against 1.4b.
"""
import struct

from t7emu import written, wint, fbytes, wfloat
from t7cases import P, regs, returned, f32_, fake_vtable, slot
from t7emu import obj
from t7cases_fixa import args, with_rets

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


# =========================================================================== SH3Sim.act: ~CSimAmmo (SIM-110)
# amun_Bomb's deleting destructor (flags 0: no free) runs ~amun_Bomb -> ~CSimAmmo (inline in 1.4b's 0x1001f060,
# out of line in ours): CSimAmmo m_pRoot +0x44, m_Link +0x58, m_pTargetInfo +0xA0, m_nSlot +0xA4; amun_Bomb's member +0xF4.
S_AP44988 = 0x10044988      # 1.4b: CSimController::s_ap44988[1024]


def _ammo(slot, root=True):
    this = obj(0)
    ov = {this + 0x44: P(this if root else obj(1)), this + 0xa0: P(0), this + 0xa4: P(slot)}
    return regs(ecx=this), args(0), ov


def _ammo_trigger(pair, f):
    rg, a, ov = _ammo(1024)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, (), True)
    tbl = pair.new.by_name['?s_ap44988@CSimController@@2PAPAXA']
    past_o, past_n = S_AP44988 + 0x1000, tbl + 0x1000
    return [('a root without a slot (m_nSlot 1024): no write at s_ap44988[1024] (1.4b writes it: %s)' % (past_o in ro['writes']),
             returned(rn) and past_o in ro['writes'] and not any(past_n <= w < past_n + 4 for w in rn['writes']))]


CASES += [
    {'name': '~CSimAmmo via amun_Bomb (SIM-110)', 'image': 'sh3sim', 'ova': 0x1001f040, 'sym': '??_Gamun_Bomb@@UAEPAXI@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['SIM-110'], 'entry': 'SIM-110',
     'follow': [(0x1001f060, '??1CSimAmmo@@UAE@XZ')],
     'off': lambda: [_ammo(5), _ammo(1023), _ammo(7, root=False), _ammo(1024, root=False)],
     'trigger': _ammo_trigger,
     'fix_spec': 'trigger: m_nSlot 1024 (a root made with the table full): s_ap44988[1024] not written'},
]


# =========================================================================== SH3Sim.act: amun_Bomb (SIM-109)
# amun_Bomb: running +0x3C, m_bMaster +0x50, m_Link.m_pTarget (the carrier) +0x84, m_vVel +0xD4, m_fDelay +0xF0,
# m_List +0xF4; the carrier (unit_Airplane): target +0x2C, m_vV +0xF4, m_nBombs +0x3D0; sObject parent +0x2C.
def _bomb(delay, carrier=True):
    this, plane, ptgt, pparent, tgt = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {this + 0x2c: P(tgt), this + 0x50: bytes([0]), this + 0x84: P(plane if carrier else 0),
          this + 0xf0: fbytes(delay), plane + 0x2c: P(ptgt), plane + 0xf4: fbytes(10.0, 20.0, 30.0),
          plane + 0x3d0: P(3), ptgt + 0x2c: P(pparent)}
    return this, ov


def _release(carrier=True):
    this, ov = _bomb(-1.0, carrier)
    return regs(ecx=this), [f32_(2.0)] + [0] * 11, ov


def _update(delay, dt, carrier=True):
    this, ov = _bomb(delay, carrier)
    return regs(ecx=this), [f32_(dt)] + [0] * 11, ov


def _release_trigger(pair, f):
    rg, a, ov = _release(False)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, (), True)
    return [('a bomb whose carrier is gone (link NULL): released, no bay count written (1.4b: %s)' % ro['outcome'],
             returned(rn) and ro['outcome'] != 'return' and wint(rn, obj(0) + 0xf0) == struct.unpack('<i', struct.pack('<f', 2.0))[0])]


def _update_trigger(pair, f):
    rg, a, ov = _update(0.5, 1.0, False)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, (), True)
    return [('the delay runs out with the carrier gone: the depth-charge update, no reparent / velocity (1.4b: %s)' % ro['outcome'],
             returned(rn) and ro['outcome'] != 'return' and written(rn, obj(0) + 0xd4) is None
             and any('DepthCharge' in n for c in rn['calls'] for n in c['callee']))]


CASES += [
    {'name': 'amun_Bomb::Release (SIM-109)', 'image': 'sh3sim', 'ova': 0x1001f1e0, 'sym': '?Release@amun_Bomb@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-109'], 'entry': 'SIM-109',
     'off': lambda: [_release()], 'trigger': _release_trigger,
     'fix_spec': 'trigger: a NULL carrier link: no bay decrement'},
    {'name': 'amun_Bomb::Update (SIM-109)', 'image': 'sh3sim', 'ova': 0x1001f210, 'sym': '?Update@amun_Bomb@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-109'], 'entry': 'SIM-109',
     'off': lambda: [_update(5.0, 1.0), _update(0.5, 1.0), _update(-1.0, 0.1)], 'trigger': _update_trigger,
     'fix_spec': 'trigger: the delay runs out with a NULL carrier link: the depth-charge update instead of the reparent'},
]


# =========================================================================== SH3Sim.act: wpn_Cannon::RangeAt (SIM-114)
# wpn_Cannon: m_fShellSpeed +0x1BC, m_f1C0 (drag; 0: the vacuum formula) +0x1C0.  Kernel's fastsin / fastcos run as
# the x87 fsin / fcos (imports: stubbed otherwise); log is inline (fyl2x) on both sides.
FAST_TRIG = {'imp:kernel.dll!?fastsin@@YAMM@Z': bytes.fromhex('D9442404' 'D9FE' 'C3'),
             'imp:kernel.dll!?fastcos@@YAMM@Z': bytes.fromhex('D9442404' 'D9FF' 'C3')}


def _trig():
    import emucheck
    for n, code in FAST_TRIG.items():
        emucheck.INTRINSICS.setdefault(n, code)


def _range(speed, drag, elev):
    this = obj(0)
    return regs(ecx=this), [f32_(elev)] + [0] * 11, {this + 0x1bc: fbytes(speed, drag)}


RANGE_NORMAL = [(70.0, 0.0, 0.5), (70.0, 0.02, 0.5), (45.0, 0.01, 0.2), (80.0, 0.05, 1.0), (70.0, 0.02, 0.0)]


def _range_off():
    _trig()
    return [_range(*r) for r in RANGE_NORMAL]


def _range_trigger(pair, f):
    _trig()
    out = []
    for desc, inp in (('a NaN shell speed', (float('nan'), 0.02, 0.5)), ('an infinite drag coefficient', (70.0, float('inf'), 0.5))):
        rg, a, ov = _range(*inp)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        out.append(('%s: the bisection ends (at most 1000 steps; 1.4b: %s)' % (desc, ro['outcome']),
                    returned(rn) and ro['outcome'] == 'timeout'))
    return out


CASES += [
    {'name': 'wpn_Cannon::RangeAt (SIM-114)', 'image': 'sh3sim', 'ova': 0x1000d9b0, 'sym': '?RangeAt@wpn_Cannon@@UAEMM@Z',
     'ret': 'float', 'switches': [], 'fixes': ['SIM-114'], 'entry': 'SIM-114',
     'off': _range_off, 'trigger': _range_trigger,
     'partial': 'RangeAt part; wpn_Cannon::Init\'s 85-degree elevation clamp is not run (Init reads the cannon\'s .sim properties through the property system and binds its barrels, ammunition and sounds from the live ship model)',
     'fix_spec': 'trigger: a bisection that never reaches |f| < 5 (NaN speed, infinite drag) ends after 1000 steps'},
]


# =========================================================================== SH3Sim.act: _SimMan::WaveHeight (SIM-02)
# (this in eax, v in edi on both sides): m_pGame +0x48; the game's water object: m_sea.m_heightScale +0x36C,
# m_scaleY +0x370, m_scaleZ +0x374, geometry +0x2D0 (sGeometry vertices +0x38: 65 x 65 vertices of 12 bytes).
NAN = float('nan')
G_AMPL, G_ATTEN = 0x1003c100, 0x1003c104      # 1.4b: g_fWavesAmplitude, g_fWavesAttenuation
GRID = 65 * 65 * 12
S_AWAVES = 0x10040778     # 1.4b: s_aWaves[65 * 65] (the grid's vertical speeds)


def _wave(x, z, with_v=True):
    this, game, geo, verts, v = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {this + 0x48: P(game), game + 0x36c: fbytes(1.0, 1.0, 1.0), game + 0x2d0: P(geo), geo + 0x38: P(verts),
          v: fbytes(0.5)}
    data = [(G_AMPL, '?g_fWavesAmplitude@@3MA', fbytes(1.0)), (G_ATTEN, '?g_fWavesAttenuation@@3MA', fbytes(0.5))]
    return regs(eax=this, edi=v if with_v else 0), [f32_(x), f32_(z)] + [0] * 10, ov, {}, data


WAVE_NORMAL = [(123.4, -56.7), (0.0, 0.0), (-1000.0, 2500.0), (29.9, 30.1), (1e6, -1e6)]


def _wave_trigger(pair, f):
    out = []
    for desc, x, z in (('a NaN x', NAN, 10.0), ('a NaN z', 5.0, NAN), ('NaN x and z', NAN, NAN)):
        rg, a, ov, _, data = _wave(x, z)
        pair.data = data
        try:
            ro = pair.run_orig(f, rg, a, ov)
            rn = pair.run_new(f, rg, a, ov, (), True)
        finally:
            pair.data = ()
        def outside(r, side, waves=None):
            # reads that are none of the case's objects, the stack or the image (1.4b: also past s_aWaves[65 * 65])
            known = [(obj(0), obj(0) + 0x100), (obj(1), obj(1) + 0x400), (obj(2), obj(2) + 0x40), (obj(3), obj(3) + GRID),
                     (obj(4), obj(4) + 4), (0x00100000, 0x00200000), (side.lo, side.hi)]
            return [k[0] for k in r['reads'] if not any(lo <= k[0] < hi for lo, hi in known)
                    or (waves and waves + 65 * 65 * 4 <= k[0] < side.hi)]
        po, pn = outside(ro, pair.orig, S_AWAVES), outside(rn, pair.new)
        out.append(('%s: the grid reads stay inside the 65 x 65 vertices / waves (1.4b: %d reads outside)' % (desc, len(po)),
                    returned(rn) and not pn and po))
        if __import__('os').environ.get('FIXA_TRACE'):
            print('ro', [hex(a) for a in po][:4], 'rn', [hex(a) for a in pn][:4])
    return out


CASES += [
    {'name': '_SimMan::WaveHeight (SIM-02)', 'image': 'sh3sim', 'ova': 0x100018c0, 'sym': '?WaveHeight@_SimMan@@QAEMMMPAM@Z',
     'ret': 'float', 'switches': [], 'fixes': ['SIM-02'], 'entry': 'SIM-02',
     'follow': [(0x10001f90, '?SimRound@@YAMM@Z')],
     'off': lambda: [_wave(x, z, w) for x, z in WAVE_NORMAL for w in (True, False)], 'trigger': _wave_trigger,
     'fix_spec': 'trigger: NaN positions read a vertex of the 65 x 65 grid (an infinite one maps to index 0 in 1.4b too)'},
]


# =========================================================================== Mission: CRadioMessageList::Load (FA-sim-1)
# A radio file line of 7 numbers and no text: the token scan runs past the line's newline and NUL into the rest of
# g_szRadioLine, so the message's text is the leftover of an earlier, longer line.  1.4b's Load (0x4c8940) runs with
# fgets as an intrinsic that hands out two scripted lines (then sets _IOEOF and returns NULL), sscanf answering 7
# (the numbers are not used), and every other callee stubbed; the CCampaignRadioMsg constructor's text argument shows
# where the text starts.  Fixed by [Stability] FixRadioLineNoText (TEST_DECISIONS.md item 11, 2026-12-16): off (the
# switch at 0, Enabled=0) = 1.4b on the scripted lines and on a missing file; on: the line without a text makes no
# message.
G_RADIOLINE = 0x00554c80        # 1.4b: char g_szRadioLine[0xffff]
RL_CNT, RL_TAB, RL_STR = 0x006b0000, 0x006b0004, 0x006b0100
RADIO_LINES = [b'1940 5 3 12 0 100 0 Same date, later in the file\n', b'1941 1 1 0 0 100 0\n']
FGETS = bytes.fromhex('5657' 'A100006B00' 'FF0500006B00' '83F802' '731C' '8B348504006B00' '8B7C240C'
                      '8A0E' '880F' '46' '47' '84C9' '75F6' '8B44240C' '5F5EC3'
                      '8B4C2414' '83490C10' '31C0' '5F5EC3')


def _radio_ov():
    ov = {RL_CNT: P(0), RL_TAB: P(RL_STR) + P(RL_STR + 0x100), RL_STR: RADIO_LINES[0] + b'\0',
          RL_STR + 0x100: RADIO_LINES[1] + b'\0', obj(1) + 0xc: P(0)}     # obj(1): the FILE (_flag +0xC)
    # the list: m_msgs (TVector +4: m_grow, m_data, m_size, m_capacity) empty with room for 64, m_played empty
    ov[obj(0)] = bytes(4) + P(16) + P(obj(6)) + P(0) + P(64) + bytes(0x14)
    return ov


RADIO_RETS = {'imp:msvcr71.dll!fopen': obj(1), 'imp:msvcr71.dll!sscanf': 7, 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(5),
              '??0CCampaignRadioMsg@@QAE@HHHHHMHPAD00@Z': obj(5)}
RADIO_INSNS = 20000000      # (each line scans the 64 KB buffer for '@' and '^': ~1M instructions)


def _radio_setup(pair):
    import emucheck
    emucheck.INTRINSICS['imp:msvcr71.dll!fgets'] = FGETS      # (run_t7_fixa restores emucheck's tables after the case)
    pair.opts.setdefault('_radio_insns', pair.opts.get('max_insns'))
    pair.opts['max_insns'] = RADIO_INSNS


def _radio_restore(pair):
    keep = pair.opts.pop('_radio_insns', None)
    if keep is None:
        pair.opts.pop('max_insns', None)
    else:
        pair.opts['max_insns'] = keep


def _radio_line_data(pair):
    """The __LINE__ that Load's new(__FILE__, __LINE__) passes to EngAlloc: 1.4b 327, ours the line of that statement
    in Mission/CampaignRadioMessages.cpp (a debug tag only): our push patched to 327 for the comparison."""
    import os
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'silenthunter_root', 'silenthunter3',
                       'src', 'Mission', 'CampaignRadioMessages.cpp')
    line = next(i + 1 for i, ln in enumerate(open(src, encoding='latin-1'))
                if 'new(__FILE__, __LINE__) CCampaignRadioMsg' in ln)
    va = pair.new.by_name['?Load@CRadioMessageList@@QAEXPAD@Z']
    code = pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo]
    k = code.find(b'\x68' + P(line))
    if k < 0:
        raise SystemExit('t7cases_fixa_sim: push %d not found in our CRadioMessageList::Load' % line)
    return [(None, va + k + 1, P(327))]


def _radio_off(pair):
    _radio_setup(pair)
    return [(regs(ecx=obj(0)), args(obj(2)), _radio_ov(), RADIO_RETS, _radio_line_data(pair)),
            (regs(ecx=obj(0)), args(obj(2)), {}, {'imp:msvcr71.dll!fopen': 0})]     # (no file: returns)


def _ctor_texts(r):
    """The text argument (the 8th) of each CCampaignRadioMsg constructor call."""
    return [c['args'][7] for c in r['calls'] if any('CCampaignRadioMsg' in n for n in c['callee']) and len(c['args']) > 7]


def _radio_on(pair, f):
    _radio_setup(pair)
    try:
        ro = with_rets(RADIO_RETS, lambda: pair.run_orig(f, regs(ecx=obj(0)), args(obj(2)), _radio_ov()))
        rn = with_rets(RADIO_RETS, lambda: pair.run_new(f, regs(ecx=obj(0)), args(obj(2)), _radio_ov(),
                                                         ('FixRadioLineNoText',), True))
    finally:
        _radio_restore(pair)
    line = pair.new.by_name['?g_szRadioLine@@3PADA']
    to, tn = _ctor_texts(ro), _ctor_texts(rn)
    want = len(b'1940 5 3 12 0 100 0 Same ')       # "date, later in the file": past line 2's newline and NUL
    return [('1.4b: the line without a text gets the text at g_szRadioLine+%d, the leftover of line 1 (1.4b texts: %s)'
             % (want, ['+%d' % (t - G_RADIOLINE) for t in to]),
             len(to) >= 2 and to[0] == G_RADIOLINE + 20 and to[1] == G_RADIOLINE + want),
            ('switch on: only line 1 makes a message (texts: %s)' % ['+%d' % (t - line) for t in tn],
             returned(rn) and tn == [line + 20])]


CASES += [
    {'name': 'CRadioMessageList::Load leftover text (FA-sim-1)', 'image': 'sh3exe', 'ova': 0x004c8940,
     'sym': '?Load@CRadioMessageList@@QAEXPAD@Z', 'ret': 'void', 'switches': ['FixRadioLineNoText'], 'fixes': [],
     'entry': 'FA-sim-1', 'off': _radio_off, 'teeth_cases': lambda pair: _radio_off(pair)[:1], 'on': _radio_on,
     'fix_spec': 'on (FixRadioLineNoText): a line without a text makes no message (1.4b takes the line buffer\'s '
                 'leftover as its text)'},
]


# =========================================================================== SH3Sim.act: _SimMan::Message (SIM-01)
# SIMMSG_LIGHT (0xF235): the light p1 (a fake sRefTarget: vtable obj(5); IsKindOf (slot 2) answers 1, GetClassID
# (slot 1) the class) goes to m_aLights[m_nLights++] (m_nLights +0x60, m_aLights[50] +0x64; CSimLink::Set a stub).
LIGHT_VT = obj(5)


def _light(n, cls=5):
    this, light = obj(0), obj(1)
    ov = {this + 0x60: P(n), light: P(LIGHT_VT), light + 0x1c: P(obj(2)), obj(2): b'Lamp\0'}
    ov.update(fake_vtable(LIGHT_VT))
    rets = {slot(LIGHT_VT, 2): 1, slot(LIGHT_VT, 1): cls}
    return regs(ecx=this), args(0xF235, light, 0), ov, rets


def _light_trigger(pair, f):
    rg, a, ov, rets = _light(50)
    ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    return [('a 51st light (m_nLights 50): not stored, the count stays 50 (1.4b: %s, count %s)' % (ro['outcome'], wint(ro, obj(0) + 0x60)),
             returned(rn) and wint(rn, obj(0) + 0x60) is None and wint(ro, obj(0) + 0x60) == 51
             and not any('Set@CSimLink' in n for c in rn['calls'] for n in c['callee']))]


CASES += [
    {'name': '_SimMan::Message lights (SIM-01)', 'image': 'sh3sim', 'ova': 0x10001db0, 'sym': '?Message@_SimMan@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-01'], 'entry': 'SIM-01', 'pops': {LIGHT_VT + 0x800 + 16 * 2: 4},
     'off': lambda: [_light(3), _light(49), _light(0, 0xD), _light(7, 0xE)], 'trigger': _light_trigger,
     'fix_spec': 'trigger: a light past the 50 slots is dropped'},
]


# =========================================================================== SH3Sim.act: cmdr_AIShip::ReportContact (SIM-04, SIM-16)
# cmdr_AIShip: m_pRecord +0xA4 (CUnit: m_pGroup +0x74; CUnitGroup: m_pLeader +0x34; the leader CUnit's commander
# +0x04).  The leader's commander (a fake: vtable CMDR_VT; IsKindOf slot 2, ReportContact slot 32) gets the contact.
# p (CAIPoint): m_nKind +0x1C (0: our own path returns false at once).
CMDR_VT = obj(6)


def _report(cmdr, fight=1, group=True, own=False):
    this, rec, grp, leader, p = obj(0), obj(1), obj(2), obj(3), obj(7)
    ov = {this + 0xa4: P(rec), rec + 0x74: P(grp if group else 0), grp + 0x34: P(rec if own else leader), leader + 0x04: P(obj(4) if cmdr else 0),
          obj(4): P(CMDR_VT), p + 0x1c: P(0)}
    ov.update(fake_vtable(CMDR_VT, 40))
    return regs(ecx=this), args(p), ov, {slot(CMDR_VT, 2): fight, slot(CMDR_VT, 32): 1}


def _report_ct_trigger(pair, f):
    rg, a, ov, rets = _report(True)
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    out = [('a fight commander as the leader: the contact is still passed on to it',
            returned(rn) and any(slot(CMDR_VT, 32) in c['callee'] for c in rn['calls']))]
    for desc, inp in (('a leader without a commander', (False,)), ('a leader whose commander is no fight commander', (True, 0))):
        rg, a, ov, rets = _report(*inp)
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        fwd = lambda r: any(slot(CMDR_VT, 32) in c['callee'] for c in r['calls'])
        out.append(('%s: the contact stays with the ship (false), not passed on (1.4b: %s%s)' % (
            desc, ro['outcome'], ', passed to it' if fwd(ro) else ''),
            returned(rn) and not fwd(rn) and (rn['regs']['eax'] & 0xff) == 0 and (ro['outcome'] != 'return' or fwd(ro))))
    return out


CASES += [
    {'name': 'cmdr_AIShip::ReportContact leader (SIM-04, SIM-16)', 'image': 'sh3sim', 'ova': 0x1001aae0,
     'sym': '?ReportContact@cmdr_AIShip@@UAE_NH@Z', 'ret': 'bool', 'switches': [], 'fixes': ['SIM-04', 'SIM-16'],
     'entry': 'SIM-04', 'pops': {CMDR_VT + 0x800 + 16 * 2: 4, CMDR_VT + 0x800 + 16 * 32: 4},
     'off': lambda: [_report(True)], 'normal': lambda: [_report(True, group=False), _report(True, own=True)],
     'trigger': _report_ct_trigger,
     'fix_spec': 'trigger: no leader commander, or one that is no fight commander: the ship keeps the contact'},
]


# =========================================================================== SH3Sim.act: SimAIShipAttack (SIM-05)
# (me in ecx, p in ebx, state in eax; rudder, speed, dt on the stack, both sides.)  me: m_fSkill +0xBC, m_nShip +0xF8
# (the unit: m_Frame.r +0x8C (identity), m_Frame.t +0xB0), m_pFollowGroup +0x164 (CAIShipGroup: m_Link.m_pTarget
# +0x40).  p: m_nFlags +0x14 (1: heard, flank speed), m_f74.. position +0x74, m_fDist +0x98, m_fSpeed +0x9C.
# Kernel's Normalize (float (&dst)[3], const float (&src)[3]) -> length: the real thing as an intrinsic
NORMALIZE = bytes.fromhex('8B4C2408' '8B542404' 'D901' 'D8C8' 'D94104' 'D8C8' 'DEC1' 'D94108' 'D8C8' 'DEC1' 'D9FA'
                          'D901' 'D8F1' 'D91A' 'D94104' 'D8F1' 'D95A04' 'D94108' 'D8F1' 'D95A08' 'C3')


def _norm():
    import emucheck
    emucheck.INTRINSICS.setdefault('imp:kernel.dll!?Normalize@@YAMAAY02M0@Z', NORMALIZE)


def _attack(z, group):
    _norm()
    me, ship, p, st, grp = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {me + 0xbc: fbytes(1.0), me + 0xf8: P(ship), me + 0x164: P(grp if group else 0),
          ship + 0x8c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0),
          ship + 0xb0: fbytes(0, 0, 0), p + 0x14: P(1), p + 0x74: fbytes(0, 0, z),
          p + 0x8c: fbytes(0, 0, 0, 0), p + 0x98: fbytes(z, 0), st: fbytes(0), obj(5): fbytes(0), obj(6): fbytes(0)}
    if group:
        ov[grp + 0x40] = P(group)
    return regs(ecx=me, ebx=p, eax=st), args(obj(5), obj(6), f32_(0.5)), ov


def _attack_trigger(pair, f):
    out = []
    for desc, z in (('beyond 600 m (the slot-release branch)', 1000.0), ('50-500 m ahead (the slot-taking branch)', 300.0)):
        rg, a, ov = _attack(z, 0)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        out.append(('no hunt group (m_pFollowGroup 0), contact %s: returns, no group access (1.4b: %s)' % (desc, ro['outcome']),
                    returned(rn) and ro['outcome'] != 'return'))
    return out


CASES += [
    {'name': 'SimAIShipAttack group (SIM-05)', 'image': 'sh3sim', 'ova': 0x1001bfa0,
     'sym': '?SimAIShipAttack@@YGXPAVcmdr_AIShip@@PAVCAIPoint@@PAM22M@Z', 'ret': 'void', 'switches': [],
     'fixes': ['SIM-05'], 'entry': 'SIM-05',
     'off': lambda: [_attack(z, g) for z in (1000.0, 300.0) for g in (obj(0), obj(7))], 'trigger': _attack_trigger,
     'fix_spec': 'trigger: no hunt group: both group branches skipped'},
]


# =========================================================================== SH3Sim.act: unit_Submarine::SetEngines (SIM-11)
# (this in eax, e in edi, both sides.)  m_pRecs +0x320 (SShipRec, 0x20 bytes: m_fOrder +0x00, m_pOwner +0x04, the
# second record's order +0x20), m_nRecs +0x324, m_Battery left / capacity +0x3A0 / +0x398 (doubles), the controller
# m_n340 +0x340 (0).  SetChargeMode is vtable slot 44 (a fake vtable SUB_VT).
SUB_VT = obj(5)


def _engines(n, recs=True):
    this, r, e = obj(0), obj(1), obj(2)
    ov = {this: P(SUB_VT), this + 0x320: P(r if recs else 0) + P(n), this + 0x340: P(0),
          this + 0x398: struct.pack('<dd', 100.0, 50.0), r: fbytes(0.75) + bytes(0x3c) + fbytes(0.25)}
    ov.update(fake_vtable(SUB_VT, 48))
    return regs(eax=this, edi=e), args(), ov


def _engines_trigger(pair, f):
    out = []
    for desc, n, recs in (('one propeller record (a one-screw boat)', 1, True), ('no propeller records (m_pRecs NULL)', 0, False)):
        rg, a, ov = _engines(n, recs)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        out.append(('%s: no order written past the records (1.4b: %s%s)' % (
            desc, ro['outcome'], ', writes record [1]' if obj(1) + 0x20 in ro['writes'] else ''),
            returned(rn) and obj(1) + 0x20 not in rn['writes'] and
            (ro['outcome'] != 'return' or obj(1) + 0x20 in ro['writes'])))
    return out


CASES += [
    {'name': 'unit_Submarine::SetEngines (SIM-11)', 'image': 'sh3sim', 'ova': 0x10009d70,
     'sym': '?SetEngines@unit_Submarine@@QAEXPAUSShip300@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['SIM-11'],
     'entry': 'SIM-11', 'pops': {SUB_VT + 0x800 + 16 * 44: 4},
     'off': lambda: [_engines(2), _engines(4)], 'trigger': _engines_trigger,
     'fix_spec': 'trigger: fewer than two propeller records: the second record is not written'},
]


# =========================================================================== SH3Sim.act: obj_Funnel::Init (SIM-12)
# obj_Funnel: target (the funnel sObject) +0x2C (geometry +0x28: bboxMax[1] +0x80; parent +0x2C; local.t +0x5C),
# m_Link.m_pTarget (the ship) +0x84, m_pSmoke +0xAC (0: no clone), m_nShaft +0xB0, m_Smoke.m_pTarget +0xE0 (CSimLink::Set
# and the inline SimCloneAt run for real).  The ship: m_Engine.m_pRpmRatios +0x308, m_nRecs +0x324.
# CSimAttached::Init answers 0, FindController the controller obj(2), SimFindCtl the particle effect obj(3) (vtable
# FUN_VT: Bind is slot 14).
FUN_VT = obj(5)
SMOKE_VT = obj(11)      # the smoke template m_pSmoke obj(9): Clone (slot 5) answers the clone obj(10)


def _funnel(shaft, nrecs, ratios=True):
    this, ship, fo = obj(0), obj(1), obj(4)
    ov = {this + 0x2c: P(fo), this + 0x84: P(ship), this + 0xac: P(obj(9)) + P(shaft), this + 0xe0: P(0), obj(9): P(SMOKE_VT),
          fo + 0x28: P(obj(6)) + P(0), fo + 0x5c: fbytes(1, 2, 3), obj(6) + 0x80: fbytes(4.0),
          ship + 0x308: P(obj(8) if ratios else 0), ship + 0x324: P(nrecs), obj(3): P(FUN_VT)}
    ov.update(fake_vtable(FUN_VT, 20))
    ov.update(fake_vtable(SMOKE_VT, 8))
    return regs(ecx=this), args(), ov


def _funnel_rets(pair):
    return {'?Init@CSimController@@UAEHXZ': 0, '?Init@CSimAttached@@UAEHXZ': 0,
            '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z': obj(2),
            '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z': obj(3), slot(SMOKE_VT, 5): obj(10)}


def _funnel_trigger(pair, f):
    out = []
    bind = lambda r: any(slot(FUN_VT, 14) in c['callee'] for c in r['calls'])
    for desc, inp in (('a boat without propeller records (the shaft clamps to index -1)', (0, 0)),
                      ('shaft 2 of 3 with no rpm ratio array (a NULL source)', (2, 3, False))):
        rg, a, ov = _funnel(*inp)
        ro = with_rets(_funnel_rets(pair), lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(_funnel_rets(pair), lambda: pair.run_new(f, rg, a, ov, (), True))
        out.append(('%s: Init fails (1), no smoke binding (1.4b: %s%s)' % (desc, ro['outcome'], ', bound' if bind(ro) else ''),
                    returned(rn) and rn['regs']['eax'] == 1 and not bind(rn) and bind(ro)))
    return out


CASES += [
    {'name': 'obj_Funnel::Init shaft (SIM-12)', 'image': 'sh3sim', 'ova': 0x1002f980, 'sym': '?Init@obj_Funnel@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-12'], 'entry': 'SIM-12', 'pops': {FUN_VT + 0x800 + 16 * 14: 24},
     'follow': [(None, '?SimCloneAt@@YAPAUsObject@@PAU1@0MMM@Z'), (0x10002120, '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z')],   # (SimCloneAt inline in 1.4b; m_pSmoke 0: returns 0)
     'off': lambda pair: [_funnel(*s) + (_funnel_rets(pair),) for s in ((0, 2), (1, 2), (5, 2), (0, 1), (0, 1, False))],
     'trigger': _funnel_trigger,
     'fix_spec': 'trigger: a shaft index that clamps to -1, or a shaft > 0 without the rpm ratio array: no binding, Init 1'},
]


# =========================================================================== SH3Sim.act: unit_Ship / unit_Submarine copy (SIM-13)
# The copy constructors run inside Clone (thiscall on both sides; the constructors' own register conventions differ
# between the builds, so they are followed, not called directly).  EngAlloc answers the copy obj(1); the source obj(0)
# has no propeller records (+0x320 / +0x324 0: no second EngAlloc) and its owned arrays: the engine's m_pRpmRatios /
# m_pPropDamage +0x308 / +0x30C, the submarine's m_Motors.m_p8 / m_pPropDamage +0x378 / +0x37C.  obj_Hydro's copy
# constructor is a stub.
SHIP_ARR = (0x308, 0x30c)
SUB_ARR = (0x378, 0x37c)


def _clone(arrays, owned=True):
    src = obj(0)
    ov = {src + 0x320: P(0) + P(0)}
    for i, o in enumerate(arrays):
        ov[src + o] = P(obj(2 + i) if owned else 0)
    return regs(ecx=src), args(), ov, {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(1)}


def _clone_trigger(arrays, kind):
    def run(pair, f):
        rg, a, ov, rets = _clone(arrays)
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        got = [wint(rn, obj(1) + o) for o in arrays]
        was = [wint(ro, obj(1) + o) for o in arrays]
        return [('a %s source owning its arrays: the copy\'s %s are 0 (1.4b shares them: %s)' % (
            kind, ' / '.join('+0x%X' % o for o in arrays), ', '.join('0x%08x' % (w or 0) for w in was)),
            returned(rn) and got == [0] * len(arrays) and was == [obj(2 + i) for i in range(len(arrays))])]
    return run


CASES += [
    {'name': 'unit_Ship::Clone copy (SIM-13)', 'image': 'sh3sim', 'ova': 0x10006790,
     'sym': '?Clone@unit_Ship@@UAEPAUsRuntimeInstance@@XZ', 'ret': 'ptr', 'switches': [], 'fixes': ['SIM-13'],
     'entry': 'SIM-13', 'follow': [(0x10006d00, '??0unit_Ship@@QAE@AAV0@@Z')],
     'off': lambda: [_clone(SHIP_ARR)], 'normal': lambda: [_clone(SHIP_ARR, False)],
     'trigger': _clone_trigger(SHIP_ARR, 'ship'),
     'fix_spec': 'trigger: the copy does not share the engine\'s owned arrays'},
    {'name': 'unit_Submarine::Clone copy (SIM-13)', 'image': 'sh3sim', 'ova': 0x100086a0,
     'sym': '?Clone@unit_Submarine@@UAEPAUsRuntimeInstance@@XZ', 'ret': 'ptr', 'switches': [], 'fixes': ['SIM-13'],
     'entry': 'SIM-13', 'follow': [(0x10008f80, '??0unit_Submarine@@QAE@AAV0@@Z'), (0x10006d00, '??0unit_Ship@@QAE@AAV0@@Z')],
     'off': lambda: [_clone(SHIP_ARR + SUB_ARR)], 'normal': lambda: [_clone(SHIP_ARR + SUB_ARR, False)],
     'trigger': _clone_trigger(SHIP_ARR + SUB_ARR, 'submarine'),
     'fix_spec': 'trigger: the copy shares neither the engine\'s nor the motors\' owned arrays'},
]


# =========================================================================== SH3Sim.act: CSimKGunNet::OnNetMessage (SIM-107, SIM-115)
# msg (sKGunFireMsg, vtable MSG_VT: GetObjectType slot 1 answers 0x976): m_nRec (a signed byte) +0x38.  this: m_pCtl
# +0x80 (the wpn_KGun k: target +0x2C, m_Link.m_pTarget +0x84 (a controller whose target's parent is the world),
# m_pBarrel +0xAC (the arm: world +0x6C; vtable ARM_VT, Clone slot 5 answers obj(13)), m_nFireEffect +0xB0 (0),
# m_nRecs +0xB4, m_pRecs +0xB8 (8 bytes: m_nProto +0; the proto obj(10), vtable PROTO_VT, Clone answers obj(11))).
# SimFindCtl finds the charge's controller (a fake obj(14), vtable DC_VT) or nothing.
MSG_VT, ARM_VT, PROTO_VT, DC_VT, MSGR_VT = obj(20), obj(21), obj(22), obj(23), obj(24)


def _kgmsg(rec, nrecs=2, proto=True, recs=True):
    this, k, msg, recs_at = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x80: P(k), this + 0x2c: P(obj(26)), obj(26) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1),
          msg: P(MSG_VT), msg + 0x38: bytes([rec & 0xff]),
          k + 0x2c: P(obj(4)), k + 0x84: P(obj(5)), obj(5) + 0x2c: P(obj(6)), obj(6) + 0x2c: P(obj(7)),
          k + 0xac: P(obj(12)) + P(0) + P(nrecs) + P(recs_at + 8 if recs else 0),
          recs_at: (P(obj(10) if proto else 0) + P(3)) * 8,     # (the records from recs_at + 8; more memory around them) obj(10): P(PROTO_VT), obj(12): P(ARM_VT),
          obj(14): P(DC_VT), obj(25): P(MSGR_VT), obj(4) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1)}
    for vt in (MSG_VT, ARM_VT, PROTO_VT, DC_VT, MSGR_VT):
        ov.update(fake_vtable(vt, 16))
    return regs(ecx=this), args(msg), ov


def _kg_rets(dc=True):
    return {slot(MSG_VT, 1): 0x976, slot(PROTO_VT, 5): obj(11), slot(ARM_VT, 5): obj(13),
            '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z': obj(14) if dc else 0,
            'imp:kernel.dll!?GetDefaultMessenger@@YAPAVsMessenger@@XZ': obj(25)}


def _kg_cases():
    return [_kgmsg(r, n, p) + (_kg_rets(),) for r, n, p in ((0, 2, False), (1, 2, False), (0, 1, True), (1, 2, True))]


def _kg_trigger(pair, f):
    out = []
    for desc, inp, dc in (('record index 5 of 2', (5, 2, True), True), ('record index -1', (-1, 2, True), True),
                          ('record 0 of none (m_pRecs NULL)', (0, 0, True, False), True),
                          ('a charge object without its controller (SimFindCtl NULL)', (0, 2, True), False)):
        rg, a, ov = _kgmsg(*inp)
        ro = with_rets(_kg_rets(dc), lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(_kg_rets(dc), lambda: pair.run_new(f, rg, a, ov, (), True))
        clone = lambda r: any('RecCloneSubHierarchy' in n for c in r['calls'] for n in c['callee'])
        if dc:
            good = returned(rn) and rn['regs']['eax'] == 1 and not clone(rn) and (ro['outcome'] != 'return' or clone(ro))
        else:
            good = returned(rn) and rn['regs']['eax'] == 1 and ro['outcome'] != 'return'
        out.append(('%s: returns 1%s (1.4b: %s%s)' % (desc, ', nothing spawned' if dc else ', the charge left alone',
                                                     ro['outcome'], ', spawned from the record read' if dc and clone(ro) else ''), good))
    return out


CASES += [
    {'name': 'CSimKGunNet::OnNetMessage (SIM-107, SIM-115)', 'image': 'sh3sim', 'ova': 0x1002ae40,
     'sym': '?OnNetMessage@CSimKGunNet@@UAEHPAVCSimMsg@@@Z', 'ret': 'int', 'switches': [], 'fixes': ['SIM-107', 'SIM-115'],
     'entry': 'SIM-107', 'follow': [(0x10002120, '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z'), (None, '?KGunNetRandom@@YAMMM@Z'),
                                    (None, '?KGunNetMul@@YAXPAMAAUSSimMat3@@0@Z')],     # (both inline in 1.4b)
     'own_reads': [(obj(1) + 0xb4, obj(1) + 0xb8)],      # (the fix's m_nRecs test)
     'pops': {DC_VT + 0x800 + 16 * 9: 4, MSG_VT + 0x800 + 16: 0, PROTO_VT + 0x800 + 16 * 5: 0, ARM_VT + 0x800 + 16 * 5: 0, MSGR_VT + 0x800 + 16 * 7: 0},
     'off': _kg_cases, 'trigger': _kg_trigger,
     'fix_spec': 'trigger: a record index from the peer outside the records, or a charge without its controller: 1, nothing done'},
]


# =========================================================================== SH3Sim.act: CSimSubTorpedoNet::OnNetMessage (SIM-106)
# msg (vtable TMSG_VT: GetObjectType slot 1): m_nTube +0x38, m_bOpen / m_nTorpType +0x39.  this: m_pCtl +0x80 (the
# wpn_SubTorpedoSys w: vtable TS_VT (SetTubeTorpedo slot 34, a stub), m_pTubes +0xAC (STorpTube, 0x38 bytes:
# m_pTorpedo +0x00, m_bOpen +0x04, the doors m_p18 / m_p1C 0), m_nTubes +0xB0).  The tubes start at obj(3) + 0x38
# (zeroed memory around them).
TMSG_VT, TS_VT = obj(20), obj(21)


def _tmsg(kind, tube, ntubes=6, torp=True):
    this, w, msg, tubes = obj(0), obj(1), obj(2), obj(3)
    t = bytearray(0x38 * 10)
    for i in range(10):
        t[0x38 * i:0x38 * i + 4] = P(obj(4) if torp else 0)
    ov = {this + 0x80: P(w), w: P(TS_VT), w + 0xac: P(tubes + 0x38) + P(ntubes), msg: P(TMSG_VT),
          msg + 0x38: bytes([tube & 0xff, 1]), tubes: bytes(t)}
    ov.update(fake_vtable(TMSG_VT, 4))
    ov.update(fake_vtable(TS_VT, 40))
    return regs(ecx=this), args(msg), ov, {slot(TMSG_VT, 1): kind}


def _tmsg_trigger(pair, f):
    out = []
    tubes = obj(3)
    for desc, inp in (('open message, tube 7 of 6', (0x978, 7)), ('open message, tube -1', (0x978, -1)),
                      ('fire message, tube 9 of 6', (0x979, 9)), ('fire message, a tube without a torpedo of that type', (0x979, 2, 6, False))):
        rg, a, ov, rets = _tmsg(*inp)
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        wr = lambda r: sorted('+0x%x' % (x - tubes) for x in r['writes'] if tubes <= x < tubes + 0x38 * 10)
        if inp[0] == 0x978:
            good = returned(rn) and rn['regs']['eax'] == 1 and not wr(rn) and bool(wr(ro))
            what = 'no tube written (1.4b writes %s)' % ', '.join(wr(ro))
        else:
            good = returned(rn) and rn['regs']['eax'] == 1 and len(rn['calls']) <= 1 + (len(inp) > 2) and ro['outcome'] != 'return' or (
                returned(rn) and rn['regs']['eax'] == 1 and not wr(rn) and not any(x >= obj(4) and x < obj(4) + 0x10000 for x in rn['writes']))
            what = 'nothing launched (1.4b: %s)' % ro['outcome']
        out.append(('%s: 1, %s' % (desc, what), good))
    return out


CASES += [
    {'name': 'CSimSubTorpedoNet::OnNetMessage tubes (SIM-106)', 'image': 'sh3sim', 'ova': 0x1002b8f0,
     'sym': '?OnNetMessage@CSimSubTorpedoNet@@UAEHPAVCSimMsg@@@Z', 'ret': 'int', 'switches': [], 'fixes': ['SIM-106'],
     'entry': 'SIM-106', 'own_reads': [(obj(1) + 0xb0, obj(1) + 0xb4)],
     'pops': {TMSG_VT + 0x800 + 16: 0, TS_VT + 0x800 + 16 * 34: 8},
     'off': lambda: [_tmsg(0x978, t) for t in (0, 3, 5)], 'trigger': _tmsg_trigger,
     'fix_spec': 'trigger: a tube index from the peer outside the tubes, or no torpedo of the type: 1, nothing written'},
]


# =========================================================================== SH3Sim.act: wpn_Hedgehog::Update (SIM-117)
# A salvo in progress: m_Link.m_pTarget (the unit u: target +0x2C (its parent +0x2C), vtable HU_VT: GetPointVelocity
# slot 26) +0x84, m_bMaster +0x50 (0), target (world.t +0x90) +0x2C, m_nFireEffect +0xB0 (0), m_nBombs[12][2] +0xD0,
# m_nReloadLeft +0x134 (0), m_fSalvoWait +0x13C (0), m_fRippleTime +0x140 (1), m_fRippleTimer +0x144 (a little: it
# runs out in this step, so all 12 pairs fire), m_fSalvosOrdered +0x14C (1).  A charge (amun_DepthCharge): target
# +0x2C (its sObject: local.m +0x38), m_vVel +0xD4.  CSimLink::Set runs for real.
HU_VT = obj(20)


def _hh(pairs):
    this, u = obj(0), obj(1)
    bombs = bytearray(96)
    for i, (a, b) in enumerate(pairs):
        bombs[8 * i:8 * i + 8] = P(a) + P(b)
    ov = {this + 0x84: P(u), this + 0x50: bytes(1), this + 0x2c: P(obj(3)), obj(3) + 0x90: fbytes(1, 2, 3),
          this + 0xb0: P(0) + P(1), this + 0xd0: bytes(bombs), this + 0x134: fbytes(0, 0, 0, 1, 1e-6, 0, 1),
          u: P(HU_VT), u + 0x2c: P(obj(2)), obj(2) + 0x2c: P(obj(4))}
    for i in range(4):
        c = obj(10 + i)
        ov[c + 0x2c] = P(obj(14 + i))
        ov[obj(14 + i) + 0x38] = fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0)
    ov.update(fake_vtable(HU_VT, 32))
    return regs(ecx=this), args(f32_(1.0)), ov


def _hh_trigger(pair, f):
    out = []
    for desc, pairs in (('the second charge of a pair missing', [(obj(10), 0)]),
                        ('a full pair, then half a pair', [(obj(10), obj(11)), (obj(12), 0)])):
        rg, a, ov = _hh(pairs)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        fired = [i for i in range(4) if obj(10 + i) + 0xd4 in rn['writes']]
        out.append(('%s: the present charges fire (%s), the empty half is skipped (1.4b: %s)' % (
            desc, ', '.join('obj(%d)' % (10 + i) for i in fired), ro['outcome']),
            returned(rn) and fired == [i for i in range(4) if any(obj(10 + i) in p for p in pairs)] and ro['outcome'] != 'return'))
    return out


CASES += [
    {'name': 'wpn_Hedgehog::Update pairs (SIM-117)', 'image': 'sh3sim', 'ova': 0x1000fe20, 'sym': '?Update@wpn_Hedgehog@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-117'], 'entry': 'SIM-117',
     'follow': [(0x10002120, '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z')], 'pops': {HU_VT + 0x800 + 16 * 26: 8},
     'off': lambda: [_hh([(obj(10), obj(11))]), _hh([(obj(10), obj(11)), (0, 0), (obj(12), obj(13))])],
     'trigger': _hh_trigger,
     'fix_spec': 'trigger: half a pair: the missing charge is skipped, the other fires'},
]


# =========================================================================== SH3Sim.act: wpn_SubTorpedoSys::FireTube (SIM-102)
# FireTube(i, aim false) on a loaded, open tube: m_bMaster +0x50 (0), m_Link.m_pTarget (the boat: its sound object
# m_n344 +0x344, vtable SND_VT: Message slot 3) +0x84, m_pTubes +0xAC (STorpTube 0x38: m_pTorpedo +0x00 (obj(4):
# m_Link +0x58, m_fGyroAngle +0xF4), m_bOpen +0x04, m_vPos[2] +0x14, the external door controller m_p1C +0x1C (its
# target +0x2C), m_fLoad +0x28, m_fLaunch +0x30, m_fGyro +0x34), m_nTubes +0xB0.  TubeFlooded and
# CSimLink::Set runs for real.
SND_VT = obj(20)


def _fire(door):
    this, boat, tubes = obj(0), obj(1), obj(2)
    tube = P(obj(4)) + bytes([1, 0, 0, 0]) + bytes(12) + fbytes(5.0) + P(0) + P(obj(5) if door else 0) + bytes(8) + \
        fbytes(0.0) + bytes(4) + fbytes(0.0, 2.0)
    ov = {this + 0x50: bytes(1), this + 0x84: P(boat), this + 0xac: P(tubes) + P(2), tubes: tube + tube,
          boat + 0x344: P(obj(3)), obj(3): P(SND_VT), obj(5) + 0x2c: P(obj(6) + 0x38), obj(4) + 0xf4: fbytes(1.0)}
    ov.update(fake_vtable(SND_VT, 8))
    return regs(ecx=this), args(1, 0), ov, {}


def _fire_trigger(pair, f):
    rg, a, ov, rets = _fire(False)
    ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    snd = lambda r: any(slot(SND_VT, 3) in c['callee'] for c in r['calls'])
    return [('a tube without an external door controller: launched (0, m_fLaunch 1), no door sound (1.4b: %s)' % ro['outcome'],
             returned(rn) and rn['regs']['eax'] == 0 and not snd(rn) and obj(2) + 0x38 + 0x30 in rn['writes']
             and ro['outcome'] != 'return')]


CASES += [
    {'name': 'wpn_SubTorpedoSys::FireTube door (SIM-102)', 'image': 'sh3sim', 'ova': 0x10012e10,
     'sym': '?FireTube@wpn_SubTorpedoSys@@UAEHH_N@Z', 'ret': 'int', 'switches': [], 'fixes': ['SIM-102'], 'entry': 'SIM-102',
     'follow': [(0x10002120, '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z'), (0x10011490, '?TubeFlooded@wpn_SubTorpedoSys@@QAE_NH@Z')],
     'pops': {SND_VT + 0x800 + 16 * 3: 12},     # (TubeFlooded: out of line in 1.4b, m_bMaster 0: false)
     'off': lambda: [_fire(True)], 'trigger': _fire_trigger,
     'fix_spec': 'trigger: no external door controller: the launch goes on without the door sound'},
]


# =========================================================================== SH3Sim.act: CSimBombNet::SerializeState (SIM-108)
# this: m_pCtl +0x80 (the amun_Bomb b: vtable BOMB_VT (Release slot 27), running +0x3C, m_fDelay +0xF0); the stream s
# (CMsgStream: writing +0x10).  SimSerLink / SimSerByte / SimSerInt are stubs (the bytes stay as the overlay has them).
BOMB_VT = obj(20)


def _bombser(writing, delay=2.0, running=1):
    this, b, s = obj(0), obj(1), obj(2)
    ov = {this + 0x80: P(b), b: P(BOMB_VT), b + 0x3c: bytes([running]), b + 0xf0: fbytes(delay),
          s: P(0) + P(obj(3)) + P(64) + P(0) + bytes([writing]) + bytes(7) + bytes(1)}
    ov.update(fake_vtable(BOMB_VT, 32))
    return regs(ecx=this), args(s), ov


def _bombser_trigger(pair, f):
    rg, a, ov = _bombser(1)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, (), True)
    rel = lambda r: any(slot(BOMB_VT, 27) in c['callee'] for c in r['calls'])
    return [('writing the state of a falling bomb with a delay: not released (1.4b releases it: %s)' % rel(ro),
             returned(rn) and not rel(rn) and rel(ro))]


CASES += [
    {'name': 'CSimBombNet::SerializeState writer (SIM-108)', 'image': 'sh3sim', 'ova': 0x10023bc0,
     'sym': '?SerializeState@CSimBombNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['SIM-108'],
     'entry': 'SIM-108', 'pops': {BOMB_VT + 0x800 + 16 * 27: 4}, 'own_reads': [(obj(2) + 0x10, obj(2) + 0x11)],
     'off': lambda: [_bombser(0), _bombser(0, 0.5), _bombser(1, 2.0, 0)], 'trigger': _bombser_trigger,
     'fix_spec': 'trigger: the writer does not release the bomb again'},
]


# =========================================================================== SH3Sim.act: CSimAIFightNet::SerializeState (SIM-104)
# Reading (writing +0x10 0): the stream s (CMsgStream: buffer +0x04, size +0x08, pos +0x0C, error +0x18) holds the
# point block's length (big-endian) and then the points; SimReadInt runs for real.  this: m_pCtl +0x80 (the fight
# commander f: vtable AIF_VT, NewPoint slot 28 answers the point obj(5)).  The point readers run for real, the
# serializers of the head (CSimAIUnitNet, SimSerByte / SimSerInt) are stubs.
AIF_VT = obj(20)


def _aifser(block_len, data):
    this, f, s, buf = obj(0), obj(1), obj(2), obj(3)
    body = struct.pack('>I', block_len) + data
    ov = {this + 0x80: P(f), f: P(AIF_VT), f + 0x48: P(obj(6)), obj(6) + 0xc4: P(obj(7)), obj(7) + 0x2240: P(obj(8)),
          obj(8) + 0x5c: fbytes(0, 0, 0), buf: body,     # (f's game -> scene origin: ToScene)
          s: P(0) + P(buf) + P(len(body)) + P(0) + bytes(8) + bytes(1)}
    ov.update(fake_vtable(AIF_VT, 32))
    return regs(ecx=this), args(s), ov, {slot(AIF_VT, 28): obj(5)}


def _aif_cases():
    pt = b'\xff\xff\xff' + bytes(96)      # a point without a unit (0xFFFF / 0xFF) and its 96 bytes of values
    return [_aifser(4, b''), _aifser(4 + len(pt), pt), _aifser(4 + 2 * len(pt), pt + pt)]


def _aif_trigger(pair, f):
    rg, a, ov, rets = _aifser(0x400, b'\xff\xff\xff')      # a block of 1 KB in a stream of 7 bytes
    ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    n = sum(1 for c in rn['calls'] if slot(AIF_VT, 28) in c['callee'])
    return [('a block longer than the stream: the reader stops at the stream error (%d point(s) made; 1.4b: %s)' % (n, ro['outcome']),
             returned(rn) and n <= 2 and ro['outcome'] == 'timeout')]


CASES += [
    {'name': 'CSimAIFightNet::SerializeState reader (SIM-104)', 'image': 'sh3sim', 'ova': 0x10024760,
     'sym': '?SerializeState@CSimAIFightNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['SIM-104'],
     'entry': 'SIM-104', 'follow': [(0x10024580, '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z'),
                                    (0x10024510, '?SimReadFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z'),
                                    (0x100254e0, '?SimSerDouble@@YA_NPAUCMsgStream@MsgNet@@PAN@Z'),
                                    (0x10002060, '?SimWrapPos@CSimController@@SAXPAVCEarthCoords@@@Z'),
                                    (None, '?SimSerPosD@@YAXPAUCMsgStream@MsgNet@@PAVCSimController@@PAM@Z'),
                                    (None, '?SimSerIntI@@YAXPAUCMsgStream@MsgNet@@PAX@Z')],    # (the last two inline in 1.4b)
     'pops': {AIF_VT + 0x800 + 16 * 28: 0}, 'own_reads': [(obj(2) + 0x18, obj(2) + 0x19)],
     'off': _aif_cases, 'trigger': _aif_trigger,
     'fix_spec': 'trigger: a block longer than the stream: the loop ends at the stream error (1.4b makes points for ever)'},
]


# =========================================================================== SH3Sim.act: CSimManNet::SerializeState (SIM-105)
# Reading: the stream (as SIM-104's) holds the length of the whole part, then blocks [size][class id][data]
# (big-endian); SimReadInt runs for real.  this: m_pCtl +0x80 (the sim controller: vtable MAN_VT, Get44988 slot 19
# answers 0: no ammunition in the slot).  Unknown ids are skipped by their size.
MAN_VT = obj(20)
DC_ID, SHELL_ID = 0x30022ba9, 0x2f9cf7dc


def _manser(blocks):
    this, ctl, s, buf = obj(0), obj(1), obj(2), obj(3)
    data = b''.join(struct.pack('>II', size, cid) + extra for size, cid, extra in blocks)
    body = struct.pack('>I', 4 + len(data)) + data
    ov = {this + 0x80: P(ctl), ctl: P(MAN_VT), buf: body + bytes(16),
          s: P(0) + P(buf) + P(len(body)) + P(0) + bytes(8) + bytes(1)}
    ov.update(fake_vtable(MAN_VT, 24))
    return regs(ecx=this), args(s), ov, {slot(MAN_VT, 19): 0}


def _man_cases():
    return [_manser([]), _manser([(8, 0x1234, b'')]), _manser([(12, 0x1234, b'\0' * 4), (8, 0x5678, b'')]),
            _manser([(12, DC_ID, struct.pack('>I', 3))]), _manser([(12, SHELL_ID, struct.pack('>I', 1023))])]


def _man_trigger(pair, f):
    out = []
    for desc, blocks, want in (('a block of size 0', [(0, 0x1234, b'')], 'timeout'),
                               ('a depth charge block naming slot 5000 (of 1024)', [(12, DC_ID, struct.pack('>I', 5000))], 'slot'),
                               ('a shell block naming slot 0xFFFFFFFF', [(12, SHELL_ID, b'\xff' * 4)], 'slot')):
        rg, a, ov, rets = _manser(blocks)
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        get = lambda r: [c for c in r['calls'] if slot(MAN_VT, 19) in c['callee']]
        if want == 'timeout':
            out.append(('%s: the reader stops (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and ro['outcome'] == 'timeout'))
        else:
            out.append(('%s: the slot table is not read (1.4b: %s, Get44988 called %d time(s))' % (desc, ro['outcome'], len(get(ro))),
                        returned(rn) and not get(rn) and len(get(ro)) == 1))
    return out


CASES += [
    {'name': 'CSimManNet::SerializeState reader (SIM-105)', 'image': 'sh3sim', 'ova': 0x1002d5e0,
     'sym': '?SerializeState@CSimManNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['SIM-105'],
     'entry': 'SIM-105', 'follow': [(0x10024580, '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z')],
     'pops': {MAN_VT + 0x800 + 16 * 19: 4}, 'own_reads': [(obj(2) + 0x18, obj(2) + 0x19)],
     'off': _man_cases, 'trigger': _man_trigger,
     'fix_spec': 'trigger: a block size below 8 ends the reader; a slot >= 1024 is not looked up'},
]


# =========================================================================== SH3Sim.act: CSimSubTorpedoNet::SerializeState (A2-SIM-03, SIM-106)
# Reading a torpedo system without tubes (m_nTubes +0xB0 0): m_Banks[2] +0xB4 (0x20 each: m_nSlots, m_p4 the places,
# ..., m_nLoadingTube +0x18, m_n1C +0x1C), m_Pairs[2] +0xF4 (0x0C each: m_nPlaces, m_p4 types, m_p8 progress).  Bank 0
# has 4 places at obj(5), bank 1 4 at obj(6), reserve 0 two places (obj(7) / obj(8)), reserve 1 one (obj(9) / obj(10)).
# The stream as SIM-104's (big-endian integers); the head's serializers are stubs.  Normal streams name fewer places
# than allocated (1.4b rewrites an equal count where ours leaves it: no visible difference, but a write the
# comparison would see).
def _tsser(words):
    this, w, s, buf = obj(0), obj(1), obj(2), obj(3)
    body = b''.join(struct.pack('>i', x) for x in words)
    bank = lambda n, p: P(n) + P(p) + bytes(0x18)
    ov = {this + 0x80: P(w), w + 0xac: P(0) + P(0), w + 0xb4: bank(4, obj(5)) + bank(4, obj(6)) +
          P(2) + P(obj(7)) + P(obj(8)) + P(1) + P(obj(9)) + P(obj(10)), obj(5): bytes(16), obj(6): bytes(16),
          obj(7): bytes(8), obj(8): bytes(8), obj(9): bytes(4), obj(10): bytes(4), buf: body, s: P(0) + P(buf) + P(len(body)) + P(0) + bytes(8) + bytes(1)}
    return regs(ecx=this), args(s), ov


TS_NORMAL = [[2, 1, 3, -1, 0, 2, -1, 4, -1, 0, 1, 2, 7, 0] + [0] * 16,
             [1, 5, -1, 0, 0, -1, 0, 0, 0] + [0] * 16,
             [3, 12, -5, 4, -1, 0, 2, 0, 0, -1, 0, 1, -1, 3, 0] + [0] * 16]


def _ts_trigger(pair, f):
    out = []
    for desc, words, check in (
            ('bank 0 names 7 places (4 allocated)', [7, 1, 2, 3, 4, 5, 6, 7, -1, 0, 0, -1, 0, 0, 0] + [0] * 16, 'over'),
            ('bank 0 names 0x7FFFFFFF places in a short stream', [0x7fffffff, 1, 2], 'stop'),
            ('reserve 0 names 0x7FFFFFFF places in a short stream', [0, -1, 0, 0, -1, 0, 0x7fffffff, 1, 2], 'stop')):
        rg, a, ov = _tsser(words)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        past = lambda r: sorted(x for x in r['writes'] if obj(5) + 16 <= x < obj(5) + 0x10000 or obj(7) + 8 <= x < obj(7) + 0x10000
                                or obj(8) + 8 <= x < obj(8) + 0x10000)
        if check == 'over':
            out.append(('%s: places 0-3 filled, nothing written past them, the count stays 4 (1.4b writes %d byte(s) past them, count %s)' % (
                desc, len(past(ro)), wint(ro, obj(1) + 0xb4)),
                returned(rn) and not past(rn) and wint(rn, obj(1) + 0xb4) in (None, 4) and past(ro) and wint(ro, obj(1) + 0xb4) == 7))
        else:
            out.append(('%s: the reader stops at the stream error, nothing written past the places (1.4b: %s, %d byte(s) past them)' % (
                desc, ro['outcome'], len(past(ro))), returned(rn) and not past(rn) and (ro['outcome'] != 'return' or past(ro))))
    return out


CASES += [
    {'name': 'CSimSubTorpedoNet::SerializeState places (A2-SIM-03, SIM-106)', 'image': 'sh3sim', 'ova': 0x1002bae0,
     'sym': '?SerializeState@CSimSubTorpedoNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [],
     'fixes': ['A2-SIM-03', 'SIM-106'], 'entry': 'A2-SIM-03', 'follow': [(None, '?SimSerIntI@@YAXPAUCMsgStream@MsgNet@@PAX@Z'),
         (None, '?SimReadFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z')],     # (both inline in 1.4b)
     'own_reads': [(obj(2) + 0x18, obj(2) + 0x19), (obj(1) + 0xb0, obj(1) + 0xb8), (obj(1) + 0xd4, obj(1) + 0xd8),
                   (obj(1) + 0xf4, obj(1) + 0xf8), (obj(1) + 0x100, obj(1) + 0x104),      # (the fix's count tests,
                   (obj(8), obj(8) + 8), (obj(10), obj(10) + 4)],      # and the old progress it keeps when the read fails)
     'off': lambda: [_tsser(w) for w in TS_NORMAL], 'trigger': _ts_trigger,
     'fix_spec': 'trigger: a count past the allocated places fills only those; a stream error ends the count loop'},
]


# =========================================================================== SH3Sim.act: cmdr_AIShip / cmdr_AIHumanSub::Init failure (SIM-116)
# The base Init answers 0; the unit (cmdr_AIShip: m_Link.m_pTarget +0x84; cmdr_AIHumanSub: m_nShip +0xF8; vtable
# UNIT_VT, IsKindOf slot 2) is not of the class, so Init fails (1) and the engine deletes the commander.  m_pArmament
# +0xD8 (m_pWeapons +0x04: list nodes obj(3) -> obj(4), member +0x0C): the weapon obj(5) reads the skill through
# m_pCrewFactor +0xA8 = &this->m_fSkill (+0xBC), obj(6) through another value obj(7).  m_pGame +0x48: its game info 0.
UNIT_VT = obj(20)


def _cinit(kind_ok, unit_at):
    this = obj(0)
    ov = {this + unit_at: P(obj(1)), this + 0x48: P(obj(8)), obj(8) + 0x83c: P(0), obj(1): P(UNIT_VT),
          this + 0xd8: P(obj(2)), obj(2) + 4: P(obj(3)), obj(3) + 4: P(obj(4)), obj(3) + 0xc: P(obj(5)),
          obj(4) + 4: P(0), obj(4) + 0xc: P(obj(6)), obj(5) + 0xa8: P(this + 0xbc), obj(6) + 0xa8: P(obj(7))}
    ov.update(fake_vtable(UNIT_VT, 8))
    return regs(ecx=this), args(), ov, {slot(UNIT_VT, 2): kind_ok}


def _cinit_trigger(base):
    def run(pair, f):
        rg, a, ov, rets = _cinit(0, base[1])
        rets = dict(rets, **{base[0]: 0})
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        g108 = pair.new.by_name['?g_fSim108@@3MA']
        return [('the unit is not of the class: Init 1, the weapon reading this commander\'s skill now reads g_fSim108, '
                 'the other weapon untouched (1.4b: %s, %d write(s): the weapon keeps the pointer into the deleted commander)' % (
                     ro['outcome'], len([x for x in ro['writes'] if x >= obj(5) and x < obj(7)])),
                 returned(rn) and rn['regs']['eax'] == 1 and wint(rn, obj(5) + 0xa8) == g108 and wint(rn, obj(6) + 0xa8) is None
                 and wint(ro, obj(5) + 0xa8) is None)]
    return run


AISHIP_BASE = ('?Init@cmdr_AIFight@@UAEHXZ', 0x84)
AIHSUB_BASE = ('?Init@cmdr_AIShip@@UAEHXZ', 0xf8)
CASES += [
    {'name': 'cmdr_AIShip::Init failure (SIM-116)', 'image': 'sh3sim', 'ova': 0x10019740, 'sym': '?Init@cmdr_AIShip@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-116'], 'entry': 'SIM-116', 'pops': {UNIT_VT + 0x800 + 16 * 2: 4},
     'off': lambda: [_cinit(0, 0x84)[:3] + (dict(_cinit(0, 0x84)[3], **{AISHIP_BASE[0]: r}),) for r in (0, 1, 5)],
     'normal': lambda: [_cinit(0, 0x84)[:3] + (dict(_cinit(0, 0x84)[3], **{AISHIP_BASE[0]: r}),) for r in (1, 5)],
     'trigger': _cinit_trigger(AISHIP_BASE),
     'fix_spec': 'trigger: Init fails: the weapons no longer point into the commander'},
    {'name': 'cmdr_AIHumanSub::Init failure (SIM-116)', 'image': 'sh3sim', 'ova': 0x10018ea0, 'sym': '?Init@cmdr_AIHumanSub@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-116'], 'entry': 'SIM-116', 'pops': {UNIT_VT + 0x800 + 16 * 2: 4},
     'off': lambda: [_cinit(0, 0xf8)[:3] + (dict(_cinit(0, 0xf8)[3], **{AIHSUB_BASE[0]: r}),) for r in (0, 1, 3)],
     'normal': lambda: [_cinit(0, 0xf8)[:3] + (dict(_cinit(0, 0xf8)[3], **{AIHSUB_BASE[0]: r}),) for r in (1, 3)],
     'trigger': _cinit_trigger(AIHSUB_BASE),
     'fix_spec': 'trigger: Init fails: the weapons no longer point into the commander'},
]


# =========================================================================== SH3Sim.act: obj_Hydro::Init single point (SIM-14, category B)
# A unit with one hydro point (m_nPoints +0x294 1): CSimUnit::Init answers 0; target +0x2C (obj(1): geometry +0x28,
# local +0x38 (identity, t 0), subObjects +0x20 the sub-object obj(4), vtable SUB_VT: every slot answers 0, so no
# zone source; FindByID finds no unit instance); m_pGame +0x48 (obj(3)).  SimFindCtl runs for real (no controllers).  The box: x +-5,
# y 0..4, z +-20.  m_fGCHeight +0x180 2, m_fFrRatio +0x184 0.5, m_fMassKg +0x17C 100, m_Coef[2] +0x194 (displacement,
# draught (surfaced / submerged), drags).  The fix sets m_Points[0].m_fDraught (+0x1CC) to the submerged draught.
SUB_VT, HYD_VT = obj(20), obj(21)


def _hydro(coef0=(50.0, 1.5), coef1=(80.0, 3.0)):
    this, t, geo = obj(0), obj(1), obj(2)
    ov = {this: P(HYD_VT), this + 0x2c: P(t), this + 0x48: P(obj(3)), this + 0x17c: fbytes(100.0, 2.0, 0.5, 0, 0) + bytes(4),
          this + 0x194: fbytes(coef0[0], coef0[1], 1, 1, 1, coef1[0], coef1[1], 1, 1, 1), this + 0x1cc: bytes(0xc8) + P(1),
          t + 0x20: P(obj(4)) + P(0), t + 0x28: P(geo), t + 0x38: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0),
          geo + 0x70: fbytes(-5, 0, -20, 5, 4, 20), obj(3) + 0x20: P(0) + P(0), obj(4): P(SUB_VT), obj(4) + 4: P(0),
          t + 0xa0: P(0), obj(3) + 0xa0: P(0)}
    ov.update(fake_vtable(SUB_VT, 32))
    ov.update(fake_vtable(HYD_VT, 64))
    rets = {slot(SUB_VT, i): 0 for i in range(32)}
    rets.update({'?Init@CSimUnit@@UAEHXZ': 0, 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': 0})
    return regs(ecx=this), args(), ov, rets


def _hydro_trigger(pair, f):
    rg, a, ov, rets = _hydro()
    ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
    off = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    on = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, ('FixSinglePointBuoyancy',), True))
    d = lambda r: struct.unpack('<f', written(r, obj(0) + 0x1cc, 4))[0] if written(r, obj(0) + 0x1cc, 4) else None
    return [('FixSinglePointBuoyancy on: the point\'s draught is the submerged draught 3 (off: %s, 1.4b: %s, left at 0)' % (d(off), d(ro)),
             returned(on) and d(on) == 3.0 and d(off) in (None, 0.0) and d(ro) in (None, 0.0) and returned(ro))]


CASES += [
    {'name': 'obj_Hydro::Init single point (SIM-14)', 'image': 'sh3sim', 'ova': 0x100051e0, 'sym': '?Init@obj_Hydro@@UAEHXZ',
     'ret': 'int', 'switches': ['FixSinglePointBuoyancy'], 'fixes': [], 'entry': 'SIM-14',
     'pops': {SUB_VT + 0x800 + 16 * 2: 4, HYD_VT + 0x800 + 16 * 36: 4},      # (IsKindOf, ToTarget)
     'follow': [(None, '?HydroFind@@YAPAUsRuntimeInstance@@PAUsObject@@I@Z'),     # (inline in 1.4b)
                (0x10002610, '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z')],
     'off': lambda: [_hydro(), _hydro((0.0, 0.0), (0.0, 0.0)), _hydro((20.0, 5.0), (40.0, 4.0))], 'trigger': _hydro_trigger,
     'fix_spec': 'teeth / trigger: with the switch the single point gets the submerged draught (1.4b leaves 0)'},
]


# =========================================================================== SH3Sim.act: amun_Torpedo::Update dud effect (SIM-113, category B)
# A running master torpedo (m_bMaster +0x50 1, vtable TORP_VT: Steer slot 29) 10 m deep (target obj(1): geometry +0x28
# (radius +0x94), parent +0x2C, local.m +0x38 identity, local.t +0x5C (0, -10, 0)); m_pGame +0x48 (m_colManager
# +0x818: vtable MGR_VT, RayCollide slot 14 answers the hit obj(8) every time); m_Link.m_pTarget +0x84 (the launcher,
# not the unit hit); m_fDepth / m_fMaxDiveAngle +0xBC / +0xC0, m_pSplash +0xD0 0, m_pDud +0xD4 (obj(3), vtable
# DUD_VT: Clone slot 5 answers obj(4)), m_pSteer +0xE8 0, m_fGyroAngle +0xF4, m_fRunTimeLeft +0xF8, m_vRun +0xFC (speed, range,
# run), m_fYaw / m_fPitch / m_fTurnRate +0x108, m_vLocalVel +0x114.  The hit (SRayHit): point, normal +0x18 (across
# the run), dir +0x24, m_pBody +0x58 (the unit obj(10): m_vV +0xF4 0).  dt 0.1 is two sub-steps of 0.05 s, both
# touching the hull: 1.4b spawns the dud effect in each, the fix once.  The hull's normal is across the run (no hard
# dud: Dud is not called, and the positions stay exact in float).  SimApproach, SimDampStep and
# SimSpawn run for real (the last two inline in 1.4b).
TORP_VT, MGR_VT, DUD_VT = obj(20), obj(21), obj(22)


def _torp(dud=True, run=50.0):
    this, t = obj(0), obj(1)
    ov = {this: P(TORP_VT), this + 0x2c: P(t), this + 0x48: P(obj(2)), this + 0x50: bytes([1]), this + 0x84: P(obj(9)),
          this + 0xbc: fbytes(10.0, 0.3), this + 0xd0: P(0) + P(obj(3) if dud else 0), this + 0xe8: P(0),
          this + 0xf4: fbytes(0, 0, 10.0, 1000.0, run, 0, 0, 0.1, 0, 0, 10.0),
          t + 0x28: P(obj(5)) + P(0) + P(obj(6)), t + 0x38: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, -10, 0), obj(5) + 0x94: fbytes(0.5),
          obj(2) + 0x818: P(obj(7)), obj(7): P(MGR_VT), obj(3): P(DUD_VT), obj(4) + 0x38: bytes(0x34),
          obj(8): fbytes(0, -10, 1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0), obj(8) + 0x58: P(obj(10)), obj(10) + 0xf4: fbytes(0, 0, 0)}
    for vt in (TORP_VT, MGR_VT, DUD_VT):
        ov.update(fake_vtable(vt, 40))
    return regs(ecx=this), args(f32_(0.1)), ov, {slot(MGR_VT, 14): obj(8), slot(DUD_VT, 5): obj(4)}


def _torp_trigger(pair, f):
    rg, a, ov, rets = _torp()
    spawns = lambda r: sum(1 for c in r['calls'] if slot(DUD_VT, 5) in c['callee'])
    ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
    off = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    on = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, ('FixDudEffectRepeat',), True))
    return [('two sub-steps on the hull: FixDudEffectRepeat on spawns the dud effect once (on %d, off %d, 1.4b %d)' % (
        spawns(on), spawns(off), spawns(ro)), returned(on) and spawns(on) == 1 and spawns(off) == 2 and spawns(ro) == 2)]


CASES += [
    {'name': 'amun_Torpedo::Update dud effect (SIM-113)', 'image': 'sh3sim', 'ova': 0x10021fc0, 'sym': '?Update@amun_Torpedo@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixDudEffectRepeat'], 'fixes': [], 'entry': 'SIM-113',
     'follow': [(0x100084c0, '?SimApproach@@YA_NPAMMMM@Z'), (None, '?SimDampStep@@YAMMM@Z'),
                (None, '?SimSpawn@@YAPAUsObject@@PAU1@0PBM@Z')],
     'pops': {TORP_VT + 0x800 + 16 * 29: 4, MGR_VT + 0x800 + 16 * 14: 16},
     'off': lambda: [_torp(), _torp(False)], 'trigger': _torp_trigger,
     'fix_spec': 'teeth / trigger: with the switch the dud effect is spawned once, not in every sub-step on the hull'},
]


# =========================================================================== SH3Controllers.act: TRuntime<CSensorData>::Clone (A2-SIM-06)
# Clone allocates the copy and runs the copy constructor (followed) on the source obj(0): m_nSensorType +0x48,
# m_nBearing +0xA0 / m_nElevation +0xA8 0 (no sector arrays).  The copy counts its type in g_nSensors[6] (1.4b
# 0x1001F670); a source that has run holds the mask 1 << type (8 / 16 / 32 for types 3..5).  As t7cases_fixa_gcd's
# _alloc_case: the images' vtable pointers, object sizes (ours has COL-60's m_nCounted) and operator new's __FILE__ /
# __LINE__ differ, so the automatic off step runs a failed allocation (EngAlloc an intrinsic answering 0) and the
# trigger step compares the copy's members [4, 0xB0) and the counter index with 1.4b; there EngAlloc is an
# intrinsic answering obj(1).
G_NSENSORS = 0x1001f670
SD_ALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _sdsrc(stype):
    return {obj(0) + 0x40: bytes(range(1, 9)), obj(0) + 0x48: P(stype) + bytes(range(9, 0x55)),
            obj(0) + 0xa0: P(0) + P(0) + P(0) + P(0)}


def _sd_off():
    import emucheck
    emucheck.INTRINSICS[SD_ALLOC] = b'\x31\xc0\xc3'
    return [(regs(ecx=obj(0)), args(), _sdsrc(t)) for t in (0, 2, 5, 8)]


def _sd_mem(r, ov, lo, hi):
    out = []
    for a in range(lo, hi):
        out.append(r['writes'].get(a))
    return out


def _sdclone_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS[SD_ALLOC] = b'\xb8' + P(obj(1)) + b'\xc3'
    out = []
    ours = pair.new.by_name['?g_nSensors@@3PAHA']
    try:
        for stype in (0, 2, 5, 8, 16, 32):
            for enabled in ((False, True) if stype < 6 else (True,)):
                ov = _sdsrc(stype)
                ro = pair.run_orig(f, regs(ecx=obj(0)), args(), ov)
                rn = pair.run_new(f, regs(ecx=obj(0)), args(), ov, (), enabled)
                mo, mn = _sd_mem(ro, ov, obj(1) + 4, obj(1) + 0xb0), _sd_mem(rn, ov, obj(1) + 4, obj(1) + 0xb0)
                diff = ['%#x' % (4 + i) for i in range(len(mo)) if mo[i] != mn[i]]
                oc = sorted({(x - G_NSENSORS) // 4 for x in ro['writes'] if G_NSENSORS <= x < G_NSENSORS + 4 * 40})
                nc = sorted({(x - ours) // 4 for x in rn['writes'] if ours <= x < ours + 4 * 40})
                if stype < 6:
                    out.append(('Enabled=%d, SensorType %d: the copy\'s members and its counter g_nSensors[%d] as 1.4b%s' % (
                        enabled, stype, stype, (' (members differ at %s)' % ' '.join(diff[:8])) if diff else ''),
                        returned(rn) and returned(ro) and not diff and oc == nc == [stype]))
                else:
                    out.append(('Enabled=1, the copy of a run sensor (type mask %d): its members as 1.4b, no counter written '
                                '(1.4b increments g_nSensors[%d], past the 6)' % (stype, stype),
                                returned(rn) and not diff and not nc and oc == [stype]))
    finally:
        emucheck.INTRINSICS.pop(SD_ALLOC, None)
    return out


CASES += [
    {'name': 'TRuntime<CSensorData>::Clone count (A2-SIM-06)', 'image': 'sh3controllers', 'ova': 0x10010170,
     'sym': '?Clone@?$TRuntime@VCSensorData@@$0?CANHLIHD@UsRenderController@@VCRuntimeProps@@@@UAEPAUsRuntimeInstance@@XZ',
     'ret': 'ptr', 'switches': [], 'fixes': ['A2-SIM-06'], 'entry': 'A2-SIM-06',
     'follow': [(0x1000ff50, '??0CSensorData@@QAE@AAV0@@Z')], 'off': _sd_off, 'trigger': _sdclone_trigger,
     'partial': 'the off / normal comparison is in the trigger step (members past the vtable and the counter index: the '
                'vtable pointer, object size and operator new arguments differ between the images); the automatic off '
                'step runs a failed allocation',
     'fix_spec': 'trigger: a type mask >= 6 is not counted (no write past g_nSensors)'},
]


# =========================================================================== SH3Collisions.act: CZoneState::GetType / GetFlood (A2-SIM-01)
# this (CZoneState): m_pZone +0x10 (CZone: m_nType +0x08), m_fLevel +0x14, m_fWater +0x20.  g_pZonesProps (1.4b
# 0x10020680) points at the properties obj(2): m_pTypes +0x30 = obj(3) + 0x44 (CZoneType 0x44 bytes:
# m_fCriticFlotation +0x14), so type -1 is the 0x44 bytes at obj(3) (in the game: the heap in front of the array).
# StabNoZoneType (ours) is a stub answering the neutral record obj(4).
G_ZPROPS = 0x10020680
ZT_NONE = obj(4)


def _zs(ztype, water=0.5, level=0.25):
    this = obj(0)
    types = obj(3) + 0x44
    ov = {this + 0x10: P(obj(1)) + fbytes(level), this + 0x20: fbytes(water), obj(1) + 8: P(ztype), obj(2) + 0x30: P(types),
          obj(3): bytes(0x14) + fbytes(0.7) + bytes(0x2c), types: (bytes(0x14) + fbytes(0.3) + bytes(0x2c)) * 3,
          ZT_NONE: bytes(0x14) + fbytes(0.0) + bytes(0x2c)}
    return ov


def _zs_cases(pair):
    data = [(G_ZPROPS, '?g_pZonesProps@@3PAVCZonesProps@@A', P(obj(2)))]
    return [(regs(ecx=obj(0)), args(), _zs(t, w, l), {'?StabNoZoneType@@YAPAXXZ': ZT_NONE}, data)
            for t, w, l in ((0, 0.5, 0.25), (2, 0.1, 0.25), (1, 0.5, 1.0))]


def _zs_trigger(get):
    def run(pair, f):
        rg, a, ov, rets, data = _zs_cases(pair)[0]
        ov = _zs(-1, 0.5, 0.25)
        ro = with_rets(rets, lambda: _with_data(pair, data, lambda: pair.run_orig(f, rg, a, ov)))
        rn = with_rets(rets, lambda: _with_data(pair, data, lambda: pair.run_new(f, rg, a, ov, (), True)))
        front = lambda r: any(obj(3) <= k[0] < obj(3) + 0x44 for k in r['reads'])
        if get:
            return [('a zone of type -1: the neutral record (1.4b: 0x%08x, the 0x44 bytes in front of the array)' % ro['regs']['eax'],
                     returned(rn) and rn['regs']['eax'] == ZT_NONE and ro['regs']['eax'] == obj(3))]
        return [('a zone of type -1: the critical flotation is the neutral record\'s, nothing read in front of the type '
                 'array (1.4b reads it there: %s)' % front(ro), returned(rn) and not front(rn) and front(ro))]
    return run


CASES += [
    {'name': 'CZoneState::GetType (A2-SIM-01)', 'image': 'sh3collisions', 'ova': 0x100073d0,
     'sym': '?GetType@CZoneState@@UAEPAVCZoneType@@XZ', 'ret': 'ptr', 'switches': [], 'fixes': ['A2-SIM-01'],
     'entry': 'A2-SIM-01', 'off': _zs_cases, 'trigger': _zs_trigger(True),
     'partial': 'the type -1 sites through GetType / GetFlood; the ZoneDamage / ApplyDamage / Start copies of the same '
                'STAB_ZONETYPE share the macro; the no-zone-properties hit (ColisionableObject.cpp:898) has no case',
     'fix_spec': 'trigger: type -1 gives the neutral record'},
    {'name': 'CZoneState::GetFlood (A2-SIM-01)', 'image': 'sh3collisions', 'ova': 0x100073f0,
     'sym': '?GetFlood@CZoneState@@UAEMXZ', 'ret': 'float', 'switches': [], 'fixes': ['A2-SIM-01'],
     'entry': 'A2-SIM-01', 'off': _zs_cases, 'trigger': _zs_trigger(False),
     'fix_spec': 'trigger: type -1 reads the neutral record, not the heap in front of the type array'},
]


# =========================================================================== sh3.exe: LoadSceneFile (SIM-202)
# LoadSceneFile(file, loader): loader->World() (+0x2240: the world, its first child +0x30) before and after the two
# LoadFile calls (an intrinsic: one that loads an object (makes obj(9) the world's first child) or one that loads
# nothing); strrchr answers the file name's '.' (obj(3) + 4).  A loaded object obj(9) is detached from its parent
# (obj(10), vtable SCN_VT: RemoveChild slot 12).
SCN_VT = obj(20)
LOADFILE = '?LoadFile@CSceneLoader@@QAEXPAD@Z'


def _lsf(loads):
    import emucheck
    emucheck.INTRINSICS[LOADFILE] = (bytes.fromhex('8B8140220000' 'C74030') + P(obj(9)) if loads else b'') + bytes.fromhex('C20400')
    ov = {obj(1) + 0x2240: P(obj(2)), obj(2) + 0x30: P(obj(8)), obj(3): b'a.dat\0\0\0', obj(9) + 0x2c: P(obj(10)),
          obj(10): P(SCN_VT)}
    ov.update(fake_vtable(SCN_VT, 16))
    return regs(), args(obj(3), obj(1)), ov, {'imp:msvcr71.dll!strrchr': obj(3) + 1}


def _lsf_trigger(pair, f):
    import emucheck
    try:
        rg, a, ov, rets = _lsf(False)
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    finally:
        emucheck.INTRINSICS.pop(LOADFILE, None)
    return [('a file that loads nothing: 0, nothing detached (1.4b: %s)' % ro['outcome'],
             returned(rn) and rn['regs']['eax'] == 0 and not any(slot(SCN_VT, 12) in c['callee'] for c in rn['calls'])
             and ro['outcome'] != 'return')]


def _lsf_off():
    return [_lsf(True)]


CASES += [
    {'name': 'LoadSceneFile (SIM-202)', 'image': 'sh3exe', 'ova': 0x005081b0, 'sym': '?LoadSceneFile@@YAPAUsObject@@PADPAVCSceneLoader@@@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['SIM-202'], 'entry': 'SIM-202', 'pops': {SCN_VT + 0x800 + 16 * 12: 12},
     'off': _lsf_off, 'trigger': _lsf_trigger,
     'fix_spec': 'trigger: nothing loaded: 0, no detach of a NULL object'},
]


# =========================================================================== sh3.exe: CTerrain::PurgeForests (SIM-227)
# this: m_sectors +0x00 (sector pointers: m_forest +0xD18), m_numSectors +0x04, m_forests (TVector) data +0x54, size
# +0x58.  A forest (CForest): m_tex[4] +0x04, m_object +0x14 (all 0 here); delete is a stub; memmove runs as an
# intrinsic (forwards).
MEMMOVE = bytes.fromhex('5657' '8B7C240C' '8B742410' '8B4C2414' 'F3A4' '8B44240C' '5F5E' 'C3')
FORESTS = [obj(10), obj(11), obj(12), obj(13)]


def _purge(forests, used):
    import emucheck
    emucheck.INTRINSICS['imp:msvcr71.dll!memmove'] = MEMMOVE
    this, secs = obj(0), obj(1)
    ov = {this: P(secs) + P(len(used)), this + 0x54: P(obj(2)) + P(len(forests)), obj(2): b''.join(P(f) for f in forests) + bytes(8),
          secs: b''.join(P(obj(4 + i)) for i in range(len(used)))}
    for i, u in enumerate(used):
        ov[obj(4 + i) + 0xd18] = P(u)
    for f in FORESTS:
        ov[f] = bytes(0x18)
    return regs(ecx=this), args(), ov


def _purge_trigger(pair, f):
    out = []
    for desc, forests, used in (('two unused forests side by side', FORESTS[:2], []),
                                ('unused, unused, used', FORESTS[:3], [FORESTS[2]])):
        rg, a, ov = _purge(forests, used)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        out.append(('%s: every unused forest freed (%d left; 1.4b keeps %d)' % (desc, wint(rn, obj(0) + 0x58), wint(ro, obj(0) + 0x58)),
                    returned(rn) and wint(rn, obj(0) + 0x58) == len(used) and wint(ro, obj(0) + 0x58) == len(used) + 1))
    return out


CASES += [
    {'name': 'CTerrain::PurgeForests (SIM-227)', 'image': 'sh3exe', 'ova': 0x005090d0, 'sym': '?PurgeForests@CTerrain@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-227'], 'entry': 'SIM-227',
     'off': lambda: [_purge(FORESTS[:2], [FORESTS[0]]), _purge(FORESTS[:1], []), _purge(FORESTS[:3], [FORESTS[0], FORESTS[1]]),
                     _purge(FORESTS[:2], FORESTS[:2])],
     'trigger': _purge_trigger,
     'fix_spec': 'trigger: the forest moved into an erased slot is tested too'},
]


# =========================================================================== sh3.exe: CGame::AttachSlotModel (SIM-217)
# AttachSlotModel(index 0, slots obj(1) (CDummySlot 0x64: dummy +0x00, object +0x2C, model +0x30), library obj(2),
# name obj(3), mode 0, types obj(4) ({0}), officer 0, flag 0): RequestSlot answers 1; g_crew[0] (1.4b 0x5F6238, 0xE4
# bytes: id +0x38, health +0x58); m_sim +0xD8 (obj(5): m_gameInfo +0x83C obj(6)).  CreateFigure answers 0 (no body
# model).  Past a created figure our build inlines sAutoPointer::Get (a Kernel import in 1.4b), so the normal inputs
# are those that return before CreateFigure: an occupied slot, an empty crew record (id -1), a man not modelled
# (health 2), RequestSlot refusing.
G_CREW = 0x5f6238


def _slot(fig, occupied=0, cid=0, health=0, request=1):
    this = obj(0)
    crew = b'Hans\0'.ljust(0x38, b'\0') + P(cid) + bytes(0x1c) + P(health) + bytes(0xe4 - 0x5c)
    ov = {this + 0xd8: P(obj(5)), obj(5) + 0x83c: P(obj(6)), obj(1): bytes(0x2c) + P(occupied) + bytes(0x34), obj(3): b'DMY\0',
          obj(4): P(0)}
    rets = {'?RequestSlot@CGame@@QAE_NHPAUCDummySlot@@PAUISlotRequester@@HH_N@Z': request,
            '?CreateFigure@CGameSim@@QAEPAUsObject@@PAD00000@Z': fig}
    return regs(ecx=this), args(0, obj(1), obj(2), obj(3), 0, obj(4), 0, 0), ov, rets, [(G_CREW, '?g_crew@@3PAUSCrewRec@@A', crew)]


def _slot_trigger(pair, f):
    rg, a, ov, rets, data = _slot(0)
    ro = with_rets(rets, lambda: _with_data(pair, data, lambda: pair.run_orig(f, rg, a, ov)))
    rn = with_rets(rets, lambda: _with_data(pair, data, lambda: pair.run_new(f, rg, a, ov, (), True)))
    made = lambda r: any('CreateFigure' in n for c in r['calls'] for n in c['callee'])
    return [('CreateFigure gives no figure (no body model): the slot is skipped (object 0, no model name; 1.4b: %s)' % ro['outcome'],
             returned(rn) and made(rn) and not any(obj(1) + 0x30 <= x < obj(1) + 0x64 for x in rn['writes'])
             and wint(rn, obj(1) + 0x2c) in (None, 0) and ro['outcome'] != 'return')]


CASES += [
    {'name': 'CGame::AttachSlotModel (SIM-217)', 'image': 'sh3exe', 'ova': 0x00406530,
     'sym': '?AttachSlotModel@CGame@@QAEXHPAUCDummySlot@@PAUsObject@@PAY0CD@DHPAH_N4@Z', 'ret': 'void', 'switches': [],
     'fixes': ['SIM-217'], 'entry': 'SIM-217',
     'off': lambda: [_slot(obj(7), occupied=obj(9)), _slot(obj(7), cid=-1), _slot(obj(7), health=2), _slot(obj(7), request=0)],
     'trigger': _slot_trigger,
     'partial': 'the slot-skip of AttachSlotModel; CreateFigure\'s and CCrewFigure::SetLight\'s SIM-217 tests have no case',
     'fix_spec': 'trigger: no figure: the slot is skipped'},
]


def _dropping(names, trig):
    """trig, then the intrinsics `names` its case set are taken out again (the trigger runs last: the other cases of
    the run meet the plain stubs)."""
    def run(pair, f):
        import emucheck
        try:
            return trig(pair, f)
        finally:
            for n in names:
                emucheck.INTRINSICS.pop(n, None)
    return run


# =========================================================================== sh3.exe: CGameInfo::UpdateRenownInPatrol (SIM-213)
# this obj(0) (CGameInfo: m_patrols[0] +0x1D9944 = the patrol obj(40) (SPatrol: m_sunkShips[100] +0x4600, 0x40 each:
# name 0x1E, class 0x1E, tonnage), m_curPatrol / m_curCareer 0, m_sideRenown[3] +0x1D9D04, m_side +0x1FEAB8 0); sim
# obj(1) (m_simData +0x7E8, m_units +0x7EC = obj(2): m_destroyed +0x27F8 (m_pFirst, m_nCount)).  The destroyed units
# (CDestroyedUnit 0x34: next +0x04, name +0x0C, class +0x10, tonnage +0x14, type +0x18, side +0x1C) are laid out
# from obj(50) (0x40 apart), their names at obj(60).  FindPlatform answers the platform obj(4) (renown +0x28 10),
# GetCurrentRealismPercentage 100; CheckIndex is a stub; strcpy runs as an intrinsic.
STRCPY = bytes.fromhex('57' '56' '8B7C240C' '8B742410' '8BC7' 'AC' 'AA' '84C0' '75FA' '8B44240C' '5E' '5F' 'C3')
PATROL = obj(40)


def _renown(units):
    import emucheck
    emucheck.INTRINSICS['imp:msvcr71.dll!strcpy'] = STRCPY
    this, sim, cfg = obj(0), obj(1), obj(2)
    ov = {this + 0x1d9944: P(PATROL), this + 0x1d9b00: P(0), this + 0x1d9ce8: P(0), this + 0x1d9d04: fbytes(1.0, 2.0, 3.0, 77.0, 88.0, 99.0),
          this + 0x1feab8: P(0), sim + 0x7e8: P(obj(3)) + P(cfg), cfg + 0x27f8: P(obj(50) if units else 0) + P(len(units)),
          obj(4) + 0x28: fbytes(10.0), PATROL + 0x4600: bytes(0x1940), PATROL + 0x5f40: b'\xee' * 0x40}
    names = b''
    for i, (name, cls, utype, side) in enumerate(units):
        u = obj(50) + 0x40 * i
        n_at = obj(60) + len(names)
        names += name + b'\0'
        c_at = obj(60) + len(names)
        names += cls + b'\0'
        ov[u] = P(0) + P(u + 0x40 if i + 1 < len(units) else 0) + P(0) + P(n_at) + P(c_at) + P(1000) + P(utype) + P(side)
    if names:
        ov[obj(60)] = names
    rets = {'imp:SimData.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PADW4EUnitType@@@Z': obj(4),
            'imp:Utils.dll!?GetCurrentRealismPercentage@GameplaySettings@@QAEHXZ': 100,
            'imp:Utils.dll!?GetGameplaySettings@@YAPAUGameplaySettings@@XZ': obj(5)}
    return regs(ecx=this), args(sim), ov, rets


RN_NORMAL = [[], [(b'Ship A', b'KLASSE', 3, 1)], [(b'Ship A', b'K1', 101, 2), (b'Plane', b'P', 301, 1), (b'Tug', b'T', 13, 0)]]


def _renown_trigger(pair, f):
    out = []
    sunk = lambda r, i: [x for x in r['writes'] if PATROL + 0x4600 + 0x40 * i <= x < PATROL + 0x4600 + 0x40 * (i + 1)]
    for desc, units, check in (
            ('a unit of side 5', [(b'Ship A', b'K', 3, 5)], 'side'),
            ('a ship name of 0x50 characters', [(b'N' * 0x50, b'K', 3, 1)], 'name'),
            ('101 sunk ships', [(b'S%d' % i, b'K', 3, 1) for i in range(101)], 'count')):
        rg, a, ov, rets = _renown(units)
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        if check == 'side':
            rd = lambda r: any(k[0] == obj(0) + 0x1d9d04 + 4 * 5 for k in r['reads'])
            out.append(('%s: no renown factor read past m_sideRenown[3] (1.4b reads [5]: %s)' % (desc, rd(ro)),
                        returned(rn) and not rd(rn) and rd(ro)))
        elif check == 'name':
            out.append(('%s: the name cut to its 0x1E-byte field, nothing written into the next record (1.4b writes %d byte(s) there)' % (
                desc, len(sunk(ro, 1))), returned(rn) and not sunk(rn, 1) and sunk(ro, 1) and written(rn, PATROL + 0x4600 + 0x1d, 1) == b'\0'))
        else:
            past = lambda r: [x for x in r['writes'] if PATROL + 0x5f1e <= x < PATROL + 0x5f40]
            out.append(('%s: 100 recorded, no 101st record (class +0x1E, tonnage +0x3C) written over the fields after m_sunkShips[100] (1.4b writes %d byte(s) there)' % (
                desc, len(past(ro))), returned(rn) and not past(rn) and sunk(rn, 99) and past(ro)))
    return out


CASES += [
    {'name': 'CGameInfo::UpdateRenownInPatrol (SIM-213)', 'image': 'sh3exe', 'ova': 0x004e25f0,
     'sym': '?UpdateRenownInPatrol@CGameInfo@@QAEXPAVCGameSim@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['SIM-213'],
     'entry': 'SIM-213', 'off': lambda: [_renown(u) for u in RN_NORMAL], 'trigger': _dropping(['imp:msvcr71.dll!strcpy'], _renown_trigger),
     'fix_spec': 'trigger: a side outside 0..2 gives no renown factor; names cut to their field; at most 100 sunk ships'},
]


# =========================================================================== sh3.exe: CGameSim::Action (SIM-228)
# this obj(0) (dt 1, g_bSceneDirty 1: no early return; GetTimeCompr 1.0: one sub step of 1; no player, no materials, stats off); m_lastAction +0x814 = the node obj(3) whose siblings (+0x34)
# are obj(4) (vtable ACT_VT: Action is a stubbed virtual) or none; m_crewAI / m_units / m_terrain / m_gameInfo /
# m_colManager, the time compression manager and the messenger are fakes with ACT_VT (their calls are stubs).  sInput::Input (a Kernel data import) reads as NULL:
# the low pages read as zero (NULL_FAULT is off in off cases).
ACT_VT = obj(30)
# __allmul (64-bit product, callee pops 16): run for real, as the clock's FILETIME step uses it
ALLMUL = bytes.fromhex('8B442408' '8B4C2410' '0BC8' '8B4C240C' '7509' '8B442404' 'F7E1' 'C21000'
                       '53' 'F7E1' '8BD8' '8B442408' 'F7642414' '03D8' '8B442408' 'F7E1' '03D3' '5B' 'C21000')


def _action(last=True, sib=True):
    import emucheck
    emucheck.INTRINSICS['__allmul'] = ALLMUL
    emucheck.INTRINSICS['imp:Utils.dll!?GetTimeCompr@@YAMW4E_TimeCompr@@@Z'] = bytes.fromhex('D9E8C3')   # 1.0
    emucheck.ALIASES['?CheckDepthReports@CGameInfo@@QAEXPAUCGameSimView@@M@Z'] = '?CheckDepthReports@CGameInfo@@QAEXPAVCGameSim@@M@Z'
    emucheck.ALIASES['?UpdateReports@CGameInfo@@QAEXPAHPAUCGameSimView@@M@Z'] = '?UpdateReports@CGameInfo@@QAEXPAHPAVCGameSim@@M@Z'
    this = obj(0)
    ov = {this + 0x7ec: P(obj(5)) + P(obj(6)), this + 0x79c: P(obj(7)), this + 0x83c: P(obj(8)), this + 0x818: P(obj(9)),
          this + 0x814: P(obj(3) if last else 0), this + 0x824: fbytes(10.0, 2.0), obj(3) + 0x34: P(obj(4) if sib else 0),
          obj(4): P(ACT_VT), obj(4) + 0x34: P(0), this + 0xc0: P(0), this + 0x7f8: P(0), this + 0x848: P(0),
          this + 0x908: bytes(0x44)}
    for k in (5, 6, 7, 8, 9, 10, 11):
        ov[obj(k)] = P(ACT_VT)
    ov.update(fake_vtable(ACT_VT, 24))
    rets = {'imp:Utils.dll!?GetTimeComprManager@@YAPAVITimeComprManager@@XZ': obj(10),
            'imp:MessageNet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ': obj(11)}
    return regs(ecx=this), args(0x3f800000), ov, rets, [(0x566644, '?g_bSceneDirty@@3_NA', b'\x01')]


def _action_trigger(pair, f):
    import emucheck
    rg, a, ov, rets, data = _action(last=False)
    emucheck.NULL_FAULT = False
    try:
        ro, rn = _with_data(pair, data, lambda: with_rets(rets, lambda: (pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True))))
    finally:
        emucheck.NULL_FAULT = True
    rd = lambda r: any(k[0] == 0x34 for k in r['reads'])
    return [('no "LastAction" node (m_lastAction NULL): no sibling read through it, the step goes on (1.4b reads NULL+0x34: %s)' % rd(ro),
             returned(rn) and not rd(rn) and rd(ro))]


CASES += [
    {'name': 'CGameSim::Action (SIM-228)', 'image': 'sh3exe', 'ova': 0x004d7190, 'sym': '?Action@CGameSim@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-228'], 'entry': 'SIM-228',
     'pops': {ACT_VT + 0x800 + 16 * i: 0 if i in (5, 11) else 4 for i in range(24)}, 'follow': [(None, '?StateDumpScene@@YAXPAXM@Z')],
     'own_zero_reads': True,      # (StateDumpScene, ours only: its switch s_on reads 0)
     'off': lambda: [_action(), _action(sib=False)],
     'trigger': _dropping(['__allmul', 'imp:Utils.dll!?GetTimeCompr@@YAMW4E_TimeCompr@@@Z'], _action_trigger),
     'fix_spec': 'trigger: no LastAction node: the sub steps update no siblings'},
]


# =========================================================================== sh3.exe: CSceneLoader::Answer object / material (SIM-216)
# this obj(0) (CSceneLoader: data +0x2010 = the chunk obj(23) (id 0x11 0x22), objectList +0x2244 = the slot obj(22),
# materialList +0x2248 = the slot obj(21), m_bNoLights +0x2255).  cEngAnswer::Answer (a Kernel import) runs as code that
# puts the object at obj(20) (the "loaded" one, or NULL) into *objectList.  Objects: ID +0x0C, geometry +0x28 0.
# The function statics (unlit / flag 2) start at 0.  Normal inputs keep to the paths without a conflict log (ours
# asks FindBypID twice there: once for the test).
ANSWER = bytes.fromhex('8B8144220000' '8B15') + P(obj(20)) + bytes.fromhex('8910' '33C0' 'C20C00')
SL_ID = P(0x11) + P(0x22)


def _scene_answer(typ, sub, first=0, loaded=0, m2255=0, light=5, mat=0, found=obj(9)):
    import emucheck
    emucheck.INTRINSICS['imp:kernel.dll!?Answer@cEngAnswer@@UAEHHHH@Z'] = ANSWER
    this = obj(0)
    chunk = bytearray(0x80)
    chunk[0:8] = SL_ID
    chunk[0x42:0x46] = P(light)
    ov = {this + 0x2010: P(obj(23)), this + 0x2244: P(obj(22)) + P(obj(21)), this + 0x2255: bytes([m2255]),
          obj(23): bytes(chunk), obj(22): P(first), obj(21): P(mat), obj(20): P(loaded),
          obj(5) + 0xc: SL_ID, obj(5) + 0x28: P(0), obj(6) + 0xc: P(0x11) + P(0x99), obj(6) + 0x28: P(0),
          obj(8) + 0xc: SL_ID}
    rets = {'imp:kernel.dll!?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z': found,
            'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': found}
    return regs(ecx=this), args(typ, sub, 0x40), ov, rets


def _scene_answer_trigger(pair, f):
    out = []
    for desc, inp in (('an object chunk whose load gave no object', _scene_answer(4, 0, 0, 0)),
                      ('an object already loaded, its ID not found again', _scene_answer(4, 0, obj(5), obj(5), found=0)),
                      ('a material already loaded, its ID not found again', _scene_answer(2, 0, mat=obj(8), found=0))):
        rg, a, ov, rets = inp
        ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        log = any('WriteLog' in n for c in rn['calls'] for n in c['callee'])
        out.append(('%s: logged, returns 0, nothing read through NULL (1.4b: %s)' % (desc, ro['outcome']),
                    returned(rn) and log and rn['regs']['eax'] == 0 and ro['outcome'].startswith('fault')))
    return out


CASES += [
    {'name': 'CSceneLoader::Answer objects (SIM-216)', 'image': 'sh3exe', 'ova': 0x004da190,
     'sym': '?Answer@CSceneLoader@@UAEHHHH@Z', 'ret': 'int', 'switches': [], 'fixes': ['SIM-216'], 'entry': 'SIM-216',
     'off': lambda: [_scene_answer(4, 0, 0, obj(5)), _scene_answer(4, 0, obj(6), obj(5)), _scene_answer(4, 2, m2255=1, light=1),
                     _scene_answer(4, 2, 0, obj(5), m2255=1)],
     'trigger': _dropping(['imp:kernel.dll!?Answer@cEngAnswer@@UAEHHHH@Z'], _scene_answer_trigger),
     'partial': 'the conflict logs with a found ID have no equality check (ours asks FindBypID once more for the NULL test)',
     'fix_spec': 'trigger: no loaded object / an ID not found again: logged with "?" instead of a NULL read'},
]


# =========================================================================== sh3.exe: CTerrainSector::PlaceMines / PlaceNets (SIM-225)
# this obj(0) (m_terrain +0xC0 = obj(1), m_gridX / m_gridY +0xC4 / +0xC8 (3, 2), m_originX / Z +0xCC / +0xD0);
# terrain: m_scene +0x14 = obj(2) (m_libObjects +0xB8 obj(3), m_time +0x82C 1940-05-10 12:30), m_mines +0x44 /
# m_nets +0x48 = the std::map obj(4) (head +4 = obj(5); one node obj(10): key +0xC, item +0x10 = obj(11), whose
# m_owner obj(12) has the entry / exit date and time at +0x54..+0x60).  FindByName (a Kernel import) runs as code
# answering the dword at obj(40) and is not recorded (ours asks it twice more for the fix's test: a lookup);
# the library object's Clone (vtable PLC_VT slot 5) answers the dummy obj(7) (parent +0x2C obj(8): RemoveChild,
# slot 12; child +0x30).  find / _Inc run on both sides; Place is a stub.
PLC_VT = obj(31)
FIND_NAME = b'\xa1' + P(obj(40)) + bytes.fromhex('C20400')
FBN = 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z'
MAP_FIND = '?find@?$_Tree@V?$_Tmap_traits@HPAUCMineItem@@U?$less@H@std@@V?$allocator@U?$pair@$$CBHPAUCMineItem@@@std@@@3@$00@std@@@std@@QAE?AViterator@12@ABH@Z'
MAP_INC = '?_Inc@const_iterator@?$_Tree@V?$_Tmap_traits@HPAUCMineItem@@U?$less@H@std@@V?$allocator@U?$pair@$$CBHPAUCMineItem@@@std@@@3@$00@std@@@std@@QAEXXZ'


def _place(at, node=None, active=True, child=0, lib=obj(6)):
    """node: None (an empty map) or the node's key."""
    import emucheck
    emucheck.INTRINSICS[FBN] = FIND_NAME
    emucheck.SILENT.add(FBN)
    this, head, nd = obj(0), obj(5), obj(10)
    st = struct.pack('<8H', 1940, 5, 5, 10, 12, 30, 0, 0)
    entry = (19400101, 0) if active else (19410101, 0)
    ov = {this + 0xc0: P(obj(1)) + P(3) + P(2) + fbytes(5000.0, 7000.0), obj(1) + 0x14: P(obj(2)), obj(2) + 0xb8: P(obj(3)),
          obj(2) + 0x82c: st, obj(1) + at: P(obj(4)), obj(4): P(0) + P(head) + P(1 if node is not None else 0),
          obj(40): P(lib), obj(6): P(PLC_VT), obj(7) + 0x2c: P(obj(8)) + P(child), obj(8): P(PLC_VT),
          obj(11): P(obj(12)), obj(12) + 0x54: P(entry[0]) + P(entry[1]) + P(19451231) + P(2359)}
    if node is None:
        ov[head] = P(head) + P(head) + P(head) + P(0) + P(0) + bytes([1, 1, 0, 0])
    else:
        ov[head] = P(nd) + P(nd) + P(nd) + P(0) + P(0) + bytes([1, 1, 0, 0])
        ov[nd] = P(head) + P(head) + P(head) + P(node) + P(obj(11)) + bytes([1, 0, 0, 0])
    ov.update(fake_vtable(PLC_VT, 16))
    return regs(ecx=this), args(), ov, {slot(PLC_VT, 5): obj(7)}


def _place_trigger(at):
    def trig(pair, f):
        import emucheck
        try:
            rg, a, ov, rets = _place(at, 0x20003, lib=0)
            ro = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov))
            rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        finally:
            emucheck.INTRINSICS.pop(FBN, None)
            emucheck.SILENT.discard(FBN)
        return [('no library objects (FindByName NULL): nothing placed, nothing allocated (1.4b: %s)' % ro['outcome'],
                 returned(rn) and not rn['writes'] and not rn['calls'] and ro['outcome'].startswith('fault'))]
    return trig


# The two vtables the function stores into its new objects: the original's 0x526640 (stored after the sMaterial
# constructor) and 0x5307f8 (after the sGeometry constructor) are named as ours, so the stores compare by name.
PLC_VTABLES = [('??_SsMaterial@@6B@', 0x00526640), ('??_SsGeometry@@6B@', 0x005307f8)]


def _place_names(pair):
    for n, ova in PLC_VTABLES:
        if n not in pair.orig.by_name:
            pair.orig.pe.add_name(ova, n)
            pair.orig.by_name[n] = ova
    pair.t.__dict__.pop('_dkey', None)


def _place_off(at):
    return lambda pair: _place_names(pair) or [_place(at), _place(at, 0x20003), _place(at, 0x20003, active=False), _place(at, 0x20003, child=obj(9)),
                    _place(at, 0x50003)]


CASES += [
    {'name': 'CTerrainSector::PlaceMines (SIM-225)', 'image': 'sh3exe', 'ova': 0x00509db0,
     'sym': '?PlaceMines@CTerrainSector@@QAEXXZ', 'ret': 'void', 'switches': [], 'fixes': ['SIM-225'], 'entry': 'SIM-225',
     'pops': {PLC_VT + 0x800 + 16 * 12: 12}, 'follow': [(0x00509990, MAP_FIND), (0x00509710, MAP_INC)],
     'off': _place_off(0x44), 'trigger': _place_trigger(0x44),
     'fix_spec': 'trigger: no "Dummy" / "NavalMine" library object: no mines placed'},
    {'name': 'CTerrainSector::PlaceNets (SIM-225)', 'image': 'sh3exe', 'ova': 0x00509fc0,
     'sym': '?PlaceNets@CTerrainSector@@QAEXXZ', 'ret': 'void', 'switches': [], 'fixes': ['SIM-225'], 'entry': 'SIM-225',
     'pops': {PLC_VT + 0x800 + 16 * 12: 12}, 'follow': [(0x00509990, MAP_FIND), (0x00509710, MAP_INC)],
     'off': _place_off(0x48), 'trigger': _place_trigger(0x48),
     'fix_spec': 'trigger: no "AntiSubNetDummy" / "Col_AntiSubNet" library object: no nets placed'},
]


# =========================================================================== sh3.exe: CCrewFigure::DrawRank / InitRanks (SIM-220)
# The statics s_rankMaterial / s_ranksIni (the original's 0x5fefb4 / 0x5fefb8; ours: DrawRank's first two absolute
# operands) are named on both sides and set per case.  DrawRank: this obj(0) (m_rankTex +0x2C = obj(4): width +0x28
# 256, height +0x2C 128; m_rankCleared +0x30); the ini obj(2) (vtable INI_VT: GetPrivateProfileStringPtr slot 8 answers
# "1" at obj(3), GetPrivateProfileInt slot 10 answers Rot); sscanf runs as code giving (0.25, 0.5) for every pair;
# sCamera::DrawPrimitive runs as code copying x..v (9 floats) of the four points to obj(50).  The camera (on the stack)
# and its other methods are stubs.  InitRanks: LoadTgaTexture answers obj(4), the allocation obj(5); WriteMessage (a
# Kernel data import) reads as NULL in the emulator.
INI_VT = obj(32)
SSCANF = bytes.fromhex('8B44240C' 'C70000008034' '8B442410' 'C7000000003F' 'B802000000' 'C3').replace(bytes.fromhex('C70000008034'), bytes.fromhex('C7000000803E'))
DRAWPRIM = bytes.fromhex('565753' 'BF') + P(obj(50)) + bytes.fromhex('8B5C2410') + b''.join(
    bytes.fromhex('8B73') + bytes([4 * i]) + bytes.fromhex('B909000000' 'F3A5') for i in range(4)) + bytes.fromhex('5B5F5E' 'C20800')
DRAWPRIM_SYM = 'imp:kernel.dll!?DrawPrimitive@sCamera@@QAEXPAPAUsPoint@@_N@Z'
RANK_STATICS = [('fixa:s_rankMaterial', 0x005fefb4, 0), ('fixa:s_ranksIni', 0x005fefb8, 1)]


def _rank_names(pair):
    ops = pair.mem_operands('?DrawRank@CCrewFigure@@QAEXHH@Z')
    for n, ova, k in RANK_STATICS:
        for side, va in ((pair.orig, ova), (pair.new, ops[k])):
            if n not in side.by_name:
                side.pe.add_name(va, n)
                side.by_name[n] = va
    # the default "" of GetPrivateProfileStringPtr (the original's 0x51da7c; ours: InitRanks' literal, found below)
    if 'fixa:empty' not in pair.orig.by_name:
        import capstone
        va = pair.new.by_name['?InitRanks@@YA_NPBD@Z']
        b = pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + 0x200]
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        lits = [int(i.op_str, 16) for i in md.disasm(b, va) if i.mnemonic == 'push' and i.op_str.startswith('0x')]
        e = next(x for x in lits if pair.new.in_image(x) and pair.new.image_bytes[x - pair.new.lo] == 0)
        for side, x in ((pair.orig, 0x0051da7c), (pair.new, e)):
            side.pe.add_name(x, 'fixa:empty')
            side.by_name['fixa:empty'] = x
    _place_names(pair)
    pair.t.__dict__.pop('_dkey', None)
    return [(ova, n) for n, ova, k in RANK_STATICS]


def _rank_intrinsics(on=True):
    import emucheck
    for n, code in ((DRAWPRIM_SYM, DRAWPRIM), ('imp:msvcr71.dll!sscanf', SSCANF)):
        if on:
            emucheck.INTRINSICS[n] = code
        else:
            emucheck.INTRINSICS.pop(n, None)


def _drawrank(st, rank, crop=1, cleared=1, rot=0, mat=obj(1), ini=obj(2)):
    _rank_intrinsics()
    this = obj(0)
    ov = {this + 0x2c: P(obj(4)) + bytes([cleared, 0, 0, 0]), obj(4) + 0x28: P(256) + P(128), obj(2): P(INI_VT),
          obj(3): b'1\0', obj(50): bytes(0x90)}
    ov.update(fake_vtable(INI_VT, 16))
    rets = {slot(INI_VT, 8): obj(3), slot(INI_VT, 10): rot & 0xffffffff}
    data = [(st[0][0], st[0][1], P(mat)), (st[1][0], st[1][1], P(ini))]
    return regs(ecx=this), args(rank, crop), ov, rets, data


def _initranks(st, width=256, height=128, mat=0):
    _rank_intrinsics()
    ov = {obj(2): P(INI_VT), obj(3): b'1\0', obj(4) + 0x28: P(width) + P(height), obj(5): bytes(0x40)}
    ov.update(fake_vtable(INI_VT, 16))
    rets = {slot(INI_VT, 8): obj(3), 'imp:FileManager.dll!?LoadTgaTexture@@YAPAUsTexture@@PADII0@Z': obj(4),
            'imp:kernel.dll!??2@YAPAXIPBDH@Z': obj(5)}
    data = [(st[0][0], st[0][1], P(mat)), (st[1][0], st[1][1], P(obj(2)))]
    return regs(), args(obj(6)), ov, rets, data


def _run_both(pair, f, inp, nullf=True):
    import emucheck
    rg, a, ov, rets, data = inp
    emucheck.NULL_FAULT = nullf
    try:
        return _with_data(pair, data, lambda: with_rets(rets, lambda: (pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True))))
    finally:
        emucheck.NULL_FAULT = True


def _drawrank_trigger(pair, f):
    st = _rank_names(pair)
    try:
        ro, rn = _run_both(pair, f, _drawrank(st, 3, rot=-1))
        uv = lambda r: (wfloat(r, obj(50) + 0x1c), wfloat(r, obj(50) + 0x20))
        rel = lambda r: any('ReleaseRenderTarget' in n for c in r['calls'] for n in c['callee'])
        ro2, rn2 = _run_both(pair, f, _drawrank(st, -1, cleared=0))
        return [('Rot -1: taken as 3, the first point gets u[3], v[3] = (0.25, 1.0) (1.4b: %r, from below u[])' % (uv(ro),),
                 returned(rn) and uv(rn) == (0.25, 1.0) and uv(ro) != uv(rn)),
                ('rank -1 (clear only): the render target is released (1.4b: %s)' % rel(ro2),
                 returned(rn2) and rel(rn2) and not rel(ro2))]
    finally:
        _rank_intrinsics(False)


def _initranks_trigger(pair, f):
    st = _rank_names(pair)
    try:
        ro, rn = _run_both(pair, f, _initranks(st, width=128), nullf=False)
        nullcall = lambda r: any(n.startswith('indirect:0x0000') for c in r['calls'] for n in c['callee'])
        return [('a 128 x 128 rank texture with no WriteMessage: no call through the NULL pointer (1.4b calls it: %s)' % nullcall(ro),
                 returned(rn) and not nullcall(rn) and nullcall(ro) and rn['regs']['eax'] & 0xff == 1)]
    finally:
        _rank_intrinsics(False)


CASES += [
    {'name': 'CCrewFigure::DrawRank (SIM-220)', 'image': 'sh3exe', 'ova': 0x005004d0, 'sym': '?DrawRank@CCrewFigure@@QAEXHH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-220'], 'entry': 'SIM-220',
     'pops': {INI_VT + 0x800 + 16 * 8: 12, INI_VT + 0x800 + 16 * 10: 12},
     'off': lambda pair: [_drawrank(_rank_names(pair), *k) for k in ((3, 1, 1, 0), (3, 2, 1, 1), (3, 1, 0, 2), (5, 1, 1, 3), (3, 1, 1, 6), (-1, 1, 1, 0), (-1, 1, 0, 0))] +
                         [_drawrank(_rank_names(pair), 3, mat=0), _drawrank(_rank_names(pair), 3, ini=0)],
     'normal': lambda pair: [_drawrank(_rank_names(pair), *k) for k in ((3, 1, 1, 0), (3, 2, 1, 1), (3, 1, 0, 2), (5, 1, 1, 3), (3, 1, 1, 6))],
     'trigger': _drawrank_trigger,
     'partial': 'rank -1 (clear only) is in the off cases only: with the fix on it releases the target (by design)',
     'fix_spec': 'trigger: a negative Rot is taken modulo 4; the clear-only path releases the render target'},
    {'name': 'InitRanks (SIM-220)', 'image': 'sh3exe', 'ova': 0x00500a50, 'sym': '?InitRanks@@YA_NPBD@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['SIM-220'], 'entry': 'SIM-220',
     'pops': {INI_VT + 0x800 + 16 * 8: 12},
     'off': lambda pair: [_initranks(_rank_names(pair)), _initranks(_rank_names(pair), 256, 64), _initranks(_rank_names(pair), mat=obj(1))],
     'trigger': _initranks_trigger,
     'fix_spec': 'trigger: a wrong width with no WriteMessage calls nothing'},
]


# =========================================================================== sh3.exe: CSunHalo::Update / Render (SIM-223)
# this obj(0) (m_sun +0x00 = obj(1): geometry +0x28 = obj(2), materials +0x5C = obj(3), [0] = the material obj(4):
# colorVec +0x2C (0.5, 0.25, 1.0), alpha +0x38 0.75; m_intensity +0xB4 0.5); the camera obj(5) (its methods are
# stubs: ProjectToViewport answers 1).  sOcclusionQuery::bAvailable (a Kernel data import) reads as NULL in the
# emulator: Update takes the no-query path.  Render: sCamera::DrawPrimitive runs as code copying the points to obj(50)
# (as for DrawRank); the colour is at +0x0C of each point.
def _halo(geom=True, mat=True, intensity=0.5):
    this = obj(0)
    ov = {this: P(obj(1)), this + 0xb4: fbytes(intensity), obj(1) + 0x28: P(obj(2) if geom else 0), obj(2) + 0x5c: P(obj(3)),
          obj(3): P(obj(4) if mat else 0), obj(4) + 0x2c: fbytes(0.5, 0.25, 1.0, 0.75), obj(50): bytes(0x90)}
    rets = {'imp:kernel.dll!?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z': 1}
    return regs(ecx=this), args(obj(5)), ov, rets


def _halo_render_off():
    _rank_intrinsics()
    return [_halo(), _halo(intensity=0.01), _halo(geom=False, intensity=0.01)]


def _halo_update_trigger(pair, f):
    import emucheck
    out = []
    for desc, inp, at in (('a sun without geometry', _halo(geom=False), 0x5c), ('a sun without material', _halo(mat=False), 0x38)):
        rg, a, ov, rets = inp
        emucheck.NULL_FAULT = False
        try:
            ro, rn = with_rets(rets, lambda: (pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)))
        finally:
            emucheck.NULL_FAULT = True
        rd = lambda r: any(k[0] == at for k in r['reads'])
        out.append(('%s: no halo (m_intensity 0), nothing read through NULL (1.4b reads NULL+0x%x: %s)' % (desc, at, rd(ro)),
                    returned(rn) and not rd(rn) and rd(ro) and wfloat(rn, obj(0) + 0xb4) == 0.0))
    return out


def _halo_render_trigger(pair, f):
    try:
        rg, a, ov, rets = _halo(geom=False)
        ro, rn = with_rets(rets, lambda: (pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)))
        col = lambda r: tuple(wfloat(r, obj(50) + 0xc + 4 * i) for i in range(4))
        return [('a sun without geometry: the halo is white times m_intensity (1.4b: %r, from the uninitialised colour)' % (col(ro),),
                 returned(rn) and col(rn) == (0.5, 0.5, 0.5, 1.0) and col(ro) != col(rn))]
    finally:
        _rank_intrinsics(False)


CASES += [
    {'name': 'CSunHalo::Update (SIM-223)', 'image': 'sh3exe', 'ova': 0x00503ce0, 'sym': '?Update@CSunHalo@@QAEXPAUsCamera@@@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-223'], 'entry': 'SIM-223',
     'off': lambda: [_halo(), _halo(intensity=0.0)], 'trigger': _halo_update_trigger,
     'partial': 'the occlusion-query path (bAvailable set) has no case: the import reads as NULL in the emulator',
     'fix_spec': 'trigger: a sun without geometry / material gives no halo'},
    {'name': 'CSunHalo::Render (SIM-223)', 'image': 'sh3exe', 'ova': 0x00503940, 'sym': '?Render@CSunHalo@@QAEXPAUsCamera@@@Z',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-223'], 'entry': 'SIM-223',
     'off': _halo_render_off, 'trigger': _halo_render_trigger,
     'fix_spec': 'trigger: a sun without geometry: a white halo'},
]


# =========================================================================== sh3.exe: CWaterObject::ComputeHorizon (SIM-222)
# this obj(0) (vtable WAT_VT: GetHeight, slot 17, runs as code answering 0.0; geometry +0x28 = obj(2): vertices +0x38
# obj(3), faceIndices +0x40 obj(60) (8192 faces); m_sea tile sizes +0xC4..+0xCC 1.0); the camera obj(5) (world.t +0x90
# (0, 0.1, 0), zNear +0xE0 1, scaleX / aspect 1).  VectorInverseTransform is a stub (the points stay in world space).
# The 5 x 5 quads around the camera are faces ((j + 32) * 64 + i + 32) * 2 + t; a face (0, 1, 2) crosses the near plane
# (two horizon points at t = 0.5, on screen), a face (3, 3, 3) does not.
WAT_VT = obj(33)


def _horizon(cross):
    """cross(i, j): whether the two triangles of quad (i, j) cross."""
    import emucheck
    emucheck.INTRINSICS[slot(WAT_VT, 17)] = bytes.fromhex('D9EE' 'C20800')
    this, cam = obj(0), obj(5)
    faces = bytearray(P(3) * 3 * 8192)
    for i in range(-2, 3):
        for j in range(-2, 3):
            if cross(i, j):
                for t in range(2):
                    k = ((j + 32) * 64 + i + 32) * 2 + t
                    faces[12 * k:12 * k + 12] = P(0) + P(1) + P(2)
    ov = {this: P(WAT_VT), this + 0x28: P(obj(2)), this + 0xc4: fbytes(1.0, 1.0, 1.0), this + 0x4ec: P(0),
          obj(2) + 0x38: P(obj(3)), obj(2) + 0x40: P(obj(60)), obj(60): bytes(faces),
          obj(3): fbytes(0.0, 0.0, 0.0, 0.5, 0.0, 2.0, -0.5, 0.0, 2.0, 0.0, 0.0, 5.0),
          cam + 0x90: fbytes(0.0, 0.1, 0.0), cam + 0xe0: fbytes(1.0, 1.0, 1.0)}
    ov.update(fake_vtable(WAT_VT, 24))
    return regs(ecx=this), args(cam), ov


HZ_NORMAL = [lambda i, j: False, lambda i, j: j == -2, lambda i, j: j == -2 or (j == -1 and i < 0), lambda i, j: i == 0 and j == 0]


def _horizon_trigger(pair, f):
    rg, a, ov = _horizon(lambda i, j: True)
    ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
    past = lambda r: [x for x in r['writes'] if obj(0) + 0x4f0 <= x < obj(0) + 0x800]
    return [('all 50 triangles cross: 16 pairs kept (m_horizonCount 32), nothing written past m_horizon[32] '
             '(1.4b writes %d byte(s) there, m_horizonCount %r)' % (len(past(ro)), wint(ro, obj(0) + 0x4ec)),
             returned(rn) and wint(rn, obj(0) + 0x4ec) == 32 and not past(rn) and past(ro))]


CASES += [
    {'name': 'CWaterObject::ComputeHorizon (SIM-222)', 'image': 'sh3exe', 'ova': 0x00502930,
     'sym': '?ComputeHorizon@CWaterObject@@QAEXPAUsCamera@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['SIM-222'],
     'entry': 'SIM-222', 'off': lambda: [_horizon(c) for c in HZ_NORMAL], 'trigger': _dropping([slot(WAT_VT, 17)], _horizon_trigger),
     'fix_spec': 'trigger: more than 16 crossing triangles: m_horizon[32] holds the first 16 pairs'},
]


# =========================================================================== sh3.exe: CGameSim::DrawMuseum (SIM-223)
# this obj(0) (CGameSim): m_loader +0xC4 = obj(1) (world +0x223C = obj(2)); m_camera +0xCC (worldObject +0x1D4 =
# obj(2): the outside world); m_water +0x2A8 (geometry +0x2D0 = obj(3): materials +0x5C = obj(4) -> obj(5); the wave
# sizes +0x36C..; m_horizonCount +0x794 0); m_lights +0x808, m_terrainNode +0x810, m_sunHalo +0x81C; no fade, no
# post effect, stats off.  The camera's methods, the engine calls and the water's ComputeHorizon / RenderReflection
# are stubs; FindByID answers no sky controller.  g_bUnderwater starts as 0 (one pass).
MUS_VT = obj(34)


def _museum_names(pair):
    # the original's atexit (0x51760c: its CRT copy differs from our library's, so it stays unnamed) as ours, and the
    # destructor of the static s_overlay it registers (the original's 0x51ccd0) as ours (the push in front of it)
    import emucheck, capstone
    va = pair.new.by_name['?DrawMuseum@CGameSim@@QAEXXZ']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    last = None
    for i in md.disasm(pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + 0x100], va):
        if i.mnemonic == 'push' and i.op_str.startswith('0x'):
            last = int(i.op_str, 16)
        if i.mnemonic == 'call' and i.op_str == '0x%x' % pair.new.by_name['_atexit']:
            break
    emucheck.ALIASES['code:0x0051760c'] = '_atexit'
    dtor = 'fixa:DrawMuseum_s_overlay_dtor'    # (our name, _$E2, is not unique in the image)
    for side, x in ((pair.orig, 0x0051ccd0), (pair.new, last)):
        side.pe.add_name(x, dtor)
        side.by_name[dtor] = x
        side._ident.pop(x, None)
    for x in (0x0051760c, 0x0051ccd0):
        pair.orig._ident.pop(x, None)


def _museum(lights=True, halo=True):
    this = obj(0)
    ov = {this + 0xc4: P(obj(1)), obj(1) + 0x2240: P(obj(2)), this + 0x1d4: P(obj(2)), this + 0x2d0: P(obj(3)),
          obj(3) + 0x5c: P(obj(4)), obj(4): P(obj(5)), this + 0x2a8 + 0xc4: fbytes(1.0, 1.0, 1.0), this + 0x794: P(0),
          this + 0x2a8 + 0x4f0: bytes(4), this + 0x7a8: fbytes(0.1, 0.9) + P(0x112233) + fbytes(0.0, 0.5) + P(0) + fbytes(1000.0),
          this + 0x808: P(obj(6) if lights else 0) + P(0) + P(obj(7)) + P(0) + P(0) + P(obj(8) if halo else 0), this + 0xcc: P(MUS_VT),
          this + 0x848: P(0), this + 0x900: P(0) + P(0) + bytes(0x24), this + 0x930: fbytes(1.0),
          obj(2): P(MUS_VT), obj(6): P(MUS_VT), obj(7): P(MUS_VT)}
    ov.update(fake_vtable(MUS_VT, 24))
    rets = {'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': 0}
    return regs(ecx=this), args(), ov, rets


def _museum_trigger(pair, f):
    import emucheck
    out = []
    for desc, inp, what in (('no "Sky" object (m_lights NULL)', _museum(lights=False), 'sky'),
                            ('a Sky without "Sun" (m_sunHalo NULL)', _museum(halo=False), 'halo')):
        rg, a, ov, rets = inp
        emucheck.NULL_FAULT = False
        try:
            ro, rn = with_rets(rets, lambda: (pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)))
        finally:
            emucheck.NULL_FAULT = True
        if what == 'sky':
            bad = lambda r: [c for c in r['calls'] if any('Child@sObject' in n for n in c['callee']) and 0 in c['args'][:1]] + \
                            [k for k in r['reads'] if k[0] < 0x1000]
        else:
            bad = lambda r: [c for c in r['calls'] if any('@CSunHalo@@' in n for n in c['callee'])]
        out.append(('%s: not detached / re-attached, not asked for its controllers (1.4b: %d such step(s))' % (desc, len(bad(ro))) if what == 'sky'
                    else '%s: no halo update / render through NULL (1.4b: %d call(s))' % (desc, len(bad(ro))),
                    returned(rn) and not bad(rn) and bad(ro)))
    return out


CASES += [
    {'name': 'CGameSim::DrawMuseum (SIM-223)', 'image': 'sh3exe', 'ova': 0x004d90f0, 'sym': '?DrawMuseum@CGameSim@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['SIM-223'], 'entry': 'SIM-223',
     'pops': {MUS_VT + 0x800 + 16 * 11: 4, MUS_VT + 0x800 + 16 * 12: 12, MUS_VT + 0x800 + 16 * 17: 0, MUS_VT + 0x800 + 16 * 19: 12,
              MUS_VT + 0x800 + 16 * 20: 0},     # (root: AddChild / RemoveChild; m_camera: SetActive / ClearViewport / Render)
     'follow': [(None, '?ScenePostEffect@hooks@cp@@YAXPAHPAM_N@Z'), (None, '?Mod_SceneSetParameters@@YAXPAUsCamera@@MMMMMMMMMM@Z'),
                (None, '?Mod_SceneEnd@@YAXPAUsCamera@@@Z'), (None, '?SceneNightFogFactor@hooks@cp@@YAM_N@Z')],
     'off': lambda pair: _museum_names(pair) or [_museum()], 'trigger': _museum_trigger,
     'fix_spec': 'trigger: no Sky object / no Sun: the frame is drawn without them'},
]


# =========================================================================== emulator state per case
# Each case of this module starts from the emulator's tables as they were when the module was loaded (cases of other
# modules that run first may leave intrinsics, silent calls, aliases or stub returns behind), and leaves them so.
def _emu_snapshot():
    import emucheck
    return (dict(emucheck.INTRINSICS), set(emucheck.SILENT), dict(emucheck.ALIASES), dict(emucheck.RET_OF), emucheck.NULL_FAULT)


def _emu_restore(snap):
    import emucheck
    for table, saved in zip((emucheck.INTRINSICS, emucheck.SILENT, emucheck.ALIASES, emucheck.RET_OF), snap):
        table.clear()
        table.update(saved)
    emucheck.NULL_FAULT = snap[4]


_EMU_START = _emu_snapshot()


def _fresh_off(off):
    def run(pair):
        _emu_restore(_EMU_START)
        return off(pair) if off.__code__.co_argcount else off()
    return run


def _clean_after(trig):
    def run(pair, f):
        nf = __import__('emucheck').NULL_FAULT       # (run_t7 sets it for the trigger and resets it after)
        try:
            return trig(pair, f)
        finally:
            _emu_restore(_EMU_START[:4] + (nf,))
    return run


for _c in CASES:
    _c['off'] = _fresh_off(_c['off'])
    if _c.get('trigger'):
        _c['trigger'] = _clean_after(_c['trigger'])
