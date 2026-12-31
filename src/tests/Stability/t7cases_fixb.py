r"""t7cases_fixb.py: T7 emulator cases of round 2's slice "fix_b" (the category B switches of status/switches.tsv and
the MIS / UI / SH3A / SH3B / GA / GB / A2-* / A3-* / V fixes of status/fixes.tsv), in the form of t7cases.py: one
function of one image, the original's address and our decorated name, the off inputs (Enabled=0 against the
emulated original), the switch's `on` check (GAMEPLAY_FIXES.md) and, for a category A fix, the normal inputs with
Enabled=1 (= 1.4b) and its trigger input (FIX_STATUS.md: no fault, the documented fallback).
Run by run_t7_fixb.py.
"""
import struct

from t7emu import obj, fbytes, ibytes, random_cases, wint, wfloat, written   # noqa: F401
from t7cases import P, regs, NOARGS, f32_, a_trigger, a_normal, returned, st0, fake_vtable, slot   # noqa: F401

def abs_operands(side, va, skip=()):
    """The absolute data addresses inside side's image that the function at va uses ([imm32] operands and
    mov / push immediates), in order, once each."""
    import capstone
    end = side.extent(va)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(side.pe.read(va, end - va), va):
        for op in i.operands:
            a = None
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                a = op.mem.disp & 0xffffffff
            elif op.type == capstone.x86.X86_OP_MEM and op.mem.base != 0 and op.mem.disp & 0xffffffff > 0x400000:
                a = op.mem.disp & 0xffffffff        # [reg + static]
            elif op.type == capstone.x86.X86_OP_IMM and i.mnemonic in ('mov', 'push'):
                a = op.imm & 0xffffffff
            if a is not None and side.in_image(a) and not side.pe.is_code(a) and a not in skip and a not in out:
                out.append(a)
    return out


def name_static(pair, name, ova, f, near=0):
    """Names the unnamed static ova of the original's function f[0] on both sides: ours is the operand at the same
    position among our function's absolute operands (our [Stability] statics left out).  Returns our address."""
    sv = set(pair.enabled_vars).union(*pair.switch_vars.values()) if pair.switch_vars else set(pair.enabled_vars)
    oo = abs_operands(pair.orig, f[0])
    no = [a for a in abs_operands(pair.new, f[2], sv) if not any(lo <= a < hi for lo, hi in pair.new_only)]
    nva = no[oo.index(ova)] - near
    for s, va in ((pair.orig, ova - near), (pair.new, nva)):
        s.pe.add_name(va, name)
        s.by_name.setdefault(name, va)
    return nva


def name_func(pair, ova, sym):
    """The original's unnamed function ova gets our name sym (its calls then compare by name)."""
    pair.orig.pe.add_name(ova, sym)
    pair.orig.by_name.setdefault(sym, ova)


def obj_writes(r):
    """The run's writes outside the first 64 KB (fs:[0], the SEH frame link, is mapped at 0)."""
    return {a: v for a, v in r['writes'].items() if a >= 0x10000}


def seh_trigger(fn):
    """A trigger of a function with an SEH frame: fs:[0] is at 0 in the emulator, so the first 64 KB stay mapped
    (no NULL_FAULT); the checks then test the result, not a fault."""
    def run(pair, f):
        import emucheck
        keep, emucheck.NULL_FAULT = emucheck.NULL_FAULT, False
        try:
            return fn(pair, f)
        finally:
            emucheck.NULL_FAULT = keep
    return run


# Real x86 bodies of the CRT string functions (cdecl) for the cases that need their effect (the emulator's stubs
# do not write): strncpy (with the zero padding), strcpy, strlen.
CRT_CODE = {
    'strncpy': bytes.fromhex('5657' '8B7C240C' '8B742410' '8B4C2414' '85C9' '7418' '8A06' '8807' '47' '49' '84C0' '7403'
                             '46' 'EBEF' '85C9' '7407' 'C60700' '47' '49' 'EBF5' '8B44240C' '5F' '5E' 'C3'),
    'strcpy': bytes.fromhex('5657' '8B7C240C' '8B742410' '8A06' '8807' '46' '47' '84C0' '75F6' '8B44240C' '5F' '5E' 'C3'),
    'strlen': bytes.fromhex('8B4C2404' '33C0' '803C0100' '7403' '40' 'EBF7' 'C3'),
}


def crt_real(names=('strncpy', 'strcpy', 'strlen')):
    """The CRT string functions named run for real (emucheck INTRINSICS) on both sides."""
    import emucheck
    for n in names:
        for dll in ('msvcr71.dll', 'MSVCR71.dll'):
            emucheck.INTRINSICS['imp:%s!%s' % (dll, n)] = CRT_CODE[n]


M = 0xffffffff
G_PGAME = (0x005449b0,'?g_pGame@@3PAVCGame@@A')     # 1.4b / our symbol


def _game(gi_fields):
    """g_pGame -> CGame (+0xD8 m_sim) -> CGameSim (+0x83C m_gameInfo) -> CGameInfo with the given fields."""
    game, sim, gi = obj(0x20), obj(0x21), obj(0x30)
    ov = {game + 0xd8: P(sim), sim + 0x83c: P(gi)}
    for off, b in gi_fields.items():
        ov[gi + off] = b
    return ov, [(G_PGAME[0], G_PGAME[1], P(game))]


# --------------------------------------------------------------------------- SetSoundVariant (Menu/SoundSM.cpp)
REPORT_STATE, SURFACED, SILENT = 0x1fea58, 0x1da484, 0x1fea5c
SND_NAME = b'Wo_Rep_X1\0'           # the letter before the last character is the variant
SND_STATES = [1, 6, 58, 2, 61, 0, 33, 4]


def _snd(state, name=SND_NAME, surfaced=0, silent=0):
    ov, data = _game({REPORT_STATE: P(state), SURFACED: bytes([surfaced]), SILENT: bytes([silent])})
    nm = obj(1)
    if name is not None:
        ov[nm] = name
    return [nm if name is not None else 0] + [0] * 11, ov, data


SND_SYM = '?SetSoundVariant@@YAXPAD@Z'


def _snd_static(pair):
    return name_static(pair, 's_name@SetSoundVariant', 0x005540a8, pair.func(0x00494300, SND_SYM))


def snd_off(pair):
    _snd_static(pair)
    out = []
    for s in SND_STATES:
        for sf, sl in ((0, 0), (1, 0), (0, 1)):
            args, ov, data = _snd(s, surfaced=sf, silent=sl)
            out.append((regs(), args, ov, {}, data))
    return out


def snd_normal(pair):
    return snd_off(pair)


def _snd_letter(r):
    b = written(r, obj(1) + len(SND_NAME) - 3, 1)
    return chr(b[0]) if b else None


def snd_on(pair, f):
    out = []
    for s, want in ((6, 'K'), (1, 'K'), (2, 'P'), (58, 'S'), (33, None)):
        args, ov, data = _snd(s)
        pair.data = data
        try:
            r = pair.run_new(f, regs(), args, ov, ['FixCrewSoundVariant6'], True)
        finally:
            pair.data = ()
        got = _snd_letter(r)
        out.append(('report state %d: variant letter %s' % (s, want or 'kept (X)'),
                    returned(r) and (got == want if want else got in (None, 'X'))))
    return out


def snd_trigger(pair, f):
    out = []
    for desc, name in (('a NULL name', None), ('a one-character name', b'a\0'), ('a 300-character name', b'A' * 300 + b'\0')):
        args, ov, data = _snd(1, name)
        pair.data = data
        try:
            ro = pair.run_orig(f, regs(), args, ov)
            rn = pair.run_new(f, regs(), args, ov, (), True)
        finally:
            pair.data = ()
        out.append(('%s: returns, nothing written (1.4b: %s)' % (desc, ro['outcome']),
                    returned(rn) and not rn['writes']))
    return out


CASES = [
    {'name': 'SetSoundVariant', 'image': 'sh3exe', 'ova': 0x00494300, 'sym': '?SetSoundVariant@@YAXPAD@Z',
     'ret': 'void', 'switches': ['FixCrewSoundVariant6'], 'entry': 'A3-G2-25', 'off': snd_off, 'on': snd_on,
     'fixes': ['UI-27'], 'normal': snd_normal, 'trigger': snd_trigger,
     'fix_spec': 'trigger: a NULL, one-character or over-long name returns unchanged (SetSoundVariant part of UI-27)',
     'spec': 'report state 6 gives the variant letter K'},
]


# --------------------------------------------------------------------------- StateMachine.dll
def _rs(data, size, mx):
    """CMemInStream::ReadString(dst, max): this +4 base, +8 cur, +0xC size; the data at obj(1), dst obj(2)."""
    this, buf, dst = obj(0), obj(1), obj(2)
    ov = {this + 4: P(buf) + P(buf) + P(size), buf: data + b'\xee' * 8, dst - 4: b'\x55' * 0x120}
    return regs(ecx=this), [dst, mx] + [0] * 10, ov


RS_NORMAL = [(b'abc\0', 4, 10), (b'abc\0rest', 8, 10), (b'abc', 3, 10), (b'\0', 1, 10), (b'abcdefg', 7, 10),
             (b'abc\0', 4, 4)]
RS_TRIG = [(b'abcdefghijkl\0xy', 15, 4, 'a string longer than max'), (b'abcd\0', 5, 4, 'a string of exactly max characters'),
           (b'', 0, 10, 'no data left (the terminator would go to dst[-1])')]


def rs_normal():
    return [_rs(*x) for x in RS_NORMAL]


def rs_off():
    return rs_normal() + [_rs(*x[:3]) for x in RS_TRIG]


def rs_trigger(pair, f):
    out = []
    dst = obj(2)
    for data, size, mx, desc in RS_TRIG:
        rg, args, ov = _rs(data, size, mx)
        ro = pair.run_orig(f, rg, args, ov)
        rn = pair.run_new(f, rg, args, ov, (), True)
        outside = [a for a in rn['writes'] if dst - 4 <= a < dst + 0x11c and not dst <= a < dst + mx]
        ooutside = [a for a in ro['writes'] if dst - 4 <= a < dst + 0x11c and not dst <= a < dst + mx]
        term = 0 in [rn['writes'].get(dst + i) for i in range(mx)]
        out.append(('%s (max %d): written only inside dst[0..max-1], terminated (1.4b writes %s)' % (
            desc, mx, ', '.join('dst[%d]' % (a - dst) for a in ooutside) or 'nothing outside'),
            returned(rn) and not outside and term))
    return out


def _sm(nstates, ntrans):
    """CStateMachineClass: m_states (+0x10 first, +0x14 last) of nstates CState (m_transitions +0x10 / +0x14 of
    ntrans CTransition, m_pTarget +0x40)."""
    this = obj(0)
    st = [obj(4 + i) for i in range(nstates)]
    ov = {this + 0x10: P(obj(1)) + P(obj(1) + 4 * nstates) + P(obj(1) + 4 * nstates), obj(1): b''.join(P(s) for s in st)}
    for k, s in enumerate(st):
        tr = [obj(0x10 + 4 * k + j) for j in range(ntrans)]
        ov[s + 0x10] = P(obj(2) + 0x100 * k) + P(obj(2) + 0x100 * k + 4 * ntrans) + P(obj(2) + 0x100 * k + 4 * ntrans)
        ov[obj(2) + 0x100 * k] = b''.join(P(t) for t in tr) if tr else b''
        ov[obj(2) + 0x100 * k - 4] = P(obj(0x3f))       # what 1.4b reads as m_transitions[-1]
        for t in tr:
            ov[t + 0x40] = P(0)
    ov[obj(1) - 4] = P(obj(0x3e))                       # what 1.4b reads as m_states[-1]
    return this, ov


STT_NORMAL = [(0, 0, 1), (1, 1, 0), (2, 0, 2), (3, 0, 0), (0, 2, 0), (0, 0, 3), (-1, 0, 0), (0, 0, -1)]


def stt_normal():
    this, ov = _sm(3, 2)
    return [(regs(ecx=this), [s & M, t & M, g & M] + [0] * 9, ov) for s, t, g in STT_NORMAL]


def stt_off():
    this, ov = _sm(3, 2)
    return stt_normal() + [(regs(ecx=this), [0, M, 1] + [0] * 9, ov)]


def stt_trigger(pair, f):
    this, ov = _sm(3, 2)
    ro = pair.run_orig(f, regs(ecx=this), [0, M, 1] + [0] * 9, ov)
    rn = pair.run_new(f, regs(ecx=this), [0, M, 1] + [0] * 9, ov, (), True)
    return [('transition -1: false, nothing written (1.4b writes m_transitions[-1]->m_pTarget: %s)' % bool(
        written(ro, obj(0x3f) + 0x40)), returned(rn) and rn['regs']['eax'] & 0xff == 0 and not rn['writes'])]


ADDACT = [(3, 0), (0, 2), (5, 1), (2, 7)]   # (the calls past the bounds tests pass a string by value: stack words not comparable)


SM_SIZE = '?size@?$vector@PAVCState@SME@@V?$allocator@PAVCState@SME@@@std@@@std@@QBEIXZ'
SM_FIND = ('?find@?$_Tree@V?$_Tmap_traits@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@HU?$less@V?'
           '$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@V?$allocator@U?$pair@$$CBV?$basic_string@'
           'DU?$char_traits@D@std@@V?$allocator@D@2@@std@@H@std@@@2@$0A@@std@@@std@@QAE?AViterator@12@ABV?$basic_'
           'string@DU?$char_traits@D@std@@V?$allocator@D@2@@2@@Z')


def addact_cases(pairs, pair=None):
    if pair is not None:
        name_func(pair, 0x100028e0, SM_FIND)
    this, ov = _sm(3, 2)
    ov[obj(5) - 0x100] = b'Act\0'
    return [(regs(ecx=this), [s & M, t & M, obj(5) - 0x100, 0] + [0] * 8, ov) for s, t in pairs]


def addact_trigger(pair, f):
    out = []
    for s, t, desc in ((-1, 0, 'state -1'), (0, -1, 'transition -1')):
        rg, args, ov = addact_cases([(s, t)])[0]
        ro = pair.run_orig(f, rg, args, ov)
        rn = pair.run_new(f, rg, args, ov, (), True)
        out.append(('%s: false, no action added (1.4b: %s, %d call(s))' % (desc, ro['outcome'], len(ro['calls'])),
                    returned(rn) and rn['regs']['eax'] & 0xff == 0 and not obj_writes(rn) and not rn['calls']))
    return out


def addstates_normal():
    this, ov = _sm(2, 0)
    return [(regs(ecx=this), [n & M] + [0] * 11, ov) for n in (1, 2, 0, -3)]


def addstates_trigger(pair, f):
    out = []
    for n in (65537, 0x7fffffff):
        this, ov = _sm(2, 0)
        rn = pair.run_new(f, regs(ecx=this), [n] + [0] * 11, ov, (), True)
        out.append(('count %d: -1 at once, no allocation' % n,
                    returned(rn) and rn['regs']['eax'] == 0xffffffff and not rn['calls'] and not obj_writes(rn)))
    return out


ARGS_SYM = '?Assign@CArgsParser@SME@@QAEXPAD@Z'


def _args_static(pair):
    return name_static(pair, 's_argsBuffer@CArgsParser', 0x10010d48, pair.func(0x10001450, ARGS_SYM))


def _args(text):
    this, a = obj(0), obj(1)
    return regs(ecx=this), [a] + [0] * 11, {a: text + b'\0', this: bytes(0xa4)}


ARGS_NORMAL = [b'', b'a', b'one two,three', b'  ,x  y', b' '.join(b'w%d' % i for i in range(40))]


def args_normal(pair):
    _args_static(pair)
    return [_args(t) for t in ARGS_NORMAL]


def args_trigger(pair, f):
    nva = _args_static(pair)
    out = []
    this = obj(0)
    for text, desc in ((b'x' * 300, 'a 300-character argument string'), (b' '.join(b'w%d' % i for i in range(45)), '45 words')):
        rg, args, ov = _args(text)
        ro = pair.run_orig(f, rg, args, ov)
        rn = pair.run_new(f, rg, args, ov, (), True)
        past = [a for a in rn['writes'] if pair.new.lo <= a < pair.new.hi and not nva <= a < nva + 256]
        n = wint(rn, this + 0xa0)
        out.append(('%s: at most 255 characters in s_argsBuffer, at most 40 parameters (got %s; 1.4b m_nParams %s)' % (
            desc, n, wint(ro, this + 0xa0)), returned(rn) and not past and n is not None and 0 <= n <= 40))
    return out


CASES += [
    {'name': 'CMemInStream::ReadString', 'image': 'statemachine', 'ova': 0x10001060,
     'sym': '?ReadString@CMemInStream@@UAEIPADI@Z', 'ret': 'int', 'switches': [], 'fixes': ['MIS-41', 'A2-CPK-10'],
     'entry': 'MIS-41', 'off': rs_off, 'normal': rs_normal, 'trigger': rs_trigger,
     'fix_spec': 'trigger: an over-long string, a max-character string and no data: nothing written outside dst[0..max-1]'},
    {'name': 'CStateMachineClass::SetTransitionTarget', 'image': 'statemachine', 'ova': 0x10001fb0,
     'sym': '?SetTransitionTarget@CStateMachineClass@SME@@UAE_NHHH@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['MIS-40'], 'entry': 'MIS-40', 'off': stt_off, 'follow': [(None, SM_SIZE)], 'normal': stt_normal, 'trigger': stt_trigger,
     'fix_spec': 'trigger: a negative transition gives false'},
    {'name': 'CStateMachineClass::AddAction', 'image': 'statemachine', 'ova': 0x10004250,
     'sym': '?AddAction@CStateMachineClass@SME@@UAE_NHHPAD0@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['MIS-40'], 'entry': 'MIS-40', 'off': lambda pair: addact_cases(ADDACT, pair),
     'normal': lambda pair: addact_cases(ADDACT, pair), 'trigger': seh_trigger(addact_trigger), 'follow': [(None, SM_SIZE)],
     'fix_spec': 'trigger: a negative state or transition gives false'},
    {'name': 'CStateMachineClass::AddStates', 'image': 'statemachine', 'ova': 0x10003ca0,
     'sym': '?AddStates@CStateMachineClass@SME@@UAEHH@Z', 'ret': 'int', 'switches': [], 'fixes': ['MIS-51'],
     'entry': 'MIS-51', 'off': addstates_normal, 'normal': addstates_normal, 'trigger': seh_trigger(addstates_trigger),
     'fix_spec': 'trigger: a count above 65536 gives -1 (AddStates part; Load\'s short-read -1 is MIS-39)'},
    {'name': 'CArgsParser::Assign', 'image': 'statemachine', 'ova': 0x10001450, 'sym': ARGS_SYM, 'ret': 'void',
     'switches': [], 'fixes': ['MIS-42'], 'entry': 'MIS-42', 'off': args_normal, 'normal': args_normal,
     'trigger': args_trigger, 'fix_spec': 'trigger: 300 characters / 45 words stay inside the buffer and the 40 slots'},
]


# --------------------------------------------------------------------------- sh3.exe: small free functions
def G(pair, sym):
    """(the original's address, our symbol) of a named global."""
    return pair.orig.by_name[sym], sym


def with_rets(rets, fn):
    """fn(pair, f) with stubbed callees' return values set (emucheck RET_OF)."""
    def run(pair, f):
        import emucheck
        emucheck.RET_OF.update(rets)
        try:
            return fn(pair, f)
        finally:
            for n in rets:
                emucheck.RET_OF.pop(n, None)
    return run


EASE_T = [0.0, 0.1, 0.3, 0.5, 0.74, 0.8, 0.9, 0.95]


def ease_normal():
    return [(regs(), [f32_(t)] + [0] * 11, {}) for t in EASE_T]


def ease_trigger(pair, f):
    out = []
    for t in (2.0, 30.0, 63.5):
        ro = pair.run_orig(f, regs(), [f32_(t)] + [0] * 11, {})
        rn = pair.run_new(f, regs(), [f32_(t)] + [0] * 11, {}, (), True)
        out.append(('t = %g (key index %d): 0, no Bezier call on keys past the 5-key table (1.4b: %d calls)' % (
            t, int(t * 4 + 0.499) - 1 if t < 64 else 0, len(ro['calls'])), returned(rn) and st0(rn) == 0.0 and not rn['calls']))
    return out


def _rle(stream, ln):
    dst, src = obj(0), obj(1)
    return regs(), [dst, src, ln] + [0] * 9, {src: stream + b'\0' * 8}


def rle_runs(*runs):
    b = b''
    for r in runs:
        if isinstance(r, tuple):
            b += struct.pack('<h', r[0]) + bytes([r[1]])
        else:
            b += struct.pack('<h', -len(r)) + r
    return b


RLE_OK = [rle_runs((5, 7)), rle_runs(b'abc'), rle_runs((3, 1), b'xy', (2, 9)), b'']


def rle_normal():
    return [_rle(s, len(s)) for s in RLE_OK]


def rle_trigger(pair, f):
    out = []
    for s, ln, desc in ((rle_runs((5, 7)) + b'\x03', len(rle_runs((5, 7))) + 1, 'a stream whose last count is cut (1 byte left)'),
                        (b'\x05', 1, 'a one-byte stream')):
        rg, args, ov = _rle(s, ln)
        ro = pair.run_orig(f, rg, args, ov)
        rn = pair.run_new(f, rg, args, ov, (), True)
        out.append(('%s: -1 (1.4b: %s, returns 0x%x)' % (desc, ro['outcome'], ro['regs']['eax']),
                    returned(rn) and rn['regs']['eax'] == 0xffffffff))
    return out


def crew_cases(names):
    return [(regs(), [obj(1)] + [0] * 11, {obj(1): n + b'\0'}) for n in names]


CREW_NAMES = [b'Watch_crew', b'Navigation_officer', b'x', b'']


def crew_trigger(pair, f):
    rg, args, ov = crew_cases([b'Q' * 300])[0]
    ro = pair.run_orig(f, rg, args, ov)
    rn = pair.run_new(f, rg, args, ov, (), True)
    return [('a 300-character group name: returns (1.4b copies it into buf[128]: %s)' % ro['outcome'], returned(rn))]


def cmdid_cases(pair, names):
    nva = name_static(pair, 's_cmdNames@SH3Commands', pair.orig.by_name.get('?s_cmdNames@@3PAPADA', 0) or
                      abs_operands(pair.orig, 0x0050f1c0)[0], pair.func(0x0050f1c0, '?GetCommandID@SH3Commands@@SAHPBD@Z'))
    data = [(pair.orig.by_name['s_cmdNames@SH3Commands'], nva, P(obj(5)))]
    return [(regs(), [obj(1)] + [0] * 11, {obj(1): n + b'\0', obj(5): b'Cmd\0'}, {}, data) for n in names]


def cmdid_trigger(pair, f):
    out = []
    for n, desc in ((b'Q' * 300, 'a 300-character command name'), (b'Rise_UZO\xe4x', 'a name with the byte 0xE4')):
        rg, args, ov, _, data = cmdid_cases(pair, [n])[0]
        pair.data = data
        try:
            ro = pair.run_orig(f, rg, args, ov)
            rn = pair.run_new(f, rg, args, ov, (), True)
        finally:
            pair.data = ()
        out.append(('%s: returns (1.4b: %s)' % (desc, ro['outcome']), returned(rn)))
    return out


SECTOR_SYMS = ('?g_pContactsMgr@@3PAUCContactsManager@@A', '?g_pOwnContact@@3PAUsUnitContact@@A',
               '?g_pContactList@@3PAUsUnitContact@@A')


def sector_cases(pair, sets):
    """FindContactInSector(obj, lo, hi, subs): g_pContactsMgr (+0x6C new flags), g_pOwnContact (+0x108 side),
    g_pContactList (empty)."""
    out = []
    for mgr, own, flags, subs in sets:
        ov = {obj(2) + 0x6c: P(flags), obj(1) + 0x108: P(1)}
        data = [G(pair, SECTOR_SYMS[0]) + (P(obj(2) if mgr else 0),), G(pair, SECTOR_SYMS[1]) + (P(obj(1) if own else 0),),
                G(pair, SECTOR_SYMS[2]) + (P(0),)]
        out.append((regs(), [obj(0), f32_(0.5), f32_(1.0), f32_(subs)] + [0] * 8, ov, {}, data))
    return out


SECTOR_NORMAL = [(1, 1, 0, 0.0), (1, 1, 1, 0.0), (1, 1, 1, 1.0), (1, 1, 2, 1.0)]


