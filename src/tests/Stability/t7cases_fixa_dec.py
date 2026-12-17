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


# the CMapTools object: its IMessenger part (ecx) at obj(0) + 4, the vtable at obj(2), Load (slot 0x18) at obj(3) with
# its pop (thiscall, 3 arguments): with a generated vtable the stub popped nothing and the return went on into the
# data after s_szMapExt, which depends on the image's layout
MT_THIS = obj(0) + 4
MT_OV = {obj(0): struct.pack('<I', obj(2)), obj(2) + 0x18: struct.pack('<I', obj(3))}
MT_POPS = {obj(3): 12}


def _mtr(flag):
    return (regs(ecx=MT_THIS), args(obj(1)), dict(MT_OV), {}, [(None, MT_FLAG, bytes([flag]))])


def _mtr_on(pair, f):
    out = []
    for flag in (1, 0):
        pair.data = [(None, MT_FLAG, bytes([flag]))]
        try:
            ro = pair.run_orig(f, regs(ecx=MT_THIS), args(obj(1)), dict(MT_OV))
            rn = pair.run_new(f, regs(ecx=MT_THIS), args(obj(1)), dict(MT_OV), ('FixMapToolsNameRead',), True)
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
     'fixes': [], 'entry': 'TD-09', 'off': lambda pair: _mtr_names(pair) or [_mtr(0), _mtr(1)], 'pops': MT_POPS,
     'teeth_cases': lambda: [_mtr(1)],
     'on': _mtr_on, 'fix_spec': 'on: after a refused name the message loads nothing'},
]


# =========================================================================== SH3Sim.act: sShipCmdMsg::Serialize (TD-10)
# 1.4b 0x10025980, this (ecx) = the message's IMessage part (the object + 4): +0x14 the post time, +0x3C the order,
# +0x41 the declutch byte (SimSerInt 0x10024450 / SimSerByte 0x100243f0: eax = the stream, ecx / edx = the field), then
# the signed count byte +0x40 (the object's m_nShafts +0x44, never on the wire) dwords of +0x44.. (m_Data), big-endian.
# A framed message as CMessenger::Update reads it: the 2-byte header and the 2-byte object id before the body (pos 4),
# the stream's first member the message length (4 + 9 + 4 n).
SC_FOLLOW = [(0x10024450, '?SimSerInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z'),
             (0x100243f0, '?SimSerByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z'),
             (0x10024580, '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z')]
SC_VALS = [0x3f800000, 0x40000000, 0x40400000, 0x40800000, 0x40a00000, 0x40c00000, 0x40e00000, 0x41000000, 0x41100000]


def _sc_body(n, order=0x3f000000):
    return struct.pack('>II', 1234, order) + b'\x05' + b''.join(struct.pack('>I', v) for v in SC_VALS[:n])


def _sc(count, body=b'', writing=0, framed=True, length=None, data=SC_VALS):
    this, s, buf = obj(0), obj(2), obj(3)
    pre = b'\x00\x15\x01\x02' if framed else b''
    raw = pre + body
    ov = {this + 0x14: P(77), this + 0x3c: P(0x3e800000), this + 0x40: bytes([count & 0xff, 3, 0, 0]),
          this + 0x44: b''.join(P(v) for v in data[:8]), buf: raw + b'\xee' * 16}
    if length is None:
        length = len(raw) if framed else 0
    ov.update(_stream(s, buf, len(raw) if not writing else 64, writing, pos=len(pre), length=length))
    return regs(ecx=this), args(s), ov


def _sc_off():
    return [_sc(0, _sc_body(0)), _sc(2, _sc_body(2)), _sc(2, _sc_body(2), framed=False), _sc(0, _sc_body(2)),
            _sc(2, _sc_body(1)), _sc(1, _sc_body(3)), _sc(2, writing=1), _sc(0, writing=1), _sc(3, writing=1, framed=False)]


def _sc_shafts(r):
    return [written(r, obj(0) + 0x44 + 4 * i) for i in range(9)]


