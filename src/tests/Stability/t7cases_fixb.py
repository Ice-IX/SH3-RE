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