def sector_trigger(pair, f):
    out = []
    for mgr, own, desc in ((1, 0, 'no own contact (g_pOwnContact NULL)'), (0, 0, 'no contacts manager either')):
        rg, args, ov, _, data = sector_cases(pair, [(mgr, own, 1, 0.0)])[0]
        pair.data = data
        try:
            ro = pair.run_orig(f, rg, args, ov)
            rn = pair.run_new(f, rg, args, ov, (), True)
        finally:
            pair.data = ()
        out.append(('%s: false (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and rn['regs']['eax'] & 0xff == 0))
    return out


FIND_CTL = '?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'
RANGE_RETS = {FIND_CTL: obj(6)}


def range_cases(pair, own_sets):
    out = []
    for own, info, plat in own_sets:
        ov = {obj(1) + 0x114: P(obj(2) if info else 0), obj(2): P(obj(3) if plat else 0)}
        ov.update(_game({})[0])
        data = _game({})[1] + [G(pair, SECTOR_SYMS[1]) + (P(obj(1) if own else 0),)]
        out.append((regs(ecx=obj(0)), [0] * 12, ov, RANGE_RETS, data))
    return out


def range_trigger(pair, f):
    out = []
    for s, desc in (((0, 1, 1), 'no own contact'), ((1, 0, 1), 'an own contact without info'),
                    ((1, 1, 0), 'info without platform')):
        rg, args, ov, rets, data = range_cases(pair, [s])[0]
        pair.data = data
        try:
            ro = pair.run_orig(f, rg, args, ov)
            rn = pair.run_new(f, rg, args, ov, (), True)
        finally:
            pair.data = ()
        out.append(('%s: in range, false (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and rn['regs']['eax'] & 0xff == 0))
    return out


CASES += [
    {'name': 'Ease', 'image': 'sh3exe', 'ova': 0x004cc270, 'sym': '?Ease@@YAMM@Z', 'ret': 'float', 'switches': [],
     'fixes': ['UI-07'], 'entry': 'UI-07', 'off': ease_normal, 'normal': ease_normal, 'trigger': ease_trigger,
     'fix_spec': 'trigger: an overshoot (key index past 3) gives 0 without reading past the 5-key table'},
    {'name': 'RleDecode16', 'image': 'sh3exe', 'ova': 0x00506da0, 'sym': '?RleDecode16@@YAHPAD0H@Z', 'ret': 'int',
     'switches': [], 'fixes': ['A2-EXE-18'], 'entry': 'A2-EXE-18', 'off': rle_normal, 'normal': rle_normal,
     'trigger': rle_trigger, 'fix_spec': 'trigger: a cut count (fewer than 2 bytes left) gives -1 before the count is read'},
    {'name': 'GetCrewGroup', 'image': 'sh3exe', 'ova': 0x0050ed50, 'sym': '?GetCrewGroup@@YAHPBD@Z', 'ret': 'int',
     'switches': [], 'fixes': ['UI-46'], 'entry': 'UI-46', 'off': lambda: crew_cases(CREW_NAMES),
     'normal': lambda: crew_cases(CREW_NAMES), 'trigger': crew_trigger,
     'fix_spec': 'trigger: GetCrewGroup with a 300-character name returns (bounded copy)'},
    {'name': 'SH3Commands::GetCommandID', 'image': 'sh3exe', 'ova': 0x0050f1c0,
     'sym': '?GetCommandID@SH3Commands@@SAHPBD@Z', 'ret': 'int', 'switches': [], 'fixes': ['UI-46'], 'entry': 'UI-46',
     'off': lambda pair: cmdid_cases(pair, [b'Rise_UZO', b'Crew', b'a b', b'x-y']),
     'normal': lambda pair: cmdid_cases(pair, [b'Rise_UZO', b'Crew', b'a b', b'x-y']), 'trigger': cmdid_trigger,
     'fix_spec': 'trigger: GetCommandID with a 300-character name or a byte above 0x7F returns'},
    {'name': 'FindContactInSector', 'image': 'sh3exe', 'ova': 0x004c9c60,
     'sym': '?FindContactInSector@@YA_NPAUsRefTarget@@MMM@Z', 'ret': 'bool', 'switches': [], 'fixes': ['MIS-34'],
     'entry': 'MIS-34', 'off': lambda pair: sector_cases(pair, SECTOR_NORMAL),
     'normal': lambda pair: sector_cases(pair, SECTOR_NORMAL), 'trigger': sector_trigger,
     'fix_spec': 'trigger: no own contact / no contacts manager gives false'},
    {'name': 'CPageNetSync::IsOutOfRangeA', 'image': 'sh3exe', 'ova': 0x00485c40,
     'sym': '?IsOutOfRangeA@CPageNetSync@@QAE_NXZ', 'ret': 'bool', 'switches': [], 'fixes': ['GA-11'], 'entry': 'GA-11',
     'off': lambda pair: range_cases(pair, [(1, 1, 1)] * 3), 'normal': lambda pair: range_cases(pair, [(1, 1, 1)] * 3),
     'trigger': with_rets(RANGE_RETS, range_trigger),
     'fix_spec': 'trigger: no own contact (or its info / platform) gives "in range"'},
    {'name': 'CPageNetSync::IsOutOfRangeB', 'image': 'sh3exe', 'ova': 0x00485cb0,
     'sym': '?IsOutOfRangeB@CPageNetSync@@QAE_NXZ', 'ret': 'bool', 'switches': [], 'fixes': ['GA-11'], 'entry': 'GA-11',
     'off': lambda pair: range_cases(pair, [(1, 1, 1)] * 3), 'normal': lambda pair: range_cases(pair, [(1, 1, 1)] * 3),
     'trigger': with_rets(RANGE_RETS, range_trigger),
     'fix_spec': 'trigger: no own contact (or its info / platform) gives "in range"'},
]


# --------------------------------------------------------------------------- sh3.exe: MenuListBox (menucontrols.cpp)
LB_LEN = 16


def _lb(typ, num, mx=4, sel=1):
    """MenuListBox: m_items +0x10C (obj(1), mx slots and one past), m_sel +0x110, m_maxItems +0x118, m_numItems
    +0x124, m_type +0x14C, m_itemLen +0x150 (16); type 1: fixed buffers obj(2) + 0x20 i, type 2: strings obj(3) +
    0x20 i, type 0: pointers to them; the slot past the array is 0x5A5A5A5A."""
    this, it = obj(0), obj(1)
    ov = {this + 0x10c: P(it) + P(sel), this + 0x118: P(mx), this + 0x124: P(num), this + 0x14c: P(typ) + P(LB_LEN)}
    ptrs = []
    for i in range(mx):
        if typ == 1:
            b = obj(2) + 0x20 * i
            ov[b] = (b'item%d' % i if i < num else b'').ljust(0x20, b'\0')
        else:
            b = obj(3) + 0x20 * i
            ov[b] = (b'item%d' % i).ljust(0x20, b'\0')
        ptrs.append(b if (typ == 1 or i < num) else 0)
    ov[it] = b''.join(P(p) for p in ptrs) + P(0x5a5a5a5a)
    ov[obj(4)] = b'new\0'
    ov[obj(4) + 0x40] = b'0123456789abcdefghij\0'       # longer than m_itemLen
    return this, ov


TXT, LONG = obj(4), obj(4) + 0x40


def lb_cases(sets):
    """sets: (type, numItems, args)"""
    out = []
    for typ, num, args in sets:
        this, ov = _lb(typ, num)
        out.append((regs(ecx=this), [a & M for a in args] + [0] * (12 - len(args)), ov))
    return out


def lb_run(pair, f, typ, num, args):
    rg, a, ov = lb_cases([(typ, num, args)])[0]
    return pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)


def lb_trigger(items):
    """items: (description, type, numItems, args, check(ours, original))"""
    def run(pair, f):
        crt_real()
        out = []
        for desc, typ, num, args, chk in items:
            ro, rn = lb_run(pair, f, typ, num, args)
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and bool(chk(rn, ro))))
        return out
    return run


def lb_off(sets):
    def run():
        crt_real()
        return lb_cases(sets)
    return run


def term_at(r, buf):
    return r['writes'].get(buf + LB_LEN - 1) == 0


def no_write_past(r):
    return not any(obj(1) + 16 <= a < obj(1) + 20 for a in r['writes'])


SETITEM_N = [(0, 3, [TXT, 1]), (1, 3, [TXT, 1]), (1, 3, [TXT, 5]), (0, 3, [0, 2])]
ADDITEM_N = [(0, 2, [TXT]), (1, 2, [TXT]), (0, 3, [0])]
INSERT_N = [(0, 2, [TXT, 0]), (1, 2, [TXT, 1]), (0, 2, [TXT, 3]), (1, 1, [TXT, 0])]
REMOVE_N = [(0, 3, [0]), (1, 3, [1]), (0, 3, [5]), (1, 2, [1])]

LB_CASES = [
    {'name': 'MenuListBox::SetItem', 'ova': 0x004d2400, 'sym': '?SetItem@MenuListBox@@UAEXPADH@Z', 'fixes': ['UI-11', 'UI-10b'],
     'normal': SETITEM_N, 'trigger': [
         ('type 1, a NULL text: the item becomes ""', 1, 3, [0, 1], lambda rn, ro: rn['writes'].get(obj(2) + 0x20) == 0),
         ('type 1, a text longer than m_itemLen: the item ends at m_itemLen - 1', 1, 3, [LONG, 1],
          lambda rn, ro: term_at(rn, obj(2) + 0x20))],
     'spec': 'trigger: SetItem with a NULL text (type 1) gives "", a long text is terminated at m_itemLen - 1'},
    {'name': 'MenuListBox::AddItem', 'ova': 0x004d2500, 'sym': '?AddItem@MenuListBox@@UAEHPAD@Z', 'fixes': ['UI-11', 'UI-10b'],
     'normal': ADDITEM_N, 'trigger': [
         ('type 1, a NULL text: a "" item is added', 1, 2, [0], lambda rn, ro: rn['regs']['eax'] == 2 and rn['writes'].get(obj(2) + 0x40) == 0),
         ('type 1, a long text: terminated at m_itemLen - 1', 1, 2, [LONG], lambda rn, ro: term_at(rn, obj(2) + 0x40))],
     'spec': 'trigger: AddItem with a NULL text (type 1) adds "", a long text is terminated at m_itemLen - 1'},
    {'name': 'MenuListBox::InsertItem', 'ova': 0x004d2620, 'sym': '?InsertItem@MenuListBox@@UAEXPADH@Z',
     # (normal: an insert that shifts always differs: 1.4b's first shift copies m_items[n] into the unused slot n + 1,
     # which is the UI-05 write itself; those inputs are the trigger's)
     'off': INSERT_N, 'fixes': ['UI-05', 'UI-11', 'UI-10b'], 'normal': [x for x in INSERT_N if x[2][1] >= x[1]] + [(1, 2, [TXT, 2])], 'trigger': [
         ('type 0, 2 of 4 items, insert at 0: the items shift by one, slot 3 untouched (1.4b copies slot 2 there)',
          0, 2, [TXT, 0], lambda rn, ro: wint(rn, obj(1)) == TXT and wint(rn, obj(1) + 4) == obj(3) and
          wint(rn, obj(1) + 8) == obj(3) + 0x20 and obj(1) + 12 not in rn['writes']),
         ('pos -1: nothing inserted, nothing written', 0, 2, [TXT, -1], lambda rn, ro: not obj_writes(rn)),
         ('type 0, 3 of 4 items: the shift writes no slot past the array (1.4b writes m_items[4])', 0, 3, [TXT, 0],
          lambda rn, ro: no_write_past(rn) and wint(rn, obj(0) + 0x124) == 4),
         ('type 1, a NULL text at pos 0: inserted as ""', 1, 2, [0, 0], lambda rn, ro: rn['writes'].get(obj(2)) == 0),
         ('type 1, a long text: terminated at m_itemLen - 1', 1, 2, [LONG, 0], lambda rn, ro: term_at(rn, obj(2)))],
     'spec': 'trigger: InsertItem pos < 0 returns, the shift starts at m_numItems, NULL / long texts as SetItem'},
    {'name': 'MenuListBox::RemoveItem', 'ova': 0x004d2790, 'sym': '?RemoveItem@MenuListBox@@UAEXH@Z',
     'fixes': ['UI-11', 'UI-10b'], 'normal': REMOVE_N, 'trigger': [
         ('type 2: the removed copy is freed', 2, 3, [1],
          lambda rn, ro: any('EngFree' in n for c in rn['calls'] for n in c['callee']) and not any(
              'EngFree' in n for c in ro['calls'] for n in c['callee'])),
         ('type 1, the shift of an unterminated item: terminated at m_itemLen - 1', 1, 3, [0],
          lambda rn, ro: term_at(rn, obj(2)))],
     'spec': 'trigger: RemoveItem frees the removed type-2 copy; type-1 shifts are terminated'},
]
for _c in LB_CASES:
    CASES.append({'name': _c['name'], 'image': 'sh3exe', 'ova': _c['ova'], 'sym': _c['sym'], 'ret': 'auto',
                  'switches': [], 'fixes': _c['fixes'], 'entry': _c['fixes'][0], 'off': lb_off(_c.get('off', _c['normal'])),
                  'normal': lb_off(_c['normal']), 'trigger': lb_trigger(_c['trigger']), 'fix_spec': _c['spec']})


# --------------------------------------------------------------------------- sh3.exe: MenuEditBox setters (UI-08)
EB_MAX = 8
EB_BUF = obj(2)
GET_STRING = '?GetString@CMenuStrings@@UAEPADH@Z'


def _eb(owned, by_id, text):
    """MenuEditBox: m_text +0x0C (obj(2), 0x40 bytes, zero), m_maxLen +0xCC = 8, m_ownsBuffer +0xD8 (the build's offsets); the text at
    obj(3) (by_id: GetString's result)."""
    this = obj(0)
    ov = {this + 0x0c: P(EB_BUF), this + 0xcc: P(EB_MAX), this + 0xd8: P(owned), EB_BUF: bytes(0x40),
          obj(3): text + b'\0'}
    args = [7, obj(5), 3] if by_id else [obj(3), obj(5), 3]
    return regs(ecx=this), args + [0] * 9, ov, ({GET_STRING: obj(3)} if by_id else {})


def eb_cases(by_id, texts):
    def run():
        crt_real()
        return [_eb(o, by_id, t) for o in (1, 0) for t in texts]
    return run


def eb_trigger(by_id):
    def run(pair, f):
        crt_real()
        out = []
        for owned in (1, 0):
            rg, args, ov, rets = _eb(owned, by_id, b'ABCDEFGHIJKLMNOP')
            import emucheck
            emucheck.RET_OF.update(rets)
            try:
                ro = pair.run_orig(f, rg, args, ov)
                rn = pair.run_new(f, rg, args, ov, (), True)
            finally:
                for n in rets:
                    emucheck.RET_OF.pop(n, None)
            at = EB_MAX if owned else EB_MAX - 1
            out.append(('%s buffer, a 16-character text, maxLen 8: m_text[%d] = 0 (1.4b leaves it unterminated: %s)' % (
                'an owned' if owned else 'a SetBuffer', at, ro['writes'].get(EB_BUF + at)),
                returned(rn) and rn['writes'].get(EB_BUF + at) == 0 and not any(
                    EB_BUF + at < a < EB_BUF + 0x40 for a in rn['writes'])))
        return out
    return run


EB_TEXTS = [b'abc', b'', b'abcdefg']
EB_OWN = [(EB_BUF + EB_MAX - 1, EB_BUF + EB_MAX + 1), (obj(0) + 0xd8, obj(0) + 0xdc)]     # (the terminator our side stores over a 0 already there)
for _n, _a, _s, _id in (('SetText', 0x004d1600, '?SetText@MenuEditBox@@UAEXPAD@Z', 0),
                        ('SetTextID', 0x004d1640, '?SetTextID@MenuEditBox@@UAEXH@Z', 1),
                        ('SetTextEx', 0x004d1690, '?SetTextEx@MenuEditBox@@UAEXPADPAVCFont@@H@Z', 0),
                        ('SetTextIDEx', 0x004d16e0, '?SetTextIDEx@MenuEditBox@@UAEXHPAVCFont@@H@Z', 1)):
    CASES.append({'name': 'MenuEditBox::' + _n, 'image': 'sh3exe', 'ova': _a, 'sym': _s, 'ret': 'void', 'switches': [],
                  'fixes': ['UI-08'], 'entry': 'UI-08', 'off': eb_cases(_id, EB_TEXTS), 'normal': eb_cases(_id, EB_TEXTS),
                  'own_reads': EB_OWN, 'trigger': eb_trigger(_id),
                  'fix_spec': 'trigger: a text longer than m_maxLen is terminated inside the buffer (owned: m_text[maxLen], '
                              'SetBuffer: m_text[maxLen - 1])'})


# --------------------------------------------------------------------------- sh3.exe: SubCmd::NextGunCamera (UI-25)
FIND_TUBE = '?FindTubeSystem@@YAPAUsRuntimeInstance@@PAU1@@Z'


def gun_cases(sets):
    """SubCmd::NextGunCamera: m_gunCamera +0x80, m_sub +0x84 (UpdateSub a stub); FindTubeSystem answers `found`."""
    out = []
    for cam, found in sets:
        this = obj(0)
        ov = {this + 0x80: P(cam & M) + P(obj(1))}
        out.append((regs(ecx=this), [0] * 12, ov, {FIND_TUBE: obj(2) if found else 0, GET_SEL_B: obj(1)},
                    [(0x005546c4, '?g_pSubWeapon@@3PAUCSubTargeting@@A', P(obj(3)))]))
    return out


GET_SEL_B = '?GetSelectionB@CSubTargeting@@QAEPAXXZ'    # (UpdateSub, inline: m_sub = g_pSubWeapon->GetSelectionB())


GUN_NORMAL = [(9, 1), (10, 1), (11, 1), (-1, 1), (7, 1), (9, 0), (11, 0), (-1, 0)]


def gun_trigger(pair, f):
    import emucheck
    out = []
    for cam in (5, 12):
        rg, args, ov, rets, data = gun_cases([(cam, 0)])[0]
        emucheck.RET_OF.update(rets)
        pair.data = data
        try:
            ro = pair.run_orig(f, rg, args, ov)
            rn = pair.run_new(f, rg, args, ov, (), True)
        finally:
            pair.data = ()
            for n in rets:
                emucheck.RET_OF.pop(n, None)
        n_find = sum(1 for c in rn['calls'] if any('FindTubeSystem' in x for x in c['callee']))
        out.append(('m_gunCamera %d (outside 9..11), no gun found: one round of 9-10-11, then returns (1.4b: %s)' % (
            cam, ro['outcome']), returned(rn) and n_find == 3))
    return out


# --------------------------------------------------------------------------- sh3.exe: CMapGrid::GetName (UI-24)
def _gn(band, x):
    y = -38.1 + (band + 0.5) * 0.9
    return regs(ecx=obj(0)), list(struct.unpack('<II', struct.pack('<d', x))) + list(struct.unpack('<II', struct.pack('<d', y))) + [0] * 8, {}


GN_NORMAL = [(10, 5.0), (71, -20.0), (75, 5.0), (80, -5.0), (95, 5.0), (100, 5.0), (73, -20.0), (60, 50.0)]


def gn_names(pair):
    """The original's stale report names of the two irregular-square appenders get ours."""
    name_func(pair, 0x0049ca80, '?AppendIrregularSquareBC@CMapGrid@@QAEXHN@Z')
    name_func(pair, 0x0049cd30, '?AppendIrregularSquareA@CMapGrid@@QAEXHN@Z')


def gn_cases(pair, sets):
    gn_names(pair)
    return [_gn(*x) for x in sets]


def gn_trigger(pair, f):
    gn_names(pair)
    out = []
    for band in (72, 73, 74):
        rg, args, ov = _gn(band, 10.0)
        ro = pair.run_orig(f, rg, args, ov)
        rn = pair.run_new(f, rg, args, ov, (), True)
        bc = [c for c in ro['calls'] if any('IrregularSquareBC' in x for x in c['callee'])]
        out.append(('band %d west of the line (lon -10): "NO GRID" (m_name), no AppendIrregularSquareBC (1.4b calls it: %d)' % (
            band, len(bc)), returned(rn) and not any('IrregularSquare' in x for c in rn['calls'] for x in c['callee'])
                    and rn['regs']['eax'] == ro['regs']['eax']))
    return out


CASES += [
    {'name': 'SubCmd::NextGunCamera', 'image': 'sh3exe', 'ova': 0x00512470, 'sym': '?NextGunCamera@SubCmd@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['UI-25'], 'entry': 'UI-25', 'off': lambda: gun_cases(GUN_NORMAL),
     'normal': lambda: gun_cases(GUN_NORMAL), 'trigger': gun_trigger,
     'fix_spec': 'trigger: a start value outside 9-10-11 with no gun found ends after one round (NextGunCamera part; '
                 'the constructor\'s m_gunCamera = -1 not run)'},
    {'name': 'CMapGrid::GetName', 'image': 'sh3exe', 'ova': 0x0049f980, 'sym': '?GetName@CMapGrid@@QAEPADNN@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['UI-24'], 'entry': 'UI-24', 'off': lambda pair: gn_cases(pair, GN_NORMAL),
     'normal': lambda pair: gn_cases(pair, GN_NORMAL), 'trigger': gn_trigger,
     'fix_spec': 'trigger: bands 72-74 outside the regular squares give "NO GRID" without AppendIrregularSquareBC'},
]


# --------------------------------------------------------------------------- sh3.exe: CMapGrid::AppendSubXX (T7-F1)
# Round 1's finding T7-F1 (AppendSubAD): with FixGridSquareNumbers off, an index outside a LOCAL table reads the
# neighbouring words of the stack frame, laid out differently in our build.  Every AppendSubXX of MapGrid.cpp is a
# case here, parsed from the source: in-range indices must equal 1.4b (off); out-of-range indices are the finding
# (reported, not failing; USER accepted 2026-12-16, TEST_DECISIONS.md item 18); the teeth check (the switch on differs
# from 1.4b there) runs on them.
def _mapgrid_cases():
    import os
    import re
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'silenthunter_root', 'silenthunter3',
                       'src', 'Menu', 'MapGrid.cpp')
    lines = open(src, 'rb').read().decode('latin-1').split('\n')
    funcs, cur = [], None
    for k, ln in enumerate(lines):
        m = re.match(r'// FUNCTION: SH3 (0x[0-9a-f]+)', ln)
        if m and k + 1 < len(lines):
            n = re.match(r'void CMapGrid::(AppendSub\w+)\(int square, double y\)', lines[k + 1])
            cur = {'ova': int(m.group(1), 16), 'name': n.group(1), 'tables': {}, 'cases': []} if n else None
            if cur:
                funcs.append(cur)
            continue
        if cur is None:
            continue
        m = re.match(r'\s*int (t\w*)\[(\d+)\] = \{([^}]*)\}', ln)
        if m:
            cur['tables'][m.group(1)] = [int(x, 0) for x in m.group(3).split(',')]
        m = re.match(r'\s*case (0x[0-9a-f]+): v = GD20_([LGT])\((\w+), -\(int\)\(y / -([0-9.]+)f\)\); break;', ln)
        if m:
            sq, kind, tab, div = int(m.group(1), 16), m.group(2), m.group(3), float(m.group(4))
            n = len(cur['tables'][tab]) - 1 if kind == 'L' else 9 if kind == 'G' else 6
            cur['cases'].append((sq, kind, tab, div, n))
    return [f for f in funcs if f['cases']]


MAPGRID = _mapgrid_cases()


def _grid_y(i, div):
    return (i + 0.5) * div if i >= 0 else (i - 0.5) * div


def grid_fn_cases(fn, inside):
    out = []
    for sq, kind, tab, div, n in fn['cases']:
        idx = (0, n - 1) if inside else (-1, n, n + 2)
        for i in idx:
            out.append((regs(ecx=obj(0)), _dargs(sq, _grid_y(i, div)), {obj(0): bytes(16)}))
    return out


def _dargs(*vals):
    out = []
    for v in vals:
        if isinstance(v, float):
            out += list(struct.unpack('<II', struct.pack('<d', v)))
        else:
            out.append(v & 0xffffffff)
    return out + [0] * (12 - len(out))


for _fn in MAPGRID:
    if _fn['name'] == 'AppendSubAD':
        continue                    # (round 1's case in t7cases.py)
    _local = any(c[1] == 'L' for c in _fn['cases'])
    CASES.append({'name': 'CMapGrid::%s (T7-F1)' % _fn['name'], 'image': 'sh3exe', 'ova': _fn['ova'],
                  'sym': '?%s@CMapGrid@@QAEXHN@Z' % _fn['name'], 'ret': 'void', 'switches': ['FixGridSquareNumbers'],
                  'entry': 'GD-20', 'off': (lambda fn: lambda: grid_fn_cases(fn, True))(_fn),
                  'finding': (lambda fn: lambda: grid_fn_cases(fn, False))(_fn), 'finding_id': 'T7-F1',
                  'teeth_cases': (lambda fn: lambda: grid_fn_cases(fn, False))(_fn),
                  'follow': [(None, '?GridSubPick@@YAHPBHHH@Z')],
                  'partial': '%s: off = 1.4b for indices inside its %s tables; outside them: finding T7-F1' % (
                      _fn['name'], 'local' if _local else 'global'),
                  'spec': 'an index outside the table takes the nearest valid number'})


# --------------------------------------------------------------------------- BezierWaypoint: BezierWP::Load (A2-CPK-06)
def _bwp(size, name=b'NotBezier\0'):
    """A waypoint chunk at obj(2) of `size` bytes (the link words, then a name or the old fixed record), the rest
    of the 0x40-byte block 0xCC; the object at obj(0) zero."""
    blk = (P(0x11) + P(0x22) + name + bytes(0x20))[:size].ljust(0x40, b'\xcc')
    return regs(ecx=obj(0)), [obj(2), size] + [0] * 10, {obj(0): bytes(0x80), obj(2): blk}


BWP_NORMAL = [24, 28, 32, 0x40]


def bwp_trigger(pair, f):
    out = []
    for size in (0, 8, 12, 16):
        rg, args, ov = _bwp(size)
        rn = pair.run_new(f, rg, args, ov, (), True)
        out.append(('a %d-byte chunk (too short for the name): returns 0, no object write' % size,
                    returned(rn) and rn['regs']['eax'] == 0 and not obj_writes(rn)))
    return out


CASES.append({'name': 'BezierWP::Load', 'image': 'bezierwaypoint', 'ova': 0x100017a0, 'sym': '?Load@BezierWP@@UAEHPADH@Z',
              'ret': 'int', 'switches': [], 'fixes': ['A2-CPK-06'], 'entry': 'A2-CPK-06',
              'off': lambda: [_bwp(s) for s in BWP_NORMAL + [17, 20]], 'normal': lambda: [_bwp(s) for s in BWP_NORMAL],
              'trigger': bwp_trigger,
              'fix_spec': 'trigger: a chunk under 17 bytes returns 0 before the name test (1.4b reads past the block); '
                          'the old fixed record only from 24 bytes'})


# --------------------------------------------------------------------------- sh3.exe: CMapView::OnCommand (FixMapKeyScrollSpeed, A3-G2-23)
MAPCMD = {0x4b: (0xb0, -1), 0x4e: (0xb0, 1), 0x51: (0xb4, 1), 0x54: (0xb4, -1)}   # cmd: (m_scrollX / m_scrollY, sign)


def mapcmd_cases():
    out = []
    for msg in (0xaaaa0022, 0xaaaa0021):
        for cmd in list(MAPCMD) + [0x4c, 0x60, 0]:
            out.append((regs(ecx=obj(0)), [msg, cmd] + [0] * 10, {obj(0): bytes(0xc0)}))
    return out


def mapcmd_on(pair, f):
    out = []
    for cmd, (off, sign) in MAPCMD.items():
        r = pair.run_new(f, regs(ecx=obj(0)), [0xaaaa0022, cmd] + [0] * 10, {obj(0): bytes(0xc0)},
                         ['FixMapKeyScrollSpeed'], True)
        out.append(('command 0x%x: scroll %s = %+g px/s (400 for all four directions; 1.4b: 5 x 0x%x = %g)' % (
            cmd, 'x' if off == 0xb0 else 'y', sign * 400.0, cmd, 5.0 * cmd),
            returned(r) and wfloat(r, obj(0) + off) == sign * 400.0))
    return out


CASES.append({'name': 'CMapView::OnCommand', 'image': 'sh3exe', 'ova': 0x004a37a0,
              'sym': '?OnCommand@CMapView@@UAEHII@Z', 'ret': 'int', 'switches': ['FixMapKeyScrollSpeed'],
              'entry': 'A3-G2-23', 'off': mapcmd_cases, 'on': mapcmd_on,
              'spec': 'the navigation map scrolls at 400 px/s in each key direction (GAMEPLAY_FIXES.md#a3-g2-23)'})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::EvolvePlayerRank (FixPlayerRankEvolution, A3-G2-04)
RANK_LEVELS = (100.0, 200.0, 300.0)       # m_rankRenown[0..2] at +0x1d98cc (RankLevel1..3)
RANK_FLAG = obj(1) + 0x6dd0               # m_patrols[0][0].m_changedRank (m_patrols[0] at +0x1d9944)


def _rank(renown, rank):
    this = obj(0)
    ov = {this + 0x1d98cc: struct.pack('<3f', *RANK_LEVELS), this + 0x1d9944: P(obj(1)), obj(1) + 0x6dd0: bytes(8),
          this + 0x1d9b00: P(1), this + 0x1d9ce8: P(0), this + 0x1d9b28: P(obj(2)), obj(2) + 0x148: P(0)}
    data = [(0x005f5fac, '?g_PlayerRenown@@3MA', struct.pack('<f', renown)),
            (0x005f5fa4, '?g_PlayerRank@@3HA', P(rank))]
    return regs(ecx=this), [1] + [0] * 11, ov, {}, data       # inCareer: m_curCareer 0, m_curPatrol 1 (patrol 0)


RANK_SETS = [(r, k) for r in (50.0, 100.0, 150.0, 200.0, 250.0, 300.0, 350.0, 1000.0) for k in (0, 10, 11, 12, 13)]


def rank_cases():
    return [_rank(*s) for s in RANK_SETS]


def rank_on(pair, f):
    out = []
    for renown, rank in RANK_SETS:
        rg, args, ov, rets, data = _rank(renown, rank)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixPlayerRankEvolution'], True)
        finally:
            pair.data = ()
        earned = 13 if renown > 300 else 12 if renown > 200 else 11 if renown > 100 else rank
        want = max(rank, earned)
        got = wint(r, pair.new.by_name['?g_PlayerRank@@3HA']) if want != rank else rank
        flag = r['writes'].get(RANK_FLAG)
        out.append(('renown %g, rank %d: rank %d%s' % (renown, rank, want, ', ChangedRank set' if want != rank else
                                                       ', nothing written'),
                    returned(r) and got == want and (flag == 1 if want != rank else flag is None)))
    return out


CASES.append({'name': 'CGameInfo::EvolvePlayerRank', 'image': 'sh3exe', 'ova': 0x004e3290,
              'sym': '?EvolvePlayerRank@CGameInfo@@QAEX_N@Z', 'ret': 'void', 'switches': ['FixPlayerRankEvolution'],
              'entry': 'A3-G2-04', 'off': rank_cases, 'on': rank_on,
              'spec': 'rank 13 above RankLevel3, 12 above RankLevel2, 11 above RankLevel1, applied only when higher '
                      'than the current rank (GAMEPLAY_FIXES.md#a3-g2-04)'})


# --------------------------------------------------------------------------- sh3.exe: CMsgList::GetActive (FixCrewReportTimeout, A3-G2-12)
GDT = 'imp:SimData.dll!?GetDateTimeFromSystemTime@@YAXPAU_SYSTEMTIME@@PAJ1@Z'
MBD = 'imp:SimData.dll!?MinutesBetweenDates@@YAJJJJJ@Z'


def gdt_code(date, time):
    """GetDateTimeFromSystemTime(st, &date, &time) (cdecl) answering the given now."""
    return (b'\x8b\x44\x24\x08\xc7\x00' + P(date) + b'\x8b\x44\x24\x0c\xc7\x00' + P(time & M) + b'\xc3')


def _msg(rdate, rtime, timeout, idx=0, n=2):
    """The list at obj(0) (m_count +4, m_head +8) of n records obj(1).. (next +4, m_timeout +0x14, m_date +0xbd0,
    m_time +0xbd4), the record idx with the given date / time / timeout; the sim at obj(9) (m_time +0x82c)."""
    ov = {obj(0) + 4: P(n) + P(obj(1))}
    for k in range(n):
        r = obj(1 + k)
        ov[r + 4] = P(obj(2 + k) if k + 1 < n else 0)
        ov[r + 0x14] = struct.pack('<f', timeout if k == idx else 1000.0)
        ov[r + 0xbd0] = P(rdate & M) + P(rtime & M) if k == idx else P(19400101) + P(1200)
    return regs(ecx=obj(0)), [obj(9), idx] + [0] * 10, ov


NOW = (19400102, 30)          # 00:30 on 2 January 1940
MSG_SETS = [(19400102, 20, 20.0), (19400102, 5, 20.0), (19400101, 2350, 60.0), (19400101, 2345, 10.0),
            (19400102, 25, 1.0), (0, 10, 30.0), (19400101, 2500, 10.0)]


def msg_cases():
    import emucheck
    emucheck.INTRINSICS[GDT] = gdt_code(*NOW)
    return [_msg(*s) for s in MSG_SETS] + [_msg(19400102, 20, 20.0, idx=1), _msg(19400102, 20, 20.0, idx=3)]


def msg_on(pair, f):
    import emucheck
    emucheck.INTRINSICS[GDT] = gdt_code(*NOW)
    out = []
    # (record date, time, timeout, MinutesBetweenDates' answer or None when it must not be asked, kept)
    for d, t, to, mins, kept in ((19400101, 2345, 10.0, 45, False), (19400101, 2350, 60.0, 40, True),
                                 (19400102, 5, 20.0, 25, False), (0, 10, 30.0, None, True), (19400101, 2500, 10.0, None, True)):
        rg, args, ov = _msg(d, t, to)
        if mins is not None:
            emucheck.RET_OF[MBD] = mins
        try:
            r = pair.run_new(f, rg, args, ov, ['FixCrewReportTimeout'], True)
        finally:
            emucheck.RET_OF.pop(MBD, None)
        asked = [c for c in r['calls'] if any('MinutesBetweenDates' in x for x in c['callee'])]
        args_ok = (not asked and mins is None) or (len(asked) == 1 and list(asked[0]['args'][:4]) == [d, t, NOW[0], NOW[1]])
        got = r['regs']['eax'] == obj(1)
        out.append(('report of %d %04d, timeout %g, now %d %04d: %s%s' % (
            d, t, to, NOW[0], NOW[1], 'kept' if kept else 'dropped',
            ' (%d minutes by MinutesBetweenDates)' % mins if mins is not None else ' (no usable date: the original test)'),
            returned(r) and args_ok and got == kept))
    return out


CASES.append({'name': 'CMsgList::GetActive', 'image': 'sh3exe', 'ova': 0x004dba50,
              'sym': '?GetActive@CMsgList@@QAEPAUCMsgRecord@@PAVCGameSim@@H@Z', 'ret': 'ptr',
              'switches': ['FixCrewReportTimeout'], 'entry': 'A3-G2-12', 'off': msg_cases, 'on': msg_on,
              'spec': 'the waiting limit is measured in minutes of game time, date included (MinutesBetweenDates); a '
                      'record without a usable date keeps the original test (GAMEPLAY_FIXES.md#a3-g2-12)'})


# --------------------------------------------------------------------------- sh3.exe: CMissionGenerator::IsDefAvailable (FixMpGeneratorServiceDates, MIS-38)
FIND_ROSTER = 'imp:SimData.dll!?FindUnitRoster@CUnitsRoster@@QAEPAVCClassRoster@@PAD0@Z'
SIMDATA_PTR = (0x0051d850, '__imp_?ms_pstSimData@CSimData@@2PAV1@A')


def _def(units, app, dis, year, traffic=1):
    """this: m_nTraffic +0x20; def obj(1): m_units data +0x58 / size +0x5c; units obj(3+k) (type +8, origin +0xc,
    class +0x10); FindUnitRoster answers the roster obj(6) (appearance +0x10, disappearance +0x14)."""
    ov = {obj(0) + 0x20: P(traffic), obj(1) + 0x58: P(obj(2)) + P(len(units)),
          obj(2): b''.join(P(obj(3 + k)) for k in range(len(units))), obj(7): P(obj(5)),
          obj(6) + 0x10: P(app) + P(dis), obj(8): b'German\0', obj(8) + 0x10: b'KLDest\0'}
    for k, typ in enumerate(units):
        ov[obj(3 + k) + 8] = P(typ & M) + P(obj(8)) + P(obj(8) + 0x10)
    return regs(ecx=obj(0)), [obj(1), year] + [0] * 10, ov, {FIND_ROSTER: obj(6)}, [SIMDATA_PTR + (P(obj(7)),)]


DEF_SETS = [([0], 1939, 1945, 1942), ([0], 1939, 1945, 1939), ([0], 1939, 1945, 1945), ([0], 1943, 1945, 1942),
            ([3], 1939, 1945, 1946), ([5], 1939, 1945, 1942), ([7, 1], 1939, 1945, 1940), ([0], 1940, 1940, 1940)]


def def_cases():
    return [_def(*s) for s in DEF_SETS] + [_def([0], 1939, 1945, 1942, traffic=0)]


def def_on(pair, f):
    import emucheck
    out = []
    for units, app, dis, year in DEF_SETS:
        rg, args, ov, rets, data = _def(units, app, dis, year)
        emucheck.RET_OF.update(rets)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixMpGeneratorServiceDates'], True)
        finally:
            pair.data = ()
            for n in rets:
                emucheck.RET_OF.pop(n, None)
        want = any(0 <= t <= 4 for t in units) and app <= year <= dis
        out.append(('escort class in service %d..%d, mission year %d, unit types %s: %s' % (
            app, dis, year, units, 'offered' if want else 'not offered'),
            returned(r) and (r['regs']['eax'] & 0xff) == int(want)))
    return out


CASES.append({'name': 'CMissionGenerator::IsDefAvailable', 'image': 'sh3exe', 'ova': 0x004bc730,
              'sym': '?IsDefAvailable@CMissionGenerator@@QAE_NPAVCRandomUnitGroup@@J@Z', 'ret': 'bool',
              'switches': ['FixMpGeneratorServiceDates'], 'entry': 'MIS-38', 'off': def_cases, 'on': def_on,
              'spec': 'a convoy whose escort class enters or leaves service exactly on the mission date is offered '
                      '(<= / >=, as the type-only branch) (GAMEPLAY_FIXES.md#mis-38)'})