def _sc_on(pair, f):
    out = []
    for desc, count, n, framed, want in (('count 0, a framed 17-byte message (2 shafts)', 0, 2, True, 2),
                                         ('count 2, a framed message of 3 shafts', 2, 3, True, 3),
                                         ('count 0, a framed message of 8 shafts', 0, 8, True, 8),
                                         ('count 0, an unframed stream (length 0): 1.4b\'s count', 0, 2, False, 0),
                                         ('count 9, unframed: capped at 8', 9, 9, False, 8)):
        rg, a, ov = _sc(count, _sc_body(n), framed=framed)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, ('FixShipCmdShafts',), True)
        got = _sc_shafts(rn)
        ok = returned(rn) and all(got[i] == P(SC_VALS[i]) for i in range(want)) and \
            all(g is None for g in got[want:]) and written(rn, obj(2) + 0xc) == P((4 if framed else 0) + 9 + 4 * want)
        out.append(('%s: %d shaft value(s) read (1.4b reads %d)' % (desc, want, sum(1 for g in _sc_shafts(ro) if g)), ok))
    # a damaged length (not whole dwords after the 9 bytes): 1.4b's count
    rg, a, ov = _sc(2, _sc_body(2), length=4 + 9 + 4 * 2 + 1)
    rn = pair.run_new(f, rg, a, ov, ('FixShipCmdShafts',), True)
    out.append(('a length that is not 9 + 4 n after the header: 1.4b\'s count (2)', returned(rn)
                and written(rn, obj(2) + 0xc) == P(4 + 9 + 8)))
    # the writer is unchanged: 9 + 4 count bytes
    rg, a, ov = _sc(2, writing=1)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, ('FixShipCmdShafts',), True)
    out.append(('the writer with the switch on writes what 1.4b writes (17 bytes)',
                returned(rn) and written(rn, obj(2) + 0xc) == P(4 + 17) == written(ro, obj(2) + 0xc) and
                all(written(rn, obj(3) + 4 + i, 1) == written(ro, obj(3) + 4 + i, 1) is not None for i in range(17))))
    return out


CASES += [
    {'name': 'sShipCmdMsg::Serialize (TD-10)', 'image': 'sh3sim', 'ova': 0x10025980,
     'sym': '?Serialize@sShipCmdMsg@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': ['FixShipCmdShafts'],
     'fixes': [], 'entry': 'TD-10', 'follow': SC_FOLLOW, 'off': _sc_off,
     'teeth_cases': lambda: [_sc(0, _sc_body(2))], 'on': _sc_on,
     'fix_spec': 'on: the reader takes the shaft count from the framed message length (0..8 whole dwords after the 9 '
                 'bytes), else 1.4b\'s count capped at 8; the writer is unchanged'},
]


# =========================================================================== sh3.exe: sUnitContact::Serialize (TD-13)
# 1.4b 0x4b3c10, this (ecx) = the contact's IMessage part (the object + 0x10): +0x06 m_To (SIDNet), +0x20 the three
# ContactSample (0xc0 bytes, raw: SerializeBlock -> WriteBytes 0x4856b0 / ReadBytes 0x4b36b0), +0xe0 m_nSamples,
# +0xe4 m_pUnit (0 here: the id is nil), +0xe8 m_pSubObj, +0xec m_type, +0xf0 / +0xf4 the flags, +0xf8 m_side,
# +0xfc m_nSizeClass, +0x100 m_bRemoved, +0x104 / +0x108 m_pInfo / m_pDisplayInfo (0: the names are "", no platform
# lookup), +0x10c m_kind, +0x110 m_fNoise, +0x114 m_lifetime, +0x118 m_bShowSensors.  The helpers run for real.
UC_ORIG = [0x409430, 0x409510, 0x409550, 0x409660, 0x4096f0, 0x4100a0, 0x429230, 0x4856b0, 0x485d50, 0x486390, 0x4b36b0]
UC_OURS = ['?ReadInt@CNetStream@@QAE_NPAX@Z', '?WriteByte@CNetStream@@QAE_NE@Z', '?ReadByte@CNetStream@@QAE_NPAX@Z',
           '?WriteString@CNetStream@@QAE_NPBD@Z', '?ReadString@CNetStream@@QAE_NPAD@Z',
           '?SerializeUChar@CNetStream@@QAE_NPAE@Z', '?WriteInt@CNetStream@@QAE_NI@Z', '?WriteBytes@CNetStream@@QAE_NPBXI@Z',
           '?Serialize@CNetStream@@QAE_NPAUSIDNet@MsgNet@@@Z', '?ReadBytes@CNetStream@@QAE_NPAXI@Z',
           '?StabPackSample@@YAXABUContactSample@@PAE@Z', '?StabUnpackSample@@YAXAAUContactSample@@PBE@Z',
           '?StabSerializeSamples@@YAXPAVCNetStream@@PAUContactSample@@@Z']
