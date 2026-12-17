r"""t7cases_fixa_dec.py: emulator cases (run_t7_fixa.py) of the fixes the user decided on 2026-12-16
(docs/modernization/TEST_DECISIONS.md items 9, 10 and 13; item 11, FA-sim-1, is in t7cases_fixa_sim.py): each a category
B switch, default 1 (docs/stability/GAMEPLAY_FIXES.md TD-09, TD-10, TD-13), run as run_t7.py's shape: off (Enabled=0)
= the emulated 1.4b on inputs that reach the switch, teeth (the switch on changes the teeth inputs), and `on`: the
fix's spec with the switch at 1.

The message streams are MsgNet::CMsgStream (IMessageNet.h): +0x00 the length of the message being read
(CNetStream::m_length, set by MessageNet's CMessenger::Update; 0 elsewhere), +0x04 buffer, +0x08 size, +0x0C pos,
+0x10 writing, +0x18 the sticky error flag.  The stream helpers run for real on both sides (`follow`).
"""
import struct

from t7emu import obj, written
from t7cases import P, regs, returned
from t7cases_fixa import args, with_rets

CASES = []


def _stream(at, buf, size, writing=0, pos=0, length=0, err=0):
    return {at: P(length) + P(buf) + P(size) + P(pos) + bytes([writing]) + bytes(7) + bytes([err])}


def _follow_more(pair, orig, ours):
    """More callees run for real: orig = [1.4b addresses], ours = [our symbols] (not paired: one side may inline)."""
    import emucheck
    for a in orig:
        emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append((a, pair.orig.extent(a)))
    for s in ours:
        if s.startswith('?Stab') and s not in pair.new.by_name:
            continue        # (a helper of the fix that cl inlined)
        a = pair.new.by_name[s]
        emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append((a, pair.new.extent(a)))


# =========================================================================== sh3.exe: CMapTools::Serialize (TD-09)
# 1.4b 0x4ac7c0: char name[8] = "MapTool" on the stack; writing: WriteString 0x409660 (WriteByte 0x409510), reading:
# ReadString 0x4096f0 (ReadByte 0x409550): a length byte and that many characters into name, no bound.  Ours: the same
# helpers (out of line, Game.obj) and, with the switch, StabReadMapToolsName.  this (ecx) is not used; the stream is
# the argument.
MT_FOLLOW = [(0x409660, '?WriteString@CNetStream@@QAE_NPBD@Z'), (0x4096f0, '?ReadString@CNetStream@@QAE_NPAD@Z'),
             (0x409510, '?WriteByte@CNetStream@@QAE_NE@Z'), (0x409550, '?ReadByte@CNetStream@@QAE_NPAX@Z'),
             (None, '?StabReadMapToolsName@@YA_NPAVCNetStream@@PADI@Z')]
MT_FLAG = '?g_stabMapToolsRefused@@3_NA'


def _mt_name(n):
    return bytes([n]) + (b'MapTool' + b'abcdefghijklmnopqrstuvwxyz' * 10)[:n]


def _mt(data, writing=0, size=None, err=0):
    s, buf = obj(2), obj(3)
    ov = {buf: data + bytes(64)}
    ov.update(_stream(s, buf, len(data) if size is None else size, writing, err=err))
    return regs(ecx=obj(0)), args(s), ov


def _mt_off():
    return [_mt(_mt_name(7)), _mt(_mt_name(0)), _mt(_mt_name(3)), _mt(_mt_name(7), size=5), _mt(_mt_name(7), err=1),
            _mt(b'', 1, 64), _mt(b'', 1, 3)]


def _mt_on(pair, f):
    out = []
    for n in (8, 20, 255):
        rg, a, ov = _mt(_mt_name(n))
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, ('FixMapToolsNameRead',), True)
        flag = pair.new.by_name[MT_FLAG]
        pos = written(rn, obj(2) + 0xc)
        out.append(('a name of %d characters: skipped (pos %s of %d), refused, no stack overrun (1.4b: %s)'
                    % (n, pos and struct.unpack('<I', pos)[0], 1 + n, ro['outcome']),
                    returned(rn) and pos == P(1 + n) and written(rn, flag, 1) == b'\x01'
                    and written(rn, obj(2) + 0x18, 1) is None and (n < 20 or ro['outcome'] != 'return')))
    # a name cut short by the end of the stream: the error flag, as 1.4b's read
    rg, a, ov = _mt(_mt_name(12), size=6)
    rn = pair.run_new(f, rg, a, ov, ('FixMapToolsNameRead',), True)
    out.append(('a long name cut by the end of the stream: the stream error flag set',
                returned(rn) and written(rn, obj(2) + 0x18, 1) == b'\x01'))
    # "MapTool" itself: read as 1.4b reads it, not refused
    rg, a, ov = _mt(_mt_name(7))
    rn = pair.run_new(f, rg, a, ov, ('FixMapToolsNameRead',), True)
    out.append(('"MapTool": read (pos 8), not refused', returned(rn) and written(rn, obj(2) + 0xc) == P(8)
                and written(rn, pair.new.by_name[MT_FLAG], 1) in (None, b'\x00')))
    return out