# --------------------------------------------------------------------------- sh3.exe: CMsgList::Insert, duplicate arm (A3-G2-11)
def _ins_dup(rec_dt, nodes=5, count=4, dup=True):
    import t7cases
    this, args, ov = t7cases._msglist(nodes, count, dup)
    ov[obj(1) + 0xbd0] = P(rec_dt[0] & M) + P(rec_dt[1] & M)
    return regs(ecx=this), args, ov


INS_NORMAL = [((19400105, 1200), 5, 4, True), ((19400105, 1200), 21, 20, True), ((0xdeadbeef, 0x0badf00d), 5, 4, False)]


def ins_cases(pair):
    import t7cases
    pair.opts['pops'].update(t7cases.MSG_POPS)
    return [_ins_dup(*s) for s in INS_NORMAL]


def ins_trigger(pair, f):
    import t7cases
    pair.opts['pops'].update(t7cases.MSG_POPS)
    rg, args, ov = _ins_dup((0xdeadbeef, 0x0badf00d))
    ro = pair.run_orig(f, rg, args, ov)
    rn = pair.run_new(f, rg, args, ov, (), True)
    q = obj(4)                  # the queued record with id 102
    return [('a repeated id whose new record has no date yet (QueueMessage): the queued one gets the date / time '
             'arguments 19400105 1200 (1.4b: the record\'s uninitialised 0x%08x 0x%08x)' % (
                 wint(ro, q + 0xbd0) & M, wint(ro, q + 0xbd4) & M),
             returned(rn) and wint(rn, q + 0xbd0) == 19400105 and wint(rn, q + 0xbd4) == 1200)]


CASES.append({'name': 'CMsgList::Insert (A3-G2-11)', 'image': 'sh3exe', 'ova': 0x004e45e0,
              'sym': '?Insert@CMsgList@@QAEXPAUCMsgRecord@@JJ@Z', 'ret': 'void', 'switches': [], 'fixes': ['A3-G2-11'],
              'entry': 'A3-G2-11', 'off': ins_cases, 'normal': ins_cases, 'trigger': ins_trigger,
              'own_reads': [(obj(1) + 0xbd0, obj(1) + 0xbd8)],     # (the new record's date / time: 1.4b's source, the fix's not)
              'follow': [(None, '?RemoveAt@CMsgList@@QAEXH@Z')],
              'fix_spec': 'trigger: the duplicate arm re-dates the queued record with the arguments'})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::ResetCrewStats (FixMedalHitPoints, SH3A-54)
HP_TABLES = [(0x0056f190, '?g_crewFatigueMin@@3PAMA', [0.5 + k for k in range(9)]),
             (0x0056f16c, '?g_crewMoraleMax@@3PAMA', [60.0 + k for k in range(9)]),
             (0x0056f244, '?g_crewHp@@3PAMA', [20.0 + 5 * k for k in range(9)])]
HP_STEP1, HP_STEP = 5.0, 7.0          # CGameInfo +0x1d9934 (the 1st class medal), +0x1d9930 (the wound badge)


def _hp(grade, m1, m6, hp=1.0):
    """Crew record 0 of g_crew (m_grade +0x48, m_medalIdx[1] +0x80, [6] +0x94, m_hitPoints +0xa0)."""
    rec = bytearray(0xe4)
    rec[0x48:0x4c] = P(grade)
    rec[0x80:0x84] = P(m1)
    rec[0x94:0x98] = P(m6)
    rec[0xa0:0xa4] = struct.pack('<f', hp)
    ov, gd = _game({0x1d9930: struct.pack('<2f', HP_STEP, HP_STEP1)})
    data = [(0x005f6238, '?g_crew@@3PAUSCrewRec@@A', bytes(rec))] + gd + [
        (va, s, struct.pack('<9f', *vals)) for va, s, vals in HP_TABLES]
    return regs(ecx=obj(0)), [0] * 12, ov, {}, data


HP_SETS = [(g, m1, m6) for g in (0, 2, 8) for m1, m6 in ((0, 0), (1, 0), (0, 6), (1, 6), (2, 5))]


def hp_cases():
    return [_hp(*s) for s in HP_SETS]


def hp_on(pair, f):
    out = []
    crew = pair.new.by_name['?g_crew@@3PAUSCrewRec@@A']
    for g, m1, m6 in HP_SETS:
        rg, args, ov, rets, data = _hp(g, m1, m6)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixMedalHitPoints'], True)
        finally:
            pair.data = ()
        want = 20.0 + 5 * g + (HP_STEP1 if m1 == 1 else 0) + (HP_STEP if m6 == 6 else 0)
        out.append(('grade %d, medal slots %d / %d: hit points %g (the grade\'s value plus the medal bonus)' % (
            g, m1, m6, want), returned(r) and wfloat(r, crew + 0xa0) == want))
    return out


CASES.append({'name': 'CPageBarracks::ResetCrewStats', 'image': 'sh3exe', 'ova': 0x0041add0,
              'sym': '?ResetCrewStats@CPageBarracks@@QAEXH@Z', 'ret': 'void', 'switches': ['FixMedalHitPoints'],
              'entry': 'SH3A-54', 'off': hp_cases, 'on': hp_on, 'follow': [(None, '?MedalHpBonus@@YAMABUSCrewRec@@@Z')],
              'spec': 'the extra hit points of the medals are kept: full hit points = the grade\'s value + the medal '
                      'bonus (GAMEPLAY_FIXES.md#sh3a-54)'})


# --------------------------------------------------------------------------- CameraBehavior: CCameraParams::Action (ClampCameraZoom, GD-13)
CAMLIST = (0x1000c0e8, '__imp_?camlist@sCamera@@2PAU1@A')


def _zoom(zoom, scale, dt):
    """m_fZoom +0x80 (the pending zoom); sCamera::camlist -> the camera obj(1) (scaleX +0xe4, the viewport and
    z planes +0xb4..+0xe0); SetParameters is a stub whose fov argument is compared."""
    cam = bytearray(0x100)
    for k, off in enumerate(range(0xb4, 0xc4, 4)):
        cam[off:off + 4] = struct.pack('<f', [0.0, 0.0, 1.0, 1.0][k])
    cam[0xd4:0xd8] = struct.pack('<f', 5000.0)
    cam[0xe0:0xe4] = struct.pack('<f', 1.0)
    cam[0xe4:0xe8] = struct.pack('<f', scale)
    ov = {obj(0) + 0x80: struct.pack('<f', zoom), obj(1): bytes(cam), obj(7): P(obj(1))}
    return regs(ecx=obj(0)), [struct.unpack('<I', struct.pack('<f', dt))[0]] + [0] * 11, ov, {}, [CAMLIST + (P(obj(7)),)]


ZOOM_SETS = [(0.15, 1.0, 0.05), (-0.15, 1.0, 0.05), (0.15, 0.06, 0.05), (-0.15, 2.98, 0.05), (0.0, 1.0, 0.05),
             (0.02, 0.5, 0.05), (-0.02, 0.5, 0.05), (0.15, 0.03, 0.05), (-0.15, 3.5, 0.05), (0.15, 0.04, 0.2)]


def zoom_cases():
    return [_zoom(*s) for s in ZOOM_SETS]


def _fov(r):
    for c in r['calls']:
        if any('SetParameters' in x for x in c['callee']):
            return struct.unpack('<f', P(c['args'][6]))[0]
    return None


def zoom_on(pair, f):
    out = []
    for z, s, dt in ZOOM_SETS:
        rg, args, ov, rets, data = _zoom(z, s, dt)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['ClampCameraZoom'], True)
        finally:
            pair.data = ()
        if z == 0.0:
            out.append(('no pending zoom: nothing set', returned(r) and _fov(r) is None))
            continue
        step = (min(dt, -z) if z < 0 else -min(dt, z))
        raw = struct.unpack('<f', struct.pack('<f', s + step))[0]
        want = max(raw, min(s, 0.05)) if step < 0 else min(raw, max(s, 3.0))
        got = _fov(r)
        out.append(('tan(fov/2) %g, zoom step %+g: %g (kept in 0.05..3 in the step\'s direction)' % (s, step, want),
                    returned(r) and got is not None and abs(got - want) < 1e-5))
    return out


CASES.append({'name': 'CCameraParams::Action', 'image': 'camerabehavior', 'ova': 0x10003050,
              'sym': '?Action@CCameraParams@@UAEXM@Z', 'ret': 'void', 'switches': ['ClampCameraZoom'],
              'entry': 'GD-13', 'off': zoom_cases, 'on': zoom_on,
              'spec': 'the zoom keeps tan(fov / 2) inside 0.05..3 in the step\'s direction; a camera already outside '
                      'is not snapped (GAMEPLAY_FIXES.md#gd-13)'})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::CheckContactDistance (FixDangerStateTest, SIM-209)
def _danger(flood, comps, dmg_a, dmg_b, dist_units):
    """g_pSourceContact obj(1) -> m_pSubObj (+0xf8) obj(2) -> m_selTarget (+0x2c) obj(3) -> m_pObject (+0x28) obj(4)
    (world.t +0x90); the sim obj(6) -> the player unit (+0x7f8) obj(5) at the origin; the target dist_units scene
    units (x 10 m) away; compartments obj(7), *dmgA obj(8), *dmgB obj(9)."""
    ov = {obj(1) + 0xf8: P(obj(2)), obj(2) + 0x2c: P(obj(3)), obj(3) + 0x28: P(obj(4)),
          obj(4) + 0x90: struct.pack('<3f', float(dist_units), 0.0, 0.0), obj(6) + 0x7f8: P(obj(5)),
          obj(5) + 0x90: struct.pack('<3f', 0.0, 0.0, 0.0), obj(7): P(comps[0]) + P(comps[1]), obj(8): P(dmg_a),
          obj(9): P(dmg_b)}
    return (regs(ecx=obj(0)), [obj(6), flood, obj(7), obj(8), obj(9)] + [0] * 7, ov, {},
            [(0x005547ec, '?g_pSourceContact@@3PAUsUnitContact@@A', P(obj(1)))])


DANGER_SETS = [(f, c, a, b, d) for f in (0, 1) for c in ((0, 0), (1, 0)) for a, b in ((0, 0), (3, 0), (0, 2), (1, 1))
               for d in (50, 300, 600)]


def danger_cases():
    return [_danger(*s) for s in DANGER_SETS]


def danger_on(pair, f):
    out = []
    for flood, comps, a, b, d in DANGER_SETS:
        rg, args, ov, rets, data = _danger(flood, comps, a, b, d)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixDangerStateTest'], True)
        finally:
            pair.data = ()
        anyc = comps[0] or comps[1]
        dist = d * 10.0                     # (FastSqrt is within a few percent; the distances are far from the limits)
        if not anyc and not a and b:
            want = False
        else:
            want = (not flood and (a != 0 or (b != 0 and dist < 1000.0))) or (bool(anyc) and dist < 4500.0)
        out.append(('flood %d, compartments %s, damage A %d / B %d, %d m: %s' % (
            flood, comps, a, b, int(dist), 'danger' if want else 'no danger'),
            returned(r) and bool(r['regs']['eax'] & 0xff) == want))
    return out


CASES.append({'name': 'CGameInfo::CheckContactDistance', 'image': 'sh3exe', 'ova': 0x004e2070,
              'sym': '?CheckContactDistance@CGameInfo@@QAE_NPAVCGameSim@@HPAH11@Z', 'ret': 'bool',
              'switches': ['FixDangerStateTest'], 'entry': 'SIM-209', 'off': danger_cases, 'on': danger_on,
              'follow': [(None, '?FastDistance@@YAMPBM0@Z')],
              'spec': 'the danger test uses the damage sums (*dmgA, *dmgB), not the always-set pointers'})


# --------------------------------------------------------------------------- sh3.exe: CPageInterior::OnClose (GA-17)
def _onclose(scr):
    """m_screen +0x108, m_screenObj +0x10c, m_screenTex +0x110 (our layout = 1.4b's), m_screensReady +0x114;
    MenuGroup::OnClose (the tail jump) a stub."""
    return regs(ecx=obj(0)), [0] * 12, {obj(0) + 0x108: P(scr[0]) + P(scr[1]) + P(scr[2]) + b'\x01'}


def onclose_trigger(pair, f):
    rg, args, ov = _onclose((obj(1), obj(2), obj(3)))
    ro = pair.run_orig(f, rg, args, ov)
    rn = pair.run_new(f, rg, args, ov, (), True)
    return [('a closed page with a screen: m_screen / m_screenObj / m_screenTex cleared (1.4b keeps them: %s)' % (
        wint(ro, obj(0) + 0x108)), returned(rn) and all(wint(rn, obj(0) + o) == 0 for o in (0x108, 0x10c, 0x110)))]


CASES.append({'name': 'CPageInterior::OnClose', 'image': 'sh3exe', 'ova': 0x00474750,
              'sym': '?OnClose@CPageInterior@@UAEXXZ', 'ret': 'void', 'switches': [], 'fixes': ['GA-17'],
              'entry': 'GA-17', 'off': lambda: [_onclose((obj(1), obj(2), obj(3))), _onclose((0, 0, 0))],
              'normal': lambda: [_onclose((0, 0, 0))], 'trigger': onclose_trigger,
              'follow': [(0x004c4d80, '?OnClose@MenuGroup@@UAEXXZ')],     # (the empty MenuGroup::OnClose: run on both sides)
              'own_reads': [(obj(0) + 0x108, obj(0) + 0x114)],    # (our clears that store the member's own 0)
              'fix_spec': 'trigger: OnClose clears the screen pointers (a page without a screen, the only input where the '
                          'unconditional clears store nothing new, is the normal input)'})


# --------------------------------------------------------------------------- helpers for the per-entry cases below
def run2(pair, f, inp, switches=()):
    """(1.4b run, our run with Enabled=1 [+ switches]) of one input (regs, args, ov[, rets[, data]])."""
    import emucheck
    rg, args, ov = inp[:3]
    rets = inp[3] if len(inp) > 3 else {}
    emucheck.RET_OF.update(rets)
    pair.data = inp[4] if len(inp) > 4 else ()
    try:
        return pair.run_orig(f, rg, args, ov), pair.run_new(f, rg, args, ov, list(switches), True)
    finally:
        pair.data = ()
        for n in rets:
            emucheck.RET_OF.pop(n, None)


def trig(items):
    """items: [(description, input, check(ours, original) -> bool)]."""
    def run(pair, f):
        out = []
        for desc, inp, check in items:
            ro, rn = run2(pair, f, inp() if callable(inp) else inp)
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), bool(check(rn, ro))))
        return out
    return run


def acase(name, image, ova, sym, ret, fix, normal, trigger, spec, **kw):
    c = {'name': name, 'image': image, 'ova': ova, 'sym': sym, 'ret': ret, 'switches': [], 'fixes': [fix] if
         isinstance(fix, str) else list(fix), 'entry': fix if isinstance(fix, str) else fix[0], 'off': normal,
         'normal': normal, 'trigger': trigger, 'fix_spec': spec}
    c.update(kw)
    CASES.append(c)


def no_obj_writes(r, lo, hi):
    return not any(lo <= a < hi for a in r['writes'])


# --------------------------------------------------------------------------- sh3.exe: CGunSight::Select (UI-41)
def _gs(ammo, cur, count=4, stores=(5, 5, 5, 5, 5, 5, 5, 5)):
    """this: m_count +0, m_items +4 (obj(1): count item pointers obj(2+i)); gun obj(10): vtable obj(11) (SelectAmmo
    slot 35, a stub: the type stays), the stores +0x13c + 8 i, m_nAmmoType +0x1a0."""
    ov = {obj(0): P(count) + P(obj(1)), obj(1): b''.join(P(obj(2 + i)) for i in range(count)),
          obj(10): P(obj(11)), obj(10) + 0x13c: b''.join(P(s) + P(0) for s in stores), obj(10) + 0x1a0: P(cur & M)}
    for i in range(count):
        ov[obj(2 + i) + 0x100] = P(9)
    ov.update(fake_vtable(obj(11), 40))
    return regs(ecx=obj(0)), [obj(10), ammo & M] + [0] * 10, ov


GS_NORMAL = [(0, 0), (2, 2), (3, 3), (-1, 1), (1, 1, 4, (5, 0, 5, 5)), (4, 0), (0, 0, 4, (0, 5, 5, 5))]
acase('CGunSight::Select', 'sh3exe', 0x004aee10, '?Select@CGunSight@@QAE_NPAXH@Z', 'bool', 'UI-41',
      lambda: [_gs(*s) for s in GS_NORMAL],
      trig([('ammo -1 and the gun has no current ammo (-1): false, no button written', _gs(-1, -1),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0 and not r['writes']),
            ('a gun whose current type (6) has no button (4 buttons): no store past m_items', _gs(2, 6, 4, (5,) * 8),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and
             no_obj_writes(r, obj(1) + 16, obj(1) + 0x1000) and not any(a < obj(1) for a in r['writes']))]),
      'trigger: no current ammo returns false; the selected-button store only for a type below m_count',
      pops={obj(11) + 0x800 + 16 * 35: 4})     # (SelectAmmo: thiscall, one argument)