UC_OURS.append('?ReadStr@CNetStream@@QAE_NPAD@Z')
SIDNET_CTOR = 'imp:messagenet.dll!??0SIDNet@MsgNet@@QAE@XZ'
SIDNET_SETNIL = 'imp:messagenet.dll!?SetNil@SIDNet@MsgNet@@QAEXXZ'
SIDNET_ISNIL = 'imp:messagenet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ'
SIDNET_SET = bytes.fromhex('66C701FFFF' 'C64102FF' '89C8' 'C3')          # id = 0xFFFF, machine = 0xFF; return this
SIDNET_TEST = bytes.fromhex('668139FFFF' '7409' '807902FF' '7403' '31C0' 'C3' 'B801000000' 'C3')   # id == 0xFFFF || machine == 0xFF
UC_IAT = [(0x0051d76c, 0x0051d770), (0x0051d7b4, 0x0051d7b8), (0x0051d7d0, 0x0051d7d4)]   # 1.4b's IAT slots of the three
UC_VT = 0x00ab0000          # a vftable address the block carries (any value: the writer's build's)


def _uc_samples(seed=1):
    out = b''
    for k in range(3):
        s = struct.pack('<HHI', 10 + k, 20 + k, 1000 * (k + 1) + seed) + P(UC_VT) + P(0) + \
            struct.pack('<ddf', 1.5e6 + k, -2.5e5 * seed, 7.0) + P(0xcdcdcdcd) + \
            struct.pack('<fffff', 0.5, 0.0, -0.5, 45.0 * k, 12.5) + P(0xcdcdcdcd)
        out += s
    return out


def _uc_tail():
    # m_nSamples, the nil id (ffff, machine 0), type, flags, prev flags, side, size class, removed, "", "", kind,
    # noise, lifetime, show sensors (the reader's stream form)
    return struct.pack('>I', 3) + b'\xff\xff' + struct.pack('<I', 2) + struct.pack('>II', 5, 1) + \
        struct.pack('<II', 1, 2) + b'\x00' + b'\x00' + b'\x00' + struct.pack('<I', 1) + struct.pack('>II', 0x3f000000, 300) + b'\x01'


def _uc(writing, samples=None, stream_samples=None, size=None):
    this, s, buf = obj(0), obj(2), obj(3)
    ov = {this + 0x06: b'\x12\x34\x00', this + 0x20: samples if samples is not None else _uc_samples(),
          this + 0xe0: P(3) + P(0) + P(0) + P(2) + P(5) + P(1) + P(1) + P(2) + b'\0\0\0\0' + P(0) + P(0) + P(1) +
          P(0x3f000000) + P(300) + b'\x01'}
    if writing:
        ov[buf] = bytes(0x200)
        ov.update(_stream(s, buf, 0x200 if size is None else size, 1))
    else:
        body = b'\x00\x07' + (stream_samples if stream_samples is not None else _uc_samples(2)) + _uc_tail()
        ov[buf] = body + bytes(16)
        ov.update(_stream(s, buf, len(body) if size is None else size, 0))
    return regs(ecx=this), args(s), ov


def _uc_setup(pair):
    import emucheck
    _follow_more(pair, UC_ORIG, UC_OURS)
    for n, code in ((SIDNET_CTOR, SIDNET_SET), (SIDNET_SETNIL, SIDNET_SET), (SIDNET_ISNIL, SIDNET_TEST)):
        emucheck.INTRINSICS[n] = code       # (run_t7_fixa restores emucheck's tables after the case)
        emucheck.SILENT.add(n)