CASES += [
    {'name': 'CMapTools::Serialize (TD-09)', 'image': 'sh3exe', 'ova': 0x004ac7c0,
     'sym': '?Serialize@CMapTools@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': ['FixMapToolsNameRead'],
     'fixes': [], 'entry': 'TD-09', 'follow': MT_FOLLOW, 'off': _mt_off,
     'teeth_cases': lambda: [_mt(_mt_name(20))], 'on': _mt_on,
     'fix_spec': 'on: a name of 8 or more characters is skipped (the stream stays in step), refused (g_stabMapToolsRefused) '
                 'and does not overrun the stack; "MapTool" is read as 1.4b reads it'},
]


# CMapTools::OnReceive (1.4b 0x4ab070): Load(GetSaveLoadPath(), GetSaveLoadFile(), "map"); ours: with the switch and
# g_stabMapToolsRefused set, nothing (the flag cleared).  The callees are stubs (the call trace is compared).
MT_EXT = 0x00529468         # 1.4b: s_szMapExt "map"


def _mtr_names(pair):
    """Our s_szMapExt (the push before the Load call of our OnReceive whose target holds "map") named on both sides
    (the literal search finds another "map" first)."""
    import capstone
    sym = '?OnReceive@CMapTools@@UAE_NPAVIMessenger@MsgNet@@@Z'
    va = pair.new.by_name[sym]
    code = pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for i in md.disasm(code, va):
        if i.mnemonic == 'push' and i.op_str.startswith('0x'):
            a = int(i.op_str, 16)
            if pair.new.in_image(a) and pair.new.image_bytes[a - pair.new.lo:a - pair.new.lo + 4] == b'map\0':
                for s, at in ((pair.orig, MT_EXT), (pair.new, a)):
                    s.pe.add_name(at, '__td09_s_szMapExt')
                    s.by_name.setdefault('__td09_s_szMapExt', at)
                return
    raise SystemExit('t7cases_fixa_dec: our s_szMapExt not found in OnReceive')


def _mtr(flag):
    return (regs(ecx=obj(0)), args(obj(1)), {}, {}, [(None, MT_FLAG, bytes([flag]))])


def _mtr_on(pair, f):
    out = []
    for flag in (1, 0):
        pair.data = [(None, MT_FLAG, bytes([flag]))]
        try:
            ro = pair.run_orig(f, regs(ecx=obj(0)), args(obj(1)), {})
            rn = pair.run_new(f, regs(ecx=obj(0)), args(obj(1)), {}, ('FixMapToolsNameRead',), True)
        finally:
            pair.data = ()
        flag_va = pair.new.by_name[MT_FLAG]
        if flag:
            out.append(('a refused message: no Load (1.4b calls %d function(s)), the flag cleared'
                        % len(ro['calls']), returned(rn) and not rn['calls'] and ro['calls']
                        and written(rn, flag_va, 1) == b'\x00'))
        else:
            out.append(('a message that was not refused: Load is called as in 1.4b (%d call(s))' % len(rn['calls']),
                        returned(rn) and len(rn['calls']) == len(ro['calls']) > 0))
    return out


CASES += [
    {'name': 'CMapTools::OnReceive (TD-09)', 'image': 'sh3exe', 'ova': 0x004ab070,
     'sym': '?OnReceive@CMapTools@@UAE_NPAVIMessenger@MsgNet@@@Z', 'ret': 'int', 'switches': ['FixMapToolsNameRead'],
     'fixes': [], 'entry': 'TD-09', 'off': lambda pair: _mtr_names(pair) or [_mtr(0), _mtr(1)],
     'teeth_cases': lambda: [_mtr(1)],
     'on': _mtr_on, 'fix_spec': 'on: after a refused name the message loads nothing'},
]