# --------------------------------------------------------------------------- sh3.exe: FillHeadPool (A3-G1-18)
def _heads(counts):
    """FillHeadPool(SHeadSet t (0x7fb4 bytes by value: m_nNations +0, m_nHeadTga[] +4), SHeadPool* pool (obj(0):
    m_nation[] +0, m_head[] +0x1e4, m_n +0x3c8; 0x3cc bytes))."""
    t = [len(counts)] + list(counts)
    args = t + [0] * (0x7fb4 // 4 - len(t)) + [obj(0)]
    return regs(), args, {obj(0): bytes(0x1000)}


HEADS_NORMAL = [(10, 20), (60, 61), (1,), (0, 5, 7), (121,)]
acase('FillHeadPool', 'sh3exe', 0x00412ae0, '?FillHeadPool@@YAXUSHeadSet@@PAUSHeadPool@@@Z', 'void', 'A3-G1-18',
      lambda: [_heads(s) for s in HEADS_NORMAL],
      trig([('two nations of 100 heads: the pool stops at 121 pairs, nothing written past it (0x3cc bytes)',
             _heads((100, 100)), lambda r, o: returned(r) and wint(r, obj(0) + 0x3c8) == 121 and
             no_obj_writes(r, obj(0) + 0x3cc, obj(0) + 0x1000))]),
      'trigger: a head set of more than 121 pairs fills 121 and returns')


# --------------------------------------------------------------------------- sh3.exe: LastUnit (GA-08)
def _last(mode, types, n1=2):
    """LastUnit(mode, side obj(0): m_rosters[0] data +0x14 / size +0x18, [1] +0x24 / +0x28; rosters obj(2+i): type
    +0xc, platform +0x1c = obj(0x20+i)), desc at obj(1)."""
    ov = {obj(0) + 0x14: P(obj(0x10)) + P(len(types)), obj(0) + 0x24: P(obj(0x11)) + P(n1),
          obj(0x10): b''.join(P(obj(2 + i)) for i in range(len(types))),
          obj(0x11): b''.join(P(obj(0x18 + i)) for i in range(n1)), obj(1): P(0x77)}
    for i, t in enumerate(types):
        ov[obj(2 + i) + 0xc] = P(t & M)
        ov[obj(2 + i) + 0x1c] = P(obj(0x20 + i))
    for i in range(n1):
        ov[obj(0x18 + i) + 0x1c] = P(obj(0x30 + i))
    ov[obj(0x10) - 4] = P(obj(0x3f))        # (the word before the table: what 1.4b's m_items[-1] reads)
    ov[obj(0x3f) + 0x1c] = P(0x5a5a5a5a)
    return regs(), [mode, obj(0), obj(1)] + [0] * 9, ov


LAST_NORMAL = [(0, (1, 5, 13, 50)), (0, (0,)), (0, (3, 4)), (0, ()), (2, (1,)), (2, (1,), 0), (4, (1,)), (7, (1,))]
acase('LastUnit', 'sh3exe', 0x0047a2e0, '?LastUnit@@YAHHPAVCCountry@@PAPAVCPlatform@@@Z', 'int', 'GA-08',
      lambda: [_last(*s) for s in LAST_NORMAL],
      trig([('mode 0, entry 0 not a warship (type 50): -1, *desc stays 0 (no m_items[-1])', _last(0, (50, 3)),
             lambda r, o: returned(r) and r['regs']['eax'] == M and wint(r, obj(1)) == 0)]),
      'trigger: mode 0 with no warship first returns -1')


# --------------------------------------------------------------------------- sh3.exe: CPageAttackMap::UpdateTubeNames (SH3A-27)
SUBWEAPON = (0x005546c4, '?g_pSubWeapon@@3PAUCSubTargeting@@A')


def _tubes(n, tdc=True):
    """g_pSubWeapon obj(1) -> m_pTDC (+0) obj(2); GetTubeCount answers n, GetTorpedo 0 (the "-" row); sprintf is
    a stub: the calls and their row pointers (page +0x150 + 0x40 i) are compared."""
    return (regs(ecx=obj(0)), [0] * 12, {obj(1): P(obj(2) if tdc else 0)},
            {'?GetTubeCount@CTDC@@QAEHXZ': n & M, '?GetTorpedo@CTDC@@QAEPAVamun_Torpedo@@H@Z': 0,
             '?GetTorpedo@CTDC@@QAEPAVCTorpedo@@H@Z': 0},       # (1.4b's report name)
            [SUBWEAPON + (P(obj(1)),)])


def _ncalls(r, s):
    return sum(1 for c in r['calls'] if any(s in x for x in c['callee']))


acase('CPageAttackMap::UpdateTubeNames', 'sh3exe', 0x00474550, '?UpdateTubeNames@CPageAttackMap@@QAEXXZ', 'void',
      'SH3A-27', lambda pair: (name_func(pair, 0x004b6310, '?GetTorpedo@CTDC@@QAEPAVamun_Torpedo@@H@Z'),
                               [_tubes(n) for n in (1, 4, 6)])[1],   # (0 tubes: our sprintf IAT load is hoisted: codegen)
      trig([('a boat with %d tubes: 6 rows named (m_tubeNames has 6), nothing past them' % n, _tubes(n),
             lambda r, o: returned(r) and _ncalls(r, 'GetTorpedo') == 6) for n in (7, 10)] +
           [('a negative tube count: no row', _tubes(-3), lambda r, o: returned(r) and _ncalls(r, 'GetTorpedo') == 0)]),
      'trigger: more than 6 tubes name 6 rows')


# --------------------------------------------------------------------------- StateMachineCtl: StateMachineWrapper::Action (MIS-50)
def _smw(key, cur=1.0, prev=0.0):
    """this obj(0): +0x44 > 0, the child list +0x24 empty, +0x40 loaded, +0x49 not paused, m_pMachine +0x8c none,
    m_nDebugKey +0xdc; sInput::Input -> obj(5) (keys +4 + 4 k, prevKeys +0x404 + 4 k: 1.4b's reads); the word
    past the key table 0xCC."""
    inp = bytearray(b'\xcc' * 0x1000)
    for k in range(256):
        inp[4 + 4 * k:8 + 4 * k] = struct.pack('<f', cur if k == (key & 0xff) else 0.0)
        inp[0x404 + 4 * k:0x408 + 4 * k] = struct.pack('<f', prev if k == (key & 0xff) else 0.0)
    ov = {obj(0) + 0x24: P(0), obj(0) + 0x40: b'\x01', obj(0) + 0x44: P(1), obj(0) + 0x49: b'\x00', obj(0) + 0x8c: P(0),
          obj(0) + 0xdc: P(key & M), obj(0) + 0xe0: b'\x00\x00', obj(5): bytes(inp), obj(6): P(obj(5))}
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [(0x1000603c, '__imp_?Input@sInput@@2PAU1@A', P(obj(6)))]


SMW_NORMAL = [(7, 1.0, 0.0), (7, 1.0, 1.0), (7, 0.0, 0.0), (255, 1.0, 0.0), (0, 0.5, 0.0)]
acase('StateMachineWrapper::Action', 'statemachinectl', 0x10004410, '?Action@StateMachineWrapper@@UAEXM@Z', 'void',
      'MIS-50', lambda: [_smw(*s) for s in SMW_NORMAL],
      trig([('debug key %d (outside 0..255): no key read, no toggle' % k, _smw(k),
             lambda r, o: returned(r) and not r['writes']) for k in (256, 0x7fffffff, -1)]),
      'trigger: a debug key outside 0..255 is not looked up (StateMachineWrapper part; FakeActionCtl\'s CFakeCond::'
      'IsActive has the same bound)', follow=[(0x10003ef0, '?ToggleDebug@StateMachineWrapper@@QAEXXZ')],
)


# --------------------------------------------------------------------------- sh3.exe: UpdateMenuTooltip (UI-14)
def _tip(text):
    """focus obj(0) = g_MenuTipControl_z5 already (no switch of control); m_label: text +0xec, flags +0xf0 (0: no
    fade), left +0xf4 = obj(1) (its text object +0x3c with the vtable obj(2): SetText slot 3), right +0xf8 none."""
    ov = {obj(0) + 0xec: P(obj(3) if text is not None else 0) + P(0) + P(obj(1)) + P(0), obj(1) + 0x3c: P(obj(2)),
          obj(3): (text or b'') + b'\0'}
    ov.update(fake_vtable(obj(2)))
    return (regs(), [struct.unpack('<I', struct.pack('<f', 0.1))[0], obj(0), 0, 0] + [0] * 8, ov, {},
            [(0x005661a0, '?g_MenuTipControl_z5@@3PAVMenuControl@@A', P(obj(0)))])


acase('UpdateMenuTooltip', 'sh3exe', 0x004d6220, '?UpdateMenuTooltip@@YAXMPAVMenuControl@@MM@Z', 'void', 'UI-14',
      lambda: [_tip(b'Periscope'), _tip(b'')],
      trig([('a focused control whose tip text is NULL: nothing shown, no read through it',
             _tip(None), lambda r, o: returned(r) and not r['calls'])]),
      'trigger: a NULL tip string is skipped', pops={obj(2) + 0x800 + 16 * 3: 4})


# --------------------------------------------------------------------------- sh3.exe: CPeriscopeView::Refresh / OnClose (UI-33)
def _peri(recog, state=1):
    """m_recog +0x1f8 (obj(1), m_state +0x8c, vtable obj(2)), m_editing +0x1c4, m_recogShown +0x1f0; Selection_Set
    a stub."""
    ov = {obj(0) + 0x1c4: P(5), obj(0) + 0x1f0: b'\x07', obj(0) + 0x1f8: P(obj(1) if recog else 0),
          obj(1): P(obj(2)), obj(1) + 0x8c: P(state)}
    ov.update(fake_vtable(obj(2), 32))
    return regs(ecx=obj(0)), [0] * 12, ov


PERI_SPEC = 'trigger: a periscope page without the recognition item (m_recog NULL) %s'
acase('CPeriscopeView::Refresh', 'sh3exe', 0x004b05f0, '?Refresh@CPeriscopeView@@QAEXXZ', 'void', 'UI-33',
      lambda: [_peri(1, 1), _peri(1, 0)],
      trig([('no recognition item: m_editing = 0, nothing read through it', _peri(0),
             lambda r, o: returned(r) and wint(r, obj(0) + 0x1c4) == 0)]),
      PERI_SPEC % 'returns with m_editing = 0 from Refresh')
acase('CPeriscopeView::OnClose', 'sh3exe', 0x004b0790, '?OnClose@CPeriscopeView@@QAEXXZ', 'void', 'UI-33',
      lambda: [_peri(1)],
      trig([('no recognition item: OnClose does nothing', _peri(0), lambda r, o: returned(r) and not r['calls'])]),
      PERI_SPEC % 'is a no-op in OnClose')


# --------------------------------------------------------------------------- StateMachineCtl: CFakeAction::Execute (MIS-50, CFakeCond::IsActive)
def _fake(conds, args=0):
    """action obj(0): m_pConds +0xc -> conditions obj(1+i) (next +4, m_nKey +0xc, m_szParam +0x10, m_nEventType +0x50);
    sInput::Input -> obj(9), every key 1.0 at +4 and 0.0 at +0x404 except as given; args NULL (always matches)."""
    inp = bytearray(b'\xcc' * 0x1000)
    for k in range(256):
        inp[4 + 4 * k:8 + 4 * k] = struct.pack('<f', 1.0)
        inp[0x404 + 4 * k:0x408 + 4 * k] = struct.pack('<f', 1.0 if k == 9 else 0.0)
    ov = {obj(0) + 0xc: P(obj(1) if conds else 0), obj(9): bytes(inp), obj(10): P(obj(9))}
    for i, (key, typ) in enumerate(conds):
        ov[obj(1 + i) + 4] = P(obj(2 + i) if i + 1 < len(conds) else 0)
        ov[obj(1 + i) + 0xc] = P(key & M) + b'\0' * 0x40 + P(typ)
    return regs(ecx=obj(0)), [0, args] + [0] * 10, ov, {}, [(0x1000603c, '__imp_?Input@sInput@@2PAU1@A', P(obj(10)))]


FAKE_NORMAL = [[], [(5, 0)], [(9, 0)], [(5, 1), (9, 2)], [(9, 1), (255, 0)], [(0, 2)], [(3, 7)]]
acase('CFakeAction::Execute', 'statemachinectl', 0x100010a0, '?Execute@CFakeAction@@UAE_NPAXPAD@Z', 'bool', 'MIS-50',
      lambda: [_fake(c) for c in FAKE_NORMAL],
      trig([('a condition with key %d (outside 0..255), then key 9: no read of the key table outside it, the '
             'next condition decides' % k, _fake([(k, 0), (9, 0)]),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1) for k in (256, 0x40000000, -1)]),
      'trigger: a key outside 0..255 is an inactive condition (CFakeCond::IsActive, inline here; '
      'StateMachineWrapper::Action has the same bound)',
      follow=[(None, '?IsActive@CFakeCond@@QAE_NXZ'), (None, '?IsParam@CFakeCond@@QAE_NPAD@Z')],   # (inline in 1.4b)
      own_reads=[(obj(1) + 0xc, obj(1) + 0x10)])     # (the fix's bound reads m_nKey also for an event type 1.4b ignores)


# --------------------------------------------------------------------------- sh3.exe: the other UI-33 functions
def _peri_open(recog, group, tdc=False, tubes=3):
    """OnOpen: m_page +0 obj(3) (vtable obj(4): FindByID slot 21 answers obj(5) or 0; ID[0] +0xc), the lamps +0x30..
    +0x5c none, g_pSubWeapon obj(8) -> m_pTDC; the stern group obj(5) children +0x50 obj(6) (next +4 none); m_recog
    +0x1f8 obj(1) (vtable obj(2): ResetAlpha slot 23)."""
    ov = {obj(0): P(obj(3)), obj(0) + 0x30: bytes(0x30), obj(0) + 0x1f0: b'\x07', obj(0) + 0x1f8: P(obj(1) if recog
          else 0), obj(1): P(obj(2)), obj(1) + 0x8c: P(5), obj(3): P(obj(4)), obj(3) + 0xc: P(0x250000),
          obj(5) + 0x50: P(obj(6)), obj(6) + 4: P(0), obj(6) + 0x8c: P(9), obj(8): P(obj(9) if tdc else 0)}
    ov.update(fake_vtable(obj(2), 32))
    ov.update(fake_vtable(obj(4), 32))
    rets = {slot(obj(4), 21): obj(5) if group else 0, '?GetTubeCount@CTDC@@QAEHXZ': tubes,
            '?IsSternTube@CTDC@@QAEHH@Z': 1}
    return regs(ecx=obj(0)), [0] * 12, ov, rets, [SUBWEAPON + (P(obj(8)),)]


def _peri_btn(drag_off, btn_off, handle_off, button):
    """CanRaise / CanZoomOut, not dragging: the button (m_stadiButton / m_watchButton) obj(1) or none; the modal
    handle 0x1234 is not g_MenuInput's."""
    ov = {obj(0) + drag_off: b'\x00', obj(0) + btn_off: P(obj(1) if button else 0), obj(0) + handle_off: P(0x1234),
          obj(1) + 0x100: P(7)}
    return regs(ecx=obj(0)), [0] * 12, ov


def _peri_keys(bar):
    """CPeriscopeKeys::Draw: m_bar +0x30 obj(1) (vtable obj(2): Draw slot 12, m_h +0x88), m_mode +4, m_barY +0x2c;
    g_pSubWeapon none (gauge 0)."""
    ov = {obj(0) + 4: P(0), obj(0) + 0x2c: P(f32_(100.0)), obj(0) + 0x30: P(obj(1) if bar else 0), obj(1): P(obj(2)),
          obj(1) + 0x88: P(f32_(20.0))}
    ov.update(fake_vtable(obj(2), 16))
    return regs(ecx=obj(0)), [obj(9)] + [0] * 11, ov, {}, [SUBWEAPON + (P(0),)]


PERI_POPS = {obj(4) + 0x800 + 16 * 21: 12}
acase('CPeriscopeView::OnOpen', 'sh3exe', 0x004b0630, '?OnOpen@CPeriscopeView@@QAEXXZ', 'void', 'UI-33',
      lambda pair: (name_func(pair, 0x004b6350, '?GetTubeCount@CTDC@@QAEHXZ'),
                    name_func(pair, 0x004b62a0, '?IsSternTube@CTDC@@QAEHH@Z'),
                    [_peri_open(1, 1), _peri_open(1, 1, True, 3), _peri_open(1, 1, True, 0)])[-1],
      trig([('no stern lamp group (FindByID 0): nothing read through it', _peri_open(1, 0),
             lambda r, o: returned(r)),
            ('no recognition item: m_recogShown = 0, no call through it', _peri_open(0, 1),
             lambda r, o: returned(r) and written(r, obj(0) + 0x1f0, 1) == b'\0' and
             not any('indirect' in x and '%08x' % obj(2) in x for c in r['calls'] for x in c['callee']))]),
      'trigger: no stern lamp group and no recognition item are skipped', pops=PERI_POPS)
acase('CPeriscopeView::CanRaise', 'sh3exe', 0x004b1710, '?CanRaise@CPeriscopeView@@QAE_NXZ', 'bool', 'UI-33',
      lambda: [_peri_btn(0x60, 0x6c, 0x64, 1)],
      trig([('no stadimeter button: no store through it, false', _peri_btn(0x60, 0x6c, 0x64, 0),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and no_obj_writes(r, 0, obj(0)))]),
      'trigger: a missing stadimeter button is skipped', follow=[(None, '?CanZoomIn@CPeriscopeView@@QAE_NXZ')])
acase('CPeriscopeView::CanZoomOut', 'sh3exe', 0x004b1970, '?CanZoomOut@CPeriscopeView@@QAE_NXZ', 'bool', 'UI-33',
      lambda: [_peri_btn(0x61, 0x70, 0x68, 1)],
      trig([('no stopwatch button: no store through it', _peri_btn(0x61, 0x70, 0x68, 0),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and no_obj_writes(r, 0, obj(0)))]),
      'trigger: a missing stopwatch button is skipped', follow=[(None, '?CanLower@CPeriscopeView@@QAE_NXZ')])
acase('CPeriscopeKeys::Draw', 'sh3exe', 0x004b2340, '?Draw@CPeriscopeKeys@@QAEXPAX@Z', 'void', 'UI-33',
      lambda: [_peri_keys(1)],
      trig([('no gauge bar item: returns, nothing drawn', _peri_keys(0),
             lambda r, o: returned(r) and not r['calls'] and not r['writes'])]),
      'trigger: no gauge bar item returns', pops={obj(2) + 0x800 + 16 * 12: 4})


def _peri_globals(realism=0):
    return [G_PGAME + (P(obj(7)),), (0x005543dc, '?g_pGuiDials@@3PAUCGuiDials@@A', P(0)),
            (0x005546c8, '?g_bRealismRecognition@@3_NA', bytes([realism])),
            (0x005547e8, '?g_pHighlighted@@3PAUsUnitContact@@A', P(0)),
            (0x005547f0, '?g_pAimedContact@@3PAUsUnitContact@@A', P(0)),
            (0x005fefc8, '?s_current@CGameInfoTorpedo@@2PAV1@A', P(0)), SUBWEAPON + (P(0),)]


def _peri_reset(recog, compass, page_item=0, shown=1):
    """ResetAlpha: m_page +0 obj(3) (vtable obj(4): FindByID slot 21 -> obj(5) or 0), the lamps +0x48..+0x5c none,
    m_compass +0x1e0 obj(1), m_nightOverlayA / m_nightOverlayB none, m_recogShown +0x1f0, m_recog +0x1f8 obj(2); g_pGame obj(7) +0xd8
    none (no sun test); SelectTube and SetRecognition are stubs."""
    ov = {obj(0): P(obj(3)), obj(0) + 0x48: bytes(0x18), obj(0) + 0x1c4: P(3), obj(0) + 0x1e0: P(obj(1) if compass
          else 0), obj(0) + 0x1e8: P(0) + P(0) + bytes([shown]) + bytes(7) + P(obj(2) if recog else 0),
          obj(1) + 0x68: P(5), obj(2) + 0x8c: P(5), obj(3): P(obj(4)), obj(3) + 0xc: P(0x250000),
          obj(5) + 0x3c: P(obj(6)), obj(7) + 0xd8: P(0), obj(7) + 0xe4: P(0)}
    ov.update(fake_vtable(obj(4), 32))
    ov.update(fake_vtable(obj(6), 8))
    return regs(ecx=obj(0)), [0] * 12, ov, {slot(obj(4), 21): obj(5) if page_item else 0}, _peri_globals()


def _peri_action(recog, item, active=0, state=1, realism=0):
    """Action(dt, active): every member call a stub; m_14 none, g_pGame obj(7) without a camera manager, no dials,
    no followed torpedo; m_recogOff +0x1f4 obj(1), m_recog +0x1f8 obj(2) (m_state +0x8c), m_dialsLocked +0x1fc."""
    ov = {obj(0): P(obj(3)), obj(0) + 0x14: P(0), obj(0) + 0x1c4: P(2), obj(0) + 0x1f4: P(obj(1) if item else 0) +
          P(obj(2) if recog else 0) + b'\x00', obj(1) + 0x8c: P(7), obj(2) + 0x8c: P(state), obj(3): P(obj(4)),
          obj(3) + 0xc: P(0x250000), obj(7) + 0xd8: P(0), obj(7) + 0xe4: P(0)}
    ov.update(fake_vtable(obj(4), 32))
    return regs(ecx=obj(0)), [P_F(0.05), active] + [0] * 10, ov, {}, _peri_globals(realism)


def P_F(v):
    return f32_(v)


acase('CPeriscopeView::ResetAlpha', 'sh3exe', 0x004b0eb0, '?ResetAlpha@CPeriscopeView@@QAEXXZ', 'void', 'UI-33',
      lambda: [_peri_reset(1, 1), _peri_reset(1, 1, 1), _peri_reset(1, 1, 0, 0)],
      trig([('no compass item: no store through it', _peri_reset(1, 0), lambda r, o: returned(r)),
            ('no recognition item: no store through it', _peri_reset(0, 1), lambda r, o: returned(r))]),
      'trigger: no compass and no recognition item are skipped', pops={obj(4) + 0x800 + 16 * 21: 12,
                                                                      obj(6) + 0x800 + 16 * 2: 4})
acase('CPeriscopeView::Action', 'sh3exe', 0x004b2430, '?Action@CPeriscopeView@@QAEXM_N@Z', 'void', 'UI-33',
      lambda: [_peri_action(1, 1), _peri_action(1, 1, 0, 0), _peri_action(1, 1, 1), _peri_action(1, 1, 0, 1, 1)],
      trig([('no recognition item: m_recogOff left, nothing read through it', _peri_action(0, 1),
             lambda r, o: returned(r) and wint(r, obj(1) + 0x8c) is None),
            ('no m_recogOff item: nothing stored through it', _peri_action(1, 0), lambda r, o: returned(r))]),
      'trigger: no recognition item or no m_recogOff item skips the state copy', pops={obj(4) + 0x800 + 16 * 28: 12})


# --------------------------------------------------------------------------- sh3.exe: CMapWaypoint::Load (UI-22)
WP_VT = obj(0x3d)


def _wp(points):
    """m_points +0x24: obj(5) (vtable WP_VT: the deleting destructor slot 0 is real code that unlinks it: m_points =
    0, ret 4); m_attached +0x44, m_mapNewer +0x45; CMapTool::Load a stub."""
    ov = {obj(0) + 0x24: P(obj(5) if points else 0), obj(0) + 0x44: b'\x01\x00', obj(5): P(WP_VT)}
    ov.update(fake_vtable(WP_VT, 4))
    return regs(ecx=obj(0)), [obj(9)] + [0] * 11, ov


def _wp_trigger(pair, f):
    import emucheck
    k = slot(WP_VT, 0)
    emucheck.INTRINSICS[k] = b'\xc7\x05' + P(obj(0) + 0x24) + P(0) + b'\xc2\x04\x00'
    try:
        ro, rn = run2(pair, f, _wp(1))
    finally:
        emucheck.INTRINSICS.pop(k, None)
    names = [sorted(c['callee'])[0] for c in rn['calls']]
    load = [i for i, n in enumerate(names) if 'Load@CMapTool' in n]
    dtor = [i for i, n in enumerate(names) if n == k]
    return [('a waypoint tool that still holds points: they are deleted before the load (1.4b: after it, the load '
             'appended to them; 1.4b: %s)' % ro['outcome'],
             returned(rn) and load and dtor and dtor[0] < load[0] and len(dtor) == 1)]


acase('CMapWaypoint::Load', 'sh3exe', 0x004aab00, '?Load@CMapWaypoint@@UAEXPAVCIniFile@@@Z', 'void', 'UI-22',
      lambda: [_wp(0)], _wp_trigger, 'trigger: points held before the load are deleted first, m_attached = 0',
      pops={WP_VT + 0x800: 4})


# --------------------------------------------------------------------------- sh3.exe: CMapRuler / CMapRange / CMapAngle::Hide (A3-G2-01)
def _hide(pending, placed=0, drag=0):
    """m_points +0x24 none (the point loop is CMapTool::Hide's, unchanged), m_drag +0x28, m_hover +0x2c, m_pending
    +0x40, the angle's m_placed +0x44.  1.4b's slot is CMapTool::Hide: the overrides are ours."""
    ov = {obj(0) + 0x24: P(0) + P(drag) + P(3), obj(0) + 0x40: P(pending) + P(placed)}
    return regs(ecx=obj(0)), [0] * 12, ov


for _sym, _what, _pl in (('?Hide@CMapRange@@UAE_NXZ', 'ruler / range (one folded function)', 0),
                         ('?Hide@CMapAngle@@UAE_NXZ', 'angle', 1)):
    acase('CMapTool::Hide -> ' + _sym.split('@')[1] + '::Hide', 'sh3exe', 0x004aa4b0, _sym, 'bool', 'A3-G2-01',
          lambda: [_hide(0), _hide(0, 0, obj(6))],
          trig([('Shift+Delete on an unfinished %s: the pending point (and the angle\'s placed one) forgotten' % _what,
                 _hide(obj(5), obj(5) if _pl else 0, obj(5)),
                 (lambda pl: lambda r, o: returned(r) and wint(r, obj(0) + 0x40) == 0 and
                  (not pl or wint(r, obj(0) + 0x44) == 0))(_pl))]),
          'trigger: Hide with a pending point clears m_pending (angle: and m_placed), as Deactivate / OnClick do',
          follow=[(None, '?Hide@CMapTool@@UAE_NXZ')], own_reads=[(obj(0) + 0x40, obj(0) + 0x48)])


# --------------------------------------------------------------------------- sh3.exe: CContactsManager::HandleMessage (MIS-71)
OWNC = (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A')
SELC = (0x0055469c, '?g_pSelectedContact@@3PAUsUnitContact@@A')
HIGHL = (0x005547e8, '?g_pHighlighted@@3PAUsUnitContact@@A')


def _cmh(own, sensors=1, typ=0xc317, hl=0, sel=0):
    """from obj(1) (vtable obj(2): GetInterface slot 0 -> the contact obj(3), GetObjectType slot 1); the contact's
    m_bShowSensors +0x128; the old own contact obj(4) (vtable obj(5): the deleting destructor slot 0, a stub);
    m_pClosest[5] at this +0x30 (obj(4) in slot 2)."""
    ov = {obj(1): P(obj(2)), obj(3) + 0x128: bytes([sensors]), obj(4): P(obj(5)),
          obj(0) + 0x30: P(0) + P(0) + P(obj(4)) + P(0) + P(0)}
    ov.update(fake_vtable(obj(2), 4))
    ov.update(fake_vtable(obj(5), 4))
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {slot(obj(2), 0): obj(3), slot(obj(2), 1): typ},
            [OWNC + (P(own),), SELC + (P(sel),), HIGHL + (P(hl),)])


def ours(pair, *names):
    return [pair.new.by_name[n] for n in names]


def own_global_reads(names, extra=()):
    """(off wrapper, own_reads): the wrapper fills own_reads with our globals' addresses (known per build) and the
    extra ranges; inputs may take the pair."""
    rng = []

    def wrap(inputs):
        def off(pair):
            rng[:] = list(extra) + [(a, a + 4) for a in ours(pair, *names)]
            return inputs(pair) if inputs.__code__.co_argcount else inputs()
        return off
    return wrap, rng


def _cmh_trigger(pair, f):
    own, hl, sel = ours(pair, OWNC[1], HIGHL[1], SELC[1])
    ro, r = run2(pair, f, _cmh(obj(4), 1, 0xc317, obj(4), obj(4)))
    return [('a second own contact while one exists: the old one is unlinked from the highlight / selection / '
             'closest slots and deleted, then replaced (1.4b: %s)' % ro['outcome'],
             returned(r) and wint(r, own) == obj(3) and wint(r, hl) == 0 and wint(r, sel) == 0 and
             wint(r, obj(0) + 0x38) == 0 and any(slot(obj(5), 0) in c['callee'] for c in r['calls']) and
             any('Selection_OnContactRemoved' in x for c in r['calls'] for x in c['callee']))]


_cmh_wrap, _cmh_own = own_global_reads([OWNC[1]])
acase('CContactsManager::HandleMessage', 'sh3exe', 0x004b2be0,
      '?HandleMessage@CContactsManager@@UAE_NPAVIBaseObject@MsgNet@@@Z', 'bool', 'MIS-71',
      _cmh_wrap(lambda: [_cmh(0), _cmh(obj(3)), _cmh(0, 0), _cmh(obj(4), 0), _cmh(0, 1, 0x1234)]), _cmh_trigger,
      'trigger: an existing own contact is freed (after the pointers to it are dropped) before the new one is set',
      pops={obj(2) + 0x800: 8, obj(2) + 0x810: 0, obj(5) + 0x800: 4}, own_reads=_cmh_own)


# --------------------------------------------------------------------------- SimData: CUnitNamesMap::IsUnitInList / RemoveUnit (MIS-30)
NM_TREE = '?$_Tree@V?$_Tmap_traits@JPAUsNameInfo@@U?$less@J@std@@V?$allocator@U?$pair@$$CBJPAUsNameInfo@@@std@@@3@$00@std@@@std@@'
NM_FIND = '?find@' + NM_TREE + 'QAE?AViterator@12@ABJ@Z'
NM_INC = '?_Inc@const_iterator@' + NM_TREE + 'QAEXXZ'
NM_ERASE = '?erase@' + NM_TREE + 'QAE?AViterator@12@V312@@Z'


def name_hash(s):
    h = 0
    for ch in s:
        h = (h * 33 + (ch - 256 if ch > 127 else ch)) & M
    return h


def _names(name, entries):
    """this obj(0): m_pMap +0 -> the multimap obj(1) (head +4 = obj(2), size +8); the nodes obj(3+i) (left +0,
    parent +4, right +8, key +0xc, sNameInfo* +0x10 = obj(0x10+i) whose m_szName +0 = obj(0x20+i), colour +0x14,
    isnil +0x15) in key order as a right-leaning chain: node i+1 is node i's right child.  entries: [(key name, own
    name)]; the looked-up name at obj(0x30)."""
    H = obj(2)
    n = len(entries)
    nodes = [obj(3 + i) for i in range(n)]
    ov = {obj(0): P(obj(1)), obj(1): P(0) + P(H) + P(n), obj(0x30): name + b'\0',
          H: P(nodes[0] if n else H) + P(nodes[0] if n else H) + P(nodes[-1] if n else H) + P(0) + P(0) + b'\x01\x01'}
    for i, (key, own) in enumerate(entries):
        ov[nodes[i]] = (P(H) + P(nodes[i - 1] if i else H) + P(nodes[i + 1] if i + 1 < n else H) +
                        P(name_hash(key)) + P(obj(0x10 + i)) + bytes([1 if i == 0 else 0, 0]))
        ov[obj(0x10 + i)] = P(obj(0x20 + i))
        ov[obj(0x20 + i)] = own + b'\0'
    return regs(ecx=obj(0)), [obj(0x30)] + [0] * 11, ov


NM_NORMAL = [(b'U-47', []), (b'U-47', [(b'U-47', b'U-47')]), (b'U-47', [(b'U-99', b'U-99')]),
             (b'U-47', [(b'U-47', b'U-47'), (b'U-99', b'U-99')]), (b'Bismarck', [(b'Bismarck', b'Bismarck')])]
NM_FOLLOW = [(0x1000c400, NM_FIND), (None, NM_INC)]
NM_OWN = [(obj(3), obj(0x30))]     # (the fix compares the names of the entries with the hash: reads 1.4b does not make)


def _nm_dup(lookup, first, second):
    return _names(lookup, [(lookup, first), (lookup, second)])


acase('CUnitNamesMap::IsUnitInList', 'simdata', 0x1000c780, '?IsUnitInList@CUnitNamesMap@@QAE_NPAD@Z', 'bool',
      'MIS-30', lambda: [_names(*s) for s in NM_NORMAL],
      trig([('two entries share the hash of "U-47" but neither is named so: false (1.4b: true)',
             _nm_dup(b'U-47', b'Xq-1', b'Yq-2'), lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0),
            ('the second of two same-hash entries has the name: true',
             _nm_dup(b'U-47', b'Xq-1', b'U-47'), lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1)]),
      'trigger: the entry with this name, not only this hash, is looked for', follow=NM_FOLLOW, own_reads=NM_OWN)


def _deleted(r):
    """the pointers given to EngFree (the sNameInfo delete, a stub)."""
    return [c['args'][0] for c in r['calls'] if any('EngFree' in x for x in c['callee']) and c['args']]


acase('CUnitNamesMap::RemoveUnit', 'simdata', 0x1000c7d0, '?RemoveUnit@CUnitNamesMap@@QAEXPAD@Z', 'void', 'MIS-30',
      lambda: [_names(*s) for s in NM_NORMAL],
      trig([('two entries share the hash, the second has the name: its info is deleted, not the first one\'s',
             _nm_dup(b'U-47', b'Xq-1', b'U-47'),
             lambda r, o: returned(r) and obj(0x11) in _deleted(r) and obj(0x10) not in _deleted(r)),
            ('neither same-hash entry has the name: nothing removed', _nm_dup(b'U-47', b'Xq-1', b'Yq-2'),
             lambda r, o: returned(r) and not _deleted(r) and
             not any('erase' in x for c in r['calls'] for x in c['callee']))]),
      'trigger: the entry with this name is removed, not another with the same hash', follow=NM_FOLLOW, own_reads=NM_OWN)


# --------------------------------------------------------------------------- CameraManager: CCamUserData::Action (UI-03)
LINK = 'imp:Kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z'


def _cud(n_list, cam=5):
    """this obj(0): m_nCamera +0x40, m_Dummy +0x44 (m_pData +0x50), vtable obj(1) (Stop slot 12, a stub);
    g_pDummiesList -> a chain of n_list sPtrList obj(2+i) (next +4, m_pData +0xc = obj(0x10+i), m_nCamera +0x40 = 2 i)."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x40: P(cam), obj(0) + 0x44: bytes(0x10)}
    ov.update(fake_vtable(obj(1), 16))
    for i in range(n_list):
        ov[obj(2 + i) + 4] = P(obj(3 + i) if i + 1 < n_list else 0)
        ov[obj(2 + i) + 0xc] = P(obj(0x10 + i))
        ov[obj(0x10 + i) + 0x40] = P(2 * i)
    return (regs(ecx=obj(0)), [0] * 12, ov, {},
            [(0x1000602c, '?g_pDummiesList@CCameraManager@@2PAUsPtrList@@A', P(obj(2) if n_list else 0))])


def _cud_normal():
    """sAutoList::Link runs as a no-op body (ret 4) for these comparisons: the fix changes only its argument (a
    pointer to the local p in 1.4b, a dangling list head once Action returns; 0 with the fix), which the trigger
    checks; everything else (the scan, m_Dummy.m_pData, Stop) is compared."""
    import emucheck
    emucheck.INTRINSICS[LINK] = b'\xc2\x04\x00'
    return [_cud(0), _cud(3, 1), _cud(3, 9)]


def _cud_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS.pop(LINK, None)
    out = []
    for desc, inp in (('empty dummies list', _cud(0)), ('camera 3 in a list of 3', _cud(3, 3))):
        ro, r = run2(pair, f, inp)
        la = [c['args'] for c in r['calls'] if any('Link@sAutoList' in x for x in c['callee'])]
        lo = [c['args'] for c in ro['calls'] if any('Link@sAutoList' in x for x in c['callee'])]
        out.append(('%s: m_Dummy.Link(0), not into the local p (1.4b: Link(%s))' % (desc, lo[0][0] if lo and lo[0]
                    else '?'), returned(r) and la and la[0][:1] == [0]))
    return out


acase('CCamUserData::Action', 'cameramanager', 0x10001fc0, '?Action@CCamUserData@@UAEXM@Z', 'void', 'UI-03',
      _cud_normal, _cud_trigger, 'trigger: m_Dummy is linked with a NULL list head, not into the local p',
      pops={obj(1) + 0x800 + 16 * 12: 0})


# --------------------------------------------------------------------------- StateMachine: CActionsCleanup::~CActionsCleanup (MIS-56)
CLEAN_SYM = '??1CActionsCleanup@SME@@QAE@XZ'


def _clean_data(pair, n0, n1, exiting):
    """s_condActions_0 / s_execActions_3 (vectors of (CAction*, int): first / last at 1.4b's 0x10010d24 / 0x10010d34,
    ours from our destructor's operands) over obj(1) / obj(5); the actions obj(2+i) / obj(6+i) (vtable obj(9):
    DeleteMe slot 1, a stub; the second entry of each list NULL); s_bProcessExit (ours only) = exiting."""
    ops = pair.mem_operands(CLEAN_SYM)     # [Enabled, s_bProcessExit, end0, begin0, ..., begin1, end1 ...]
    ov = {obj(1): b''.join(P(obj(2 + i) if i != 1 else 0) + P(i) for i in range(n0)),
          obj(5): b''.join(P(obj(6 + i) if i != 1 else 0) + P(i) for i in range(n1))}
    for i in range(3):
        ov[obj(2 + i)] = P(obj(9))
        ov[obj(6 + i)] = P(obj(9))
    ov.update(fake_vtable(obj(9), 4))
    b1 = [a for a in ops[4:] if a not in ops[:4]]
    data = [(0x10010d24, ops[3], P(obj(1)) + P(obj(1) + 8 * n0)),
            (0x10010d34, b1[0], P(obj(5)) + P(obj(5) + 8 * n1)), (None, ops[1], bytes([exiting]))]
    return regs(), [0] * 12, ov, {}, data


acase('SME::CActionsCleanup::~CActionsCleanup', 'statemachine', 0x10001eb0, CLEAN_SYM, 'void', 'MIS-56',
      lambda pair: [_clean_data(pair, *s, 0) for s in ((0, 0), (2, 1), (3, 3), (1, 0))],
      trig([]), 'trigger: see the case\'s on check', pops={obj(9) + 0x810: 0}, own_zero_reads=True)


def _clean_trigger(pair, f):
    out = []
    for exiting in (1, 0):
        ro, r = run2(pair, f, _clean_data(pair, 3, 2, exiting))
        n = sum(1 for c in r['calls'] if slot(obj(9), 1) in c['callee'])
        out.append(((('process exit (DllMain saw DLL_PROCESS_DETACH with lpReserved set): no DeleteMe of the '
                      'actions left registered (1.4b: %d calls)') if exiting else
                     'FreeLibrary (no process exit): every registered action deleted as in 1.4b (%d calls)') %
                    sum(1 for c in ro['calls'] if slot(obj(9), 1) in c['callee']),
                    returned(r) and n == (0 if exiting else 3)))
    return out


CASES[-1]['trigger'] = _clean_trigger
CASES[-1]['fix_spec'] = ('trigger: at process exit (DllMain DLL_PROCESS_DETACH, lpReserved != NULL: s_bProcessExit) '
                         'the static destructor deletes no action; after a FreeLibrary it deletes them as 1.4b')


# --------------------------------------------------------------------------- sh3.exe: ShowGameMessage (MIS-27, A2-EXE-08)
# sprintf(d, fmt) for a format without conversions (copies it, "%%" -> "%"), cdecl: what 1.4b's call prints for the
# menu strings of these inputs; run for real on both sides (our build calls it only with the fixes off).
SPRINTF_PLAIN = bytes.fromhex('8b5424048b4c24088a013c257507807901257501418a0188024142' '84c075e9c3')
SPRINTF = 'imp:msvcr71.dll!sprintf'
GMS = '?GetMenuStringA@@YAPADH@Z'


def _gms(text, cmds=True):
    """SH3Commands::s_pSH3Commands -> obj(1) (target +0x2c = the sim obj(2), m_gameInfo +0x83c = obj(3)); the menu
    string obj(5) (GetMenuString a stub answering it, or NULL); PostLogMessage a stub (its text argument is
    compared, 512 bytes on the stack)."""
    ov = {obj(1) + 0x2c: P(obj(2)), obj(2) + 0x83c: P(obj(3)), obj(5): (text or b'') + b'\0'}
    return (regs(), [2, 0x2c8, M] + [0] * 9, ov, {GMS: obj(5) if text is not None else 0},
            [(0x006307b8, '?s_pSH3Commands@SH3Commands@@2PAV1@A', P(obj(1) if cmds else 0))])


def _gms_normal(pair):
    """1.4b's sprintf runs as SPRINTF_PLAIN, out of the call trace (our build has no call there), and the 512
    bytes of the text PostLogMessage gets are compared (emucheck DEREF); both reset by the trigger."""
    import emucheck
    name_func(pair, 0x004efb40, '?PostLogMessage@CGameInfo@@QAEXPBDHPAVCGameSim@@H_NPAH@Z')
    emucheck.INTRINSICS[SPRINTF] = SPRINTF_PLAIN
    emucheck.SILENT.add(SPRINTF)
    emucheck.DEREF = 512
    return [_gms(b'Target out of range'), _gms(b''), _gms(b'50%% of the crew'), _gms(b'x' * 300)]


def _post_text(r):
    """the text PostLogMessage got (its first argument; the stack buffer as our run left it)."""
    for c in r['calls']:
        if any('PostLogMessage' in x for x in c['callee']):
            return c
    return None


def _gms_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS.pop(SPRINTF, None)
    emucheck.SILENT.discard(SPRINTF)
    emucheck.DEREF = 0
    out = []
    for desc, inp, want_post in (
            ('no commands controller (no sim): nothing shown, no read through it', _gms(b'Hello', False), False),
            ('a menu string with "%s %d" (an id whose text has conversions): no sprintf of it, the message posted',
             _gms(b'%s %d %n'), True),
            ('an id past the table (GetMenuString NULL): an empty message posted, no read of address 0',
             _gms(None), True)):
        ro, r = run2(pair, f, inp)
        out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(r) and (_post_text(r) is not None) == want_post
                    and not any(SPRINTF in x for c in r['calls'] for x in c['callee'])))
    return out


_gms_wrap, _GMS_OWN = own_global_reads(['__imp__sprintf'], [(0x0051d70c, 0x0051d710)])
acase('ShowGameMessage', 'sh3exe', 0x004b8490, '?ShowGameMessage@@YAXHHH@Z', 'void', ('MIS-27', 'A2-EXE-08'),
      _gms_wrap(_gms_normal), _gms_trigger,
      'trigger: no sim returns; the menu string is copied as text ("%%" -> "%", NULL -> ""), never used as a format',
      own_reads=_GMS_OWN)     # (the sprintf IAT slots: the call our build makes only with the fixes off)


# --------------------------------------------------------------------------- sh3.exe: CNetText::Serialize (SH3A-03, A2-EXE-20)
def _ntext(mine, peer_len, peer_bytes, writing=0, room=None):
    """CNetText obj(0) (m_text[1000] +8 = mine, zero after it: the fix's terminator stores keep it); the stream obj(1): buffer +4 = obj(2), size +8, pos +0xc = 0,
    writing +0x10, error +0x18; the buffer: the peer's length (big-endian, as ReadInt reads it) then its bytes
    (padded with 'Z' to `room` bytes)."""
    body = struct.pack('>I', peer_len) + peer_bytes
    room = len(body) if room is None else room
    body = body + b'Z' * (room - len(body))
    ov = {obj(0) + 8: mine + bytes(1000 - len(mine)), obj(0) + 0x3f0: b'Q' * 0x10,
          obj(1) + 4: P(obj(2)) + P(len(body)) + P(0) + bytes([writing]) + bytes(7) + b'\0', obj(2): body}
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov


NT_FOLLOW = [(0x00409430, '?ReadInt@CNetStream@@QAE_NPAX@Z'), (0x00409490, '?SerializeBytes@CNetStream@@QAE_NPAXI@Z'),
             (0x00409550, '?ReadByte@CNetStream@@QAE_NPAX@Z'), (0x00409510, '?WriteByte@CNetStream@@QAE_NE@Z')]
NT_NORMAL = [(b'', 6, b'hello\0'), (b'abc', 4, b'xyz\0'), (b'', 1000, b'y' * 999 + b'\0'), (b'', 9, b'short\0'),
             (b'', 1, b'\0'), (b'', 3, b'ab\0', 0, 40)]
# (a peer's length counts the terminator (strlen + 1): the fix's m_text[len] = 0 lands on the byte after the text,
# which a fresh / shorter previous text holds as 0)
acase('CNetText::Serialize', 'sh3exe', 0x004093c0, '?Serialize@CNetText@@UAE_NPAVCNetStream@@@Z', 'bool',
      ('SH3A-03', 'A2-EXE-20'), lambda: [_ntext(*s) for s in NT_NORMAL],
      trig([('a peer text of 1500 bytes: 1000 read, terminated, the other 500 skipped, true',
             _ntext(b'', 1500, b'w' * 1500),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and written(r, obj(0) + 8 + 999, 1) == b'\0'
             and no_obj_writes(r, obj(0) + 8 + 1000, obj(0) + 0x1000) and wint(r, obj(1) + 0xc) == 1504),
            ('a peer length of 0x7fffffff with 20 bytes left: nothing written past m_text, the stream error set, false',
             _ntext(b'', 0x7fffffff, b'v' * 20),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0 and
             no_obj_writes(r, obj(0) + 8 + 1000, obj(0) + 0x1000) and written(r, obj(1) + 0x18, 1) == b'\x01'),
            ('a peer text of 1000 bytes without a terminator: m_text[999] = 0',
             _ntext(b'', 1000, b'u' * 1000),
             lambda r, o: returned(r) and written(r, obj(0) + 8 + 999, 1) == b'\0'),
            ('a peer length of 0 over an old text: the text is emptied (1.4b kept the old one)', _ntext(b'old', 0, b''),
             lambda r, o: returned(r) and written(r, obj(0) + 8, 1) == b'\0')]),
      'trigger: the peer\'s length bounded by m_text[1000], the text terminated (SH3A-03); the rest of an over-long '
      'text skipped, or the error the full read sets (A2-EXE-20)', follow=NT_FOLLOW, own_reads=[(obj(0) + 8, obj(0) + 0x3f0)])


# --------------------------------------------------------------------------- EnvSim: FastGenSpeedControl::Action (FixSpraySpeedRamp, GC-04)
INV_ROTATE = 'imp:Kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z'
# VectorInverseRotate(out, m, in) as an identity rotation (cdecl): out = in, so the boat's forward speed is the
# generator's velocity z
COPY3 = bytes.fromhex('8b4424048b4c240c8b118910' '8b5104895004' '8b5108895008' 'c3')


def _spray(speed, smoothed, vmin=2.0, vmax_minus_min=8.0):
    """this obj(0) (initialised: m_bInit +0x40; m_fMin +0x44, m_fMax +0x48 = Max - Min as the init leaves it, one
    saved generator m_nSaved +0x4c, m_pSaved +0x50 = obj(5), m_Params +0x54.., m_fSmoothedSpeed +0x84); target +0x2c
    = obj(1) (renderControllers +0xa0 = the generator obj(2): vtable obj(3) IsKindOf slot 2 answers 1, next +4 none,
    m_bStopped +0x8d, m_Velocity +0xc0 = (0, 0, speed)); dt 0.05."""
    import emucheck
    emucheck.INTRINSICS[INV_ROTATE] = COPY3
    saved = struct.pack('<9f', 3.0, 2.0, 1.5, 0.8, 4.0, 5.0, 1.0, 0.0, 2.0)
    params = struct.pack('<9f', 1.0, 1.0, 1.0, 0.5, 1.0, 1.0, 0.0, 0.0, 1.0)
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: b'\x01', obj(0) + 0x44: struct.pack('<2f', vmin, vmax_minus_min) +
          P(1) + P(obj(5)) + params + struct.pack('<3f', 0, 0, 0), obj(0) + 0x84: struct.pack('<2f', smoothed, 0.0),
          obj(1) + 0xa0: P(obj(2)), obj(2): P(obj(3)) + P(0), obj(2) + 0x8d: b'\x00',
          obj(2) + 0xc0: struct.pack('<3f', 0.0, 0.0, speed), obj(5): saved}
    ov.update(fake_vtable(obj(3), 8))
    return regs(ecx=obj(0)), [f32_(0.05)] + [0] * 11, ov, {slot(obj(3), 2): 1}


SPRAY_CASES = [(s, s) for s in (0.0, 1.0, 2.0, 3.0, 5.0, 6.0, 8.0, 9.0, 12.0, 20.0)] + [(10.0, 4.0), (0.0, 7.0)]


def _spray_on(pair, f):
    out = []
    for speed, sm in ((5.0, 5.0), (7.0, 7.0), (10.0, 10.0), (12.0, 12.0)):
        rg, args, ov, rets = _spray(speed, sm)
        emucheck_ret(rets)
        try:
            r = pair.run_new(f, rg, args, ov, ['FixSpraySpeedRamp'], True)
        finally:
            emucheck_ret({k: None for k in rets})
        s = wfloat(r, obj(0) + 0x84)
        t = wfloat(r, obj(0) + 0x88)
        want = min(max((s - 2.0) / 8.0, 0.0), 1.0) if s is not None else None
        out.append(('speed %g (Min 2, Max 10): spray factor %s = (speed - Min) / (Max - Min) = %s, full at the authored '
                    'Max (1.4b: / (Max - 2 Min))' % (speed, t, want),
                    returned(r) and t is not None and abs(t - want) < 1e-5))
    import emucheck
    emucheck.INTRINSICS.pop(INV_ROTATE, None)     # (set by _spray for this case's runs only)
    return out


def emucheck_ret(d):
    import emucheck
    for k, v in d.items():
        if v is None:
            emucheck.RET_OF.pop(k, None)
        else:
            emucheck.RET_OF[k] = v


def _spray_off():
    return [_spray(*s) for s in SPRAY_CASES]


CASES.append({'name': 'FastGenSpeedControl::Action', 'image': 'envsim', 'ova': 0x10004670,
              'sym': '?Action@FastGenSpeedControl@@UAEXM@Z', 'ret': 'void', 'switches': ['FixSpraySpeedRamp'],
              'entry': 'GC-04', 'off': _spray_off, 'on': _spray_on,
              'follow': [(0x10004380, '?VectorLerp@@YAXAAY02M00M@Z')], 'pops': {obj(3) + 0x800 + 16 * 2: 4},
              'spec': 'the spray ramps from MinSpeed to full at the authored MaxSpeed: (speed - Min) / (Max - Min) '
                      '(GAMEPLAY_FIXES.md FixSpraySpeedRamp)'})


# --------------------------------------------------------------------------- SH3Controllers: WaterInteraction::Action (FixWaterCrossingDepth, COL-77)
def _water(h, last, depth, moved=0):
    """this obj(0): target +0x2c = obj(1); m_fLastY +0x44, m_fDepth +0x48, m_bStopAllParticles +0x4c, the create
    object / world link / DeleteMe after it all 0 (a crossing does nothing but the store); the object obj(1): parent
    +0x2c = obj(2) (world.flag +0x9c, world.m[1] row +0x78, world.t[1] +0x94 = 0), local.t +0x5c, local.flag +0x68,
    world.t[1] +0x94 = h."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: bytes(4) + struct.pack('<2f', last, depth) + bytes(0x20),
          obj(1) + 0x2c: P(obj(2)), obj(1) + 0x5c: struct.pack('<3f', 0, h, 0), obj(1) + 0x68: bytes([moved]),
          obj(1) + 0x94: struct.pack('<f', h), obj(2) + 0x78: struct.pack('<3f', 0, 1, 0), obj(2) + 0x94: P(0),
          obj(2) + 0x9c: b'\x00', obj(1) + 0xa0: P(0)}
    return regs(ecx=obj(0)), [f32_(0.05)] + [0] * 11, ov


WATER_CASES = [(h, last, d, mv) for h in (-3.0, -0.5, 0.0, 0.5, 4.0) for last in (-1.0, 2.0) for d in (0.0, 1.5)
               for mv in (0, 1)]


def _water_on(pair, f):
    out = []
    for h, d in ((4.0, 1.5), (-3.0, 2.0), (1.0, 1.0)):
        r = pair.run_new(f, *_water(h, 7.0, d), switches=['FixWaterCrossingDepth'], enabled=True)
        y = wfloat(r, obj(0) + 0x44)
        out.append(('an unmoved object at height %g, Depth %g: crossing height %s = height - Depth (1.4b: the plain '
                    'height on this path)' % (h, d, y), returned(r) and y == h - d))
    return out


CASES.append({'name': 'WaterInteraction::Action', 'image': 'sh3controllers', 'ova': 0x10012ef0,
              'sym': '?Action@WaterInteraction@@UAEXM@Z', 'ret': 'void', 'switches': ['FixWaterCrossingDepth'],
              'entry': 'COL-77', 'off': lambda: [_water(*s) for s in WATER_CASES], 'on': _water_on,
              'spec': 'an object whose transform did not change this frame compares height - Depth with the surface, '
                      'as a moved one does (GAMEPLAY_FIXES.md FixWaterCrossingDepth)'})


# --------------------------------------------------------------------------- SH3Controllers: WatchMan::Action (FixLookoutSweepSpeed, COL-85)
def _watch(rot, left, right, ini, mask=7):
    """The first frame (m_pRef +0xa8 none) of an active lookout (m_bActive +0x54, m_fRotSpeed +0x44, m_fLeft +0x48,
    m_fRight +0x4c, m_fIniAngle +0x50; m_nRadMask +0xad, ours: set by SetSector / StartRotate, which store radians);
    target +0x2c = obj(1) whose parent +0x2c obj(2) is kind 9 (vtable obj(3): IsKindOf slot 2 answers 1); the
    Kernel calls (UpdateMatrix, ToRadAngles) and Turn are stubs."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x44: struct.pack('<4f', rot, left, right, ini) + b'\x01',
          obj(0) + 0xa8: P(0) + bytes([0, mask, 0, 0]), obj(1) + 0x2c: P(obj(2)), obj(1) + 0x38: bytes(0x34),
          obj(1) + 0xb1: b'\x00', obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3), 8))
    return regs(ecx=obj(0)), [f32_(0.05)] + [0] * 11, ov, {slot(obj(3), 2): 1}


WATCH_CASES = [(30.0, -90.0, 90.0, 0.0), (5.0, 10.0, 170.0, 45.0), (0.5, -45.0, 45.0, 60.0), (90.0, 0.0, 360.0, 400.0)]


def _watch_on(pair, f):
    out = []
    for mask, what in ((7, 'all four'), (2, 'Left / Right'), (1, 'RotSpeed'), (4, 'IniAngle'), (0, 'none')):
        rg, args, ov, rets = _watch(0.5, -1.0, 1.0, 0.25, mask)
        emucheck_ret(rets)
        try:
            r = pair.run_new(f, rg, args, ov, ['FixLookoutSweepSpeed'], True)
        finally:
            emucheck_ret({k: None for k in rets})
        rot = wfloat(r, obj(0) + 0x44)
        lr = (wfloat(r, obj(0) + 0x48), wfloat(r, obj(0) + 0x4c))
        k = 0.017453292
        ok = returned(r) and (rot is None) == bool(mask & 1) and (lr == (None, None)) == bool(mask & 2)
        if not mask & 1:
            ok = ok and rot is not None and abs(rot - 0.5 * k) < 1e-7
        out.append(('set in radians already: %s (m_nRadMask %d): those are not converted again, the rest from degrees '
                    '(RotSpeed now %s, Left / Right %s)' % (what, mask, rot, lr), ok))
    return out


CASES.append({'name': 'WatchMan::Action', 'image': 'sh3controllers', 'ova': 0x10012a20,
              'sym': '?Action@WatchMan@@UAEXM@Z', 'ret': 'void', 'switches': ['FixLookoutSweepSpeed'],
              'entry': 'COL-85', 'off': lambda: [_watch(*s) for s in WATCH_CASES], 'on': _watch_on,
              'pops': {obj(3) + 0x800 + 16 * 2: 4},
              'own_reads': [(obj(0) + 0xad, obj(0) + 0xae)],     # (m_nRadMask: ours; set to the 7 it holds)
              'spec': 'a sector / speed set in radians by SetSector or StartRotate is not converted from degrees '
                      'again on the first frame (GAMEPLAY_FIXES.md FixLookoutSweepSpeed)'})


# --------------------------------------------------------------------------- SH3Collisions: CZoneState::FindLinkObject (FixZoneLinkRelink, COL-23)
AP_GET = 'imp:Kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'
AP_GET_CODE = bytes.fromhex('8b41288b00c3')     # sAutoPointer::Get: *(this + 0x28), as our build inlines it


def _zlink(linked, found, part=1):
    """this obj(0): m_pZone +0x10 = obj(1) (m_pLinkTo +0x14 = obj(2), ID[0] +0xc = 0x1234), m_pLinkObj +0x50 = obj(4)
    (an sAutoPointer: vtable obj(5), the deleting destructor slot 0; its target cell +0x28 = obj(10) holding the
    linked part obj(6) or 0); the part's parent +0x2c obj(7) (vtable obj(8): RemoveChild slot 12);
    FindSubObjectByInstance answers obj(9), obj(6) or 0."""
    import emucheck
    emucheck.INTRINSICS[AP_GET] = AP_GET_CODE
    emucheck.SILENT.add(AP_GET)
    ov = {obj(0) + 0x10: P(obj(1)), obj(0) + 0x50: P(obj(4) if linked else 0), obj(1) + 0x14: P(obj(2)),
          obj(2) + 0xc: P(0x1234), obj(4): P(obj(5)), obj(4) + 0x28: P(obj(10)), obj(10): P(obj(6) if part else 0),
          obj(6) + 0x2c: P(obj(7)), obj(7): P(obj(8))}
    ov.update(fake_vtable(obj(5), 4))
    ov.update(fake_vtable(obj(8), 16))
    return (regs(ecx=obj(0)), [obj(3)] + [0] * 11, ov,
            {'imp:Utils.dll!?FindSubObjectByInstance@utl@@YAPAUsObject@@PAU2@I@Z': {9: obj(9), 6: obj(6), 0: 0}[found],
             # (EngAlloc answers 0: the new sAutoPointer's vtable is each image's own address)
             'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': 0})


ZLINK_CASES = [(0, 9), (0, 0), (1, 9), (1, 6), (1, 0), (1, 9, 0)]


def _zlink_off(pair):
    # a local sAutoPointer's vtable (each image's own; 1.4b's is unnamed)
    name_func(pair, 0x1001a530, '??_SsAutoPointer@@6B@')
    return [_zlink(*s) for s in ZLINK_CASES]


def _zlink_on(pair, f):
    import emucheck
    out = []
    for linked, found, what, want_assign, want_remove in (
            (1, 9, 'the part found under the new root: re-linked to it', True, False),
            (1, 0, 'not found under the new root: the old link kept', False, False),
            (1, 6, 'found as the same object: unchanged', False, False)):
        rg, args, ov, rets = _zlink(linked, found)
        emucheck_ret(rets)
        try:
            r = pair.run_new(f, rg, args, ov, ['FixZoneLinkRelink'], True)
        finally:
            emucheck_ret({k: None for k in rets})
        names = [x for c in r['calls'] for x in c['callee']]
        assign = [c['args'][:1] for c in r['calls'] if any('Assign@sAutoPointer' in x for x in c['callee'])]
        removed = slot(obj(8), 12) in names
        out.append(('a second zone set-up with a linked part, %s; the part is not deleted (1.4b: RemoveChild)' % what,
                    returned(r) and not removed and bool(assign) == want_assign and
                    (not want_assign or assign[0] == [obj(9)])))
    emucheck.INTRINSICS.pop(AP_GET, None)
    emucheck.SILENT.discard(AP_GET)
    return out


CASES.append({'name': 'CZoneState::FindLinkObject', 'image': 'sh3collisions', 'ova': 0x10007430,
              'sym': '?FindLinkObject@CZoneState@@QAEXPAUsObject@@@Z', 'ret': 'void', 'switches': ['FixZoneLinkRelink'],
              'entry': 'COL-23', 'off': _zlink_off, 'on': _zlink_on,
              'pops': {obj(5) + 0x800: 4, obj(8) + 0x800 + 16 * 12: 12},
              'own_reads': [(0x100190c4, 0x100190c8)],     # (the original's IAT slot of sAutoPointer::Get; ours inlines it)
              'spec': 'a second zone set-up looks the linked part up again under the new root and keeps the link '
                      'when it is not found; the part is never deleted there (GAMEPLAY_FIXES.md FixZoneLinkRelink)'})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::PlayerAwardMedals (FixMedalExperienceSum, A3-G2-03)
MEDAL_RENOWN = (1000.0, 3000.0, 6000.0, 10000.0, 20000.0, 40000.0, 80000.0)   # m_medalRenown[7] at +0x1d98e4
MEDAL_REC = 0x5d0             # a career's patrol record (m_careers[c] at +0x1d9b28: m_experience +0x41c, m_medals +0x420)


def _medal(exps):
    """this obj(0): m_curCareer 0 (+0x1d9ce8), m_curPatrol len(exps) (+0x1d9b00); the career records at obj(4) with
    each patrol's m_experience (the running total at its end); the patrol statistics m_patrols[0] (+0x1d9944) at
    obj(1), zero (no other medal)."""
    this = obj(0)
    recs = bytearray(MEDAL_REC * len(exps))
    for i, e in enumerate(exps):
        recs[i * MEDAL_REC + 0x41c:i * MEDAL_REC + 0x420] = struct.pack('<f', e)
    ov = {this + 0x1d98e4: struct.pack('<7f', *MEDAL_RENOWN), this + 0x1d9944: P(obj(1)), this + 0x1d9b00: P(len(exps)),
          this + 0x1d9b28: P(obj(4)), this + 0x1d9ce8: P(0), obj(1): bytes(0x30000), obj(4): bytes(recs)}
    return regs(ecx=this), [0] * 12, ov


MEDAL_SETS = [(500.0,), (1000.0,), (999.0,), (500.0, 2000.0), (2000.0, 3500.0), (2000.0, 3500.0, 5000.0),
              (5000.0, 12000.0, 25000.0, 41000.0), (100.0, 200.0, 300.0, 400.0, 500.0), (0.0,), (80000.0,)]


def _medal_on(pair, f):
    out = []
    for exps in MEDAL_SETS:
        r = pair.run_new(f, *_medal(exps), switches=['FixMedalExperienceSum'], enabled=True)
        last = obj(4) + (len(exps) - 1) * MEDAL_REC + 0x420
        got = [wint(r, last + 4 * i) for i in range(7)]
        want = [4 + i if exps[-1] >= MEDAL_RENOWN[i] else -1 for i in range(7)]
        out.append(('patrol totals %s: the renown medals of the last patrol from its own total %g (1.4b: the sum %g) '
                    '= %s' % (list(exps), exps[-1], sum(exps), got), returned(r) and got == want))
    return out


CASES.append({'name': 'CGameInfo::PlayerAwardMedals', 'image': 'sh3exe', 'ova': 0x004e86a0,
              'sym': '?PlayerAwardMedals@CGameInfo@@QAEXXZ', 'ret': 'void', 'switches': ['FixMedalExperienceSum'],
              'entry': 'A3-G2-03', 'off': lambda: [_medal(s) for s in MEDAL_SETS], 'on': _medal_on,
              'spec': "the renown medals compare the last patrol's experience (already the career's running total) "
                      'with the thresholds, not the sum of all patrol totals (GAMEPLAY_FIXES.md FixMedalExperienceSum)'})


# --------------------------------------------------------------------------- sh3.exe: CMissionGenerator::IsNearShallows (FixMpGeneratorShallowTest, A3-G2-09)
# m_pTerrain (+0xb8) = obj(1), vtable obj(3); GetHeight (slot 1, thiscall (double x, double z)) is an intrinsic: deep
# water (-100 m), shallow (0 m) inside the case's box (x0, x1, z0, z1) at obj(5)
def _assemble_height():
    """x0 <= x <= x1 and z0 <= z <= z1 (the doubles at obj(5), the case's overlay): 0 m, else -100 m."""
    hdr, test, shallow = 5, 12, 5
    deep_at = hdr + 4 * test + shallow
    parts = [b'\xba' + P(obj(5))]                       # mov edx, obj(5)
    for k, (argoff, jcc) in enumerate(((4, 0x72), (4, 0x77), (12, 0x72), (12, 0x77))):
        end = hdr + (k + 1) * test
        parts.append(bytes([0xdd, 0x44, 0x24, argoff, 0xdc, 0x5a, 8 * k, 0xdf, 0xe0, 0x9e, jcc, deep_at - end]))
    parts.append(bytes.fromhex('d9eec21000'))                # fldz; ret 16
    parts.append(bytes.fromhex('680000c8c2d9042458c21000'))  # push -100.0; fld [esp]; pop eax; ret 16
    return b''.join(parts)


SHALLOW_SLOT = 'indirect:0x%08x' % (obj(3) + 0x800 + 16)


def _shallows(cx, cz, box=None):
    import emucheck
    emucheck.INTRINSICS[SHALLOW_SLOT] = _assemble_height()
    ov = {obj(0) + 0xb8: P(obj(1)), obj(1): P(obj(3)), obj(5): struct.pack('<4d', *(box or (1, 0, 1, 0)))}
    ov.update(fake_vtable(obj(3), 4))
    coords = [0x5264e4, 0] + list(struct.unpack('<4I', struct.pack('<2d', cx, cz))) + [0, 0]
    return regs(ecx=obj(0)), coords + [0] * 4, ov


SHALLOW_PTS = ((1000000.0, 5000000.0), (-3200.0, 6400000.0), (21595000.0, -10795000.0))
SHALLOW_SETS = [(x, z, b) for x, z in SHALLOW_PTS for b in (None, 'at', 'nw', 'se')]


def _shallow_box(x, z, b):
    return {None: None, 'at': (x - 300, x + 300, z - 300, z + 300), 'nw': (x - 9000, x - 8000, z + 12000, z + 13000),
            'se': (x + 5000, x + 6000, z - 6000, z - 5000)}[b]


def _shallows_off():
    return [_shallows(x, z, _shallow_box(x, z, b)) for x, z, b in SHALLOW_SETS]


def _shallows_on(pair, f):
    import emucheck
    out = []
    for x, z in SHALLOW_PTS[:2]:
        for b, want, what in (('at', 1, 'shallow water at the point itself'),
                              ('se', 1, 'shallow water 5-6 km south-east of the point'),
                              ('nw', 0, 'shallow water only 12-13 km north (outside the square)'),
                              (None, 0, 'deep water everywhere')):
            r = pair.run_new(f, *_shallows(x, z, _shallow_box(x, z, b)), switches=['FixMpGeneratorShallowTest'],
                             enabled=True)
            got = r['regs'].get('eax', 0) & 0xff if returned(r) else None
            out.append(('point (%g, %g), %s: near shallows = %s (the 20 km square centred on the point; 1.4b tests the '
                        'square north-west of the point)' % (x, z, what, got), got == want))
    emucheck.INTRINSICS.pop(SHALLOW_SLOT, None)
    return out


CASES.append({'name': 'CMissionGenerator::IsNearShallows', 'image': 'sh3exe', 'ova': 0x004bcbb0,
              'sym': '?IsNearShallows@CMissionGenerator@@QAE_NVCEarthCoords@@@Z', 'ret': 'bool',
              'switches': ['FixMpGeneratorShallowTest'], 'entry': 'A3-G2-09', 'off': _shallows_off, 'on': _shallows_on,
              'follow': [(0x004ab1e0, '?NormalizeCoords@CEarthCoords@@QAEXXZ'),
                         (0x004bc480, '?GetMapSquare@@YAXNNPAH000PAM1@Z')],
              'spec': 'the shallow-water test samples the 20 km square centred on the point '
                      '(GAMEPLAY_FIXES.md FixMpGeneratorShallowTest)'})


# --------------------------------------------------------------------------- sh3.exe: CContactsManager::UpdateContact (FixContactRangeNoise, A3-G2-16)
UC_NOISE = obj(3) + 0x120          # the contact's m_fNoise (the range error, a fraction of the range)


def _ucontact(noise, flags, samples=1):
    """manager obj(0) (zero; m_pTime +0x88 = obj(6)); the unit obj(1) (vtable obj(2): GetTypeID answers 0, not a
    3-D unit) is already in g_pContactList as the contact obj(3) (m_pUnit +0xf4, m_pSubObj +0xf8 set, m_bRemoved
    +0x110 0, m_fNoise +0x120, m_nSamples +0xf0, m_flags +0x100 0); a report at time 1000 of pos obj(4), dir obj(5);
    RandomFloat answers 0.08."""
    c = bytearray(0x140)
    c[0xf0:0xf4] = P(samples)
    c[0xf4:0xf8] = P(obj(1))
    c[0xf8:0xfc] = P(1)
    c[0x120:0x124] = struct.pack('<f', noise)
    ov = {obj(0): bytes(0x100), obj(0) + 0x88: P(obj(6)), obj(6): bytes(0x10), obj(1): P(obj(2)) + P(0),
          obj(3): bytes(c), obj(4): P(0x5264e4) + bytes(0x1c), obj(5): bytes(12)}
    ov.update(fake_vtable(obj(2), 4))
    args = [obj(1), 1000, obj(4), obj(5), f32_(90.0), f32_(5.0), flags, 1, 1, 1, 0, 0]
    data = [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(3)))]
    return regs(ecx=obj(0)), args, ov, {slot(obj(2), 0): 0}, data