def _uc_off(pair):
    # writing only: a load reads the field form whatever the switch (the user's decision 2026-12-16; checked in _uc_on)
    _uc_setup(pair)
    return [_uc(1), _uc(1, size=0x40)]


def _uc_teeth(pair):
    _uc_setup(pair)
    return [_uc(1)]


def _zero_slots(block):
    b = bytearray(block)
    for k in range(3):
        for o in (0x24, 0x3c):
            b[0x40 * k + o:0x40 * k + o + 4] = bytes(4)
    return bytes(b)


def _uc_on(pair, f):
    _uc_setup(pair)
    out = []
    # writing: the block is 1.4b's (the vftable slot too: the object's own pointer) but for the two paddings (0)
    rg, a, ov = _uc(1)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, ('FixContactSampleFields',), True)
    bo = bytes((written(ro, obj(3) + i, 1) or b'?')[0] for i in range(2, 2 + 0xc0))
    bn = bytes((written(rn, obj(3) + i, 1) or b'?')[0] for i in range(2, 2 + 0xc0))
    tail = lambda r: [written(r, obj(3) + i, 1) for i in range(2 + 0xc0, 2 + 0xc0 + 0x40)]
    out.append(('writing: the 0xc0-byte block equals 1.4b\'s, the vftable slot too (%s), the paddings 0'
                % bo[8:12].hex(), returned(rn) and bo == _uc_samples() and bn == _zero_slots(bo)
                and tail(rn) == tail(ro) and written(rn, obj(2) + 0xc) == written(ro, obj(2) + 0xc)))
    # reading: the fields of the block, the object's own vftable kept (1.4b copies the stored one)
    own = P(0x00c0ffee)
    mem = bytearray(_uc_samples())
    for k in range(3):
        mem[0x40 * k + 8:0x40 * k + 12] = own
    rg, a, ov = _uc(0, samples=bytes(mem))
    ro = pair.run_orig(f, rg, a, ov)
    src = _uc_samples(2)

    def final(r, at, n, before):
        return bytes((written(r, at + i, 1) or before[i:i + 1])[0] for i in range(n))
    # (a load reads the field form whatever the switch: the switch off as on)
    for sw, label in ((('FixContactSampleFields',), 'on'), ((), 'off')):
        rn = pair.run_new(f, rg, a, ov, sw, bool(sw))
        ok = returned(rn)
        for k in range(3):
            base, blk = obj(0) + 0x20 + 0x40 * k, 0x40 * k
            ok = ok and written(ro, base + 8) == P(UC_VT)          # (1.4b: the stored vftable)
            ok = ok and all(written(rn, base + o + i, 1) is None for o in (0x08, 0x24, 0x3c) for i in range(4))
            for o, n in ((0, 8), (0xc, 0x18), (0x28, 0x14)):
                ok = ok and final(rn, base + o, n, bytes(mem[blk + o:blk + o + n])) == src[blk + o:blk + o + n]
        out.append(('reading, the switch %s: the sample fields read, the object keeps its vftable (1.4b writes the '
                    'stored %08x)' % (label, UC_VT), ok))
    # a block cut short by the end of the stream: the samples unchanged
    rg, a, ov = _uc(0, size=0x50)
    for sw, label in ((('FixContactSampleFields',), 'on'), ((), 'off')):
        rn = pair.run_new(f, rg, a, ov, sw, bool(sw))
        out.append(('reading a block cut short, the switch %s: the samples are left as they were' % label, returned(rn)
                    and all(written(rn, obj(0) + 0x20 + i, 1) is None for i in range(0xc0))))
    return out


CASES += [
    {'name': 'sUnitContact::Serialize (TD-13)', 'image': 'sh3exe', 'ova': 0x004b3c10,
     'sym': '?Serialize@sUnitContact@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void',
     'switches': ['FixContactSampleFields'], 'fixes': [], 'entry': 'TD-13', 'off': _uc_off, 'teeth_cases': _uc_teeth,
     'own_reads': UC_IAT,
     'on': _uc_on,
     'fix_spec': 'on: the samples are written field by field in 1.4b\'s 0xc0-byte x86 form (the vftable slot as '
                 '1.4b writes it), the paddings 0; a load (whatever the switch) reads the fields and keeps the object\'s vftable'},
]
