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