UC_SETS = [(n, fl) for n in (0.0, 0.08, -0.05) for fl in (0x04, 0x08, 0x0c, 0x10, 0x20, 0x24, 0x40, 0x01, 0x05, 0)]


def _uc_names(pair):
    import emucheck
    name_func(pair, 0x00417ee0, '?RandomFloat@@YAMMM@Z')
    # RandomFloat answers 0.08 (a stub's float return is random): push 0.08f; fld [esp]; pop eax; ret
    emucheck.INTRINSICS['?RandomFloat@@YAMMM@Z'] = bytes.fromhex('680ad7a33dd9042458c3')


def _uc_off(pair=None):
    if pair is not None:
        _uc_names(pair)
    return [_ucontact(*s) for s in UC_SETS]


def _uc_on(pair, f):
    out = []
    _uc_names(pair)
    for noise, flags, want, what in ((0.08, 0x04, 0.08, 'a sonar report of a contact with a drawn error 0.08: kept'),
                                     (0.0, 0x04, 0.04, 'the first sonar report: drawn (0.08), halved once'),
                                     (0.0, 0x08, 0.08, 'the first other sensor report: drawn, not halved'),
                                     (0.04, 0x0c, 0.04, 'a sonar + other report with error 0.04: kept')):
        rg, args, ov, rets, data = _ucontact(noise, flags)
        pair.data = data
        emucheck_ret(rets)
        try:
            r = pair.run_new(f, rg, args, ov, ['FixContactRangeNoise'], True)
        finally:
            emucheck_ret({k: None for k in rets})
            pair.data = []
        got = wfloat(r, UC_NOISE)
        got = noise if got is None else got
        out.append(('%s (1.4b: halved again on every sonar report) -> %s' % (what, got),
                    returned(r) and abs(got - want) < 1e-7))
    import emucheck
    emucheck.INTRINSICS.pop('?RandomFloat@@YAMMM@Z', None)
    return out


CASES.append({'name': 'CContactsManager::UpdateContact', 'image': 'sh3exe', 'ova': 0x004b3710,
              'sym': '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z',
              'ret': 'ptr', 'switches': ['FixContactRangeNoise'], 'entry': 'A3-G2-16', 'off': _uc_off, 'on': _uc_on,
              'pops': {obj(2) + 0x800: 0, obj(2) + 0x810: 4},
              'spec': "a sonar report halves the contact's range error once, when it is drawn, not on every report "
                      '(GAMEPLAY_FIXES.md FixContactRangeNoise)'})


# --------------------------------------------------------------------------- sh3.exe: CRadioMessageList::Update (FixRadioQueueSkip, MIS-31)
RQ_MINUTES = 'imp:SimData.dll!?MinutesBetweenDates@@YAJJJJJ@Z'
RQ_ADDMIN = 'imp:SimData.dll!?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z'
RQ_RADIO_ON = '?AreRadioReportsOn@CRadioReports@@QAE_NXZ'
RQ_MEMMOVE = ('imp:MSVCR71.dll!memmove', 'imp:msvcr71.dll!memmove')
# AddMinutesToDateAndTime(date, time, minutes, &date, &time): the next play far in the future (no message due)
RQ_ADDMIN_CODE = bytes.fromhex('8b442410c700ffffff7f8b442414c70000000000c3')
# memmove(dst, src, n) for dst < src (erase moves the tail down): rep movsb
RQ_MEMMOVE_CODE = bytes.fromhex('56578b7c240c8b7424108b4c2414fcf3a48b44240c5f5ec3')


def _rq_names(pair):
    import emucheck
    name_func(pair, 0x00491980, RQ_RADIO_ON)
    emucheck.INTRINSICS[RQ_ADDMIN] = RQ_ADDMIN_CODE
    for k in RQ_MEMMOVE:
        emucheck.INTRINSICS[k] = RQ_MEMMOVE_CODE
        emucheck.SILENT.add(k)


def _rq(days, date=100, time=12):
    """this obj(0): m_msgs empty (size +0xc 0), m_nNext +0x14 0, m_played (data +0x1c = obj(1), size +0x20) holding
    the messages obj(2 + i) with m_nDay +0x1c = days[i], m_nHour 12 (a day before the date: expired, MinutesBetweenDates
    answers 100 > 5); radio reports off; Update(x, y, date, time)."""
    ov = {obj(0): bytes(0x28), obj(0) + 0x1c: P(obj(1)) + P(len(days)) + P(8),
          obj(1): b''.join(P(obj(2 + i)) for i in range(len(days))) + bytes(4 * (8 - len(days)))}
    for i, d in enumerate(days):
        m = bytearray(0x34)
        m[0x1c:0x20] = P(d)
        m[0x20:0x24] = P(12)
        m[0x2c:0x30] = P(1)
        ov[obj(2 + i)] = bytes(m)
    data = [(0x0055408c, '?g_pRadioReports@@3PAVCRadioReports@@A', P(obj(12)))]
    return regs(ecx=obj(0)), [0, 0, date, time] + [0] * 8, ov, {RQ_MINUTES: 100, RQ_RADIO_ON: 0}, data


RQ_SETS = [(99, 99, 100), (99, 100, 99), (99, 99, 99), (100, 100), (99,), (100, 99, 99, 100), (101, 99, 99)]


def _rq_off(pair):
    _rq_names(pair)
    return [_rq(s) for s in RQ_SETS]


def _rq_on(pair, f):
    out = []
    _rq_names(pair)
    for days in RQ_SETS:
        rg, args, ov, rets, data = _rq(days)
        pair.data = data
        emucheck_ret(rets)
        try:
            r = pair.run_new(f, rg, args, ov, ['FixRadioQueueSkip'], True)
        finally:
            emucheck_ret({k: None for k in rets})
            pair.data = []
        n = wint(r, obj(0) + 0x20)
        n = len(days) if n is None else n
        left = []
        for i in range(n):
            v = wint(r, obj(1) + 4 * i)
            left.append(obj(2 + i) if v is None else v & 0xffffffff)
        want = [obj(2 + i) for i, d in enumerate(days) if d >= 100]
        out.append(('played queue with message days %s on day 100: every expired one removed in one pass, %d left '
                    '(1.4b: the message after a removed one is skipped)' % (list(days), n),
                    returned(r) and left == want))
    return out


CASES.append({'name': 'CRadioMessageList::Update', 'image': 'sh3exe', 'ova': 0x004c8e10,
              'sym': '?Update@CRadioMessageList@@QAEXHHJJ@Z', 'ret': 'void', 'switches': ['FixRadioQueueSkip'],
              'entry': 'MIS-31', 'off': _rq_off, 'on': _rq_on,
              'spec': 'removing a message from the played queue checks the message moved into its place in the '
                      'same pass (GAMEPLAY_FIXES.md FixRadioQueueSkip)'})


# --------------------------------------------------------------------------- MissionEngine: CMissionEngine::EvolveObjects (FixTrafficSkipAfterRemoval, MIS-28)
EVOLVE_UNIT = '?EvolveUnit@CMissionEngine@@AAEXPAVCUnit@@N@Z'
# EvolveUnit(unit, double dt) as an intrinsic: counts the call in unit +8; a unit whose +0 is set removes itself from
# the mission's m_units (data +0x27b0, size +0x27b4), as DeleteUnit does at its last waypoint
EVOLVE_UNIT_CODE = bytes.fromhex(
    '8b442404' 'ff4008' '833800' '7436' '8b5108' '5657' '8bb2b0270000' '8bbab4270000' '31c9'
    '39f9' '7d1d' '39048e' '7403' '41' 'ebf4'
    '4f' '39f9' '7d0a' '8b448e04' '89048e' '41' 'ebf2'
    '89bab4270000' '5f5e' 'c20c00')


def _evo_names(pair):
    import emucheck
    name_func(pair, 0x10001460, EVOLVE_UNIT)
    name_func(pair, 0x10001a90, '?EvolveRandomGroup@CMissionEngine@@AAEXPAVCRandomUnitGroup@@N@Z')
    emucheck.INTRINSICS[EVOLVE_UNIT] = EVOLVE_UNIT_CODE
    emucheck.SILENT.add(EVOLVE_UNIT)


def _evo(removed):
    """engine obj(0): m_pMission +8 = obj(1) with m_units (+0x27b0 data obj(2), +0x27b4 size) = the units obj(3 + i)
    (+0 removes itself, +8 the evolve count); no groups or random groups; dt 1.0."""
    n = len(removed)
    ov = {obj(0) + 8: P(obj(1)), obj(1) + 0x27a0: bytes(0x30), obj(1) + 0x27b0: P(obj(2)) + P(n),
          obj(2): b''.join(P(obj(3 + i)) for i in range(n))}
    for i, rm in enumerate(removed):
        ov[obj(3 + i)] = P(rm) + P(0) + P(0)
    return regs(ecx=obj(0)), list(struct.unpack('<2I', struct.pack('<d', 1.0))) + [0] * 10, ov


EVO_SETS = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0), (0, 0, 1), (1, 1, 1), (0, 1, 1, 0), (1,)]


def _evo_off(pair):
    _evo_names(pair)
    return [_evo(s) for s in EVO_SETS]


def _evo_on(pair, f):
    out = []
    _evo_names(pair)
    for rm in EVO_SETS:
        r = pair.run_new(f, *_evo(rm), switches=['FixTrafficSkipAfterRemoval'], enabled=True)
        counts = [wint(r, obj(3 + i) + 8) for i in range(len(rm))]
        out.append(('units removing themselves %s: every unit evolved once in the step, %s (1.4b: the unit after a '
                    'removed one is skipped)' % (list(rm), counts), returned(r) and counts == [1] * len(rm)))
    import emucheck
    emucheck.INTRINSICS.pop(EVOLVE_UNIT, None)
    emucheck.SILENT.discard(EVOLVE_UNIT)
    return out


CASES.append({'name': 'CMissionEngine::EvolveObjects', 'image': 'missionengine', 'ova': 0x10001cf0,
              'sym': '?EvolveObjects@CMissionEngine@@AAEXN@Z', 'ret': 'void', 'switches': ['FixTrafficSkipAfterRemoval'],
              'entry': 'MIS-28', 'off': _evo_off, 'on': _evo_on,
              'spec': 'a unit removed by its own evolve step does not make the loop skip the next unit (the units '
                      'loop; the groups / random groups loops and DoInitialEvolve use the same step-back macro) '
                      '(GAMEPLAY_FIXES.md FixTrafficSkipAfterRemoval)'})


# --------------------------------------------------------------------------- SH3Controllers: Flag::Action (FixAllFlagModels, COL-75)
FLAG_GEOM = (0x1001f3bc, '?g_pFlagGeom@@3PAUsGeometry@@A')
FLAG_FRAME = (0x1001f120, '?g_nFlagFrame@@3IA')
FLAG_LINK = 'Link@sAutoList'


def _flag(root_b, listed, frame):
    """The flag controller obj(0) (next +4 0, pprev +8 = &obj->controllers, target +0x2c obj(1), m_pSea +0x40 0); the
    object obj(1): geometry +0x28 = obj(2) (its draw list +0xa0 built) over the root obj(3 + root_b) (source +0x98);
    g_pFlagGeom = the root obj(3) (A) with next +4 = obj(4) (B) when `listed`; the roots' vtable obj(5) (Action
    slot 9, UpdateDrawList slot 12), verticesChanged +0xa4 0; g_nFlagFrame `frame` (the current frame is the
    import's value)."""
    ov = {obj(0) + 4: P(0) + P(obj(1) + 0x24), obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: P(0),
          obj(1) + 0x28: P(obj(2)), obj(1) + 0xa0: P(0), obj(2) + 0x98: P(obj(3 + root_b)), obj(2) + 0xa0: P(1),
          obj(3): P(obj(5)) + P(obj(4) if listed else 0), obj(3) + 0x98: P(0), obj(3) + 0xa4: b'\x00',
          obj(4): P(obj(5)) + P(0), obj(4) + 0x98: P(0), obj(4) + 0xa4: b'\x00'}
    ov.update(fake_vtable(obj(5), 16))
    data = [(FLAG_GEOM[0], FLAG_GEOM[1], P(obj(3))), (FLAG_FRAME[0], FLAG_FRAME[1], P(frame))]
    return regs(ecx=obj(0)), [f32_(0.05)] + [0] * 11, ov, {}, data


FLAG_SETS = [(b, l, fr) for b in (0, 1) for l in (0, 1) for fr in (0x7fff1234, 0)]


def _flag_names(pair):
    for va, sym in (FLAG_GEOM, FLAG_FRAME):     # (the original's globals are unnamed: compared by our names)
        name_func(pair, va, sym)


def _flag_off(pair):
    _flag_names(pair)
    return [_flag(*s) for s in FLAG_SETS]


def _flag_on(pair, f):
    out = []
    _flag_names(pair)
    for b, listed, what, want_link in ((1, 0, 'a flag over a second model B (only A registered)', True),
                                       (1, 1, 'B already registered after A', False),
                                       (0, 0, 'a flag over the registered model A', False)):
        rg, args, ov, rets, data = _flag(b, listed, 0x7fff1234)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixAllFlagModels'], True)
        finally:
            pair.data = []
        links = [c.get('ecx') for c in r['calls'] if any(FLAG_LINK in x for x in c['callee'])]
        acts = [c for c in r['calls'] if slot(obj(5), 9) in c['callee']]
        out.append(('%s: its root %s registered in g_pFlagGeom (Link %s), every registered root stepped (%d Action '
                    'calls; 1.4b: only the first root)' % (what, 'is' if want_link else 'is not again', links, len(acts)),
                    returned(r) and (links == [obj(4)] if want_link else not links) and
                    len(acts) == (2 if listed else 1)))
    return out


# (our COL-75 category A part tests g_pFlagGeom before the frame: a read by our side only)
_flag_wrap, _flag_own = own_global_reads([FLAG_GEOM[1]], [(FLAG_GEOM[0], FLAG_GEOM[0] + 4)])
CASES.append({'name': 'Flag::Action', 'image': 'sh3controllers', 'ova': 0x10007a60,
              'sym': '?Action@Flag@@UAEXM@Z', 'ret': 'void', 'switches': ['FixAllFlagModels'],
              'entry': 'COL-75', 'off': _flag_wrap(_flag_off), 'on': _flag_on, 'own_reads': _flag_own,
              'pops': {obj(5) + 0x800 + 16 * 9: 4, obj(5) + 0x800 + 16 * 12: 12},
              'spec': "every flag's root geometry is registered and stepped once per frame, not only the first "
                      'model (GAMEPLAY_FIXES.md FixAllFlagModels)'})


# --------------------------------------------------------------------------- SH3Controllers: SearchLightEffect::Action (FixSearchlightFalloff, COL-95)
SPOT_GLOBALS = ((0x1001f62c, '?g_pSpotTexture@@3PAUsRefTarget@@A'), (0x1001f630, '?g_pHaloTexture@@3PAUsRefTarget@@A'))
SPOT_GETTEX = 'imp:Kernel.dll!?GetTexture@sTextureManager@@QAEPAUsTexture@@PAD@Z'
SPOT_ADDTEX = 'AddTexture@sTextureManager'


def _spot(rng, a, b, init=0):
    """The first frame (m_bInit +0x184 0) of a searchlight obj(0): Range +0x170, Atenuation A +0x174 / B +0x178,
    no sea (+0x168), target +0x2c obj(1); the shared spot / halo materials exist (g_pSpotTexture obj(2),
    g_pHaloTexture obj(3)); Tex.GetTexture finds no texture of the name."""
    ov = {obj(0): bytes(0x1a0), obj(0) + 0x170: struct.pack('<3f', rng, a, b), obj(0) + 0x184: bytes([init, 0]),
          obj(0) + 0x2c: P(obj(1)), obj(1): bytes(0x100), obj(2): bytes(0x40), obj(3): bytes(0x40),
          obj(6): bytes(0x200)}
    data = [(va, sym, P(obj(2 + i))) for i, (va, sym) in enumerate(SPOT_GLOBALS)]
    return regs(ecx=obj(0)), [f32_(0.05)] + [0] * 11, ov, {SPOT_GETTEX: 0}, data


SPOT_SETS = [(100.0, 1.0, 0.5), (100.0, 0.0, 0.5), (100.0, -1.0, 0.5), (50.0, 2.0, 0.01), (300.0, 0.5, 0.0),
             (100.0, 1.0, 0.5, 1)]


SPOT_ALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _spot_names(pair):
    """(the original's globals and sConicLight vtable are unnamed: compared by our names; EngAlloc answers the
    buffer obj(6) without a trace: its __LINE__ argument moved with the fix's code above Action)"""
    import emucheck
    for va, sym in SPOT_GLOBALS + ((0x10019858, '??_SsConicLight@@6B@'),):
        name_func(pair, va, sym)
    emucheck.INTRINSICS[SPOT_ALLOC] = b'\xb8' + P(obj(6)) + b'\xc3'
    emucheck.SILENT.add(SPOT_ALLOC)


def _spot_off(pair):
    _spot_names(pair)
    return [_spot(*s) for s in SPOT_SETS]


def _ramp(a, b, rng):
    k = b * rng
    out = []
    for i in range(128):
        v = struct.unpack('<f', struct.pack('<f', a / (i * k * 0.0078125 + a)))[0]
        v = min(v, 1.0)
        out.append(round(v * 255.0) & 0xff)
    return out


def _spot_on(pair, f):
    import emucheck
    out = []
    _spot_names(pair)
    emucheck.DEREF = 128
    try:
        for rng, a, b in ((100.0, 1.0, 0.5), (50.0, 2.0, 0.01), (100.0, -1.0, 0.5)):
            rg, args, ov, rets, data = _spot(rng, a, b)
            pair.data = data
            emucheck_ret(rets)
            try:
                r = pair.run_new(f, rg, args, ov, ['FixSearchlightFalloff'], True)
            finally:
                emucheck_ret({k: None for k in rets})
                pair.data = []
            aa = a if a > 0 else 1.0
            adds = [c for c in r['calls'] if any(SPOT_ADDTEX in x for x in c['callee'])]
            texels = list(adds[0].get('deref', {}).get(1, b''))[:128] if adds else []
            want = _ramp(aa, b, rng)
            mat = wint(r, obj(0) + 0x188)
            out.append(('a light with Range %g, A %g, B %g: its own spot material (m_pSpotMat %s), the falloff ramp '
                        'texture from its own A / B / Range (first texels %s; 1.4b: the first light\'s ramp for all)' % (
                            rng, a, b, None if mat is None else hex(mat & 0xffffffff), texels[:4]),
                        returned(r) and mat not in (None, 0) and len(adds) == 1 and
                        all(abs(x - y) <= 1 for x, y in zip(texels, want)) and len(texels) == 128))
    finally:
        emucheck.DEREF = 0
        emucheck.INTRINSICS.pop(SPOT_ALLOC, None)
        emucheck.SILENT.discard(SPOT_ALLOC)
    return out


CASES.append({'name': 'SearchLightEffect::Action', 'image': 'sh3controllers', 'ova': 0x1000dd40,
              'sym': '?Action@SearchLightEffect@@UAEXM@Z', 'ret': 'void', 'switches': ['FixSearchlightFalloff'],
              'entry': 'COL-95', 'off': _spot_off, 'on': _spot_on,
              'follow': [(None, '?AcquireSpotMaterial@@YAPAUsRefTarget@@MMM@Z')],
              'own_reads': [(obj(0) + 0x188, obj(0) + 0x18c)],      # (m_pSpotMat: ours)
              'spec': "each searchlight's spot uses a falloff ramp from its own Atenuation and Range (shared by "
                      'lights with the same B x Range / A) (GAMEPLAY_FIXES.md FixSearchlightFalloff)'})


# --------------------------------------------------------------------------- SH3Controllers: CSensorData copy / destructor (FixSensorStationCount, COL-60)
SENS_COUNTS = (0x1001f670, '?g_nSensors@@3PAHA')        # int g_nSensors[6]: the sensors of each type
SENS_VT = ((0x1001a010, '??_7?$TRuntime@VCSensorData@@$0?CANHLIHD@UsRenderController@@VCRuntimeProps@@@@6B@'),
           (0x1001a088, '??_7CSensorData@@6B@'))
SENS_COUNTED = 0xb0                                      # our m_nCounted (after m_fTarget +0xac)


def _sens_names(pair):
    for va, sym in (SENS_COUNTS,) + SENS_VT:
        name_func(pair, va, sym)


def _sens_copy(stype, ran, counts=(5, 5, 5, 5, 5, 5)):
    """new CSensorData(o): o = obj(1) (m_bFlag +0x44 = ran: Action has run and made m_nSensorType +0x48 the mask
    1 << type; no bearing / elevation sectors +0xa0 / +0xa8); this obj(0); g_nSensors = counts."""
    o = bytearray(0xb8)
    o[0x44] = ran
    o[0x48:0x4c] = P(stype)
    # (this +0xb0 = -1 in the input: our copy's m_nCounted = -1 then keeps the input byte, an own_reads write)
    ov = {obj(0): bytes(0xb0) + P(0xffffffff) + bytes(4), obj(1): bytes(o)}
    data = [(SENS_COUNTS[0], SENS_COUNTS[1], struct.pack('<6i', *counts))]
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {}, data


SENS_COPY_SETS = [(t, 0) for t in range(6)] + [(1 << t, 1) for t in range(6)]
SENS_COPY_OFF = [s for s in SENS_COPY_SETS if s[0] < 6]     # (1.4b counts the copied value: a mask >= 6 writes past)


def _sens_copy_off(pair):
    _sens_names(pair)
    return [_sens_copy(*s) for s in SENS_COPY_OFF]


def _sens_copy_on(pair, f):
    out = []
    _sens_names(pair)
    for stype, ran in SENS_COPY_SETS:
        rg, args, ov, rets, data = _sens_copy(stype, ran)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixSensorStationCount'], True)
        finally:
            pair.data = []
        t = stype if not ran else stype.bit_length() - 1
        a = ours(pair, SENS_COUNTS[1])[0]
        counts = [wint(r, a + 4 * i) for i in range(6)]
        counts = [5 if c is None else c for c in counts]
        want = [6 if i == t else 5 for i in range(6)]
        out.append(('a copy of a sensor of type %d (%s): g_nSensors[%d] counted, m_nCounted = %s (1.4b: the copied '
                    'value %d is the index)' % (t, 'its source has run: the mask %d' % stype if ran else 'raw type', t,
                                                wint(r, obj(0) + SENS_COUNTED), stype),
                    returned(r) and counts == want and wint(r, obj(0) + SENS_COUNTED) == t))
    return out


CASES.append({'name': 'CSensorData::CSensorData(CSensorData &)', 'image': 'sh3controllers', 'ova': 0x1000ff50,
              'sym': '??0CSensorData@@QAE@AAV0@@Z', 'ret': 'ptr', 'switches': ['FixSensorStationCount'],
              'entry': 'COL-60', 'off': _sens_copy_off, 'on': _sens_copy_on,
              'own_reads': [(obj(1) + 0x44, obj(1) + 0x45), (obj(0) + SENS_COUNTED, obj(0) + SENS_COUNTED + 4)],
              'spec': 'a sensor copy counts its raw type (the index SensorStation tests) and remembers it '
                      '(GAMEPLAY_FIXES.md FixSensorStationCount)'})


def _sens_dtor(stype, counted):
    ov = {obj(0): bytes(0xb8), obj(0) + 0x48: P(stype), obj(0) + SENS_COUNTED: P(counted)}
    data = [(SENS_COUNTS[0], SENS_COUNTS[1], struct.pack('<6i', 5, 5, 5, 5, 5, 5))]
    return regs(ecx=obj(0)), [0] * 12, ov, {}, data


SENS_DTOR_SETS = [(st, c) for st in (0, 1, 2, 3, 4, 8, 16, 32, 7) for c in (-1, 0, 2, 5)]


def _sens_dtor_off(pair):
    _sens_names(pair)
    return [_sens_dtor(*s) for s in SENS_DTOR_SETS]


def _sens_dtor_on(pair, f):
    out = []
    _sens_names(pair)
    for stype, counted in ((8, 3), (8, -1), (2, 2), (1, 5), (16, -1)):
        rg, args, ov, rets, data = _sens_dtor(stype, counted)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixSensorStationCount'], True)
        finally:
            pair.data = []
        a = ours(pair, SENS_COUNTS[1])[0]
        counts = [wint(r, a + 4 * i) for i in range(6)]
        counts = [5 if c is None else c for c in counts]
        want = [4 if i == counted else 5 for i in range(6)]
        out.append(('destroying a sensor with m_nSensorType %d that counted type %d: exactly that counter taken back '
                    '%s (1.4b: the index whose bit equals the type)' % (stype, counted, counts),
                    returned(r) and counts == want))
    return out


CASES.append({'name': 'CSensorData::~CSensorData', 'image': 'sh3controllers', 'ova': 0x100100d0,
              'sym': '??1CSensorData@@UAE@XZ', 'ret': 'void', 'switches': ['FixSensorStationCount'],
              'entry': 'COL-60', 'off': _sens_dtor_off, 'on': _sens_dtor_on,
              'own_reads': [(obj(0) + SENS_COUNTED, obj(0) + SENS_COUNTED + 4)],
              'spec': "a sensor's destructor takes back exactly the counter its construction counted "
                      '(GAMEPLAY_FIXES.md FixSensorStationCount)'})


# --------------------------------------------------------------------------- Utils: utl::IntersectSphereMesh (FixDegenerateCollisionFaces, GE-16)
ISM_GETDIST = '?GetDistance@utl@@YAMAAY02M00000PAUQuat@@@Z'
ISM_STATICS = [(0x1000fd58, 0x1000fd78, 'FIXB_S_X'), (0x1000ed58, 0x1000ed78, 'FIXB_S_Y'),
               (0x1000dd58, 0x1000dd78, 'FIXB_S_Z')]     # s_x / s_y / s_z[1024] (static, unnamed in both maps)
# (the second address, ours, is only a fallback: _ism_names takes it from our build's code, see our_code_statics)


def our_code_statics(pair, sym, kind, n=0x800):
    """Our function sym's unnamed statics, found in its code (a layout change of our build moves them):
    kind 'indexed' = the [disp + reg*scale] operands without a base register (static arrays), 'zeroed' = the
    destinations of `mov dword ptr [imm32], 0`, 'byteset' = of `mov byte ptr [imm32], imm8`; in code order, once each."""
    import capstone
    from capstone import x86 as CX
    va = pair.new.by_name[sym]
    b = pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + min(n, pair.new.extent(va) - va)]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(b, va):
        ops = i.operands
        if not ops or ops[0].type != CX.X86_OP_MEM:
            continue
        m, a = ops[0].mem, ops[0].mem.disp & 0xffffffff
        if kind == 'indexed':
            hit = m.base == 0 and m.index != 0 and pair.new.in_image(a)
        else:
            hit = (i.mnemonic == 'mov' and m.base == 0 and m.index == 0 and len(ops) == 2 and
                   ops[1].type == CX.X86_OP_IMM and ops[0].size == (4 if kind == 'zeroed' else 1) and
                   (kind != 'zeroed' or ops[1].imm == 0))
        if hit and a not in out:
            out.append(a)
    return out
ISM_VERTS = ((0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0))
ISM_FACES = {'good': ((0, 1, 2), (0, 0, 1, 0)), 'good2': ((1, 3, 2), (0, 0, 1, 0)),
             'line': ((0, 1, 1), (0, 0, 1, 0)),           # zero area (two corners the same)
             'noplane': ((0, 1, 2), (0, 0, 0, 0))}        # a zero plane


def _ism_names(pair):
    import emucheck
    ours_ = our_code_statics(pair, '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z', 'indexed')
    if len(ours_) >= 3:     # the loop writes s_x, s_y, s_z in that order (Utils/Geometry.cpp), as [i*4 + array - 4]
        ISM_STATICS[:] = [(ova, nva + 4, nm) for (ova, _, nm), nva in zip(ISM_STATICS, ours_)]   # (1.4b: fd54 -> fd58)
    for ova, nva, nm in ISM_STATICS:
        pair.orig.pe.add_name(ova, nm)
        pair.new.pe.add_name(nva, nm)
        pair.new.by_name[nm] = nva
    name_func(pair, 0x10004290, ISM_GETDIST)
    # GetDistance answers 0 (every face tested is the closest so far): fldz; ret
    emucheck.INTRINSICS[ISM_GETDIST] = bytes.fromhex('d9eec3')


def _ism(faces):
    """IntersectSphereMesh(geom obj(0), s obj(1) = (0.3, 0.3, 0.5, r 1), pt obj(2), n obj(3), dist obj(4) = 100):
    the geometry's numVertices +0x28 / numFaces +0x2c, vertices +0x38 = obj(5), faceIndices +0x40 = obj(6), faces
    (the planes) +0x44 = obj(7)."""
    g = bytearray(0x48)
    g[0x28:0x30] = P(len(ISM_VERTS)) + P(len(faces))
    g[0x38:0x3c] = P(obj(5))
    g[0x40:0x48] = P(obj(6)) + P(obj(7))
    ov = {obj(0): bytes(g), obj(1): struct.pack('<4f', 0.3, 0.3, 0.5, 1.0), obj(2): bytes(12), obj(3): bytes(12),
          obj(4): struct.pack('<f', 100.0), obj(5): b''.join(struct.pack('<3f', *v) for v in ISM_VERTS),
          obj(6): b''.join(struct.pack('<3i', *ISM_FACES[k][0]) for k in faces),
          obj(7): b''.join(struct.pack('<4f', *ISM_FACES[k][1]) for k in faces)}
    return regs(), [obj(0), obj(1), obj(2), obj(3), obj(4)] + [0] * 7, ov


ISM_SETS = [('good',), ('line',), ('noplane',), ('good', 'line'), ('line', 'good2', 'noplane'), ('good', 'good2')]


def _ism_off(pair):
    _ism_names(pair)
    return [_ism(s) for s in ISM_SETS]


def _ism_on(pair, f):
    import emucheck
    out = []
    _ism_names(pair)
    for faces in ISM_SETS:
        r = pair.run_new(f, *_ism(faces), switches=['FixDegenerateCollisionFaces'], enabled=True)
        n = sum(1 for c in r['calls'] if ISM_GETDIST in c['callee'])
        good = sum(1 for k in faces if k.startswith('good'))
        hit = r['regs'].get('eax', 0) & 0xff if returned(r) else None
        out.append(('faces %s: the zero-area / zero-plane ones skipped, %d measured, hit = %s (1.4b: every face '
                    'measured, a degenerate one a hit with a zero normal)' % (list(faces), n, hit),
                    returned(r) and n == good and hit == (1 if good else 0)))
    emucheck.INTRINSICS.pop(ISM_GETDIST, None)
    return out


CASES.append({'name': 'utl::IntersectSphereMesh', 'image': 'utils', 'ova': 0x100051a0,
              'sym': '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z', 'ret': 'bool',
              'switches': ['FixDegenerateCollisionFaces'], 'entry': 'GE-16', 'off': _ism_off, 'on': _ism_on,
              'follow': [(0x10003ee0, '?FaceOutside@@YA_NPAUsGeometry@@PAMHM@Z')],
              'spec': 'a collision face with zero area or a zero plane is skipped by the sphere test '
                      '(GAMEPLAY_FIXES.md FixDegenerateCollisionFaces)'})


# --------------------------------------------------------------------------- Utils: CBSphereFinder::Message (FixOrbitCameraCentre, GE-17)
BSF_INVT = 'imp:Kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z'
BSF_NORM = 'imp:Kernel.dll!?Normalize@@YAMAAY02M0@Z'
# Normalize(dir, v): returns |v|, dir = v / |v| (x87)
BSF_NORM_CODE = bytes.fromhex('8b442408' 'd900d8c8' 'd94004d8c8dec1' 'd94008d8c8dec1' 'd9fa' '8b4c2404'
                              'd900d8f1d919' 'd94004d8f1d95904' 'd94008d8f1d95908' 'c3')


def _bsf_setup():
    import emucheck
    emucheck.INTRINSICS[BSF_INVT] = COPY3        # the root at the origin, unrotated: root space = world space
    emucheck.INTRINSICS[BSF_NORM] = BSF_NORM_CODE


def _bsf(c, r, sph, t):
    """finder obj(0) (m_pRoot +4 = obj(1), the running sphere m_c +8 = c, m_r +0x14 = r); Message(0, obj(2), 0):
    the sub-object obj(2) (geometry +0x28 = obj(3) with numFaces +0x2c 1 and the sphere +0x88 = sph; visible
    +0xaf; world +0x6c unrotated, translated by t)."""
    _bsf_setup()
    world = struct.pack('<9f', 1, 0, 0, 0, 1, 0, 0, 0, 1) + struct.pack('<3f', *t)
    ov = {obj(0) + 4: P(obj(1)) + struct.pack('<4f', *c, r), obj(1) + 0x6c: struct.pack('<12f', *([0.0] * 12)),
          obj(2) + 0x28: P(obj(3)), obj(2) + 0x6c: world, obj(2) + 0xaf: b'\x01',
          obj(3) + 0x2c: P(1), obj(3) + 0x88: struct.pack('<4f', *sph)}
    return regs(ecx=obj(0)), [0, obj(2), 0] + [0] * 9, ov


BSF_SETS = [((0, 0, 0), 0.5, (10, 0, 0, 200), (100, 0, 0)), ((0, 0, 0), 0.5, (1, 2, 3, 50), (0, 0, 0)),
            ((5, 0, 0), 1.0, (0, 0, 0, 40), (0, 30, 0)), ((0, 0, 0), 0.5, (10, 0, 0, 20), (100, 0, 0)), ((0, 0, 0), 40.0, (1, 0, 0, 2), (3, 0, 0)),
            ((0, 0, 0), 2.0, (0, 0, 0, 3), (10, 0, 0))]


def _bsf_on(pair, f):
    import emucheck
    out = []
    for c, r, sph, t in BSF_SETS[:3]:
        rr = pair.run_new(f, *_bsf(c, r, sph, t), switches=['FixOrbitCameraCentre'], enabled=True)
        got = tuple(wfloat(rr, obj(0) + 8 + 4 * k) for k in range(4))
        want = (sph[0] + t[0], sph[1] + t[1], sph[2] + t[2], float(sph[3]))
        out.append(('a sub-object sphere %s (its object at %s) containing the running sphere %s r %g: the sphere '
                    'becomes it in the root\'s space %s (1.4b: copied as stored, in the sub-object\'s frame)' % (
                        sph, t, c, r, got), returned(rr) and all(
                            g is not None and abs(g - w) < 1e-4 for g, w in zip(got, want))))
    for k in (BSF_INVT, BSF_NORM):
        emucheck.INTRINSICS.pop(k, None)
    return out


CASES.append({'name': 'CBSphereFinder::Message', 'image': 'utils', 'ova': 0x10005340,
              'sym': '?Message@CBSphereFinder@@UAEHHII@Z', 'ret': 'int', 'switches': ['FixOrbitCameraCentre'],
              'entry': 'GE-17', 'off': lambda: [_bsf(*s) for s in BSF_SETS], 'on': _bsf_on,
              'follow': [(0x10002a30, '?TransformPoint@@YAXPAMPAUTransform3D@@0@Z')],
              'spec': "the merged bounding sphere takes a containing sub-object's sphere at its centre in the "
                      "root's space (GAMEPLAY_FIXES.md FixOrbitCameraCentre)"})


# --------------------------------------------------------------------------- sh3.exe: CFontBase::ComputeLines (FixLongOneLineText, SIM-221)
def _font1(text, flags=0x20):
    """a loaded font obj(0) (m_loaded +0x384, m_lineCount +0x13a0, m_lineEnds +0x3a0); ComputeLines(0, 0, 100, 20,
    text obj(1), flags, 1, 1): FONT_ONELINE (0x20) gives one line ending at the text's last visible character."""
    ov = {obj(0) + 0x384: b'\x01', obj(0) + 0x3a0: bytes(8), obj(0) + 0x13a0: P(0), obj(1): text + b'\x00'}
    return regs(ecx=obj(0)), [f32_(0), f32_(0), f32_(100.0), f32_(20.0), obj(1), flags, f32_(1.0), f32_(1.0),
                              0, 0, 0, 0], ov


FONT1_TEXTS = [b'A', b'Hello', b'x' * 100, b'x' * 127, b'x' * 128, b'x' * 200, b'x' * 255, b'x' * 256, b'x' * 300,
               b'ab cd']


def _font1_on(pair, f):
    out = []
    for n in (127, 128, 200, 300):
        r = pair.run_new(f, *_font1(b'y' * n), switches=['FixLongOneLineText'], enabled=True)
        e = wint(r, obj(0) + 0x3a0)
        out.append(('a one-line text of %d characters: its line ends at index %s = %d - 1 (1.4b: the length as a '
                    'signed char, negative from 128 on)' % (n, e, n), returned(r) and e == n - 1))
    return out


CASES.append({'name': 'CFontBase::ComputeLines', 'image': 'sh3exe', 'ova': 0x0050e280,
              'sym': '?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z', 'ret': 'int', 'switches': ['FixLongOneLineText'],
              'entry': 'SIM-221', 'off': lambda: [_font1(t) for t in FONT1_TEXTS], 'on': _font1_on,
              'follow': [(0x0050d960, '?GetLength@CTextCursor@@QAEDXZ'), (None, '?VisibleLength@@YAHPBD@Z')],
              'spec': 'a FONT_ONELINE text of 128 or more characters ends its line at its last character '
                      '(the one-line part of GAMEPLAY_FIXES.md FixLongOneLineText)'})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::PoolPageUp (FixPoolListBounds, SH3A-47)
POOL_DATA = ((0x0056f320, '?g_CrewPools@@3PAUCCrewPool@@A'), (0x005fd918, '?g_CrewPoolSel@@3HA'))
POOL_ICON = lambda i: obj(0x10 + i)     # noqa: E731  m_pPoolOfficerIcons[32] at +0x614
POOL_BADGE = lambda i: obj(0x40 + i)    # noqa: E731  m_pPoolEntryMarks[12] (grade badges) at +0x694, right after the icons
POOL_VT, POOL_TXT_VT = obj(0x70), obj(0x71)


def _pool(scroll, n):
    """page obj(0): slider +0x730 = obj(1) (m_value +0x100 0 < m_max +0x104 5), page up / down +0x734 / +0x738 =
    obj(2); m_nPoolScroll[0] +0x1330 = scroll + 1 (the call scrolls up by one); the officer icons obj(0x10..0x2f),
    badges obj(0x40..0x4b), crew icons +0x95c obj(0x50..), row names +0x5e0 / text items +0x5ec obj(0x60..) (their
    SetTextID sub-object +0x3c, vtable obj(0x71)); icon positions m_fPoolIconX / Y +0x754 / +0x7d4; the pool 0 with n
    officers (grade 7).  PoolPageUp(n, 0, 0)."""
    this = obj(0)
    ov = {this + 0x5e0: b''.join(P(obj(0x60 + i)) for i in range(3)) + b''.join(P(obj(0x63 + i)) for i in range(3)),
          this + 0x614: b''.join(P(POOL_ICON(i)) for i in range(32)) + b''.join(P(POOL_BADGE(i)) for i in range(12)),
          this + 0x730: P(obj(1)) + P(obj(2)) + P(obj(2)),
          this + 0x754: struct.pack('<12f', *[10.0 * i for i in range(12)]) + bytes(0x50) +
          struct.pack('<12f', *[5.0 * i for i in range(12)]),
          this + 0x95c: b''.join(P(obj(0x50 + i)) for i in range(12)), this + 0x1330: P(scroll + 1) + bytes(8),
          obj(1) + 0x100: P(0) + P(5)}
    for o in [POOL_ICON(i) for i in range(32)] + [POOL_BADGE(i) for i in range(12)] + [obj(0x50 + i) for i in range(12)]:
        ov[o] = P(POOL_VT)
    for i in range(6):
        ov[obj(0x60 + i) + 0x3c] = P(POOL_TXT_VT)
    ov.update(fake_vtable(POOL_VT, 16))
    ov.update(fake_vtable(POOL_TXT_VT, 4))
    pool = bytearray(0x6bd0)
    for k in range(32):
        pool[k * 0xe4 + 0x54:k * 0xe4 + 0x58] = P(7)
    data = [(POOL_DATA[0][0], POOL_DATA[0][1], bytes(pool)), (POOL_DATA[1][0], POOL_DATA[1][1], P(0))]
    return regs(ecx=this), [n, 0, 0] + [0] * 9, ov, {}, data


POOL_SETS = [(0, 12), (3, 20), (9, 32), (15, 32), (20, 32)]       # (scroll + 12 <= 32: the icons only)
POOL_TEETH = [(21, 32), (25, 32), (28, 32)]                       # (1.4b: icon indices 32.. are the badges)


def _pool_on(pair, f):
    out = []
    for scroll, n in POOL_SETS[-1:] + POOL_TEETH:
        rg, args, ov, rets, data = _pool(scroll, n)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixPoolListBounds'], True)
        finally:
            pair.data = []
        moved = [c.get('ecx') for c in r['calls'] if slot(POOL_VT, 14) in c['callee']]
        badge_moved = [m for m in moved if m in [POOL_BADGE(i) for i in range(12)]]
        hidden = [i for i in range(12) if scroll + i >= 32]
        st = [wint(r, POOL_BADGE(i) + 0x8c) for i in hidden]
        out.append(('the pool list scrolled to %d: icon indices 32.. are not touched; badges %s hidden (state %s), '
                    'no badge moved as an icon (%d MoveTo calls on badges; 1.4b: m_pPoolOfficerIcons[32..] '
                    'is m_pPoolEntryMarks[])' % (scroll, hidden, st, len(badge_moved)),
                    returned(r) and not badge_moved and all(s == 0 for s in st) and len(moved) == 12 - len(hidden)))
    return out


CASES.append({'name': 'CPageBarracks::PoolPageUp', 'image': 'sh3exe', 'ova': 0x00426e20,
              'sym': '?PoolPageUp@CPageBarracks@@QAEXHHH@Z', 'ret': 'void', 'switches': ['FixPoolListBounds'],
              'entry': 'SH3A-47', 'off': lambda: [_pool(*s) for s in POOL_SETS],
              'teeth_cases': lambda: [_pool(*s) for s in POOL_TEETH], 'on': _pool_on,
              'pops': {POOL_VT + 0x800 + 16 * 14: 20, POOL_TXT_VT + 0x800 + 16 * 2: 4},
              'spec': 'the pool list shows icons 0..31 only: a row past them hides its grade badge '
                      '(GAMEPLAY_FIXES.md FixPoolListBounds)'})


# --------------------------------------------------------------------------- EnvSim (CP plugin code): [Stiebler] FixFoggyStormsMonthWrap / FixFoggyStormsRainTime (COL-29)
# On-only cases ('ova': None, run_t7_fixb.run_case): Stiebler's weather rules are our community-patch code (the GWX
# EnvSim.act caves re-implemented), with no 1.4b function; the option off is Stiebler's packed stamp, on the fix.
CPENV_GATE = '?g_cpEnvSim@@3UCPEnvSimGate@@A'          # +8 foggyStormsMonthWrap, +9 foggyStormsRainTime, +4 options
CPENV_STATE = '?g_cpStiebler@@3UCPStieblerState@@A'    # count, -, now +8, rainStart +0xc, prevFog +0x10, unused +0x14
CPENV_FOLLOW = [(None, '?WeatherStamp@@YAHPAVSEnvMgr@@@Z'), (None, '?GameHourStamp@@YAHPAVSEnvMgr@@@Z'),
                (None, '?GameHourCount@@YAHPAVSEnvMgr@@@Z')]


def _cpenv(pair, month_wrap, rain_time, date, state, opts, mgr_extra=None):
    """the manager obj(0) (m_pRoot +0x394 = obj(1): the game time SYSTEMTIME at +0x82c = date (y, m, d, h)); the
    gate g_cpEnvSim (foggyStorms, options obj(2): RainFogHours +0x50, ResetWind +0x54)
    and Stiebler's state (count, unused, now, rainStart, prevFog, unused)."""
    y, m, d, h = date
    gate = bytearray(0x18)
    gate[3] = 1
    gate[4:8] = P(obj(2))
    gate[8], gate[9] = month_wrap, rain_time
    st = struct.pack('<4iB3xi', *state)
    o = bytearray(0x60)
    for off, v in opts.items():
        o[off:off + 4] = struct.pack('<f', v) if isinstance(v, float) else P(v)
    ov = {obj(0) + 0x394: P(obj(1)), obj(1) + 0x82c: struct.pack('<8H', y, m, 0, d, h, 0, 0, 0), obj(2): bytes(o)}
    ov.update(mgr_extra or {})
    pair.data = [(None, CPENV_GATE, bytes(gate)), (None, CPENV_STATE, st)]
    return ov


def _hours(y, m, d, h):
    # real game hours, as GameHourCount
    if m <= 2:
        y -= 1
    mp = m - 3 if m > 2 else m + 9
    return (y * 365 + y // 4 - y // 100 + y // 400 + (153 * mp + 2) // 5 + d - 1) * 24 + h


def _packed(y, m, d, h):
    return ((y - 1938) & 0xff) << 24 | (m & 0xff) << 16 | (d * 24 + h) & 0xffff


def _wrap72_on(pair, f):
    out = []
    # a wind target of 20 above the maximum 15, rain fog that began at `start`: within FoggyStormsRainFogHours (72) the
    # storm goes on (it wraps to the excess, 5); older, it is reset to FoggyStormsResetWind (3.0)
    for start, now, what in (((1942, 1, 31, 20), (1942, 2, 1, 10), '14 hours later, across the month end'),
                             ((1942, 12, 31, 20), (1943, 1, 1, 2), '6 hours later, across the year end'),
                             ((1942, 3, 10, 0), (1942, 3, 12, 0), '48 hours later, inside a month')):
        for wrap in (0, 1):
            stamp = _hours if wrap else _packed
            extra = {obj(0) + 0x2bc: b'\x01', obj(0) + 0x3d4: struct.pack('<f', 20.0),
                     obj(0) + 0x3dc: struct.pack('<2f', 1.0, 15.0)}
            ov = _cpenv(pair, wrap, 0, now, (0, 2, 0, stamp(*start), 1, 0), {0x50: 72, 0x54: 3.0}, extra)
            try:
                r = pair.run_new(f, regs(), [obj(0)] + [0] * 11, ov)
            finally:
                pair.data = []
            got = wfloat(r, obj(0) + 0x3d4) if returned(r) else None
            inside = start[1] == now[1]
            want = 5.0 if (wrap or inside) else 3.0     # (packed: a new month / year is a jump of 2^16 / 2^24)
            out.append(('FixFoggyStormsMonthWrap=%d, rain fog from %s, a storm at %s (%s): wind target %s (%s)' % (
                wrap, start, now, what, got, 'real hours: within 72 h, the storm goes on' if wrap else
                "Stiebler's packed stamp: a new month counts as old, reset" if not inside else 'within 72 h'),
                got == want))
    return out


CASES.append({'name': 'CPEnvSim_StieblerWind (72 h window)', 'image': 'envsim', 'ova': None,
              'sym': '?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z', 'ret': 'void',
              'switches': ['FixFoggyStormsMonthWrap'], 'entry': 'COL-29', 'on': _wrap72_on, 'follow': CPENV_FOLLOW,
              'spec': "the weather stamps of Stiebler's rules count real game hours, so the 72-hour test also works "
                      'across a month or year end (GAMEPLAY_FIXES.md FixFoggyStormsMonthWrap)'})


def _rainfog_on(pair, f):
    out = []
    now = (1942, 3, 10, 12)
    stale = _packed(1942, 3, 7, 6)          # d.now: the stamp of the last over-maximum check, three days old
    for rain, wrap in ((0, 0), (1, 0), (1, 1), (0, 1)):
        # wind 5 <= max 10: no wrap test (d.now stays as it was); the fog target is rain fog (3), last period's not
        extra = {obj(0) + 0x2bc: b'\x03', obj(0) + 0x3d4: struct.pack('<f', 5.0),
                 obj(0) + 0x3dc: struct.pack('<2f', 1.0, 10.0)}
        stale_now = _hours(1942, 3, 7, 6) if wrap else stale
        ov = _cpenv(pair, wrap, rain, now, (0, 2, stale_now, 0, 0, 0), {0x50: 72, 0x54: 3.0}, extra)
        a = ours(pair, CPENV_STATE)[0]
        try:
            r = pair.run_new(f, regs(), [obj(0)] + [0] * 11, ov)
        finally:
            pair.data = []
        got = wint(r, a + 0xc)
        want = ((_hours if wrap else _packed)(*now)) if rain else stale_now
        out.append(('FixFoggyStormsRainTime=%d (MonthWrap %d): rain fog begins at %s: its start stamp = %s (%s)' % (
            rain, wrap, now, got, 'the current game time' if rain else
            "Stiebler's: the stamp of the last over-maximum check, 3 days old"), returned(r) and got == want))
    return out


CASES.append({'name': 'CPEnvSim_StieblerWind', 'image': 'envsim', 'ova': None,
              'sym': '?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z', 'ret': 'void',
              'switches': ['FixFoggyStormsRainTime'], 'entry': 'COL-29', 'on': _rainfog_on, 'follow': CPENV_FOLLOW,
              'spec': "a rain fog's 72-hour window starts at the game time it begins (GAMEPLAY_FIXES.md "
                      'FixFoggyStormsRainTime)'})


# --------------------------------------------------------------------------- SH3Sound (CP plugin code): [Stiebler] FixSpeechVoicePrefix (KRN-61)
SND_SMOKE = '??_C@_0BD@JGKGPGHK@WaO_K_SmokeHorizon?$AA@'


def _speech_on(pair, f):
    out = []
    smoke = ours(pair, SND_SMOKE)[0]
    for name, fix, want_sub in ((b'4\\WaO_K_Ship_spotted', 0, True), (b'4\\WaO_K_Ship_spotted', 1, True),
                                (b'12\\WaO_K_Ship_spotted', 0, False), (b'12\\WaO_K_Ship_spotted', 1, True),
                                (b'100\\WaO_K_Ship_spotted', 1, True), (b'12\\SoM_K_Ship_spotted', 1, False),
                                (b'12\\WaO', 1, False)):
        # a smoke report pending (the live block obj(1) +0x1002); Speak's file name obj(2)
        pair.data = [(None, '?g_cpSndFixVoice@@3EA', bytes([fix])), (None, '?g_cpSndRepeat@@3EA', b'\x00'),
                     (None, '?g_cpSndLive@@3PAXA', P(obj(1)))]
        ov = {obj(1) + 0x1000: bytes(0x100), obj(1) + 0x1002: b'\x01', obj(2): name + b'\x00'}
        try:
            r = pair.run_new(f, regs(), [obj(2)] + [0] * 11, ov, enabled=True)
        finally:
            pair.data = []
        got = r['regs'].get('eax') if returned(r) else None
        sub = got == smoke
        out.append(('FixSpeechVoicePrefix=%d, smoke report pending, Speak(%s): %s (%s)' % (
            fix, name.decode(), 'WaO_K_SmokeHorizon' if sub else 'as requested' if got == obj(2) else hex(got or 0),
            'the role after the first backslash' if fix else "Stiebler's: the role at file[2], a one-digit voice"),
            sub == want_sub and (sub or got == obj(2))))
    return out


CASES.append({'name': 'CPSnd_SpeechName', 'image': 'sh3sound', 'ova': None, 'sym': '?CPSnd_SpeechName@@YAPADPAD@Z',
              'ret': 'ptr', 'switches': ['FixSpeechVoicePrefix'], 'entry': 'KRN-61', 'on': _speech_on,
              'spec': "Stiebler's speech substitutions also match a crew voice folder of two or three digits "
                      '(GAMEPLAY_FIXES.md FixSpeechVoicePrefix)'})


# --------------------------------------------------------------------------- SH3Sim: obj_Hydro::Init (FixSinglePointBuoyancy, SIM-14)
HY_NAMES = ((0x10031270, '?Init@CSimUnit@@UAEHXZ'), (0x10004420, '?Find@SSimFound@@QAEXPAUsRefTarget@@@Z'),
            (0x100304f0, '?SetState@CSimUnitBase@@UAEXPAMAAUSSimMat3@@_N2@Z'),
            (0x100312f0, '?SetBox@CSimUnit@@QAEXPAM@Z'),
            (0x10002610, '?HydroFind@@YAPAUsRuntimeInstance@@PAUsObject@@I@Z'),
            (0x10002120, '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z'))
HY_DRAUGHT0 = 0x1cc      # m_Points[0].m_fDraught (m_vPos +0x1d0, m_fShare +0x1dc)


def _hy_names(pair):
    for va, sym in HY_NAMES:
        name_func(pair, va, sym)


def _hydro(npts, draught1, gch=2.0):
    """obj_Hydro obj(0) (vtable obj(9)): target +0x2c obj(1) (geometry +0x28 obj(2): bbox -5..5 x -1..3 x -40..40),
    the game record +0x130 obj(3), +0x48 obj(4) (no value sources); m_fGCHeight +0x180, m_fFrRatio, the surfaced /
    submerged coefficients (draught m_Coef[1] +0x1ac = draught1), m_nPoints +0x294; CSimUnit::Init answers 0, the
    flooding parts' value sources none (HydroFind, run for real, finds none)."""
    this = bytearray(0x2c0)
    this[0:4] = P(obj(9))
    this[0x2c:0x30] = P(obj(1))
    this[0x48:0x4c] = P(obj(4))
    this[0x130:0x134] = P(obj(3))
    this[0x180:0x184] = struct.pack('<f', gch)
    this[0x18c:0x190] = struct.pack('<f', 0.5)          # (m_fFrRatio region; read as a float only)
    this[0x194:0x198] = struct.pack('<f', 1000.0)       # m_Coef[0].m_fDisplacement
    this[0x198:0x19c] = struct.pack('<f', 4.0)          # m_Coef[0].m_fDraught
    this[0x1ac:0x1b0] = struct.pack('<f', draught1)     # m_Coef[1].m_fDraught
    this[0x294:0x298] = P(npts)
    ov = {obj(0): bytes(this), obj(1): bytes(0x28) + P(obj(2)) + bytes(0xd4), obj(1) + 0x38: struct.pack('<12f', 1, 0, 0, 0, 1, 0, 0, 0, 1,
                                                                                         0, 0, 0),
          obj(2) + 0x70: struct.pack('<6f', -5, -1, -40, 5, 3, 40), obj(3): bytes(0x100), obj(4): bytes(0x100)}
    ov.update(fake_vtable(obj(9), 40))
    return regs(ecx=obj(0)), [0] * 12, ov, {'?Init@CSimUnit@@UAEHXZ': 0}


HY_SETS = [(1, 8.0), (1, 12.0), (1, 0.0), (2, 8.0), (4, 10.0), (3, 6.0)]


def _hy_off(pair):
    _hy_names(pair)
    return [_hydro(*s) for s in HY_SETS]


def _hy_on(pair, f):
    out = []
    _hy_names(pair)
    for draught in (8.0, 12.0):
        rg, args, ov, rets = _hydro(1, draught)
        emucheck_ret(rets)
        try:
            r = pair.run_new(f, rg, args, ov, ['FixSinglePointBuoyancy'], True)
        finally:
            emucheck_ret({k: None for k in rets})
        d = wfloat(r, obj(0) + HY_DRAUGHT0)
        out.append(('one hydro point, submerged draught %g: the point\'s draught = %s (the n > 1 branch\'s value; '
                    '1.4b leaves the memset 0)' % (draught, d), returned(r) and d == draught))
    return out


CASES.append({'name': 'obj_Hydro::Init', 'image': 'sh3sim', 'ova': 0x100051e0, 'sym': '?Init@obj_Hydro@@UAEHXZ',
              'ret': 'int', 'switches': ['FixSinglePointBuoyancy'], 'entry': 'SIM-14', 'off': _hy_off, 'on': _hy_on,
              'pops': {obj(9) + 0x800 + 16 * 36: 4},
              'follow': [(0x10002610, '?HydroFind@@YAPAUsRuntimeInstance@@PAUsObject@@I@Z')],
              'own_reads': [(obj(4) + 0x20, obj(4) + 0x24)],      # (the original inlines HydroFind's first look)
              'spec': "a unit with one hydro point gets that point's submerged draught, so its buoyancy blends "
                      'between the surfaced and the submerged draught (GAMEPLAY_FIXES.md FixSinglePointBuoyancy)'})


# --------------------------------------------------------------------------- SH3Sim: amun_Torpedo::Update (FixDudEffectRepeat, SIM-113)
# A running torpedo (master copy, 5 units deep, below the water so no GetHeight) whose traced ray hits a hull every
# sub-step (RayCollide, slot 14 of the collision manager obj(3), answers the hit obj(4): body obj(5), normal across
# the run so the bounce is soft and no dud is forced); the dud effect obj(6) is cloned (its slot 5) for each spawn.
TP_RAY = 'indirect:0x%08x' % (obj(10) + 0x800 + 16 * 14)
TP_CLONE = 'indirect:0x%08x' % (obj(11) + 0x800 + 16 * 5)


def _torp(dt, dud=True, speed=1.0):
    import emucheck
    emucheck.INTRINSICS[TP_RAY] = b'\xb8' + P(obj(4)) + b'\xc2\x10\x00'       # mov eax, hit; ret 16
    emucheck.INTRINSICS[TP_CLONE] = b'\xb8' + P(obj(7)) + b'\xc3'              # mov eax, clone; ret
    t = bytearray(0x140)
    t[0:4] = P(obj(9))
    t[0x2c:0x30] = P(obj(1))
    t[0x48:0x4c] = P(obj(2))
    t[0x50] = 1                                                     # m_bMaster
    t[0xbc:0xc4] = struct.pack('<2f', 0.5, 0.35)                   # depth, max dive angle
    t[0xd4:0xd8] = P(obj(6) if dud else 0)                         # m_pDud
    t[0xec:0xf8] = struct.pack('<3f', 9.5, 2.35, 0.0)              # turn radius, max turn, gyro
    t[0xfc:0x108] = struct.pack('<3f', speed, 1000.0, 0.0)         # set speed, range, run
    t[0x110:0x120] = struct.pack('<4f', 0.1, 0.0, 0.0, speed)      # turn rate, local velocity
    o = bytearray(0xa0)
    o[0x28:0x2c] = P(obj(8))
    o[0x38:0x68] = struct.pack('<12f', 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, -5.0, 0)
    hit = struct.pack('<3f', 0, -5.0, 0.2) + bytes(0xc) + struct.pack('<3f', 1, 0, 0) + bytes(0x34) + P(obj(5))
    ov = {obj(0): bytes(t), obj(1): bytes(o), obj(2): bytes(0x900), obj(2) + 0x818: P(obj(3)), obj(3): P(obj(10)),
          obj(4): hit + bytes(0x20), obj(5): bytes(0x200), obj(6): P(obj(11)) + bytes(0x80), obj(7): bytes(0x100),
          obj(8): bytes(0x94) + struct.pack('<f', 0.7) + bytes(0x40)}
    ov.update(fake_vtable(obj(9), 40))
    ov.update(fake_vtable(obj(10), 20))
    ov.update(fake_vtable(obj(11), 8))
    return regs(ecx=obj(0)), [f32_(dt)] + [0] * 11, ov


TP_SETS = [(0.15, True), (0.1, True), (0.04, True), (0.15, False), (0.1, True, 0.0)]


def _tp_off(pair):
    name_func(pair, 0x100084c0, '?SimApproach@@YA_NPAMMMM@Z')
    return [_torp(*s) for s in TP_SETS]


def _tp_clones(r):
    return sum(1 for c in r['calls'] if TP_CLONE in c['callee'])


def _tp_on(pair, f):
    out = []
    name_func(pair, 0x100084c0, '?SimApproach@@YA_NPAMMMM@Z')
    for dt in (0.15, 0.1, 0.04):
        rg, args, ov = _torp(dt)
        ro = pair.run_orig(f, rg, args, ov)
        rn = pair.run_new(f, rg, args, ov, ['FixDudEffectRepeat'], True)
        n, n0 = _tp_clones(rn), _tp_clones(ro)
        out.append(('a dud bouncing off a hull in each of %d sub-step(s): the dud effect spawned %d time(s), '
                    'm_pDud then 0 (1.4b: %d spawns)' % (round(dt / 0.05 + 0.49), n, n0),
                    returned(rn) and n == 1 and wint(rn, obj(0) + 0xd4) == 0))
    return out


CASES.append({'name': 'amun_Torpedo::Update', 'image': 'sh3sim', 'ova': 0x10021fc0,
              'sym': '?Update@amun_Torpedo@@UAEXM@Z', 'ret': 'void', 'switches': ['FixDudEffectRepeat'],
              'entry': 'SIM-113', 'off': _tp_off, 'on': _tp_on,
              'pops': {obj(9) + 0x800 + 16 * 29: 4, obj(9) + 0x800 + 16 * 21: 4},
              'follow': [(0x100084c0, '?SimApproach@@YA_NPAMMMM@Z'), (None, '?SimDampStep@@YAMMM@Z'),
                         (None, '?SimSpawn@@YAPAUsObject@@PAU1@0PBM@Z')],
              'spec': 'a dud torpedo that keeps touching the hull spawns its dud effect once, like the splash and the '
                      'explosion effects (GAMEPLAY_FIXES.md FixDudEffectRepeat)'})


def _cleanup(trigger, keys):
    """the trigger, then the case's intrinsics (global in emucheck) removed: the trigger runs last."""
    def run(pair, f):
        import emucheck
        try:
            return trigger(pair, f)
        finally:
            for k in keys:
                emucheck.INTRINSICS.pop(k, None)
                emucheck.SILENT.discard(k)
    return run


# --------------------------------------------------------------------------- sh3.exe: DrawScrambledText (UI-10 part a)
SCR_TOLOWER = bytes.fromhex('8b442404' '8d48bf' '83f919' '7703' '83c020' 'c3')     # ASCII tolower


def _scr(text, state):
    """the text obj(4), the font obj(1) (vtable obj(2): Render slot 2, 14 arguments, a stub), *state obj(3);
    RandomInt answers 7, tolower runs for real."""
    import emucheck
    emucheck.INTRINSICS['imp:msvcr71.dll!tolower'] = SCR_TOLOWER
    emucheck.INTRINSICS['imp:MSVCR71.dll!tolower'] = SCR_TOLOWER
    ov = {obj(1): P(obj(2)), obj(3): P(state), obj(4): text + b'\x00'}
    ov.update(fake_vtable(obj(2), 8))
    return regs(), [obj(0), obj(4), obj(1), f32_(10.0), f32_(20.0), f32_(200.0), f32_(16.0), 4, 0xffffffff,
                    obj(3), 0, 0], ov, {'?RandomInt@@YAHH@Z': 7}


SCR_TEXT = b'Kapitaenleutnant 1942'
SCR_NORMAL = [(SCR_TEXT, 0x000005), (SCR_TEXT, 0x010305), (SCR_TEXT, 0x020300), (b'U-47!', 0x010900), (b'', 3),
              (SCR_TEXT, 0), (b'x' * 51, 0x020101)]


def _scr_normal(pair):
    name_func(pair, 0x417f30, '?RandomInt@@YAHH@Z')
    return [_scr(*s) for s in SCR_NORMAL]


def _scr_render_text(r):
    rec = [c for c in r['calls'] if any('indirect:' in n for n in c['callee'])]
    return rec


acase('DrawScrambledText', 'sh3exe', 0x004ce060, '?DrawScrambledText@@YAXPAUsCamera@@PADPAVCFont@@MMMMHIPAI@Z',
      'void', 'UI-10', _scr_normal,
      _cleanup(trig([('a 52-character text (one past the 52-byte buffer with its 0): returns, rendered once, the state advanced',
             lambda: _scr(b'y' * 52, 0x010103),
             lambda r, o: returned(r) and len(_scr_render_text(r)) == 1 and wint(r, obj(3)) == 0x020103),
            ('a 200-character text: returns (1.4b writes 201 bytes into its 52-byte stack buffer), the state advanced',
             lambda: _scr(b'Z' * 200, 0x010103),
             lambda r, o: returned(r) and len(_scr_render_text(r)) == 1 and wint(r, obj(3)) == 0x020103)]),
               ['imp:msvcr71.dll!tolower', 'imp:MSVCR71.dll!tolower']),
      'UI-10a: DrawScrambledText (MenuHorizListBox::Draw while a selection scrambles) cuts the text to the 51 '
      'characters its 52-byte buffer holds; shorter texts are drawn as by 1.4b',
      pops={obj(2) + 0x800 + 16 * 2: 56})


# --------------------------------------------------------------------------- sh3.exe: MenuListBox::Grow (UI-11, the Grow part)
# EngAlloc's __FILE__ / __LINE__ arguments differ between the builds, so EngAlloc runs as a silent bump allocator
# (the heap pointer at obj(20), blocks from obj(21)), out of the call trace; the blocks' contents are compared.
GROW_ALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _grow_alloc():
    import emucheck
    hp = P(obj(20)).hex()
    emucheck.INTRINSICS[GROW_ALLOC] = bytes.fromhex('a1' + hp + '8b4c2404' '83c10f' '83e1f0' '010d' + hp + 'c3')
    emucheck.SILENT.add(GROW_ALLOC)


def _grow(n, count=2, type_=0, itemlen=8):
    """this obj(0): m_items +0x10c = obj(1) (count item pointers obj(2 + i)), m_maxItems +0x118, m_type +0x14c,
    m_itemLen +0x150."""
    _grow_alloc()
    this = bytearray(0x160)
    this[0x10c:0x110] = P(obj(1))
    this[0x118:0x11c] = P(count)
    this[0x14c:0x150] = P(type_)
    this[0x150:0x154] = P(itemlen)
    ov = {obj(0): bytes(this), obj(1): b''.join(P(obj(2 + i)) for i in range(count)) + bytes(16),
          obj(20): P(obj(21)), obj(21): bytes(0x400)}
    return regs(ecx=obj(0)), [n & M] + [0] * 11, ov


GROW_NORMAL = [(1,), (3,), (1, 2, 1), (4, 0, 1, 16), (2, 5, 0)]

acase('MenuListBox::Grow', 'sh3exe', 0x004d2900, '?Grow@MenuListBox@@UAEXH@Z', 'void', 'UI-11',
      lambda: [_grow(*s) for s in GROW_NORMAL],
      _cleanup(trig([('Grow(0): no block allocated, the list unchanged', lambda: _grow(0),
             lambda r, o: returned(r) and wint(r, obj(20)) is None and no_obj_writes(r, obj(0), obj(0) + 0x160)
             and not r['calls']),
            ('Grow(-2) of a 2-item list: no block allocated (1.4b: EngAlloc(0), leaked), the list unchanged',
             lambda: _grow(-2, 2, 1),
             lambda r, o: returned(r) and wint(r, obj(20)) is None and no_obj_writes(r, obj(0), obj(0) + 0x160)
             and not r['calls'] and wint(o, obj(20)) is not None)]), [GROW_ALLOC]),
      'UI-11 (Grow part): Grow(n <= 0) allocates nothing (1.4b allocates (count + n) * 4 bytes and leaks them); '
      'growth by n > 0 is 1.4b\'s')


# --------------------------------------------------------------------------- sh3.exe: PlayExtMsg / PlayMsg (UI-27, the speech parts)
# GetMsgCategory answers the category at obj(9), CMsgList::GetActive the record at obj(8) (intrinsics); the record
# obj(6): m_nParams +0x18, m_param[7] +0x1c, m_ogg[7][7][0x3c] +0x38, m_val[7] +0xbb4.  The speech controller obj(2)
# (vtable obj(3): Play slot 17, PlayNumber slot 18); SetSoundVariant and CMsgList::RemoveAt are compared calls.
XM_CAT = '?GetMsgCategory@@YAXPAUsRefTarget@@PAH@Z'
XM_ACTIVE = '?GetActive@CMsgList@@QAEPAUCMsgRecord@@PAVCGameSim@@H@Z'
XM_PLAY, XM_NUM = 'indirect:0x%08x' % (obj(3) + 0x800 + 16 * 17), 'indirect:0x%08x' % (obj(3) + 0x800 + 16 * 18)


def _xm_names(pair, ova, sym, static_ova, static_name):
    import emucheck
    for va, nm in ((0x494280, XM_CAT), (0x4dba50, XM_ACTIVE), (0x494300, '?SetSoundVariant@@YAXPAD@Z'),
                   (0x4db9b0, '?RemoveAt@CMsgList@@QAEXH@Z')):
        name_func(pair, va, nm)
    emucheck.INTRINSICS[XM_CAT] = bytes.fromhex('8b442408' '8b0d' + P(obj(9)).hex() + '8908' 'c3')
    emucheck.INTRINSICS[XM_ACTIVE] = bytes.fromhex('a1' + P(obj(8)).hex() + 'c20800')
    nva = pair.new.by_name[sym]
    if static_name not in pair.new.by_name:
        name_static(pair, static_name, static_ova, (ova, None, nva, pair.new.extent(nva)))


def _xm(params, ctl=True, prefix=b'Pre_', suffix=b'_Suf', cat=2, rec=True):
    """params: [(flag, files (up to 7 names; '0...' = a number), value)]."""
    r = bytearray(0xbd0)
    r[0x18:0x1c] = P(len(params))
    for i, (flag, files, val) in enumerate(params):
        r[0x1c + 4 * i:0x20 + 4 * i] = P(flag)
        for j, nm in enumerate(files):
            a = 0x38 + (7 * i + j) * 0x3c
            r[a:a + len(nm)] = nm
        r[0xbb4 + 4 * i:0xbb8 + 4 * i] = P(val & M)
    ov, data = _game({})
    ov.update({obj(1): bytes(0x40), obj(2): P(obj(3)), obj(4): (prefix or b'') + bytes(8),
               obj(5): (suffix or b'') + bytes(8), obj(6): bytes(r), obj(8): P(obj(6) if rec else 0),
               obj(9): P(cat & M)})
    ov.update(fake_vtable(obj(3), 24))
    return (regs(), [obj(1), obj(2) if ctl else 0, obj(4) if prefix is not None else 0,
                     obj(5) if suffix is not None else 0] + [0] * 8, ov, {}, data)


XM_FILES = [b'Ship', b'Plane', b'Smoke', b'Mast']
XM_NORMAL = [[(1, XM_FILES, 0), (1, XM_FILES, 2)], [(1, XM_FILES, 3), (0, XM_FILES, 1), (1, [b'0'], 1234)],
             [(1, [b'0'], 7)], [], [(1, XM_FILES, 1)] * 7]


def _xm_normal(pair):
    _xm_names(pair, 0x4945c0, '?PlayExtMsg@@YAXPAUsRefTarget@@PAVSMActionInst@@PAD2@Z', 0x5541b0, 'FIXB_S_EXTMSG_FILE')
    return [_xm(p) for p in XM_NORMAL] + [_xm(XM_NORMAL[0], cat=-1), _xm(XM_NORMAL[0], rec=False)]


def _xm_count(r, name):
    return sum(1 for c in r['calls'] if name in c['callee'])


def _xm_removed(r):
    return _xm_count(r, '?RemoveAt@CMsgList@@QAEXH@Z') == 1


acase('PlayExtMsg', 'sh3exe', 0x004945c0, '?PlayExtMsg@@YAXPAUsRefTarget@@PAVSMActionInst@@PAD2@Z', 'void', 'UI-27',
      _xm_normal,
      _cleanup(trig([
          ('no speech controller (a unit without one): nothing spoken, the message still removed',
           _xm(XM_NORMAL[0], ctl=False), lambda r, o: returned(r) and _xm_removed(r) and not _xm_count(r, XM_PLAY)),
          ('no suffix argument: nothing spoken, the message removed', _xm(XM_NORMAL[0], suffix=None),
           lambda r, o: returned(r) and _xm_removed(r) and not _xm_count(r, XM_PLAY)),
          ('no prefix argument: nothing spoken, the message removed', _xm(XM_NORMAL[0], prefix=None),
           lambda r, o: returned(r) and _xm_removed(r) and not _xm_count(r, XM_PLAY)),
          ('a parameter value 60 (past m_ogg[7][7] read flat): that parameter skipped, the others spoken',
           _xm([(1, XM_FILES, 60), (1, XM_FILES, 1)]),
           lambda r, o: returned(r) and _xm_removed(r) and _xm_count(r, XM_PLAY) == 1),
          ('a parameter value -1: skipped (no read before the record), the next one spoken',
           _xm([(1, XM_FILES, -1), (1, XM_FILES, 2)]),
           lambda r, o: returned(r) and _xm_removed(r) and _xm_count(r, XM_PLAY) == 1)]), [XM_CAT, XM_ACTIVE]),
      'UI-27 (PlayExtMsg): no speech controller or a missing prefix / suffix speaks nothing (the message is still '
      'removed); a parameter value outside m_ogg[7][7] read flat is skipped; normal messages are spoken as by 1.4b',
      pops={obj(3) + 0x800 + 16 * 17: 4, obj(3) + 0x800 + 16 * 18: 8},
      own_reads=[(obj(5), obj(5) + 0x20)])     # (MIS-49's strlen(suffix) before PlayNumber: ours only)


def _pm(ctl=True, prefix=b'Pre_', suffix=b'_Suf'):
    ov = {obj(2): P(obj(3)), obj(4): (prefix or b'') + bytes(8), obj(5): (suffix or b'') + bytes(8)}
    ov.update(fake_vtable(obj(3), 24))
    return regs(), [obj(1), obj(2) if ctl else 0, obj(4) if prefix is not None else 0,
                    obj(5) if suffix is not None else 0] + [0] * 8, ov


def _pm_normal(pair):
    name_func(pair, 0x494300, '?SetSoundVariant@@YAXPAD@Z')
    nva = pair.new.by_name['?PlayMsg@@YAXPAUsRefTarget@@PAVSMActionInst@@PAD2@Z']
    if 'FIXB_S_MSG_FILE' not in pair.new.by_name:
        name_static(pair, 'FIXB_S_MSG_FILE', 0x5542b8, (0x494750, None, nva, pair.new.extent(nva)))
    return [_pm(), _pm(prefix=b''), _pm(suffix=b'x' * 40)]


acase('PlayMsg', 'sh3exe', 0x00494750, '?PlayMsg@@YAXPAUsRefTarget@@PAVSMActionInst@@PAD2@Z', 'void', 'UI-27',
      _pm_normal,
      trig([('no speech controller: returns, nothing played', _pm(ctl=False),
             lambda r, o: returned(r) and not r['calls'] and not r['writes']),
            ('no prefix: returns, nothing played', _pm(prefix=None),
             lambda r, o: returned(r) and not r['calls'] and not r['writes']),
            ('no suffix: returns, nothing played', _pm(suffix=None),
             lambda r, o: returned(r) and not r['calls'] and not r['writes'])]),
      'UI-27 (PlayMsg): no speech controller or a missing prefix / suffix plays nothing; otherwise 1.4b\'s',
      pops={obj(3) + 0x800 + 16 * 17: 4})


# --------------------------------------------------------------------------- sh3.exe: CPlayNumberAction::Execute (UI-27, the PlayNumber part)
# The owner obj(0) (vtable obj(1): GetUnit slot 14 answers [obj(9)]); the parser's GetStringParam(n) answers
# obj(4) + 0x40 n (the var name at obj(4) + 0x40, the file at + 0x80; an address of 0 stored at obj(13) / obj(14)
# gives NULL); the variables obj(6) (vtable obj(7): GetFloat slot 2 answers the float at obj(10)); the speech
# controller lookup (unit +0x20 -> FindByID, silent: our test calls it twice) answers [obj(12)].
PN_STR = 'imp:StateMachine.dll!?GetStringParam@CArgsParser@SME@@QAEPADH@Z'
PN_FIND = 'imp:Kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
PN_UNIT = 'indirect:0x%08x' % (obj(1) + 0x800 + 16 * 14)
PN_FLOAT = 'indirect:0x%08x' % (obj(7) + 0x800 + 16 * 2)
PN_NUM = 'indirect:0x%08x' % (obj(3) + 0x800 + 16 * 18)


def _pn_setup(pair):
    import emucheck
    name_func(pair, 0x494300, '?SetSoundVariant@@YAXPAD@Z')
    name_func(pair, 0x517824, '__ftol2')
    emucheck.INTRINSICS[PN_UNIT] = b'\xa1' + P(obj(9)) + b'\xc3'
    # GetStringParam(n): n 1 -> [obj(13)], n 2 -> [obj(14)]
    emucheck.INTRINSICS[PN_STR] = bytes.fromhex('8b442404' '8b0485' + P(obj(13) - 4).hex() + 'c20400')
    emucheck.INTRINSICS[PN_FLOAT] = b'\xd9\x05' + P(obj(10)) + b'\xc2\x04\x00'
    emucheck.INTRINSICS[PN_FIND] = b'\xa1' + P(obj(12)) + b'\xc2\x0c\x00'
    emucheck.SILENT.add(PN_FIND)


def _pn(var=b'lCount', file=b'Num_', value=42.0, unit=True, ctl=True, vars_=True):
    ov = {obj(0): P(obj(1)), obj(9): P(obj(5) if unit else 0), obj(5): bytes(0x20) + P(obj(11)),
          obj(4) + 0x40: (var or b'') + b'\x00', obj(4) + 0x80: (file or b'') + b'\x00',
          obj(13): P(obj(4) + 0x40 if var is not None else 0) + P(obj(4) + 0x80 if file is not None else 0),
          obj(6): P(obj(7)), obj(10): struct.pack('<f', value), obj(12): P(obj(2) if ctl else 0), obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(1), 20))
    ov.update(fake_vtable(obj(3), 24))
    ov.update(fake_vtable(obj(7), 8))
    v = obj(6) if vars_ else 0
    return (regs(ecx=obj(8)), [obj(0), obj(4)] + [0] * 10, ov,
            {'imp:Utils.dll!?GetLocalVarsFrom@@YAPAVIVariables@@PAUsRefTarget@@@Z': v,
             'imp:Utils.dll!?GetDefaultSet@@YAPAVIVariables@@XZ': v})


PN_NORMAL = [{}, {'var': b'Speed'}, {'value': -3.7}, {'unit': False}, {'var': None}, {'vars_': False},
             {'file': b'x' * 58}]


def _pn_normal(pair):
    _pn_setup(pair)
    return [_pn(**k) for k in PN_NORMAL]


acase('CPlayNumberAction::Execute', 'sh3exe', 0x00494970, '?Execute@CPlayNumberAction@@UAE_NPAXPAD@Z', 'bool',
      'UI-27', _pn_normal,
      _cleanup(trig([
          ('a unit without a speech controller: false, nothing spoken', _pn(ctl=False),
           lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 0 and not _xm_count(r, PN_NUM)),
          ('no file argument: false, nothing spoken', _pn(file=None),
           lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 0 and not _xm_count(r, PN_NUM))]),
          [PN_UNIT, PN_STR, PN_FLOAT, PN_FIND]),
      'UI-27 (CPlayNumberAction): no speech controller or no file name: false, nothing spoken; otherwise 1.4b\'s',
      pops={obj(3) + 0x800 + 16 * 18: 8}, follow=[(0x517824, '__ftol2')],
      own_reads=[(obj(4) + 0x80, obj(4) + 0xc0)])      # (the strlen(file) of the test: ours only)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::TickCategory (FixMedalHitPoints, SH3A-54)
# Quarters 6 (records 20..22 in g_CrewRanges[6], the officer record 8), the medic flag m_bQuartersMedic[0] (+0x384),
# m_nWounded +0x130; a crew record (0xe4 bytes): id +0x38, m_grade +0x48, m_healthStatus +0x58, the medal slots
# +0x80 / +0x94, m_hitPoints +0xa0.  UpdateCategoryMark is a compared call.
def _crew_rec(id_, grade, status, hp, m1=0, m6=0):
    r = bytearray(0xe4)
    r[0x38:0x3c] = P(id_ & M)
    r[0x48:0x4c] = P(grade)
    r[0x58:0x5c] = P(status)
    r[0x80:0x84] = P(m1)
    r[0x94:0x98] = P(m6)
    r[0xa0:0xa4] = struct.pack('<f', hp)
    return bytes(r)


def _tick(recs, officer, medic=1, wounded=3):
    """recs: the three records of quarters 6 (records 20..22), officer: record 8; each (id, grade, status, hp, m1,
    m6)."""
    crew = bytearray(23 * 0xe4)
    for i in range(23):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for i, rc in [(8, officer)] + [(20 + k, r) for k, r in enumerate(recs)]:
        if rc:
            crew[i * 0xe4:(i + 1) * 0xe4] = _crew_rec(*rc)
    ranges = b''.join(P(a) + P(b) for a, b in ((0, 0),) * 6 + ((20, 23), (23, 23), (0, 0), (0, 0)))
    this = bytearray(0x390)
    this[0x130:0x134] = P(wounded)
    this[0x384] = medic
    ov, gd = _game({0x1d9930: struct.pack('<2f', HP_STEP, HP_STEP1)})
    ov[obj(0)] = bytes(this)
    data = [(0x005f6238, '?g_crew@@3PAUSCrewRec@@A', bytes(crew)), (0x0056e720, '?g_CrewRanges@@3PAUCCrewRange@@A',
                                                                    ranges),
            (0x005fd30c, '?g_crewWoundedCount@@3HA', P(wounded))] + gd + [
        (va, s, struct.pack('<9f', *vals)) for va, s, vals in HP_TABLES]
    return regs(ecx=obj(0)), [6] + [0] * 11, ov, {}, data


TICK_SETS = [
    ([(1, 2, 1, 29.0, 0, 6), (2, 0, 0, 20.0, 1, 0), None], (9, 8, 1, 59.0)),          # wounded + medal; fit + medal
    ([(1, 2, 1, 29.0), (2, 0, 0, 24.0, 1, 0), (3, 1, 0, 26.0)], (9, 8, 0, 70.0, 1, 6)),  # 1.4b clamps 24 -> 20
    ([(1, 2, 1, -3.0, 0, 6), (2, 0, 1, 19.5), (3, 4, 2, 10.0)], (9, 8, 1, 30.0, 1, 0)),
    ([(1, 2, 1, 29.0, 0, 6), (2, 0, 0, 20.0, 1, 0), None], (9, 8, 1, 59.0), 0),        # no medic
    ([None, None, None], None)]


def _tick_off(pair):
    name_func(pair, 0x428620, '?UpdateCategoryMark@CPageBarracks@@QAEXH@Z')
    return [_tick(*s) for s in TICK_SETS]


def _tick_on(pair, f):
    out = []
    name_func(pair, 0x428620, '?UpdateCategoryMark@CPageBarracks@@QAEXH@Z')
    crew = pair.new.by_name['?g_crew@@3PAUSCrewRec@@A']
    for k, (recs, off, want, what) in enumerate((
            (TICK_SETS[0][0], TICK_SETS[0][1], (30.0, 0, 1, 22.0, 0),
             'wounded grade 2 with the wound badge (full 30 + 7) at 29: 30, still wounded; fit grade 0 with the '
             '1st class medal (full 20 + 5) at 20: 22; the officer at 59 -> 60 = full: fit'),
            (TICK_SETS[1][0], TICK_SETS[1][1], (30.0, 1, 1, 25.0, 0),
             'a fit man with the 1st class medal at 24: 25 (his full value), not cut to the grade\'s 20')), 1):
        rg, args, ov, rets, data = _tick(recs, off)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixMedalHitPoints'], True)
        finally:
            pair.data = ()
        hp20, st20, wounded_gone, hp21 = (wfloat(r, crew + 20 * 0xe4 + 0xa0), wint(r, crew + 20 * 0xe4 + 0x58),
                                          wint(r, obj(0) + 0x130), wfloat(r, crew + 21 * 0xe4 + 0xa0))
        good = returned(r) and hp21 == want[3]
        if k == 1:
            good = good and hp20 == want[0] and st20 is None
            good = good and wint(r, crew + 8 * 0xe4 + 0x58) == 0 and wounded_gone == 2
        out.append(('%s (hp %s / %s)' % (what, hp20, hp21), good))
    return out


_tick_wrap, _tick_own = own_global_reads([G_PGAME[1]], [(G_PGAME[0], G_PGAME[0] + 4)])
CASES.append({'name': 'CPageBarracks::TickCategory', 'image': 'sh3exe', 'ova': 0x0042cdc0,
              'sym': '?TickCategory@CPageBarracks@@QAEXH@Z', 'ret': 'void', 'switches': ['FixMedalHitPoints'],
              'entry': 'SH3A-54', 'off': _tick_wrap(_tick_off), 'on': _tick_on,
              'own_reads': _tick_own,        # (our build loads g_pGame for the macro's medal bonus before the switch test)
              'follow': [(None, '?MedalHpBonus@@YAMABUSCrewRec@@@Z')],
              'spec': 'the medics heal a wounded man up to his full hit points with the medal bonus, and the fit '
                      'regain theirs up to that value (GAMEPLAY_FIXES.md#sh3a-54)'})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::ResetCrewState (FixMedalHitPoints, SH3A-54)
# The port reset of the whole crew (121 records of g_crew; no extra crew in 111..120, no damage control officer in
# record 11): every survivor's hit points are set to his full value; ApplySkill, MapRankIndex and GetCategoryUsed
# are compared calls.
RCS_NAMES = ((0x42cd40, '?ApplySkill@CPageBarracks@@QAEXH_N@Z'), (0x43def0, '?MapRankIndex@@YAHH@Z'),
             (0x417f60, '?GetCategoryUsed@CPageBarracks@@QAEHHPAH0@Z'))


def _rcs(recs):
    """recs: {index: (id, grade, status, hp, m1, m6)}."""
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for i, rc in recs.items():
        crew[i * 0xe4:(i + 1) * 0xe4] = _crew_rec(*rc)
    ov, gd = _game({0x1d9930: struct.pack('<2f', HP_STEP, HP_STEP1)})
    ov[obj(0)] = bytes(0x2700)
    data = [(0x005f6238, '?g_crew@@3PAUSCrewRec@@A', bytes(crew)), (0x005fd30c, '?g_crewWoundedCount@@3HA', P(4)),
            (0x005fd310, '?g_crewLostCount@@3HA', P(1)), (0x005fcdfc, '?g_nOfficers@@3HA', P(3)),
            (0x005fce00, '?g_nPettyOfficers@@3HA', P(5)), (0x005fce04, '?g_nSeamen@@3HA', P(20))] + gd + [
        (va, s, struct.pack('<9f', *vals)) for va, s, vals in HP_TABLES]
    return regs(ecx=obj(0)), [0] * 12, ov, {}, data


RCS_SETS = [{0: (5, 8, 1, 10.0, 1, 0), 13: (40, 2, 0, 5.0, 0, 6), 14: (41, 1, 2, 0.0), 50: (60, 4, 0, 40.0, 1, 6)},
            {13: (40, 2, 0, 5.0)}, {}, {20: (1, 0, 1, 3.0, 0, 6), 110: (2, 5, 2, 1.0), 3: (3, 7, 2, 0.0)}]


def _rcs_off(pair):
    for va, nm in RCS_NAMES:
        name_func(pair, va, nm)
    return [_rcs(s) for s in RCS_SETS]


def _rcs_on(pair, f):
    for va, nm in RCS_NAMES:
        name_func(pair, va, nm)
    crew = pair.new.by_name['?g_crew@@3PAUSCrewRec@@A']
    rg, args, ov, rets, data = _rcs(RCS_SETS[0])
    pair.data = data
    try:
        r = pair.run_new(f, rg, args, ov, ['FixMedalHitPoints'], True)
    finally:
        pair.data = ()
    got = [wfloat(r, crew + i * 0xe4 + 0xa0) for i in (0, 13, 50)]
    return [('patrol start: the officer (grade 8, 1st class medal) %s = 60 + 5, the seaman (grade 2, wound badge) %s '
             '= 30 + 7, the petty officer (grade 4, both) %s = 40 + 12' % tuple(got),
             returned(r) and got == [65.0, 37.0, 52.0])]


CASES.append({'name': 'CPageBarracks::ResetCrewState', 'image': 'sh3exe', 'ova': 0x00435300,
              'sym': '?ResetCrewState@CPageBarracks@@QAEXXZ', 'ret': 'void', 'switches': ['FixMedalHitPoints'],
              'entry': 'SH3A-54', 'off': _tick_wrap(_rcs_off), 'on': _rcs_on, 'own_reads': _tick_own,
              'follow': [(None, '?MedalHpBonus@@YAMABUSCrewRec@@@Z')],
              'spec': 'the port reset at patrol start keeps the medal bonus: full hit points = the grade\'s value + '
                      'the medal bonus (GAMEPLAY_FIXES.md#sh3a-54)'})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::CheckShipsInRange (FixDangerStateTest, SIM-209)
# CountDamage is a compared call (the sums come prepared: compartments obj(7), *dmgA obj(8), *dmgB obj(9), *type
# obj(10)); the contacts obj(1 + i) of g_pContactList (next +4, m_type +0xfc, m_flags +0x100, m_side +0x108,
# m_bRemoved +0x110, m_kind +0x11c, the position +0x40 / +0x48 doubles, +0x50 float) against g_pOwnContact obj(6);
# this obj(0) (CGameInfo, m_side +0x1feab8 = 2); DistanceTo runs.
def _sir(flood, comps, dmg_a, dmg_b, contacts):
    ov = {obj(0) + 0x1feab8: P(2), obj(6): bytes(0x60), obj(7): P(comps[0]) + P(comps[1]), obj(8): P(dmg_a),
          obj(9): P(dmg_b), obj(10): P(0)}
    for i, (side, flags, removed, kind, type_, dist) in enumerate(contacts):
        c = bytearray(0x120)
        c[4:8] = P(obj(2 + i) if i + 1 < len(contacts) else 0)
        c[0x40:0x54] = struct.pack('<2df', float(dist), 0.0, 0.0)
        c[0xfc:0x100] = P(type_)
        c[0x100:0x104] = P(flags)
        c[0x108:0x10c] = P(side)
        c[0x110] = removed
        c[0x11c:0x120] = P(kind)
        ov[obj(1 + i)] = bytes(c)
    data = [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(1) if contacts else 0)),
            (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(obj(6)))]
    return regs(ecx=obj(0)), [obj(11), flood, obj(7), obj(8), obj(9), obj(10)] + [0] * 6, ov, {}, data


SIR_SHIP, SIR_PLANE = (1, 3, 0, 1, 5, 2000.0), (1, 2, 0, 2, 301, 600.0)
SIR_SETS = [(f, c, a, b, cs) for f in (0, 1) for c in ((0, 0), (1, 0)) for a, b in ((0, 0), (3, 0), (0, 2), (1, 1))
            for cs in ([SIR_SHIP], [SIR_PLANE], [(1, 2, 0, 1, 101, 3000.0), SIR_PLANE], [(2, 3, 0, 1, 5, 100.0)],
                       [(1, 3, 1, 1, 5, 100.0), (1, 3, 0, 3, 5, 100.0), (1, 0, 0, 1, 5, 100.0)], [])]


def _sir_names(pair):
    name_func(pair, 0x4e1df0, '?CountDamage@CGameInfo@@QAEXPAVCGameSim@@HPAH11@Z')
    name_func(pair, 0x4b2e40, '?DistanceTo@sUnitContact@@QAEMPAVCEarthCoords@@@Z')


def _sir_off(pair):
    _sir_names(pair)
    return [_sir(*s) for s in SIR_SETS]


def _sir_on(pair, f):
    _sir_names(pair)
    out = []
    for flood, comps, a, b, cs in SIR_SETS:
        rg, args, ov, rets, data = _sir(flood, comps, a, b, cs)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixDangerStateTest'], True)
        finally:
            pair.data = ()
        anyc = comps[0] or comps[1]
        if not anyc and not a and b:
            want = False
        else:
            want = False
            for side, flags, removed, kind, type_, dist in cs:
                if side != 1 or not flags & 0xf or removed or kind in (0, 3):
                    continue
                if not flood and ((a and flags & 1) or (b and dist < 1000.0)):
                    want = True
                    break
                if anyc and dist < 4500.0:
                    want = True
                    break
        out.append(('flood %d, compartments %s, damage A %d / B %d, %d contact(s): %s' % (
            flood, comps, a, b, len(cs), 'danger' if want else 'no danger'),
            returned(r) and bool(r['regs']['eax'] & 0xff) == want))
    return out


CASES.append({'name': 'CGameInfo::CheckShipsInRange', 'image': 'sh3exe', 'ova': 0x004e1f00,
              'sym': '?CheckShipsInRange@CGameInfo@@QAE_NPAVCGameSim@@HPAH111@Z', 'ret': 'bool',
              'switches': ['FixDangerStateTest'], 'entry': 'SIM-209', 'off': _sir_off, 'on': _sir_on,
              'follow': [(0x4b2e40, '?DistanceTo@sUnitContact@@QAEMPAVCEarthCoords@@@Z')],
              'spec': 'the danger test over the contacts uses the damage sums (*dmgA, *dmgB), not the always-set '
                      'pointers'})


# --------------------------------------------------------------------------- StateMachine: CStateMachineClass::Process (MIS-46, the Process part)
# this obj(0) (m_nID +4 = 7); the instance obj(1) (vtable obj(9): Reset slot 6; m_nID +4, m_pState +0x10, m_pNext
# +0x14); its state obj(2) (m_transitions begin +0x10 / end +0x14 -> the array obj(3)); a transition (m_cond
# +0xc: action index, args +0x10; m_actions +0x34 / +0x38; m_pTarget +0x40).  The conditions come from the class's
# s_condActions_0 (data obj(10): one condition obj(11), vtable obj(12), Execute slot 4 an intrinsic driven by its
# args block: 0 false, 1 true, 2 true after moving the transition vector to the array at block +4 / +8 and
# overwriting the old slot (+0xc) with the decoy transition (+0x10), as a freed block's reuse would); the actions
# from s_execActions_3 (data obj(15): obj(16), vtable obj(17), Execute slot 4 a compared stub).
SM_COND_EXEC = 'indirect:0x%08x' % (obj(12) + 0x800 + 16 * 4)
SM_ACT_EXEC = 'indirect:0x%08x' % (obj(17) + 0x800 + 16 * 4)


def _smp_names(pair):
    import emucheck
    st = P(obj(2) + 0x10).hex()
    emucheck.INTRINSICS[SM_COND_EXEC] = bytes.fromhex(
        '8b442408' '8b08' '85c9' '7422' '83f902' '7518' '8b5004' '8915' + st + '8b5008' '8915' + P(obj(2) + 0x14).hex()
        + '8b500c' '8b4810' '890a' 'b001' 'c20800' '32c0' 'c20800')
    sym = '?Process@CStateMachineClass@SME@@UAE_NPAVCStateMachine@2@@Z'
    nva = pair.new.by_name[sym]
    f = (0x10002d40, None, nva, pair.new.extent(nva))
    for nm, ova in (('FIXB_S_COND_ACTIONS', 0x10010d24), ('FIXB_S_EXEC_ACTIONS', 0x10010d34)):
        if nm not in pair.new.by_name:
            name_static(pair, nm, ova, f)
    name_func(pair, 0x10002a30, '?FindAction@SME@@YAPAVCAction@1@PAUSActionCall@1@H@Z')


def _smp_tr(i, mode, arg_tag, target, ctl=None):
    """transition obj(0x20 + i): condition 0 with the args block obj(0x30 + i), one action call obj(0x40 + i)
    (action 0, args arg_tag), the target."""
    t = bytearray(0x48)
    t[0xc:0x14] = P(0) + P(obj(0x30 + i))
    t[0x34:0x3c] = P(obj(0x50 + i)) + P(obj(0x50 + i) + 4)
    t[0x40:0x44] = P(target)
    blk = P(mode) + (ctl or bytes(16))
    return {obj(0x20 + i): bytes(t), obj(0x30 + i): blk, obj(0x40 + i): P(0) + P(arg_tag),
            obj(0x50 + i): P(obj(0x40 + i))}


def _smp(modes, same_id=True, realloc=False):
    ov = {obj(0): P(0) + P(7), obj(1): P(obj(9)) + P(7 if same_id else 3) + bytes(8) + P(obj(2)) + P(0),
          obj(2): bytes(0x10) + P(obj(3)) + P(obj(3) + 4 * len(modes)),
          obj(3): b''.join(P(obj(0x20 + i)) for i in range(len(modes))), obj(10): P(obj(11)) + P(0),
          obj(11): P(obj(12)), obj(15): P(obj(16)) + P(0), obj(16): P(obj(17))}
    for i, m in enumerate(modes):
        ctl = None
        if m == 2:
            # the vector moves to obj(4) (same transitions); the old slot i now holds the decoy obj(0x2f)
            ctl = P(obj(4)) + P(obj(4) + 4 * len(modes)) + P(obj(3) + 4 * i) + P(obj(0x2f))
        ov.update(_smp_tr(i, m, 0xa000 + i, obj(0x60 + i), ctl))
    ov[obj(4)] = b''.join(P(obj(0x20 + i)) for i in range(len(modes)))
    ov.update(_smp_tr(0xf, 0, 0xdead, obj(0x6f)))           # the decoy transition (its action args 0xdead)
    ov.update(fake_vtable(obj(9), 8))
    ov.update(fake_vtable(obj(12), 8))
    ov.update(fake_vtable(obj(17), 8))
    data = [(0x10010d24, 'FIXB_S_COND_ACTIONS', P(obj(10))), (0x10010d34, 'FIXB_S_EXEC_ACTIONS', P(obj(15)))]
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {}, data


SMP_NORMAL = [([0, 1],), ([1, 0],), ([0, 0, 0],), ([],), ([0, 1], False), ([0, 0, 1],)]


def _smp_normal(pair):
    _smp_names(pair)
    return [_smp(*s) for s in SMP_NORMAL]


def _smp_acts(r):
    return [c['args'][1] for c in r['calls'] if SM_ACT_EXEC in c['callee'] and len(c['args']) > 1]


acase('CStateMachineClass::Process', 'statemachine', 0x10002d40,
      '?Process@CStateMachineClass@SME@@UAE_NPAVCStateMachine@2@@Z', 'bool', 'MIS-46', _smp_normal,
      _cleanup(trig([
          ('the second transition\'s condition moves the transition vector (its old slot reused): the fired '
           'transition\'s own action runs (args 0xa001), the state moves to its target',
           _smp([0, 2]), lambda r, o: returned(r) and _smp_acts(r) == [0xa001] and wint(r, obj(1) + 0x10) == obj(0x61)
           and _smp_acts(o) != [0xa001]),
          ('the first condition moves it: its own action (0xa000), not the decoy\'s', _smp([2, 1]),
           lambda r, o: returned(r) and _smp_acts(r) == [0xa000] and wint(r, obj(1) + 0x10) == obj(0x60))]),
          [SM_COND_EXEC]),
      'MIS-46 (Process): when the firing condition reallocated the state\'s transition vector, the transition read '
      'before the condition ran supplies the actions (1.4b re-reads the freed slot); otherwise 1.4b\'s',
      pops={obj(9) + 0x800 + 16 * 6: 0, obj(17) + 0x800 + 16 * 4: 8})


# --------------------------------------------------------------------------- sh3.exe: CSubTargeting::CycleTarget (FixCameraCycleSensorOnly, MIS-63)
# As part 2's MIS-63 case (t7cases_fixb_2.py CSubTargeting::CycleTarget): the own contact obj(2) shows the
# current object 0x5000; GetContact (a compared call) answers the contact obj(3) (object 0x6000) every time.
CT_GETC = '?GetContact@CSubTargeting@@QAEPAUsUnitContact@@HPAU2@@Z'


def _cyc(current, flags, kind=1, back=0):
    ov = {obj(2) + 0xf8: P(obj(4)), obj(4) + 0x2c: P(obj(6)), obj(6) + 0x28: P(0x5000),
          obj(3) + 4: P(0), obj(3) + 0xf8: P(obj(5)), obj(3) + 0x100: P(flags), obj(3) + 0x110: b'\0',
          obj(3) + 0x11c: P(kind), obj(5) + 0x2c: P(obj(7)), obj(7) + 0x28: P(0x6000)}
    return (regs(ecx=obj(0)), [current, back] + [0] * 10, ov, {CT_GETC: obj(3)},
            [(0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(obj(2))),
             (0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(3)))])


CYC_SETS = [(0x5000, f, k, b) for f in (0, 1, 4, 0x10) for k in (1, 2) for b in (0, 1)] + [(0, 0, 1, 0)]


def _cyc_off(pair):
    name_func(pair, 0x4b4120, CT_GETC)
    return [_cyc(*s) for s in CYC_SETS]


def _cyc_on(pair, f):
    import emucheck
    name_func(pair, 0x4b4120, CT_GETC)
    out = []
    for flags, want, what in ((0, 0x5000, 'no sensor reports it (flags 0): the camera stays on the current object'),
                              (0x10, 0x5000, 'flags 0x10 only (no sensor bit): stays'),
                              (4, 0x6000, 'a sensor reports it (flags 4): the camera goes to it')):
        rg, args, ov, rets, data = _cyc(0x5000, flags)
        emucheck.RET_OF.update(rets)
        pair.data = data
        try:
            r = pair.run_new(f, rg, args, ov, ['FixCameraCycleSensorOnly'], True)
        finally:
            pair.data = ()
            emucheck.RET_OF.pop(CT_GETC, None)
        got = r['regs'].get('eax') if returned(r) else None
        out.append(('%s (0x%x)' % (what, got or 0), got == want))
    return out


CASES.append({'name': 'CSubTargeting::CycleTarget (FixCameraCycleSensorOnly)', 'image': 'sh3exe', 'ova': 0x004b4430,
              'sym': '?CycleTarget@CSubTargeting@@QAEPAXPAX_N@Z', 'ret': 'ptr',
              'switches': ['FixCameraCycleSensorOnly'], 'entry': 'MIS-63', 'off': _cyc_off, 'on': _cyc_on,
              'partial': 'the category A part of MIS-63: t7cases_fixb_2.py CSubTargeting::CycleTarget',
              'spec': 'the camera cycle visits only contacts the boat\'s own sensors report (flags 0xf) and stays on '
                      'the current object when none does'})
