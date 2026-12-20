r"""t7cases_fixa_mp.py: emulator cases (run_t7_fixa.py) of round 2's slice "fix_a", part MP (Multiplayer.act,
MessageNet.dll, the game-service library): the category A fixes whose check sits inside one function, run as
run_t7.py's shape (off = 1.4b, Enabled=1 normal = 1.4b, the FIX_STATUS trigger: no fault and the fallback).
Object layouts are those of our headers (named in each helper); the off check verifies them against 1.4b.
"""
import struct

from t7emu import obj, wint, written
from t7cases import P, regs, a_trigger, a_normal, returned, fake_vtable, slot
from t7cases_fixa import args, no_writes, with_rets


def _be(v):
    return struct.pack('>I', v & 0xffffffff)


# =========================================================================== Client.cpp: CClient::OnSetBarrier
def _barrier(n_src, srcs=None, master=0):
    """CClient: m_Barriers[3] +0x44 (SBarrier 0x2C: m_bSet +0, m_bTimed +1, m_nTime +4, m_Sources[8] +8,
    m_nSources +0x28), m_Players[8] +0xCC (m_Players[0].m_bMaster: the record zeroed, so OnTimeout returns at once),
    m_nPlayers +0x1CC; the message body obj(1): the barrier id (big-endian int)."""
    this = obj(0)
    srcs = srcs if srcs is not None else list(range(1, n_src + 1))
    b = bytes(8) + b''.join(P(s) for s in srcs) + bytes(4 * (8 - len(srcs))) + P(n_src)
    ov = {this + 0x44: b * 3, this + 0xcc: bytes(0x20 * 8) + P(3)}
    return this, ov


def _setbarrier(n_src, frm, bid=1):
    this, ov = _barrier(n_src)
    ov = dict(ov)
    ov[obj(1)] = _be(bid)
    return regs(ecx=this), args(frm, 0x66, obj(1), 4), ov


def _setbarrier_trigger():
    this = obj(0)
    sb = this + 0x44 + 0x2c          # barrier 1
    return [('a ninth source for a barrier with 8 sources: ignored (1.4b writes m_Sources[8], which is m_nSources)',
             *_setbarrier(8, 9), lambda rn, ro: returned(rn) and
             not any(sb + 8 <= a < sb + 0x2c for a in rn['writes']))]


BITSTREAM_READ = [(0x10038360, '??0CGSBitStream@@QAE@XZ'), (0x100381e0, '?SetReadBuffer@CGSBitStream@@QAEXPADH@Z'),
                  (0x10038510, '?ReadInt@CGSBitStream@@QAE_NPAI@Z'), (0x10041840, '?GSGetInt@@YAIPAD@Z')]


# =========================================================================== GSSession.cpp: CGSSession::Pack (read)
def _sess_blob(ca, cb, players=0):
    s = b'Sess'.ljust(0x21, b'\0') + b'host'.ljust(0x10, b'\0') + struct.pack('>H', 2346) + _be(7) + \
        b'addr'.ljust(0x10, b'\0') + _be(8) + _be(2) + _be(ca) + _be(cb) + b'\x01\x00' + _be(5) + b'\x00' + _be(0) + \
        b'1.4b'.ljust(0x21, b'\0') + b'info'.ljust(0x80, b'\0')
    for i in range(players):
        s += (b'P%d' % i).ljust(0x10, b'\0') + bytes(range(16)) + b'\x01'
    return s


def _pack(ca, cb, players=None):
    """CGSSession::Pack(buf, size, false): SGSSessionInfo at +0 (m_nCountA +0x58, m_nCountB +0x5C, m_Players[8]
    +0x10E, 0x21 bytes each), m_Stream +0x244 (CGSBitStream); GSTime's time() stub answers 1000."""
    this = obj(0)
    blob = _sess_blob(ca, cb, (ca + cb) & 0xffffffff if players is None else players).ljust(0x400, b'\0')
    # (the CGSBitStream readers are stubs here: the counts the reply carries are preset in the record, as the
    # readers would store them; the checks are on Pack's own test and its player reads)
    return regs(ecx=this), args(obj(1), 0x400, 0), {this: bytes(0x58) + struct.pack('<II', ca & 0xffffffff, cb & 0xffffffff) + bytes(0x200), obj(1): blob}


TIME = 'imp:msvcr71.dll!time'


def _pack_cases():
    return [_pack(a, b) + ({TIME: 1000},) for a, b in ((2, 1), (8, 0), (0, 0), (4, 4))]


def _pack_trigger(pair, f):
    pl = obj(0) + 0x10e

    def no_player_reads(rn):
        return not [c for c in rn['calls'] if c['args'] and pl <= c['args'][0] < pl + 0x21 * 8]
    return with_rets({TIME: 1000}, lambda: a_trigger([
        ('count A 9, count B 0xFFFFFFFF (the sum wraps to 8): -3, no player read (1.4b reads 8 and reports '
         'counts of 9 and 4294967295)', *_pack(9, 0xffffffff, 8),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xfffffffd and no_player_reads(rn)),
        ('count A 0xFFFFFFF9, count B 0xF (sum 8): -3', *_pack(0xfffffff9, 0xf, 8),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xfffffffd and no_player_reads(rn))])(pair, f))


CASES = [
    {'name': 'CClient::OnSetBarrier', 'image': 'multiplayer', 'ova': 0x10002ab0,
     'sym': '?OnSetBarrier@CClient@@QAEXGEPAXF@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-116'],
     'entry': 'MP-116', 'follow': BITSTREAM_READ, 'off': a_normal([_setbarrier(2, 7), _setbarrier(0, 3, 0), _setbarrier(7, 12, 2),
                                         _setbarrier(3, 2), _setbarrier(1, 1, 5)]),
     'trigger': lambda pair, f: a_trigger(_setbarrier_trigger())(pair, f),
     'fix_spec': 'trigger: a ninth source of a barrier is ignored (m_Sources[8] / m_nSources not written)'},
    {'name': 'CGSSession::Pack', 'image': 'multiplayer', 'ova': 0x10042480, 'sym': '?Pack@CGSSession@@QAEHPADH_N@Z',
     'ret': 'int', 'switches': [], 'fixes': ['MP-204'], 'entry': 'MP-204', 'off': _pack_cases,
     'trigger': _pack_trigger,
     'fix_spec': 'trigger: a reply whose count A or B alone exceeds 8 (their sum wrapping to 8) gives -3'},
]


# =========================================================================== SessionInfo.cpp / Client.cpp / Replay.cpp
# (MP-102 / MP-103: the stream readers of the session records, read mode; our VC7.1 build with the fixes on runs the
# fixed path, the original 1.4b the unfixed one)
MPSTREAM_READ = [(0x10001d10, '?SerializeShort@CMPStream@@QAE_NPAF@Z'), (0x10003870, '?SerializeByte@CMPStream@@QAE_NPAE@Z'),
                 (0x10005a40, '?ReadInt@CMPStream@@QAE_NPAX@Z'), (0x10003960, '?ReadString@CMPStream@@QAE_NPAD@Z'),
                 (0x10003260, '?ReadBytes@CMPStream@@QAE_NPADI@Z')]
SPID_FOLLOW = MPSTREAM_READ + [(0x1000a7b0, '?Serialize@SPlayerId@@QAEXPAVCMPStream@@@Z')]
STREAM = obj(2)


def _stream(data):
    """CMPStream (CMsgStream): buffer +4, size +8, pos +0xC, writing +0x10, error +0x18; the data at obj(3)."""
    return {STREAM: P(0) + P(obj(3)) + P(len(data)) + P(0) + bytes(16), obj(3): data}


def _pid_bytes(name, nlen=None, pid=0x1234):
    return struct.pack('>H', pid) + b'\x02' + _be(1) + _be(80) + _be(5) + \
        bytes([len(name) if nlen is None else nlen]) + name


def _spid(name, nlen=None):
    """SPlayerId::Serialize(s): m_nId +0, m_nSlot +2, m_Name[0x11] +3, m_nPing +0x14, m_unused_18 +0x18, m_bMaster +0x1C;
    the record obj(0) is followed by a guard (obj(0) + 0x20..0x60)."""
    ov = _stream(_pid_bytes(name, nlen) + bytes(64))
    ov[obj(0)] = b'\x5a' * 0x60
    return regs(ecx=obj(0)), args(STREAM), ov


def _spid_trigger():
    return [('a 40-character name (0x11-byte field): the stream fails, the name not read (1.4b reads 40 bytes into '
             'm_Name, over m_nPing .. m_bMaster and past the record)', *_spid(b'N' * 40),
             lambda rn, ro: returned(rn) and written(rn, STREAM + 0x18, 1) == b'\x01' and
             no_writes(rn, obj(0) + 3, obj(0) + 0x14) and no_writes(rn, obj(0) + 0x20, obj(0) + 0x60))]


def _start(n, players=None):
    """SStartInfo::Serialize(s): m_nTime +0, m_nParam +4, m_nPlayers +8 (big-endian short), m_Players[8] +0xC
    (0x20 each); a guard after the record (obj(0) + 0x10C..0x200)."""
    data = _be(1000) + _be(3) + struct.pack('>H', n) + \
        b''.join(_pid_bytes(b'P%d' % i) for i in range(n if players is None else players))
    ov = _stream(data + bytes(32))
    ov[obj(0)] = b'\x5a' * 0x200
    return regs(ecx=obj(0)), args(STREAM), ov


def _start_trigger():
    return [('a player count of 9 (8 slots): the stream fails, no ninth player read past the array (1.4b reads it '
             'into the bytes after m_Players[8])', *_start(9),
             lambda rn, ro: returned(rn) and written(rn, STREAM + 0x18, 1) == b'\x01' and
             no_writes(rn, obj(0) + 0x10c, obj(0) + 0x200))]


def _rhead(tag, tlen=None):
    """SReplayFileHead::Serialize(s): m_szTag[0x20] +0, m_nVersion +0x20, m_nValue +0x24; a guard after it."""
    data = bytes([len(tag) if tlen is None else tlen]) + tag + _be(1) + _be(0)
    ov = _stream(data + bytes(32))
    ov[obj(0)] = b'\x5a' * 0x100
    return regs(ecx=obj(0)), args(STREAM), ov


def _rhead_trigger():
    return [('a 60-character tag (0x20-byte field): the header fails, nothing written past m_szTag (1.4b reads 60 '
             'bytes over m_nVersion / m_nValue and past the record)', *_rhead(b'T' * 60),
             lambda rn, ro: returned(rn) and written(rn, STREAM + 0x18, 1) == b'\x01' and
             no_writes(rn, obj(0) + 0x20, obj(0) + 0x100))]


CASES += [
    {'name': 'SPlayerId::Serialize', 'image': 'multiplayer', 'ova': 0x1000a7b0,
     'sym': '?Serialize@SPlayerId@@QAEXPAVCMPStream@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-103'],
     'entry': 'MP-103', 'follow': MPSTREAM_READ,
     'off': a_normal([_spid(b'Kaleun'), _spid(b''), _spid(b'P' * 16), _spid(b'abc', 2)]),
     'trigger': lambda pair, f: a_trigger(_spid_trigger())(pair, f),
     'fix_spec': 'trigger: a name length byte >= 0x11 fails the stream before the read (no write past m_Name)'},
    {'name': 'SStartInfo::Serialize', 'image': 'multiplayer', 'ova': 0x10002350,
     'sym': '?Serialize@SStartInfo@@QAEXPAVCMPStream@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-102'],
     'entry': 'MP-102', 'follow': SPID_FOLLOW, 'off': a_normal([_start(2), _start(8), _start(0), _start(3, 2)]),
     'trigger': lambda pair, f: a_trigger(_start_trigger())(pair, f),
     'partial': 'SStartInfo::Serialize (OnStartGame\'s clamp of k into m_Players[8] not run)',
     'fix_spec': 'trigger: a player count above 8 fails the stream (no read past m_Players[8])'},
    {'name': 'SReplayFileHead::Serialize', 'image': 'multiplayer', 'ova': 0x1000b540,
     'sym': '?Serialize@SReplayFileHead@@QAEXPAVCMPStream@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-103'],
     'entry': 'MP-103', 'follow': MPSTREAM_READ,
     'off': a_normal([_rhead(b'SH3/REP/FLE'), _rhead(b''), _rhead(b'X' * 31), _rhead(b'SH3', 5)]),
     'trigger': lambda pair, f: a_trigger(_rhead_trigger())(pair, f),
     'fix_spec': 'trigger: a tag length byte >= 0x20 fails the header (no write past m_szTag)'},
]


def _onstart(n, me_in=True):
    """CClient::OnStartGame(from, type, data, size): m_Players[8] +0xCC (0x20 each; m_Players[0].m_nId: this
    machine's id 0x500), m_nPlayers +0x1CC; the body: SStartInfo's stream form (ids 0x500 + i; with me_in false none
    is this machine's)."""
    data = _be(1000) + _be(3) + struct.pack('>H', n) + \
        b''.join(_pid_bytes(b'P%d' % i, pid=(0x500 + i if me_in else 0x600 + i)) for i in range(n))
    this = obj(0)
    ov = {this: b'\x5a' * 0x400, this + 0xcc: struct.pack('<H', 0x500), obj(3): data}
    return regs(ecx=this), args(7, 0x65, obj(3), len(data)), ov


def _onstart_trigger():
    this = obj(0)
    return [('8 players none of which is this machine (k reaches 8): the eighth goes to m_Players[7], m_nPlayers '
             'stays 8 (1.4b writes m_Players[8], which is m_nPlayers and the members after it)', *_onstart(8, False),
             lambda rn, ro: returned(rn) and wint(rn, this + 0x1cc) in (8, None) and
             written(rn, this + 0xcc + 7 * 0x20, 2) == struct.pack('<H', 0x607) and
             no_writes(rn, this + 0x1d0, this + 0x1ec))]


CASES += [
    {'name': 'CClient::OnStartGame', 'image': 'multiplayer', 'ova': 0x10002840,
     'sym': '?OnStartGame@CClient@@QAEXGEPAXF@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-102'],
     'entry': 'MP-102', 'follow': SPID_FOLLOW + [(0x10002350, '?Serialize@SStartInfo@@QAEXPAVCMPStream@@@Z')],
     'off': a_normal([_onstart(3), _onstart(8), _onstart(2, False), _onstart(0)]),
     'trigger': lambda pair, f: a_trigger(_onstart_trigger())(pair, f),
     'fix_spec': 'trigger: 8 players without this machine: k clamped into m_Players[8] (the eighth to m_Players[7])'},
]


# =========================================================================== Client.cpp: the library callbacks
# (the IGSClientCallback methods take this + 0x28, the IClientBarriers ones this + 0x2C: CClient's bases
# sRuntimeInstance, IClientPlayers +0x18, IClientConnection +0x1C, IClientMessages +0x20, INetTransport +0x24,
# IGSClientCallback +0x28, IClientBarriers +0x2C)
CB, BAR = 0x28, 0x2c


def _client(n=3, master=None, name_ids=(0x500, 0x501, 0x502, 0x503)):
    """CClient: m_Barriers[3] +0x44, m_Players[8] +0xCC (m_nId +0, m_Name +3, m_bMaster +0x1C), m_nPlayers +0x1CC,
    m_Session (CSessionDesc) +0x1D0 (m_Name +0, m_Packed +0x21), m_bConnected +0x394, m_bChanged +0x398,
    m_nStabWaitStart[3] +0x3A4 (ours only)."""
    this = obj(0)
    pl = b''
    for i in range(8):
        r = bytearray(0x20)
        if i < n:
            r[0:2] = struct.pack('<H', name_ids[i])
            r[3:5] = b'P%d' % i
            if master == i:
                r[0x1c:0x20] = P(1)
        pl += bytes(r)
    ov = {this: b'\x5a' * 0x400, this + 0x44: bytes(0x2c * 3), this + 0xcc: pl + P(n),
          this + 0x394: b'\x01\x01\x00\x00' + P(0) + P(666) + b'\x01\x00\x00\x00' + bytes(12)}
    return this, ov


def _left(i, master=None):
    this, ov = _client(master=master)
    return regs(ecx=this + CB), args(0x500 + i), ov


def _left_trigger():
    this = obj(0)
    return [('the host (player 1, m_bMaster) leaves: m_bConnected false, no Disconnect from inside the library '
             'callback (1.4b calls Disconnect there, which deletes the library client it is called from)',
             *_left(1, master=1), lambda rn, ro: returned(rn) and written(rn, this + 0x394, 1) == b'\x00' and
             not [c for c in rn['calls'] if any('Disconnect' in n for n in c['callee'])])]


def _delbar(body):
    this, ov = _client()
    ov = dict(ov)
    ov[obj(1)] = body
    return regs(ecx=this), args(7, 0x67, obj(1), len(body)), ov


def _delbar_trigger():
    this = obj(0)
    return [('a body with an id of 1000 and no time: only traced (1.4b clears m_Barriers[1000], 44 KB past the '
             'object)', *_delbar(_be(1000)), lambda rn, ro: returned(rn) and no_writes(rn)),
            ('a 2-byte body (no id): only traced (1.4b clears m_Barriers[the uninitialised id])', *_delbar(b'\x00\x01'),
             lambda rn, ro: returned(rn) and no_writes(rn))]


def _strings(fn_args):
    return fn_args


def _newplayer(name):
    this, ov = _client(n=2)
    ov = dict(ov)
    ov[obj(1)] = name + b'\0'
    return regs(ecx=this + CB), args(0x510, obj(1), 0), ov


def _register(name, sess):
    this, ov = _client(n=1)
    ov = dict(ov)
    ov[obj(1)] = name + b'\0'
    ov[obj(2)] = sess + b'\0'
    return regs(ecx=this + CB), args(0x500, obj(2), 3, 4, obj(1), 0, 1), ov


def _sessinfo(data):
    this, ov = _client(n=2)
    ov = dict(ov)
    ov[obj(1)] = data + b'\0'
    return regs(ecx=this + CB), args(1, 0, obj(1)), ov


def _str_trigger():
    this = obj(0)
    pl2 = this + 0xcc + 2 * 0x20
    return [('OnReceive_NewPlayer, a 60-character name: cut to 16 characters inside m_Name[0x11] (1.4b copies 61 '
             'bytes over the record and the next player)', *_newplayer(b'N' * 60),
             lambda rn, ro: returned(rn) and written(rn, pl2 + 3 + 16, 1) == b'\0' and no_writes(rn, pl2 + 0x14, pl2 + 0x18)
             and no_writes(rn, pl2 + 0x1c, pl2 + 0x60)),
            ('OnRegister, a 60-character player name and a 100-character session name: cut inside m_Name[0x11] / '
             'm_Session.m_Name[0x21]', *_register(b'N' * 60, b'S' * 100),
             lambda rn, ro: returned(rn) and written(rn, this + 0xcc + 3 + 16, 1) == b'\0' and
             no_writes(rn, this + 0xcc + 0x14, this + 0xcc + 0x20) and written(rn, this + 0x1d0 + 0x20, 1) == b'\0'),
            ('OnReceive_SessionInfo, 300 bytes of session data: cut inside m_Session.m_Packed[0x80]',
             *_sessinfo(b'D' * 300), lambda rn, ro: returned(rn) and written(rn, this + 0x1d0 + 0x21 + 0x7f, 1) == b'\0'
             and no_writes(rn, this + 0x1d0 + 0xa1, this + 0x1d0 + 0x130))]


TICK = 'imp:kernel32.dll!GetTickCount'


def _isbar(bid, waitstart, bset=1, tick=1000):
    this, ov = _client()
    ov = dict(ov)
    b = bytearray(0x2c * 3)
    b[0x2c * bid] = bset
    ov[this + 0x44] = bytes(b)
    ov[this + 0x3a4] = P(waitstart) * 3
    return regs(ecx=this + BAR), args(bid), ov, {TICK: tick}


def _isbar_trigger(pair, f):
    this = obj(0)
    return with_rets({TICK: 10000000}, lambda: a_trigger([
        ('barrier 1 set, this machine waiting since tick 1 (now 10000000): false, m_bConnected false (a lost '
         'connection; 1.4b waits for ever)', *_isbar(1, 1, tick=10000000)[:3],
         lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and written(rn, this + 0x394, 1) == b'\x00')])(pair, f))


CASES += [
    {'name': 'CClient::OnReceive_PlayerLeft', 'image': 'multiplayer', 'ova': 0x10001920,
     'sym': '?OnReceive_PlayerLeft@CClient@@UAEXG@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-101'],
     'entry': 'MP-101', 'off': a_normal([_left(1), _left(2), _left(0), _left(7), _left(2, master=1)]),
     'normal': a_normal([_left(1), _left(2), _left(0), _left(7)]),
     'trigger': lambda pair, f: a_trigger(_left_trigger())(pair, f),
     'partial': 'OnReceive_PlayerLeft (CClient::Action\'s disconnect after Process is the next frame\'s, with the '
                'library client: not run)',
     'fix_spec': 'trigger: the host leaving marks the client disconnected without calling Disconnect'},
    {'name': 'CClient::OnDeleteBarrier', 'image': 'multiplayer', 'ova': 0x10002bd0,
     'sym': '?OnDeleteBarrier@CClient@@QAEXGEPAXF@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-104'],
     'entry': 'MP-104', 'follow': BITSTREAM_READ,
     'off': a_normal([_delbar(_be(1) + _be(5000)), _delbar(_be(2) + _be(0)), _delbar(_be(7) + _be(1)),
                      _delbar(_be(0) + b'\x00')]),
     'trigger': lambda pair, f: a_trigger(_delbar_trigger())(pair, f),
     'fix_spec': 'trigger: a body without a valid id is only traced (no Clear)'},
    {'name': 'CClient::OnReceive_NewPlayer', 'image': 'multiplayer', 'ova': 0x10001890,
     'sym': '?OnReceive_NewPlayer@CClient@@UAEXGPAD_N@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-117'],
     'entry': 'MP-117', 'off': a_normal([_newplayer(b'Kaleun'), _newplayer(b''), _newplayer(b'P' * 15)]),
     'trigger': lambda pair, f: a_trigger(_str_trigger()[:1])(pair, f),
     'partial': 'OnRegister / OnReceive_NewPlayer / OnReceive_SessionInfo (CLobbyRemote::OnSession\'s copies: a '
                'separate case)',
     'fix_spec': 'trigger: a too long player name is cut to the field'},
    {'name': 'CClient::OnRegister', 'image': 'multiplayer', 'ova': 0x10001810,
     'sym': '?OnRegister@CClient@@UAEXGPADII0_N1@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-117'],
     'entry': 'MP-117', 'off': a_normal([_register(b'Kaleun', b'Wolfpack'), _register(b'P' * 15, b'S' * 31)]),
     'trigger': lambda pair, f: a_trigger(_str_trigger()[1:2])(pair, f),
     'fix_spec': 'trigger: a too long player / session name is cut to its field'},
    {'name': 'CClient::OnReceive_SessionInfo', 'image': 'multiplayer', 'ova': 0x10001b60,
     'sym': '?OnReceive_SessionInfo@CClient@@UAEXGIPAD@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-117'],
     'entry': 'MP-117', 'off': a_normal([_sessinfo(b'title\ttext'), _sessinfo(b''), _sessinfo(b'D' * 126)]),
     'trigger': lambda pair, f: a_trigger(_str_trigger()[2:])(pair, f),
     'fix_spec': 'trigger: too long session data are cut to m_Packed[0x80]'},
    {'name': 'CClient::IsBarrierSet', 'image': 'multiplayer', 'ova': 0x10002040,
     'sym': '?IsBarrierSet@CClient@@UAE_NH@Z', 'ret': 'bool', 'switches': [], 'fixes': ['MP-106'],
     'entry': 'MP-106', 'follow': [(None, '?StabBarrierExpired@CClient@@QAE_NH@Z'), (None, '?StabBarrierDone@CClient@@QAEXH@Z')],
     'own_reads': [(obj(0) + 0x3a4, obj(0) + 0x3b0)],
     'off': lambda: [_isbar(1, 0), _isbar(0, 0, 0), _isbar(2, 0)],
     'normal': lambda: [_isbar(1, 0), _isbar(0, 0, 0), _isbar(2, 0)],     # (a wait in progress also reads the clock)
     'trigger': _isbar_trigger,
     'partial': 'IsBarrierSet\'s expiry (StabBarrierExpired); normal inputs without a wait in progress (one in '
                'progress makes the same decisions with one more GetTickCount call)',
     'fix_spec': 'trigger: a barrier held past its limit ends as a lost connection (false, m_bConnected false)'},
]


# =========================================================================== LobbyRemote.cpp: CLobbyRemote::OnSession
def _onsession(slen):
    """CLobbyRemote::OnSession(lobby, id, type, name, e, host, g, h, version, info, data, size, maxPlayers, c0,
    players, c4, addr, altAddr, s) (the library callback; ecx as passed): m_nState at ecx + 0x120 (7: refreshing);
    the strings obj(1..6), the 16-byte game data obj(7); the SRemoteSession is a stack local."""
    this = obj(0)
    ov = {this: bytes(0x120) + P(7) + bytes(0x100), obj(7): bytes(16)}
    for i in range(1, 7):
        ov[obj(i)] = (b'%d' % i) * slen + b'\0'
    return regs(ecx=this), list((3, 77, 6, obj(1), 0, obj(2), 0, 0, obj(3), obj(4), obj(7), 16, 8, 0,
                                2, 0, obj(5), obj(6), 0)), ov


def _onsession_trigger():
    return [('1024-character name, host, version, info and addresses from a server: copied cut to their fields, '
             'the function returns (1.4b copies them whole over its stack frame and return address)',
             *_onsession(1024), lambda rn, ro: returned(rn))]


CASES += [
    {'name': 'CLobbyRemote::OnSession', 'image': 'multiplayer', 'ova': 0x10006a40,
     'sym': '?OnSession@CLobbyRemote@@UAEXHHFPADH0HH00PAXIHHHH00H@Z', 'ret': 'void', 'switches': [],
     'fixes': ['MP-117'], 'entry': 'MP-117', 'off': a_normal([_onsession(3), _onsession(1)]),
     'trigger': lambda pair, f: a_trigger(_onsession_trigger())(pair, f),
     'fix_spec': 'trigger: too long server strings are cut to the session record\'s fields'},
]


# =========================================================================== LobbyRemote.cpp: CLobbyRemote::StartLan
LAN_CTOR = '??0CLobbyLan@@QAE@PAVCGSConnectInfo@@PAUSRemoteSession@@@Z'
ENGALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _startlan(old):
    """CLobbyRemote::StartLan(s): vtable +0 (slot 9 GetConnectInfo: a fake), m_nState +0x380, m_pLan +0x390,
    m_Session +0x3C0 (0x8F dwords copied from the new helper's +0x168); the old helper obj(6) (its vtable obj(7):
    slot 0 the deleting destructor); EngAlloc / the CLobbyLan constructor answer the new helper obj(5)."""
    this = obj(0)
    ov = {this: P(obj(4)) + bytes(0x37c) + P(5) + bytes(12) + P(obj(6) if old else 0) + bytes(0x300),
          obj(5): bytes(0x400), obj(6): P(obj(7)) + bytes(0x3c0)}
    ov.update(fake_vtable(obj(4)))
    ov.update(fake_vtable(obj(7)))
    rets = {ENGALLOC: obj(5), LAN_CTOR: obj(5), slot(obj(4), 9): obj(8)}
    return regs(ecx=this), args(obj(9)), ov, rets


def _startlan_trigger(pair, f):
    rg, a, ov, rets = _startlan(True)
    return with_rets(rets, lambda: a_trigger([
        ('a second StartLan while a helper lobby exists: the old helper is stopped and deleted before the new one '
         'is stored (1.4b overwrites m_pLan: the old helper and its socket leak and keep running)', rg, a, ov,
         lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x390) == obj(5) and
         [c for c in rn['calls'] if any('Stop@CLobbyLan' in n for n in c['callee'])] and
         [c for c in rn['calls'] if any(n == slot(obj(7), 0) for n in c['callee'])])])(pair, f))


CASES += [
    {'name': 'CLobbyRemote::StartLan', 'image': 'multiplayer', 'ova': 0x10005b00,
     'sym': '?StartLan@CLobbyRemote@@UAEHPAUSRemoteSession@@@Z', 'ret': 'int', 'switches': [], 'fixes': ['MP-115'],
     'entry': 'MP-115', 'own_reads': [(obj(0) + 0x390, obj(0) + 0x394)],     # (the fix's test of m_pLan)
     'pops': {obj(4) + 0x800 + 16 * 9: 0, obj(7) + 0x800: 4},
     'off': lambda: [_startlan(False)], 'trigger': _startlan_trigger,
     'fix_spec': 'trigger: an existing helper lobby is stopped and deleted first'},
]


# =========================================================================== LobbyRemote.cpp: CLobbyRemote::Download
def _wininet():
    import emucheck
    for n, pop in (('wininet.dll!InternetOpenA', 20), ('wininet.dll!InternetOpenUrlA', 24),
                   ('wininet.dll!InternetReadFile', 16), ('wininet.dll!InternetCloseHandle', 4)):
        emucheck.IMPORT_POP.setdefault(n, pop)


NET, URLH = 0x77000010, 0x77000020
OPEN, OPENURL, READ = 'imp:wininet.dll!InternetOpenA', 'imp:wininet.dll!InternetOpenUrlA', 'imp:wininet.dll!InternetReadFile'
FOPEN = 'imp:msvcr71.dll!fopen'


def _empty_literal(pair, ova, sym):
    """InternetOpenA's first argument is the literal "" (no characters: emucheck's literal matching needs 2): the
    first pushed read-only address of each side's function that holds a NUL byte, entered in the translator."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    found = []
    for side, va in ((pair.orig, ova), (pair.new, pair.new.by_name[sym])):
        b = side.image_bytes[va - side.lo:va - side.lo + 0x200]
        for ins in md.disasm(b, va):
            if ins.mnemonic == 'push' and ins.op_str.startswith('0x'):
                v = int(ins.op_str, 16)
                if side.in_image(v) and side.pe.read(v, 1) == b'\0':
                    found.append(v)
                    break
    if len(found) == 2:
        pair.t.__dict__.setdefault('_lits', {})[found[0]] = found[1]


def _download(url_ok=True, file_ok=True):
    """CLobbyRemote::Download(url): m_nState +0x380, m_nError +0x384; WinINet and fopen are stubs (the handles NET /
    URLH, fopen obj(3) or NULL, InternetReadFile 0: nothing to read)."""
    _wininet()
    this = obj(0)
    ov = {this: bytes(0x400), obj(1): b'http://gsconnect/gsinit.php?user=a&dp=SH3\0'}
    rets = {OPEN: NET, OPENURL: URLH if url_ok else 0, READ: 0, FOPEN: obj(3) if file_ok else 0}
    return regs(ecx=this), args(obj(1)), ov, rets


def _closes(r):
    return [c['args'][0] for c in r['calls'] if any('InternetCloseHandle' in n for n in c['callee'])]


def _download_trigger(pair, f):
    rg, a, ov, rets = _download(True, False)
    return with_rets(rets, lambda: a_trigger([
        ('GSDownload.ini cannot be created (fopen NULL): both WinINet handles closed, nothing read or written, 0 '
         '(1.4b reads into fwrite(NULL) and leaks the URL handle)', rg, a, ov,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and sorted(_closes(rn)) == [NET, URLH] and
         not [c for c in rn['calls'] if any(('InternetReadFile' in n or 'fwrite' in n or 'LoadServers' in n)
                                            for n in c['callee'])])])(pair, f))


def _download_on(pair, f):
    rg, a, ov, rets = _download(True, True)
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    return [('a fetched URL: the URL handle is closed as well as the session handle (1.4b closes only the session: '
             'the leak MP-114 fixes; so this input is not among the normal ones)',
             returned(rn) and sorted(_closes(rn)) == [NET, URLH])]


CASES += [
    {'name': 'CLobbyRemote::Download', 'image': 'multiplayer', 'ova': 0x10005460, 'sym': '?Download@CLobbyRemote@@QAEHPAD@Z',
     'ret': 'int', 'switches': [], 'fixes': ['MP-114'], 'entry': 'MP-114',
     'off': lambda pair: _empty_literal(pair, 0x10005460, '?Download@CLobbyRemote@@QAEHPAD@Z') or
     [_download(True, True), _download(False, True)],
     'normal': lambda: [_download(False, True)],
     'on': _download_on, 'trigger': _download_trigger,
     'partial': 'Download (normal input: the URL cannot be opened; with a fetched URL ours closes the URL handle too, '
                'by design); the constructor\'s m_nSocket = -1: a separate case',
     'fix_spec': 'trigger: an unwritable GSDownload.ini closes both handles and reads nothing; on: a fetched URL\'s '
                 'handle is closed'},
]


# =========================================================================== winsock: CLobbyLan's constructor, CGSSocket::Open
WS_POP = {'socket': 12, 'bind': 12, 'closesocket': 4, 'ioctlsocket': 12, 'htons': 4, 'WSAGetLastError': 0,
          'setsockopt': 20, 'connect': 12, 'select': 20, 'getsockopt': 20, '__WSAFDIsSet': 8}
SOCK = 0x000004d0


def _winsock():
    import emucheck
    for n, pop in WS_POP.items():
        emucheck.IMPORT_POP.setdefault('ws2_32.dll!' + n, pop)


def ws(n):
    return 'imp:WS2_32.dll!' + n


def _lanctor(init_ok, login_ok=True):
    """CLobbyLan(info, s): the base CGSLobbyLan (its constructor a stub), m_Session +0x168 (0x8F dwords from s),
    m_nError +0x3A4, m_nSocket +0x3AC, m_pInfo +0x3B0; CGSLobbyLan::Init / Login are stubs answering init_ok /
    login_ok; socket() answers SOCK, bind / ioctlsocket 0."""
    _winsock()
    this = obj(0)
    ov = {this: b'\x5a' * 0x400, obj(1): bytes(0x200), obj(2): bytes(0x240)}
    rets = {'?Init@CGSLobbyLan@@QAE_NPADH@Z': int(init_ok), '?Login@CGSLobbyLan@@QAE_NPAD00@Z': int(login_ok),
            ws('socket'): SOCK, ws('bind'): 0, ws('ioctlsocket'): 0, ws('htons'): 0x1234}
    return regs(ecx=this), args(obj(1), obj(2)), ov, rets


def _map_orig(pair, pairs):
    """Enter original -> our addresses of unnamed original data (a vftable) in the translator."""
    t = pair.t
    extra = t.__dict__.setdefault('_fixa_extra', {})
    for ova, sym in pairs:
        for k in range(4):      # (memory writes are translated byte by byte)
            extra[ova + k] = pair.new.by_name[sym] + k
    if not t.__dict__.get('_fixa_wrapped'):
        base = t.orig_to_new
        t.orig_to_new = lambda va: extra[va] if va in extra else base(va)
        t._fixa_wrapped = True


LAN_VFT = [(0x1004ef20, '??_7CLobbyLan@@6B@')]


def _lanctor_trigger(pair, f):
    out = []
    for init_ok, what in ((False, 'Init'), (True, 'Login')):
        rg, a, ov, rets = _lanctor(init_ok, False)
        out += with_rets(rets, lambda: a_trigger([
            ('the router %s fails: m_nSocket = -1, so Process and the destructor see no socket (1.4b leaves the '
             'allocator\'s bytes there and the destructor closes that "socket")' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x3ac) == -1)])(pair, f))
    return out


def _sockopen(btype, bind_ok):
    """CGSSocket::Open(type, bind, retry): m_nType +4, m_hSocket +8, m_bConnected +0xC; bind NULL (UDP: binds any
    address); socket() answers SOCK, bind 0 or SOCKET_ERROR; SetBuffers a stub."""
    _winsock()
    this = obj(0)
    ov = {this: b'\x5a' * 0x40}
    rets = {ws('socket'): SOCK, ws('bind'): 0 if bind_ok else 0xffffffff, ws('closesocket'): 0,
            ws('WSAGetLastError'): 10048, ws('htons'): 0}
    return regs(ecx=this), args(btype, 0, 0), ov, rets


def _sockopen_trigger(pair, f):
    rg, a, ov, rets = _sockopen(2, False)
    return with_rets(rets, lambda: a_trigger([
        ('a UDP socket whose bind fails: closed and m_hSocket = INVALID_SOCKET, false (1.4b keeps the closed '
         'handle, which Send / Close use again)', rg, a, ov,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and wint(rn, obj(0) + 8) == -1)])(pair, f))


CASES += [
    {'name': 'CLobbyLan::CLobbyLan', 'image': 'multiplayer', 'ova': 0x10007430,
     'sym': '??0CLobbyLan@@QAE@PAVCGSConnectInfo@@PAUSRemoteSession@@@Z', 'ret': 'ptr', 'switches': [],
     'fixes': ['MP-113'], 'entry': 'MP-113', 'off': lambda pair: _map_orig(pair, LAN_VFT) or [_lanctor(True), _lanctor(False), _lanctor(True, False)],
     'normal': lambda: [_lanctor(True)], 'trigger': _lanctor_trigger,
     'fix_spec': 'trigger: a failed Init or Login leaves m_nSocket -1'},
    {'name': 'CGSSocket::Open', 'image': 'multiplayer', 'ova': 0x1003e230, 'sym': '?Open@CGSSocket@@QAE_NHPAVCGSAddress@@_N@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-207'], 'entry': 'MP-207',
     'off': lambda: [_sockopen(2, True), _sockopen(1, True), _sockopen(2, False), _sockopen(7, True)],
     'normal': lambda: [_sockopen(2, True), _sockopen(1, True), _sockopen(7, True)], 'trigger': _sockopen_trigger,
     'fix_spec': 'trigger: a failed bind leaves m_hSocket INVALID_SOCKET'},
]


# =========================================================================== LobbyRemote.cpp: CLobbyRemote's constructor
STR = '?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@'
MSVCP_POP = {'??0' + STR + 'QAE@XZ': 0, '??4' + STR + 'QAEAAV01@PBD@Z': 4, '?find@' + STR + 'QBEIPBDI@Z': 8,
             '?replace@' + STR + 'QAEAAV12@IIPBD@Z': 12, '?c_str@' + STR + 'QBEPBDXZ': 0,
             '??1' + STR + 'QAE@XZ': 0}
FIND = 'imp:msvcp71.dll!?find@' + STR + 'QBEIPBDI@Z'


def _msvcp():
    import emucheck
    for n, pop in MSVCP_POP.items():
        emucheck.IMPORT_POP.setdefault('msvcp71.dll!' + n, pop)


def _remctor(ini):
    """CLobbyRemote(ini): m_nState +0x380, m_nError +0x384, m_pLan +0x390, m_nSocket +0x3A4 ... (the offsets: the
    original's constructor); with an ini the [Ubi.Com] reads, the URL string and the download are stubs."""
    _winsock()
    _wininet()
    _msvcp()
    this = obj(0)
    ov = {this: b'\x5a' * 0x600}
    if ini:
        ov[obj(1)] = b'Data\\Cfg\\Multiplayer.cfg\0'
    return regs(ecx=this), args(obj(1) if ini else 0), ov


REM_VFT = [(0x1004ee58, '??_7CLobbyRemote@@6BIRemoteLobby@@@'), (0x1004ee54, '??_7CLobbyRemote@@6BCGSConnectInfo@@@'),
           (0x1004eea8, '??_7CLobbyRemote@@6BIGSRemoteCallbacks@@@'), (0x1004ee10, '??_7CLobbyRemote@@6BIGSRemoteBase1@@@'),
           (0x1004fe98, '??_7CLobbyRemote@@6BIGSRemoteBase2@@@'), (0x1004fe84, '??_7CLobbyRemote@@6BIGSRemoteBase3@@@'),
           (0x1004fe80, '??_7CLobbyRemote@@6BIGSRemoteBase4@@@'), (0x1004fdf8, '??_7CLobbyRemote@@6BIGSRemoteBase5@@@'),
           (0x1004fdf0, '??_7CLobbyRemote@@6BIGSRemoteBase6@@@')]


def _remctor_setup(pair):
    """The original's unnamed vftables (their order: the constructor's stores) and base constructor
    (0x10012440, CGSLobbyRemote's) entered under our names."""
    _map_orig(pair, REM_VFT)
    _empty_literal(pair, 0x10005460, '?Download@CLobbyRemote@@QAEHPAD@Z')
    pair.orig.identity(0x10012440)
    pair.orig._ident[0x10012440] = frozenset(['??0CGSLobbyRemote@@QAE@XZ'])


def _remctor_case(ini, pos=0xffffffff):
    return _remctor(ini) + ({FIND: pos, ws('socket'): SOCK, ws('ioctlsocket'): 0},)


def _remctor_trigger(pair, f):
    return with_rets({FIND: 0xffffffff}, lambda: a_trigger([
        ('no ini (the constructor returns at once): m_nSocket = -1, so the destructor closes no socket (1.4b leaves '
         'the allocator\'s bytes there)', *_remctor(False), lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x38c) == -1)])(pair, f))


CASES += [
    {'name': 'CLobbyRemote::CLobbyRemote', 'image': 'multiplayer', 'ova': 0x10006510, 'sym': '??0CLobbyRemote@@QAE@PAD@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['MP-114'], 'entry': 'MP-114',
     'off': lambda pair: _remctor_setup(pair) or [_remctor_case(True), _remctor_case(True, 10),
                                                  _remctor_case(False)], 'normal': lambda: [_remctor_case(True, 10)],
     'trigger': _remctor_trigger,
     'partial': 'the constructor\'s m_nSocket = -1 (normal input: an ini read through the stubbed CIniFile and '
                'std::string, the socket opened; the URL download a stub)',
     'fix_spec': 'trigger: no ini leaves m_nSocket -1'},
]


# =========================================================================== FileTransfer.cpp
STRN = '?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@'
LBOUND = ('?_Lbound@?$_Tree@V?$_Tmap_traits@V' + STRN + 'PAVCFileEntry@@U?$less@V' + STRN + '@2@V?$allocator@U?$pair@$$CBV'
          + STRN + 'PAVCFileEntry@@@std@@@2@$0A@@std@@@std@@IBEPAU_Node@?$_Tree_nod@V?$_Tmap_traits@V' + STRN
          + 'PAVCFileEntry@@U?$less@V' + STRN + '@2@V?$allocator@U?$pair@$$CBV' + STRN
          + 'PAVCFileEntry@@@std@@@2@$0A@@std@@@2@ABV' + STRN[:-6] + '@2@@Z')


def _ft_setup(pair):
    """The original's map lookup (0x100033a0, unnamed) under our _Lbound's name; the msvcp71 string imports."""
    _msvcp()
    import emucheck
    for n, pop in (('??0' + STRN + 'QAE@PBD@Z', 4), ('??1' + STRN + 'QAE@XZ', 0), (LESS[len('imp:msvcp71.dll!'):], 0)):
        emucheck.IMPORT_POP.setdefault('msvcp71.dll!' + n, pop)
    pair.orig.identity(0x100033a0)
    pair.orig._ident[0x100033a0] = frozenset([LBOUND])


def _files(slot_vals):
    """CGSDownload's m_Files (this +0x10: +0x14 the head node obj(0)+0x200): one node obj(5) (key +0xC, the
    CFileEntry* +0x28 = obj(6): a vector, +4 first obj(7), +8 last); the cases' rets: _Lbound answers obj(5), the
    key compare (operator<) 0: found."""
    this = obj(0)
    first = obj(7)
    vals = b''.join(P(v) for v in slot_vals)
    ov = {this: bytes(0x14) + P(this + 0x200) + bytes(0x2e8), obj(5): bytes(0x28) + P(obj(6)) + bytes(8),
          obj(6): P(0) + P(first) + P(first + 4 * len(slot_vals)) + P(first + 4 * len(slot_vals)),
          first: vals + P(1) * 8, obj(1): b'Data/Cfg/themap.map\0'}
    return this, ov


LESS = 'imp:msvcp71.dll!??$?MDU?$char_traits@D@std@@V?$allocator@D@1@@std@@YA_NABV' + STRN[:-6] + '@0@0@Z'


SIDNET_SET = 'imp:messagenet.dll!??4SIDNet@MsgNet@@QAEAAU01@ABU01@@Z'


def _sidnet_copy(on):
    """The original's OnFile calls MessageNet's SIDNet::operator= (msg->m_Owner = m_ID); ours copies the 3 bytes
    inline (a codegen-only difference): while OnFile's checks run, the import is an unrecorded intrinsic doing that
    copy (id word and machine byte; returns this, ret 4).  Set by the case's off, cleared after
    its trigger."""
    import emucheck
    if on:
        emucheck.INTRINSICS[SIDNET_SET] = bytes.fromhex('8B442404' '668B10' '668911' '8A5002' '885102' '8BC1' 'C20400')
        emucheck.SILENT.add(SIDNET_SET)
    else:
        emucheck.INTRINSICS.pop(SIDNET_SET, None)
        emucheck.SILENT.discard(SIDNET_SET)


def _setstatus(slot, nslots=2):
    this, ov = _files([1] * nslots)
    rets = {LBOUND: obj(5), LESS: 0}
    return regs(ecx=this), args(obj(1), slot, 3), ov, rets


def _onfile(slot, nslots=2, per_player=1):
    """OnFile(msg): msg (as the original addresses it) obj(2): m_Owner +0x34, m_Name +0x38, the sender's slot
    (m_ID.machine) +0x26, m_bPerPlayer +0x29."""
    this, ov = _files([1] * nslots)
    rets = {LBOUND: obj(5), LESS: 0}
    m = bytearray(0x100)
    m[0x26] = slot
    m[0x29] = per_player
    m[0x38:0x38 + 20] = b'Data/Cfg/themap.map\0'
    ov[obj(2)] = bytes(m)
    return regs(ecx=this), args(obj(2)), ov, rets


def _ft_trigger(mk, what, ret=None):
    def run(pair, f):
        rg, a, ov, rets = mk(5)
        return with_rets(rets, lambda: a_trigger([
            (what, rg, a, ov, lambda rn, ro: returned(rn) and no_writes(rn, obj(7), obj(7) + 0x40) and
             (ret is None or rn['regs']['eax'] & 0xffff == ret))])(pair, f))
    return run


CASES += [
    {'name': 'CGSDownload::SetStatus', 'image': 'multiplayer', 'ova': 0x10004100, 'sym': '?SetStatus@CGSDownload@@QAEXPADHH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['MP-111'], 'entry': 'MP-111',
     'own_reads': [(obj(6) + 8, obj(6) + 12)],   # (the fix's size test: the vector's end)
     'off': lambda pair: _ft_setup(pair) or [_setstatus(0), _setstatus(1)],
     'trigger': _ft_trigger(_setstatus, 'slot 5 of a 2-slot file entry: nothing written (1.4b writes past the vector)'),
     'fix_spec': 'trigger: a slot past the entry\'s vector is ignored'},
    {'name': 'CGSDownload::OnFile', 'image': 'multiplayer', 'ova': 0x10004190, 'sym': '?OnFile@CGSDownload@@QAEFPAVCFileMessage@@@Z',
     'ret': 'short', 'switches': [], 'fixes': ['MP-111'], 'entry': 'MP-111',
     'own_reads': [(0x1004e210, 0x1004e214),     # (the original's IAT slot of SIDNet::operator=: see _sidnet_copy)
                   (obj(6) + 8, obj(6) + 12)],   # (the fix's size test: the vector's end)
     'off': lambda pair: _ft_setup(pair) or _sidnet_copy(True) or [_onfile(0), _onfile(1), _onfile(1, 2, 0)],
     'trigger': lambda pair, f: (_ft_trigger(_onfile, 'a file announced by slot 5 of a 2-slot entry: 3, nothing written '
                                             '(1.4b reads and writes past the vector)', 3)(pair, f), _sidnet_copy(False))[0],
     'fix_spec': 'trigger: a sender slot past the entry\'s vector answers 3'},
]


# CFileMessage::OnSend / OnReceive: the owner found through the default ID manager
IDMAN = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
ISNIL = 'imp:messagenet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ'
MAN, MANVT, OWN, OWNVT = obj(4), obj(7), obj(5), obj(8)
FM_POPS = {MANVT + 0x800 + 16 * 21: 4, MANVT + 0x800 + 16 * 5: 4, MANVT + 0x800 + 16 * 19: 8,
           OWNVT + 0x800 + 16 * 1: 0}


def _filemsg_calls(on):
    """While OnReceive's checks run: SIDNet::operator= as _sidnet_copy; the original imports SIDNet::IsNil, ours
    inlines the header's body (id == 0xFFFF || machine == 0xFF): an unrecorded intrinsic of that body; our
    FileNameIsTransferred (MP-108's list of the two exchanged files) is not compared, like the Stab helpers."""
    import re
    import emucheck
    _sidnet_copy(on)
    if on:
        emucheck.INTRINSICS[ISNIL] = bytes.fromhex('33C0' '668339FF' '7406' '807902FF' '7502' 'B001' 'C3')
        emucheck.SILENT.add(ISNIL)
        _filemsg_calls.saved = emucheck.STAB_CALLS
        emucheck.STAB_CALLS = re.compile(emucheck.STAB_CALLS.pattern + '|FileNameIsTransferred')
    else:
        emucheck.INTRINSICS.pop(ISNIL, None)
        emucheck.SILENT.discard(ISNIL)
        emucheck.STAB_CALLS = getattr(_filemsg_calls, 'saved', emucheck.STAB_CALLS)


def _filemsg(name, owner_type=None, isnil=0):
    """CFileMessage: m_Flags +0x1C, m_ID +0x20, m_nStatus +0x24, m_bPerPlayer +0x25, m_Owner +0x30, m_Name +0x34,
    m_Path +0x134, m_nSent +0x638, the sender m_From.machine +0xC; GetDefaultIDManager answers MAN (vtable MANVT:
    slot 21 FindObject answers the owner's IBaseObject OWN + 4 or NULL, slot 5 SetCrtWorld, slot 19 RegisterObject);
    the owner's vtable OWNVT (slot 1 GetObjectType answers owner_type); isnil: m_ID is nil (the first packet)."""
    import emucheck
    emucheck.IMPORT_POP.setdefault('messagenet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ', 0)
    emucheck.IMPORT_POP.setdefault('messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ', 0)
    for n, pop in (('filemanager.dll!?GetUserPath@@YAPADXZ', 0), ('filemanager.dll!?RemoveFile@@YA_NPAD@Z', 0)):
        emucheck.IMPORT_POP.setdefault(n, pop)
    this = obj(0)
    m = bytearray(0x700)
    m[0xc] = 1
    m[0x20:0x24] = b'\xff\xff\xff\x00' if isnil else b'\x07\x00\x01\x00'
    m[0x24] = 2
    m[0x30:0x34] = b'\x09\x00\x00\x00'
    m[0x34:0x34 + len(name) + 1] = name + b'\0'
    ov = {this: bytes(m), OWN: P(0) + P(OWNVT) + bytes(0x80), obj(9): b'C:/Users/me/Documents/SH3\0'}
    ov.update(fake_vtable(MANVT))
    ov.update(fake_vtable(OWNVT))
    rets = {IDMAN: MAN, slot(MANVT, 21): OWN + 4 if owner_type is not None else 0, slot(MANVT, 5): 0,
            slot(MANVT, 19): 0x00010022, 'imp:filemanager.dll!?GetUserPath@@YAPADXZ': obj(9),
            'imp:filemanager.dll!?RemoveFile@@YA_NPAD@Z': 1}
    if owner_type is not None:
        rets[slot(OWNVT, 1)] = owner_type
    ov[MAN] = P(MANVT)
    return regs(ecx=this), args(obj(6)), ov, rets


def _called(r, part):
    return [c for c in r['calls'] if any(part in n for n in c['callee'])]


def _fm_trigger(kind):
    def run(pair, f):
        out = []
        tests = [('the message\'s owner ID names an object of another type (0x1F5): it is not used as the download '
                  'manager, no SetStatus (1.4b casts it and calls SetStatus on it)', b'Data/Cfg/themap.map', 0x1f5, 0,
                  lambda rn: not _called(rn, 'SetStatus@CGSDownload'))]
        if kind == 'receive':
            for nm, what in ((b'../../sh3.exe', 'a name leaving the user folder (../../sh3.exe)'),
                             (b'C:/Windows/win.ini', 'an absolute name (C:/Windows/win.ini)'),
                             (b'Data/Cfg/Main.cfg', 'a name the game never transfers (Data/Cfg/Main.cfg)')):
                tests.append(('the first packet of a file named %s: ignored (true), nothing registered, no file removed '
                              '(1.4b deletes and then writes that path)' % what, nm, None, 1,
                              lambda rn: not _called(rn, 'RemoveFile') and not _called(rn, slot(MANVT, 19))))
        for what, nm, ot, isnil, ok in tests:
            rg, a, ov, rets = _filemsg(nm, ot, isnil)
            out += with_rets(rets, lambda: a_trigger([
                (what, rg, a, ov, lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and ok(rn))])(pair, f))
        return out
    return run


def _fm_on(pair, f):
    rg, a, ov, rets = _filemsg(b'Data/Cfg/themap.map', 0x1f6, 0)
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    return [('the owner is the download manager (type 0x1F6): SetStatus is called on it (as 1.4b; the type test\'s '
             'extra GetObjectType call keeps this input out of the normal ones)',
             returned(rn) and len(_called(rn, 'SetStatus@CGSDownload')) == 1)]


CASES += [
    {'name': 'CFileMessage::OnSend', 'image': 'multiplayer', 'ova': 0x10004720,
     'sym': '?OnSend@CFileMessage@@UAE_NPAVIMessenger@MsgNet@@@Z', 'ret': 'bool', 'switches': [], 'fixes': ['MP-112'],
     'entry': 'MP-112', 'pops': FM_POPS,
     'off': lambda: [_filemsg(b'Data/Cfg/themap.map'), _filemsg(b'Data/Cfg/themap.map', 0x1f6)],
     'normal': lambda: [_filemsg(b'Data/Cfg/themap.map')], 'on': _fm_on, 'trigger': _fm_trigger('send'),
     'fix_spec': 'trigger: an owner of another type is not used; on: the download manager is'},
    {'name': 'CFileMessage::OnReceive', 'image': 'multiplayer', 'ova': 0x10004780,
     'sym': '?OnReceive@CFileMessage@@UAE_NPAVIMessenger@MsgNet@@@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['MP-112', 'MP-108'], 'entry': 'MP-108', 'pops': FM_POPS,
     'follow': [(None, '?FileNameIsTransferred@@YA_NPBD@Z'), (None, '?StabIEq@@YAHPBD0@Z')],
     'own_reads': [(obj(0) + 0x34, obj(0) + 0x134),     # (MP-108's test of the name)
                   (0x1004e210, 0x1004e214), (0x1004e22c, 0x1004e230)],    # (the IAT slots: _filemsg_calls)
     'off': lambda: _filemsg_calls(True) or [_filemsg(b'Data/Cfg/themap.map'), _filemsg(b'Data/Cfg/themap.map', 0x1f6),
                                          _filemsg(b'Data/Cfg/PlayerSettings.cfg', None, 1),
                                          _filemsg(b'Data/Cfg/themap.map', None, 1)],
     'normal': lambda: [_filemsg(b'Data/Cfg/themap.map'), _filemsg(b'Data/Cfg/PlayerSettings.cfg', None, 1),
                        _filemsg(b'Data/Cfg/themap.map', None, 1)],
     'on': _fm_on,
     'trigger': lambda pair, f: (_fm_trigger('receive')(pair, f), _filemsg_calls(False))[0],
     'fix_spec': 'trigger: an owner of another type is not used (MP-112), a peer\'s unsafe or unexpected file name is '
                 'ignored (MP-108); on: the download manager is'},
]


# CFileMessage::Serialize: a received chunk
WRITEBIN = 'imp:filemanager.dll!?WriteBinaryFile@@YA_NPAD0H_N@Z'


def _fmser(n, have=None):
    """CFileMessage::Serialize(stream) reading phase 2: the stream (STREAM, data at obj(3)) holds the status byte 2,
    the 16-bit length n (big-endian) and `have` bytes (default n); WriteBinaryFile a stub."""
    import emucheck
    emucheck.IMPORT_POP.setdefault('filemanager.dll!?WriteBinaryFile@@YA_NPAD0H_N@Z', 0)
    have = n if have is None else have
    this = obj(0)
    m = bytearray(0x700)
    m[0x24] = 2
    m[0x134:0x134 + 12] = b'Data/x.map\0\0'
    ov = {this: bytes(m)}
    ov.update(_stream(b'\x02' + struct.pack('>H', n) + bytes((i * 7) & 0xff for i in range(have))))
    return regs(ecx=this), args(STREAM), ov, {WRITEBIN: 1}


def _fmser_trigger(pair, f):
    out = []
    for n, have, what in ((0x800, 0x800, 'a 2048-byte chunk (more than buf[0x400])'),
                          (0x100, 0x10, 'a 256-byte length with 16 bytes left in the packet')):
        rg, a, ov, rets = _fmser(n, have)
        out += with_rets(rets, lambda: a_trigger([
            ('%s: nothing read into buf or appended to the file (1.4b reads it over its stack frame / appends what '
             'the buffer held)' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and not _called(rn, 'WriteBinaryFile'))])(pair, f))
    return out


CASES += [
    {'name': 'CFileMessage::Serialize', 'image': 'multiplayer', 'ova': 0x10003f50,
     'sym': '?Serialize@CFileMessage@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-110'],
     'entry': 'MP-110', 'follow': MPSTREAM_READ, 'own_reads': [(STREAM + 8, STREAM + 0x10)],  # (the fix's size test)
     'off': lambda: [_fmser(0x10), _fmser(0x400), _fmser(0)], 'trigger': _fmser_trigger,
     'fix_spec': 'trigger: a chunk longer than buf or than the rest of the packet is neither read nor written'},
]


# =========================================================================== MessageNet: CMessenger::Send / Update
MSG, MSGVT, OWNR, OWNRVT, IDM, IDMVT, TRN, TRNVT = obj(1), obj(2), obj(3), obj(4), obj(5), obj(6), obj(7), obj(8)


def _send(dest, nmach=2, local=0, owner=True, bcast=False):
    """CMessenger::Send(msg): m_streams +0x28 (obj(9): 2 * nmach CNetStream pointers, each stream obj(10) + i *
    0x100, a 0x80-byte buffer), m_numMachines +0x2C, m_idManager +0x30 (vtable IDMVT: slot 16 GetLocalMachine
    answers local), m_transport (+0x24, vtable TRNVT).  The message MSG (vtable MSGVT): slot 3 GetOwner answers
    OWNR, 4 CheckFlags 0 (not broadcast, unreliable, no 0x800), 13 Get_To answers a SIDNet at obj(11) with machine
    dest, 15 Get_ToMacID dest."""
    this = obj(0)
    ov = {this: bytes(0x24) + P(TRN) + P(obj(9)) + bytes([nmach, 0, 0, 0]) + P(IDM) + bytes(0x40),
          MSG: P(MSGVT), OWNR: P(OWNRVT), IDM: P(IDMVT), TRN: P(TRNVT), obj(11): b'\x07\x00' + bytes([dest, 0]),
          obj(9): b''.join(P(obj(10) + i * 0x100) for i in range(2 * nmach))}
    for i in range(2 * nmach):
        ov[obj(10) + i * 0x100] = P(0) + P(obj(12) + i * 0x80) + P(0x80) + bytes(0x18)
    for vt in (MSGVT, OWNRVT, IDMVT, TRNVT):
        ov.update(fake_vtable(vt, 40))
    rets = {slot(MSGVT, 3): OWNR if owner else 0, slot(MSGVT, 4): 3 if bcast else 0, slot(MSGVT, 13): obj(11),
            slot(MSGVT, 15): dest, slot(IDMVT, 16): local, slot(OWNRVT, 1): 0x1f6, '?MsgLogOpen@MsgNet@@YAHXZ': 0}
    return regs(ecx=this), args(MSG), ov, rets


def _send_on(pair, f):
    out = []
    for dest, local, k, what in ((1, 0, 3, 'machine 1'), (0xff, 1, 3, 'the local machine (1)')):
        rg, a, ov, rets = _send(dest, 2, local)
        rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
        out.append(('a message to %s of 2: serialised into its unreliable stream m_streams[%d] (Begin sets its '
                    'nesting), the path 1.4b takes' % (what, k),
                    returned(rn) and written(rn, obj(10) + k * 0x100 + 0x14, 1) is not None))
    return out


def _send_trigger(pair, f):
    rg, a, ov, rets = _send(5)
    return with_rets(rets, lambda: a_trigger([
        ('a message to machine 5 in a 2-machine session: dropped before a stream is chosen (1.4b takes '
         'm_streams[7], past the 4 streams, and writes the message into what it points at)', rg, a, ov,
         lambda rn, ro: returned(rn) and no_writes(rn, obj(10), obj(13)) and not _called(rn, 'indirect:0x%04x' % (TRNVT >> 16)))])(pair, f))


CASES += [
    {'name': 'CMessenger::Send', 'image': 'messagenet', 'ova': 0x10003770, 'sym': '?Send@CMessenger@MsgNet@@IAEXPAVIMessage@2@@Z',
     'ret': 'void', 'switches': [], 'fixes': ['MP-17'], 'entry': 'MP-17',
     'pops': {MSGVT + 0x800 + 16 * 4: 4, MSGVT + 0x800 + 16 * 13: 4, MSGVT + 0x800 + 16 * 14: 4,
              MSGVT + 0x800 + 16 * 6: 4, MSGVT + 0x800 + 16 * 2: 4},
     'off': lambda: [_send(1, owner=False), _send(5, bcast=True)], 'on': _send_on, 'trigger': _send_trigger,
     'partial': 'normal inputs only those that return before the destination test (no owner; a broadcast to an '
                'unknown machine): past it Send serialises through the stream helpers, the message\'s Serialize '
                'and the transport, where ours also calls its [Debug] MessageLog test (MsgLogOpen) and counts A2-MP-09\'s sent '
                'messages: differences that are not MP-17\'s; so the path itself is the on check',
     'fix_spec': 'trigger: a destination machine without a stream drops the message'},
]


def _update(in_update, nq=3):
    """CMessenger::Update(): m_queue +0x10 (a std::list: head node +0x14 obj(9), size +0x18: nq), m_maxQueue +0x1C,
    m_idManager +0x30 (IDM), m_transport +0x34 (TRN: slot 0 GetTime 0.0, GetChunk a stub that leaves buf NULL),
    m_bStabInUpdate +0x50 (ours only, A2-MP-11; 1.4b's object ends at +0x50).  The normal inputs keep the queue
    empty (nq 0: the head node points at itself)."""
    this = obj(0)
    ov = {this: bytes(0x10) + P(0) + P(obj(9)) + P(nq) + P(10000) + bytes(0x10) + P(IDM) + P(TRN) + bytes(0x18) +
          bytes([1 if in_update else 0, 0, 0, 0]),
          obj(9): P(obj(9)) + P(obj(9)) + P(0), IDM: P(IDMVT), TRN: P(TRNVT)}
    for vt in (IDMVT, TRNVT):
        ov.update(fake_vtable(vt, 40))
    rets = {slot(TRNVT, 0): 0, slot(IDMVT, 7): 0, '?MsgLogOpen@MsgNet@@YAHXZ': 0}
    return regs(ecx=this), args(), ov, rets


UPD_OWN = [(obj(0) + 0x50, obj(0) + 0x54)]     # (A2-MP-11's member: set and cleared again by ours) + _update_setup's


def _msglog_calls(on):
    """Our [Debug] MessageLog test (MsgLogOn: its static, MsgLogOpen) is not 1.4b's and not a fix: while
    Update's checks run, MsgLogOpen is not compared (like the Stab helpers); cleared after the trigger."""
    import re
    import emucheck
    if on:
        _msglog_calls.saved = emucheck.STAB_CALLS
        emucheck.STAB_CALLS = re.compile(emucheck.STAB_CALLS.pattern + '|MsgLogOpen@MsgNet')
    else:
        emucheck.STAB_CALLS = getattr(_msglog_calls, 'saved', emucheck.STAB_CALLS)


def _update_setup(pair):
    """Reads by ours only: MsgLogOn's static (the [imm32] read before the call of MsgLogOpen) and MP-13's save
    window (StabInSaveWindow inline: g_defMessenger +0x110)."""
    import capstone
    _msglog_calls(True)
    if len(UPD_OWN) > 1:
        return
    va = pair.new.by_name['?Update@CMessenger@MsgNet@@UAEHXZ']
    open_va = pair.new.by_name['?MsgLogOpen@MsgNet@@YAHXZ']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    last = None
    for i in md.disasm(pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + 0x100], va):
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                last = op.mem.disp & 0xffffffff
        if i.mnemonic == 'call' and i.op_str == hex(open_va):
            UPD_OWN.append((last, last + 4))
            break
    g = pair.new.by_name['?g_defMessenger@MsgNet@@3UCDefaultMessenger@1@A'] + 0x110
    UPD_OWN.append((g, g + 4))


def _update_trigger(pair, f):
    rg, a, ov, rets = _update(True, 3)
    _msglog_calls(False)
    return with_rets(rets, lambda: a_trigger([
        ('Update entered again from inside Update (m_bStabInUpdate set): answers the queue size (3), reads no '
         'network chunk, walks no queue (1.4b runs a second Update over the same queue and streams)', rg, a, ov,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 3 and not rn['calls'])])(pair, f))


CASES += [
    {'name': 'CMessenger::Update', 'image': 'messagenet', 'ova': 0x100045a0, 'sym': '?Update@CMessenger@MsgNet@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['MP-19', 'A2-MP-11'], 'entry': 'MP-19',
     'own_reads': UPD_OWN, 'pops': {TRNVT + 0x800 + 16 * 2: 12},
     'off': lambda pair: _update_setup(pair) or [_update(False, 0)], 'trigger': _update_trigger,
     'fix_spec': 'trigger: a nested Update returns the queue size at once'},
]


# =========================================================================== GameService: Log / STraceLog::Error (MP-201)
VSPRINTF = 'imp:msvcr71.dll!vsprintf'


def _vsprintf_setup(pair):
    """The original links vsprintf statically (0x10041d60), ours imports it: one name for both, so its answer
    (RET_OF) and the call compare apply alike."""
    pair.orig.identity(0x10041d60)
    pair.orig._ident[0x10041d60] = frozenset([VSPRINTF])
    if not VS_OWN:      # (ours reads its IAT slot)
        VS_OWN.extend((va, va + 4) for va, n in pair.new.pe.iat.items() if 'imp:' + n == VSPRINTF)


VS_OWN = []


def _log(error, vs):
    """CGameServer::Log(s, error, fmt, ...) (static, cdecl): s obj(0) (m_Trace +0x50FC), fmt obj(1) "%s", the
    player name obj(2) "100%n%s"; vsprintf answers vs (< 0: the formatting failed)."""
    ov = {obj(0): bytes(0x5200), obj(1): b'Player %s joined\0', obj(2): b'100%n%s\0'}
    return regs(), args(obj(0), int(error), obj(1), obj(2)), ov, {VSPRINTF: vs & 0xffffffff}


def _err(vs):
    """STraceLog::Error(fmt, ...) (cdecl, this first): m_Buf +0x1C, m_bFile +5 (0: no file); GSLog a stub."""
    ov = {obj(0): bytes(0x400), obj(1): b'Player %s joined\0', obj(2): b'100%n%s\0'}
    return regs(), args(obj(0), obj(1), obj(2)), ov, {VSPRINTF: vs & 0xffffffff}


def _fmt_is_pct_s(pair, va):
    return isinstance(va, int) and pair.new.in_image(va) and pair.new.pe.read(va, 3) == b'%s\0'


def _log_trigger(pair, f):
    out = []
    for error, callee in ((True, 'Error@STraceLog'), (False, 'Print@STraceLog')):
        rg, a, ov, rets = _log(error, 24)
        out += with_rets(rets, lambda: a_trigger([
            ('a formatted line (a player name with %%n / %%s in it) to %s: passed as the argument of "%%s", not as the '
             'format (1.4b formats the player\'s text again: %%n writes, %%s reads a stray pointer)' % callee.split('@')[0],
             rg, a, ov, lambda rn, ro: returned(rn) and len(_called(rn, callee)) == 1 and
             _fmt_is_pct_s(pair, _called(rn, callee)[0]['args'][1]))])(pair, f))
    return out


def _err_trigger(pair, f):
    rg, a, ov, rets = _err(24)
    return with_rets(rets, lambda: a_trigger([
        ('Error\'s formatted line (with %n / %s from a player name) to GSLog: as the argument of "%s" (1.4b passes it '
         'as GSLog\'s format)', rg, a, ov,
         lambda rn, ro: returned(rn) and len(_called(rn, 'GSLog')) == 1 and
         _fmt_is_pct_s(pair, _called(rn, 'GSLog')[0]['args'][0]))])(pair, f))


CASES += [
    {'name': 'CGameServer::Log', 'image': 'multiplayer', 'ova': 0x10039ea0, 'sym': '?Log@CGameServer@@SAXPAV1@_NPBDZZ',
     'ret': 'void', 'switches': [], 'fixes': ['MP-201'], 'entry': 'MP-201', 'own_reads': VS_OWN,
     'off': lambda pair: _vsprintf_setup(pair) or [_log(True, 24), _log(False, 24), _log(True, -1)],
     'normal': lambda: [_log(True, -1), _log(False, -1)], 'trigger': _log_trigger,
     'partial': 'normal inputs: a failed vsprintf only (every formatted line reaches Error / Print with the new '
                '"%s" argument, by design; the text logged is the same for lines without \'%\', which needs the CRT\'s '
                'real formatting: the emulator stubs vsprintf)',
     'fix_spec': 'trigger: the formatted line goes to Error / Print as "%s"\'s argument'},
    {'name': 'STraceLog::Error', 'image': 'multiplayer', 'ova': 0x10041510, 'sym': '?Error@STraceLog@@QAA_NPBDZZ',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-201'], 'entry': 'MP-201', 'own_reads': VS_OWN,
     'off': lambda pair: _vsprintf_setup(pair) or [_err(24), _err(-1)], 'normal': lambda: [_err(-1)],
     'trigger': _err_trigger,
     'partial': 'normal input: a failed vsprintf only (as CGameServer::Log)',
     'fix_spec': 'trigger: the formatted line goes to GSLog as "%s"\'s argument'},
]


# =========================================================================== GameService: CStaticMessage::ReadMsg (MP-203)
def _readmsg(lenb, size, buf=True):
    """CStaticMessage::ReadMsg(buf, size, raw, crypt): buf obj(1) starting with the 16-bit length lenb (GSGetShort
    followed), size the bytes received so far; the header is 12 bytes."""
    ov = {obj(0): bytes(0x40), obj(1): lenb + bytes(0x3000)}
    return regs(ecx=obj(0)), args(obj(1) if buf else 0, size, 1, obj(2)), ov


def _readmsg_trigger(pair, f):
    return a_trigger([('a length of 0x2020 (more than 0x1000) with 16 bytes received: -3, "Size too large" (1.4b '
                       'answers 0, wait for more data, and the connection waits for 8 KB that never become a message)',
                       *_readmsg(b'\x20\x20', 16), lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xfffffffd)])(pair, f)


CASES += [
    {'name': 'CStaticMessage::ReadMsg', 'image': 'multiplayer', 'ova': 0x1003ed50,
     'sym': '?ReadMsg@CStaticMessage@@QAEHPADH_NPAVCSimpleCrypt@@@Z', 'ret': 'int', 'switches': [], 'fixes': ['MP-203'],
     'entry': 'MP-203', 'follow': [(0x10041870, '?GSGetShort@@YAGPAD@Z')],
     'off': lambda: [_readmsg(b'\x20\x20', 16, False), _readmsg(b'\x20\x20', 4), _readmsg(b'\x20\x20', 0x3000),
                     _readmsg(b'\x00\x20', 0x10), _readmsg(b'\x00\x04', 0x10)],
     'trigger': _readmsg_trigger,
     'partial': 'ReadMsg\'s order; CGameClient::Poll_ReadTCPMessages\' disconnect is a separate case',
     'fix_spec': 'trigger: a too large length is an error before "wait for more data"'},
]


# =========================================================================== GameService: CGSLinkService::KeepAlive (MP-208)
LINK_FOLLOW = [(0x10044950, '?Send@CGSLinkService@@QAEFPAVCGSLinkMsg@@@Z'), (0x100447e0, '?Disconnect@CGSLinkService@@QAEFXZ'),
               (0x10044490, '?ResetState@CGSLinkService@@QAEXXZ')]
TIMER_VT, CB_OBJ, CB_VT = obj(4), obj(5), obj(6)


def _keepalive(now, last_recv, last_send, sent):
    """CGSLinkService::KeepAlive(): m_bStarted +0x21, m_bConnected +0x24, m_Msg +0x1074, m_pCallback +0x2284 (CB_OBJ,
    vtable CB_VT: slot 2 OnDisconnect), m_Timer +0x2288 (vtable TIMER_VT: slot 1 Elapsed answers now),
    m_nLastRecv +0x229C, m_nLastSend +0x22A0; Send / Disconnect / ResetState followed; the message's WriteMsg
    answers 20, the socket's Send `sent`."""
    this = obj(0)
    m = bytearray(0x2300)
    m[0x21] = 1
    m[0x24] = 1
    m[0x2284:0x2288] = P(CB_OBJ)
    m[0x2288:0x228c] = P(TIMER_VT)
    m[0x229c:0x22a0] = P(last_recv)
    m[0x22a0:0x22a4] = P(last_send)
    ov = {this: bytes(m), CB_OBJ: P(CB_VT)}
    ov.update(fake_vtable(TIMER_VT))
    ov.update(fake_vtable(CB_VT))
    rets = {slot(TIMER_VT, 1): now, '?WriteMsg@CGSLinkMsg@@QAEHPADHPAVCSimpleCrypt@@@Z': 20,
            '?Send@CGSSocket@@QAEHPADH@Z': sent & 0xffffffff}
    return regs(ecx=this), args(), ov, rets


def _keepalive_trigger(pair, f):
    rg, a, ov, rets = _keepalive(40000, 39000, 0, -1)
    return with_rets(rets, lambda: a_trigger([
        ('the keep-alive Send fails (the socket sends nothing): OnDisconnect reported once, by Send (1.4b reports it '
         'a second time after Send has dropped the link)', rg, a, ov,
         lambda rn, ro: returned(rn) and len(_called(rn, slot(CB_VT, 2))) == 1)])(pair, f))


CASES += [
    {'name': 'CGSLinkService::KeepAlive', 'image': 'multiplayer', 'ova': 0x10044a70, 'sym': '?KeepAlive@CGSLinkService@@UAEFXZ',
     'ret': 'short', 'switches': [], 'fixes': ['MP-208'], 'entry': 'MP-208', 'follow': LINK_FOLLOW,
     'pops': {CB_VT + 0x800 + 16 * 2: 4},
     'off': lambda: [_keepalive(40000, 39000, 0, 20), _keepalive(200000, 1000, 190000, 20),
                     _keepalive(40000, 39000, 39000, 20), _keepalive(40000, 39000, 0, -1)],
     'normal': lambda: [_keepalive(40000, 39000, 0, 20), _keepalive(200000, 1000, 190000, 20),
                        _keepalive(40000, 39000, 39000, 20)],
     'trigger': _keepalive_trigger,
     'fix_spec': 'trigger: a failed keep-alive Send reports the disconnect once'},
]


# =========================================================================== GameService: GameLobbyLan::OnSession (MP-205)
LANTIMER_VT = obj(4)


def _lansession(count):
    """GameLobbyLan::OnSession(buf, size, time): m_bNotify +0x96, m_List +0x98 (m_nCount +0x9C: count), m_Timer
    +0x95B8 (vtable LANTIMER_VT: slot 1 Elapsed), m_From +0x968C (GetString answers obj(3)), m_Session +0xA2D8
    (Pack answers 0x1000: a whole session); the list's Find answers NULL: a new session."""
    this = obj(0)
    m = bytearray(0xa600)
    m[0x96] = 1
    m[0x9c:0xa0] = P(count)
    m[0x95b8:0x95bc] = P(LANTIMER_VT)
    ov = {this: bytes(m), obj(1): bytes(0x800), obj(3): b'192.168.1.20\0'}
    ov.update(fake_vtable(LANTIMER_VT))
    rets = {'?Pack@CGSSession@@QAEHPADH_N@Z': 0x1000, '?Find@CGSSessionList@@QAEPAVCGSSession@@PBD0@Z': 0,
            '?GetString@CGSAddress@@QAEPBDXZ': obj(3), slot(LANTIMER_VT, 1): 500, '?Add@CGSSessionList@@QAE_NPAVCGSSession@@@Z': 1}
    return regs(ecx=this), args(obj(1), 0x7e0, 400), ov, rets


def _lansession_trigger(pair, f):
    rg, a, ov, rets = _lansession(0x40)
    return with_rets(rets, lambda: a_trigger([
        ('a new LAN session while the list holds its 64: not announced (NotifyNew) and not added, 0 (1.4b announces '
         'it on every reply although Add refuses it)', rg, a, ov,
         lambda rn, ro: returned(rn) and not _called(rn, 'NotifyNew') and not _called(rn, 'Add@CGSSessionList') and
         len(_called(ro, 'NotifyNew')) == 1)])(pair, f))


CASES += [
    {'name': 'GameLobbyLan::OnSession', 'image': 'multiplayer', 'ova': 0x10038ab0, 'sym': '?OnSession@GameLobbyLan@@QAEFPADHI@Z',
     'ret': 'short', 'switches': [], 'fixes': ['MP-205'], 'entry': 'MP-205', 'own_reads': [(obj(0) + 0x9c, obj(0) + 0xa0)],
     'off': lambda: [_lansession(0), _lansession(0x3f)], 'trigger': _lansession_trigger,
     'fix_spec': 'trigger: a session the full list cannot hold is not announced'},
]


# =========================================================================== sh3.exe Sensors: CSensorsCtl::UpdateSensors (MP-23)
SUB, SUBVT = obj(1), obj(2)


def _unit(i, typ=7, record=True, target=True):
    """One list entry obj(3 + i) -> holder obj(6 + i) (m_Link.m_pTarget +0x84, m_pRecord +0xA4) -> CUnit obj(9 + i)
    (m_eType +0x4C, m_pszCountry +0x50, m_pszClass +0x54, m_pszName +0x58: strings at obj(12))."""
    e, h, u = obj(3 + i), obj(6 + i), obj(9 + i)
    hb = bytearray(0x100)
    hb[0x84:0x88] = P(obj(13) if target else 0)
    hb[0xa4:0xa8] = P(u if record else 0)
    ub = bytearray(0x100)
    ub[0x4c:0x5c] = P(typ) + P(obj(12)) + P(obj(12) + 8) + P(obj(12) + 16)
    return e, {e: P(0) + P(0) + P(0) + P(h), h: bytes(hb), u: bytes(ub)}


def _updsensors(units):
    """CSensorsCtl::UpdateSensors(dt): m_pSub +0x254 (vtable SUBVT: slot 20 answers the first list entry), m_pUnit
    +0x258 (another unit); entries linked by +4; UpdateSensorStates, FindContact, Detect stubs."""
    this = obj(0)
    ov = {this: bytes(0x254) + P(SUB) + P(obj(14)) + bytes(0x100), SUB: P(SUBVT),
          obj(12): b'Type7C\0\0Name\0\0\0\0Germany\0', obj(13): bytes(0x40)}
    ov.update(fake_vtable(SUBVT))
    es = []
    for i, kw in enumerate(units):
        e, o = _unit(i, **kw)
        ov.update(o)
        es.append(e)
    for a, b in zip(es, es[1:]):
        ov[a] = ov[a][:4] + P(b) + ov[a][8:]
    return regs(ecx=this), args(struct.unpack('<I', struct.pack('<f', 0.5))[0]), ov, {slot(SUBVT, 20): es[0] if es else 0}


def _findcontact_name(pair):
    """0x004b2a40 is CContactsManager::FindContact (the original's name takes an SContactUnit *, ours a CTypeID *;
    the caller passes the CUnit), 0x00518700 CSensorsCtl::Detect (parameter types named differently): ours too."""
    for va, ours in ((0x004b2a40, '?FindContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@@Z'),
                     (0x00518700, '?Detect@CSensorsCtl@@QAEXPAVCSimUnit@@PAUsUnitContact@@PAVCUnit@@PAVcmdr_AIFight@@KM@Z')):
        pair.orig._ident[va] = frozenset(set(pair.orig.identity(va)) | {ours})


def _updsensors_trigger(pair, f):
    rg, a, ov, rets = _updsensors([dict(record=False), dict(target=False), {}])
    return with_rets(rets, lambda: a_trigger([
        ('a unit controller without its CUnit, one without its object data, then a whole one: the first two are '
         'skipped, the third detected (1.4b reads the NULL unit\'s type)', rg, a, ov,
         lambda rn, ro: returned(rn) and len(_called(rn, 'Detect@CSensorsCtl')) == 1)])(pair, f))


CASES += [
    {'name': 'CSensorsCtl::UpdateSensors', 'image': 'sh3exe', 'ova': 0x00519730, 'sym': '?UpdateSensors@CSensorsCtl@@QAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['MP-23'], 'entry': 'MP-23',
     'own_reads': [(obj(6 + i) + 0x84, obj(6 + i) + 0x88) for i in range(3)],     # (the fix's m_pTarget test)
     'off': lambda pair: _findcontact_name(pair) or [_updsensors([{}, dict(typ=105), {}]), _updsensors([])], 'trigger': _updsensors_trigger,
     'fix_spec': 'trigger: holders without a unit or object data are skipped'},
]


# CSensorsCtl::Action's first call (MP-24)
TGT, ROOT, ROOTVT, SHIPC, UNITC = obj(1), obj(2), obj(3), obj(4), obj(5)
AP_GET = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'
FINDCTL = 'imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'


def _action(is_unit, sub, unit):
    """CSensorsCtl::Action(dt), not yet initialised (m_bInitialized +0x268 = 0): the target +0x2C (TGT, its parent
    +0x2C ROOT, whose vtable ROOTVT slot 2 IsKindOf answers is_unit); utl::FindCtl answers the ship controller
    SHIPC or NULL (sub), whose m_p +0x130 is UNITC or NULL (unit; its object +0xBC); m_pSub +0x254, m_pUnit
    +0x258, m_pRootUnit +0x270; the sensor slots' Assign / Get and the sweep are stubs."""
    this = obj(0)
    ov = {this: bytes(0x2c) + P(TGT) + bytes(0x260), TGT: bytes(0x2c) + P(ROOT) + bytes(0x10),
          ROOT: P(ROOTVT) + bytes(0x28) + P(0) + bytes(0x10), SHIPC: bytes(0x130) + P(UNITC if unit else 0) + bytes(0x10),
          UNITC: bytes(0xbc) + P(obj(6)) + bytes(0x10)}
    ov.update(fake_vtable(ROOTVT))
    rets = {slot(ROOTVT, 2): int(is_unit), FINDCTL: SHIPC if sub else 0, AP_GET: 0}
    return regs(ecx=this), args(struct.unpack('<I', struct.pack('<f', 0.5))[0]), ov, rets


def _action_trigger(pair, f):
    out = []
    for is_unit, sub, what in ((True, False, 'no ship controller under the target (FindCtl NULL)'),
                               (False, True, 'a target whose root is no unit (m_pRootUnit NULL)')):
        rg, a, ov, rets = _action(is_unit, sub, True)
        out += with_rets(rets, lambda: a_trigger([
            ('%s: Action stays uninitialised (m_bInitialized 0, m_pUnit not set) and returns (1.4b reads m_pSub->m_p '
             'of NULL, or initialises and then reads the NULL root\'s light every frame)' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and not written(rn, obj(0) + 0x268, 1) and no_writes(rn, obj(0) + 0x258, obj(0) + 0x25c))])(pair, f))
    return out


CASES += [
    {'name': 'CSensorsCtl::Action', 'image': 'sh3exe', 'ova': 0x00519a10, 'sym': '?Action@CSensorsCtl@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['MP-24'], 'entry': 'MP-24', 'pops': {ROOTVT + 0x800 + 16 * 2: 4},
     'off': lambda pair: _map_orig(pair, [(0x00631114, '?g_fSensorDt@@3MA')]) or
     [_action(True, True, False)], 'trigger': _action_trigger,
     'partial': 'Action\'s initialisation (normal input: a ship controller without a unit; with a unit the '
                'original calls sAutoPointer::Get on the sensor slots for m_bNoSensors, which is overwritten at once, '
                'and ours makes no such call: a codegen difference of that loop, not MP-24\'s); MP-24\'s other part (UpdateSensorStates without crew data keeps the '
                'efficiencies) is a separate case',
     'fix_spec': 'trigger: a missing ship controller or unit root leaves the controller uninitialised'},
]


# CSensorsCtl::UpdateSensorStates without crew data (MP-24)
AP_GET_CODE = bytes.fromhex('8B4128' '8B00' 'C3')     # sAutoPointer::Get: return *ref (ref +0x28)


def _autoptr_get(on):
    """The original calls Kernel's sAutoPointer::Get, ours inlines it (return *ref): while UpdateSensorStates'
    checks run the import is an unrecorded intrinsic of that body; cleared after the trigger."""
    import emucheck
    if on:
        emucheck.INTRINSICS[AP_GET] = AP_GET_CODE
        emucheck.SILENT.add(AP_GET)
    else:
        emucheck.INTRINSICS.pop(AP_GET, None)
        emucheck.SILENT.discard(AP_GET)


SENS, NODE, RUNIT, WATERVT, CREW = obj(1), obj(2), obj(3), obj(4), obj(5)


def _sstates(stype, crew):
    """UpdateSensorStates(dt): m_sensors[10] +0x40 (0x2C each, ref +0x28: slot 0's points at SENS, the others at a
    NULL), m_pRootUnit +0x270 (RUNIT: m_water +0x2A8 with vtable WATERVT, slot 17 GetHeight; m_pCrew +0x83C: CREW
    or NULL); the sensor SENS: target +0x2C (NODE: world.t +0x90), m_nSensorType +0x48, heights +0x60 / +0x64."""
    this = obj(0)
    m = bytearray(0x300)
    for i in range(10):
        m[0x40 + 0x2c * i + 0x28:0x40 + 0x2c * i + 0x2c] = P(obj(6) if i == 0 else obj(6) + 4)
    m[0x270:0x274] = P(RUNIT)
    sb = bytearray(0x100)
    sb[0x2c:0x30] = P(NODE)
    sb[0x48:0x4c] = P(stype)
    sb[0x60:0x68] = struct.pack('<ff', -100.0, 100.0)
    rb = bytearray(0x900)
    rb[0x2a8:0x2ac] = P(WATERVT)
    rb[0x83c:0x840] = P(CREW if crew else 0)
    ov = {this: bytes(m), obj(6): P(SENS) + P(0), SENS: bytes(sb), NODE: bytes(0x90) + struct.pack('<fff', 10, 0.5, 20),
          RUNIT: bytes(rb), CREW: struct.pack('<40f', *([0.7] * 40))}
    ov.update(fake_vtable(WATERVT))
    return regs(ecx=this), args(struct.unpack('<I', struct.pack('<f', 0.5))[0]), ov


def _sstates_trigger(pair, f):
    out = a_trigger([('a %s sensor of a unit without crew data (m_pCrew NULL): its efficiency is not written (1.4b reads the '
                      'NULL crew\'s operator)' % what, *_sstates(t, False),
                      lambda rn, ro: returned(rn) and no_writes(rn, obj(0) + 0x204, obj(0) + 0x208))
                     for t, what in ((1, 'radar'), (8, 'hydrophone'), (0x20, 'visual'))])(pair, f)
    _autoptr_get(False)
    return out


CASES += [
    {'name': 'CSensorsCtl::UpdateSensorStates', 'image': 'sh3exe', 'ova': 0x005181f0,
     'sym': '?UpdateSensorStates@CSensorsCtl@@QAEXM@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-24'], 'entry': 'MP-24',
     'follow': [(None, '?HydrophoneSensorActive@hooks@cp@@YA_NH@Z')],
     'own_reads': [(0x0051d5e4, 0x0051d5e8)],     # (the original's IAT slot of sAutoPointer::Get: _autoptr_get)
     'pops': {WATERVT + 0x800 + 16 * 17: 8},
     'off': lambda: _autoptr_get(True) or [_sstates(1, True), _sstates(8, True), _sstates(0x20, True)],
     'trigger': _sstates_trigger,
     'fix_spec': 'trigger: without crew data the sensor efficiencies stay'},
]


# =========================================================================== Replay.cpp: CPageRecord::Parse (MP-01)
STRCHR = 'imp:msvcr71.dll!strchr'
SSCANF = 'imp:msvcr71.dll!sscanf'


def _strchr(on):
    """msvcr71's strchr as an intrinsic while Parse's checks run (Parse calls it three times with different answers;
    a stub has one): the C loop, cdecl (mov eax,[esp+4]; mov dl,[esp+8]; scan to dl or NUL)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[STRCHR] = bytes.fromhex('8B442404' '8A542408' '8A08' '38D1' '7407' '84C9' '7404' '40' 'EBF3'
                                                   'C3' '33C0' 'C3')
    else:
        emucheck.INTRINSICS.pop(STRCHR, None)


def _parse(desc, scanned=3):
    """CPageRecord::Parse(): m_szDesc +0x21 (desc), m_szDescText[0x40] +0x133, m_szHostName[0x10] +0x173, m_nDescNumber +0x18C,
    m_nGameMode +0x194, m_nGameType +0x198; sscanf answers `scanned` (it writes nothing: the inputs that reach the
    member writes are the on / trigger checks)."""
    this = obj(0)
    m = bytearray(0x200)
    m[0x21:0x21 + len(desc) + 1] = desc + b'\0'
    return regs(ecx=this), args(), {this: bytes(m)}, {SSCANF: scanned}


def _parse_on(pair, f):
    rg, a, ov, rets = _parse(b'7 1 2 $Kaleun$Wolfpack$')
    rn = with_rets(rets, lambda: pair.run_new(f, rg, a, ov, (), True))
    return [('fields that fit: copied (host "Kaleun", "Wolfpack"), true',
             returned(rn) and rn['regs']['eax'] & 0xff == 1 and written(rn, obj(0) + 0x173, 7) == b'Kaleun\0' and
             written(rn, obj(0) + 0x133, 9) == b'Wolfpack\0')]


def _parse_trigger(pair, f):
    out = []
    for d, what in ((b'7 1 2 $' + b'H' * 20 + b'$x$', 'host name has 20 characters (field 16)'),
                    (b'7 1 2 $h$' + b'Q' * 70 + b'$', 'second field has 70 characters (field 64)')):
        rg, a, ov, rets = _parse(d)
        out += with_rets(rets, lambda: a_trigger([
            ('a session record whose %s: false (the session marked bad), no member written (1.4b copies it over the '
             'record\'s next members)' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and no_writes(rn, obj(0) + 0x133, obj(0) + 0x1a0))])(pair, f))
    _strchr(False)
    return out


CASES += [
    {'name': 'CPageRecord::Parse', 'image': 'multiplayer', 'ova': 0x1000bf70, 'sym': '?Parse@CPageRecord@@QAE_NXZ',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-01'], 'entry': 'MP-01',
     'off': lambda: _strchr(True) or [_parse(b'7 1 2 $Kaleun$Wolfpack$', 2), _parse(b'7 1 2 Kaleun'),
                                     _parse(b'7 1 2 $Kaleun'), _parse(b'7 1 2 $Kaleun$Wolfpack')],
     'on': _parse_on, 'trigger': _parse_trigger,
     'partial': 'normal inputs: the records Parse refuses before its writes (sscanf is a stub that writes no numbers, '
                'so a whole record would store stack bytes that differ between the two builds); the copy of a whole '
                'record is the on check',
     'fix_spec': 'trigger: a too long field fails the record before any member is written'},
]


# CReplayWriter::Save (MP-03)
def _rwsave(f, opened):
    """CReplayWriter::Save(f): m_pFile +0xC (obj(2) or NULL); f obj(1) or NULL."""
    return regs(ecx=obj(0)), args(f), {obj(0): bytes(0xc) + P(obj(2) if opened else 0) + bytes(0x200)}


CASES += [
    {'name': 'CReplayWriter::Save', 'image': 'multiplayer', 'ova': 0x1000b980, 'sym': '?Save@CReplayWriter@@UAE_NPAU_iobuf@@@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-03'], 'entry': 'MP-03', 'off': lambda: [_rwsave(0, True), _rwsave(0, False)],
     'trigger': lambda pair, f: a_trigger([
         ('a writer without an open file asked to copy into a save: false, nothing touched (1.4b answers true for the '
          'empty .sav SaveAs has truncated)', *_rwsave(obj(1), False),
          lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and not rn['calls'])])(pair, f),
     'partial': 'normal inputs: no target file (both refuse at once); past the file test ours also checks the log\'s '
                'state (A2-MP-02, ferror on the file), so a copy with an open file is A2-MP-02\'s path',
     'fix_spec': 'trigger: a writer without a file refuses the save'},
]


# CReplayWriter::SendNetChunk (A2-MP-02: a dropped chunk marks the log lost)
FWRITE = 'imp:msvcr71.dll!fwrite'


def _rwchunk(closed, opened, wrote):
    """CReplayWriter::SendNetChunk(data, size, reliable, machine 3): m_pFile +0xC, m_Stream +0x8110 (error +0x8128),
    m_bClosed +0x8134, m_bStabLost +0x8135 (ours: A2-MP-02); SChunkData::Serialize a stub, fwrite answers wrote."""
    this = obj(0)
    m = bytearray(0x8200)
    m[0xc:0x10] = P(obj(2) if opened else 0)
    m[0x8134] = int(closed)
    return regs(ecx=this), args(obj(1), 0x20, 1, 3), {this: bytes(m), obj(1): bytes(0x20)}, {FWRITE: wrote}


def _rwchunk_trigger(pair, f):
    out = []
    for closed, opened, wrote, what in ((False, True, 0, 'the chunk\'s fwrite fails'),
                                        (True, True, 1, 'the writer is already closed'),
                                        (False, False, 1, 'the writer has no file')):
        rg, a, ov, rets = _rwchunk(closed, opened, wrote)
        out += with_rets(rets, lambda: a_trigger([
            ('%s: 0 and the log is marked lost (m_bStabLost: StabState 2, so CPageModeC::Save refuses a copy with a '
             'hole; 1.4b keeps no such mark and saves the incomplete log)' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and written(rn, obj(0) + 0x8135, 1) == b'\x01')])(pair, f))
    return out


CASES += [
    {'name': 'CReplayWriter::SendNetChunk', 'image': 'multiplayer', 'ova': 0x1000bc20,
     'sym': '?SendNetChunk@CReplayWriter@@UAEHPAXI_NE@Z', 'ret': 'int', 'switches': [], 'fixes': ['A2-MP-02'],
     'entry': 'A2-MP-02', 'own_zero_reads': True,      # (A2-MP-04's capture writer: our static, NULL)
     'off': lambda: [_rwchunk(False, True, 1)], 'trigger': _rwchunk_trigger,
     'partial': 'the writer\'s lost mark (normal input: a chunk written; a dropped chunk sets the mark, by design); '
                'the refusal on it is the CPageModeC::Load case',
     'fix_spec': 'trigger: a dropped chunk marks the writer lost'},
]


# =========================================================================== Replay.cpp: CReplayMux::Write's chunk walk (MP-09)
MUX_FOLLOW = [(0x10003870, '?SerializeByte@CMPStream@@QAE_NPAE@Z'), (0x10003210, '?WriteBytes@CMPStream@@QAE_NPADI@Z')]
GETDEST = 'imp:messagenet.dll!?GetMessageDest@MsgNet@@YAGG@Z'


def _mux(msgs, tail=b''):
    """CReplayMux::Write(data, size, a, machine, b 1, c 0, d 0): the chunk obj(1) = header byte + messages (each a
    big-endian word with the length in the low 10 bits, then its bytes) + tail; GetMessageDest answers 1 (to A);
    the sources +0x4094.. NULL (nothing sent)."""
    import emucheck
    emucheck.IMPORT_POP.setdefault('messagenet.dll!?GetMessageDest@MsgNet@@YAGG@Z', 0)
    data = b'\x07' + b''.join(struct.pack('>H', n) + bytes(k & 0xff for k in range(1, max(n - 2, 0) + 1)) for n in msgs) + tail
    return regs(ecx=obj(0)), args(obj(1), len(data), 1, 3, 1, 0, 0), {obj(0): bytes(0x40b0), obj(1): data + bytes(0x400)}, {GETDEST: 1}


def _mux_trigger(pair, f):
    out = []
    for msgs, tail, what in (((0,), b'\x00' * 8, 'a message of length 0 (1.4b walks on the same offset for ever)'),
                             ((), b'\x02\x00abc', 'a message of 512 bytes in a 6-byte chunk (1.4b copies 507 bytes '
                                                   'from past the chunk into the stream)'),
                             ((1,), b'\x00' * 6, 'a message of length 1 (1.4b walks on inside the message)')):
        rg, a, ov, rets = _mux(msgs, tail)
        out += with_rets(rets, lambda: a_trigger([
            ('%s: the walk ends, nothing copied to stream A' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and no_writes(rn, obj(0) + 5, obj(0) + 0x1004))])(pair, f))
    return out


CASES += [
    {'name': 'CReplayMux::Write', 'image': 'multiplayer', 'ova': 0x1000adb0, 'sym': '?Write@CReplayMux@@UAEHHH_NE000@Z',
     'ret': 'int', 'switches': [], 'fixes': ['MP-09'], 'entry': 'MP-09', 'follow': MUX_FOLLOW,
     'off': lambda: [_mux((4, 6)), _mux((2,)), _mux((0x3fe,)), _mux(())], 'trigger': _mux_trigger,
     'fix_spec': 'trigger: a bad message length ends the chunk walk'},
]


# =========================================================================== PageModes.cpp: CPageModeB::Sync (MP-10)
MAS, MASVT, MSGR, MSGRVT, RDR, RDRVT, CHUNK = obj(1), obj(2), obj(3), obj(4), obj(5), obj(6), obj(7)
GETMSGR = 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'
# CReplayReader::GetChunkTime (virtual, slot 14) as an intrinsic on the fake reader: Fill a no-op; m_pChunk +4;
# *a = *b = m_pChunk->m_Data.m_fStart (+8); true, or false without a chunk (thiscall, ret 8)
CHUNKTIME_CODE = bytes.fromhex('8B4104' '85C0' '741C' '8B542404' '85D2' '7405' '8B4808' '890A' '8B542408' '85D2' '7405'
                               '8B4808' '890A' 'B001' 'C20800' '32C0' 'C20800')


# IMessenger::Update (slot 5) on the fake messenger: consumes the reader's head chunk (RDR->m_pChunk = NULL), 0
UPDATE_CODE = bytes.fromhex('C705') + struct.pack('<I', RDR + 4) + bytes.fromhex('00000000' '33C0' 'C3')


def _chunktime(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(RDRVT, 14)] = CHUNKTIME_CODE
        emucheck.INTRINSICS[slot(MSGRVT, 5)] = UPDATE_CODE
    else:
        emucheck.INTRINSICS.pop(slot(RDRVT, 14), None)
        emucheck.INTRINSICS.pop(slot(MSGRVT, 5), None)


def _sync(t):
    """CPageModeB::Sync(m, r): the master MAS (vtable MASVT: every slot answers 0, so no Has*), the reader RDR
    (vtable RDRVT, slot 14 GetChunkTime the intrinsic above) whose head chunk CHUNK has the time t (None: no chunk);
    the default messenger MSGR (vtable MSGRVT: Update the intrinsic that consumes the chunk)."""
    import emucheck
    emucheck.IMPORT_POP.setdefault(GETMSGR[4:], 0)
    ov = {obj(0): bytes(0x40), MAS: P(MASVT), MSGR: P(MSGRVT),
          RDR: P(RDRVT) + P(CHUNK if t is not None else 0) + bytes(0x10),
          CHUNK: bytes(8) + (P(t) if isinstance(t, int) else struct.pack('<f', t or 0.0)) + bytes(8)}
    for vt in (MASVT, MSGRVT, RDRVT):
        ov.update(fake_vtable(vt, 30))
    rets = {slot(MASVT, k): 0 for k in range(30)}
    rets[GETMSGR] = MSGR
    return regs(ecx=obj(0)), args(MAS, RDR), ov, rets


def _sync_trigger(pair, f):
    out = []
    for t, what in ((0x7fc00000, 'a quiet NaN'), (0xffc00001, 'a negative NaN')):
        rg, a, ov, rets = _sync(t)
        out += with_rets(rets, lambda: a_trigger([
            ('a head chunk whose time is %s: Sync stops (true) without dispatching it (1.4b dispatches the chunk '
             'with the NaN time; in the game the NaN is never consumed and the load spins)' % what, rg, a, ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and
             not _called(rn, slot(MSGRVT, 5)) and len(_called(ro, slot(MSGRVT, 5))) == 1)])(pair, f))
    _chunktime(False)
    return out


CASES += [
    {'name': 'CPageModeB::Sync', 'image': 'multiplayer', 'ova': 0x1000f230, 'sym': '?Sync@CPageModeB@@QAE_NPAVIMaster@@PAVCReplayReader@@@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-10'], 'entry': 'MP-10',
     'pops': {RDRVT + 0x800 + 16 * 11: 0},
     'off': lambda: _chunktime(True) or [_sync(None), _sync(12.5), _sync(-3.0)], 'trigger': _sync_trigger,
     'fix_spec': 'trigger: a NaN chunk time ends the fast-forward'},
]


# =========================================================================== PageNetSession.cpp (MP-28)
GETRC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
PGVT, RC, RCVT, INST, INSTVT, MST, MSTVT, CLI, CLIVT, CONN, CONNVT = (obj(1), obj(2), obj(3), obj(4), obj(5), obj(6),
                                                                      obj(7), obj(8), obj(9), obj(10), obj(11))
# IClientConnection::GetDisconnectReason (slot 9) on the fake connection: *code = 0x1390 (thiscall, ret 8)
DISCREASON_CODE = bytes.fromhex('8B442404' 'C70090130000' 'C20800')
PG_POPS = {RCVT + 0x800 + 16 * 5: 12, INSTVT + 0x800 + 16 * 3: 12, CLIVT + 0x800 + 16 * 3: 12, PGVT + 0x800 + 16 * 25: 4,
           PGVT + 0x800 + 16 * 4: 8}


# Pages.h's inline Query* (the original inlines them; ours has out-of-line copies): followed on our side
QUERY_FOLLOW = [(None, '?QueryBarriers@@YAPAVIClientBarriers@@XZ'), (None, '?QueryConnection@@YAPAVIClientConnection@@XZ'),
                (None, '?QueryMaster@@YAPAVIMaster@@XZ'), (None, '?QueryPlayers@@YAPAVIClientPlayers@@XZ')]


def _discreason(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(CONNVT, 9)] = DISCREASON_CODE
    else:
        emucheck.INTRINSICS.pop(slot(CONNVT, 9), None)


def _master_chain(master=True):
    """The page obj(0) (vtable PGVT: slot 25 SetB, slot 4 OnMessage); QueryMaster / QueryConnection / QueryPlayers
    (Pages.h, inline): sRuntimeClass::GetRuntimeClass answers RC (or NULL: no master), its CreateInstance (slot 5)
    INST, whose Message (slot 3) the master MST; GetClient (slot 9) the client CLI, whose Message (slot 3) CONN for
    the connection and the players alike (vtable CONNVT: slot 4 IsConnected 0)."""
    ov = {obj(0): P(PGVT) + bytes(0x4100), RC: P(RCVT), INST: P(INSTVT), MST: P(MSTVT), CLI: P(CLIVT), CONN: P(CONNVT)}
    for vt in (PGVT, RCVT, INSTVT, MSTVT, CLIVT, CONNVT):
        ov.update(fake_vtable(vt, 40))
    rets = {GETRC: RC if master else 0, slot(RCVT, 5): INST, slot(INSTVT, 3): MST, slot(MSTVT, 9): CLI,
            slot(CLIVT, 3): CONN, slot(CONNVT, 4): 0}
    return ov, rets


def _polllobby(master):
    ov, rets = _master_chain(master)
    return regs(ecx=obj(0)), args(16), ov, rets


def _polllobby_trigger(pair, f):
    rg, a, ov, rets = _polllobby(False)
    out = with_rets(rets, lambda: a_trigger([
        ('no master (so no client connection): the page reports "connection lost" (SetB(0x1393)) and leaves through '
         'OnMessage (1.4b asks the NULL connection for its disconnect reason)', rg, a, ov,
         lambda rn, ro: returned(rn) and [c['args'][:1] for c in _called(rn, slot(PGVT, 25))] == [[0x1393]] and
         len(_called(rn, slot(PGVT, 4))) == 1)])(pair, f))
    _discreason(False)
    return out


CASES += [
    {'name': 'CPageNetSession::PollLobby', 'image': 'multiplayer', 'ova': 0x1000cad0, 'sym': '?PollLobby@CPageNetSession@@QAEXH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['MP-28'], 'entry': 'MP-28', 'pops': PG_POPS, 'follow': QUERY_FOLLOW,
     'off': lambda: _discreason(True) or [_polllobby(True)], 'trigger': _polllobby_trigger,
     'partial': 'PollLobby (normal input: a client that is not connected, so its own disconnect reason is reported); '
                'Request5 / Request6 / the leave paths are separate cases',
     'fix_spec': 'trigger: without a client the page reports a lost connection'},
]


def _request5(rec=True, fmt=1):
    """CPageNetSession::Request5(e): the record obj(12) (CPageRecord::Format answers fmt); the master chain, the
    master's GetRemoteLobby (slot 12) NULL; CPageBase::InitNet answers 1."""
    ov, rets = _master_chain(True)
    ov[obj(12)] = bytes(0x200)
    rets.update({slot(MSTVT, 12): 0, '?Format@CPageRecord@@QAE_NXZ': fmt, '?InitNet@CPageBase@@QAE_NEE_N@Z': 1})
    return regs(ecx=obj(0)), args(obj(12) if rec else 0), ov, rets


def _request6(c=5, sp=True):
    """CPageNetSession::Request6(e): GetC (page slot 2) answers c; the start parameters obj(12) or NULL; the master
    chain with GetClient (slot 9) NULL: no client, so QueryPlayers / QueryBarriers answer NULL."""
    ov, rets = _master_chain(True)
    ov[obj(12)] = bytes(0x20)
    rets.update({slot(PGVT, 2): c, slot(MSTVT, 9): 0})
    return regs(ecx=obj(0)), args(obj(12) if sp else 0), ov, rets


def _req_trigger(mk, what):
    def run(pair, f):
        rg, a, ov, rets = mk()
        return with_rets(rets, lambda: a_trigger([
            (what, rg, a, ov, lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and
             [c['args'][:1] for c in _called(rn, slot(PGVT, 25))] == [[0x29b]])])(pair, f))
    return run


CASES += [
    {'name': 'CPageNetSession::Request5', 'image': 'multiplayer', 'ova': 0x1000e4b0,
     'sym': '?Request5@CPageNetSession@@QAE_NPAUSPageEntry@@@Z', 'ret': 'bool', 'switches': [], 'fixes': ['MP-28'],
     'entry': 'MP-28', 'pops': PG_POPS, 'follow': QUERY_FOLLOW, 'off': lambda: [_request5(False), _request5(True, 0)],
     'trigger': _req_trigger(_request5, 'hosting through the lobby while the master has no remote lobby: SetB(0x29b), '
                                        'false (1.4b asks the NULL lobby for its state)'),
     'fix_spec': 'trigger: no remote lobby fails the request'},
    {'name': 'CPageNetSession::Request6', 'image': 'multiplayer', 'ova': 0x1000e860,
     'sym': '?Request6@CPageNetSession@@QAE_NPAUSPageEntry@@@Z', 'ret': 'bool', 'switches': [], 'fixes': ['MP-28'],
     'entry': 'MP-28', 'pops': PG_POPS, 'follow': QUERY_FOLLOW, 'off': lambda: [_request6(4), _request6(5, False)],
     'trigger': _req_trigger(_request6, 'starting the game while the master has no client: SetB(0x29b), false (1.4b '
                                        'asks the NULL players interface for the session)'),
     'fix_spec': 'trigger: no client fails the request'},
]


LOB, LOBVT, LSES, PREC = obj(13), obj(14), obj(15), obj(16)


def _pollconn(name):
    """CPageNetSession::PollConnecting(dt): m_Sessions +0x10, m_nSessions +0x4010 (0: no records yet); the master
    chain, the master's GetLobby (slot 3: the same slot as the instance's Message, so INST answers ... see below)
    LOB (vtable LOBVT: slot 10 IsChanged 1, 8 GetSessionCount 1, 9 GetSession LSES); the session LSES: m_Name +4
    (0x31 bytes), m_Version +0x35, m_Address +0xB6, m_Info +0x136 "SH3PC1.4", m_bStarted +0x160; EngAlloc answers
    the record PREC (its constructor and Parse stubs)."""
    ov, rets = _master_chain(True)
    rets[slot(MSTVT, 3)] = LOB        # (IMaster::GetLobby)
    ls = bytearray(0x200)
    ls[4:4 + len(name) + 1] = name + b'\0'
    ls[0x35:0x35 + 12] = b'192.168.1.5\0'
    ls[0xb6:0xb6 + 20] = b'7 1 2 $Kaleun$Wolf$\0'
    ls[0x136:0x136 + 9] = b'SH3PC1.4\0'
    ov.update({LOB: P(LOBVT), LSES: bytes(ls), PREC: bytes(0x1b0)})
    ov.update(fake_vtable(LOBVT, 30))
    rets.update({slot(LOBVT, 10): 1, slot(LOBVT, 8): 1, slot(LOBVT, 9): LSES, ENGALLOC: PREC,
                 '??0CPageRecord@@QAE@XZ': PREC, '?Parse@CPageRecord@@QAE_NXZ': 1})
    return regs(ecx=obj(0)), args(16), ov, rets


def _pollconn_trigger(pair, f):
    rg, a, ov, rets = _pollconn(b'N' * 48)
    return with_rets(rets, lambda: a_trigger([
        ('a lobby session named with 48 characters: the record\'s m_szName[0x21] holds 32 of them, its description '
         'after it stays (1.4b copies 49 bytes over the description it has just stored)', rg, a, ov,
         lambda rn, ro: returned(rn) and written(rn, PREC + 0x20, 1) == b'\0' and
         written(rn, PREC + 0x21, 20) == b'7 1 2 $Kaleun$Wolf$\0')])(pair, f))


CASES += [
    {'name': 'CPageNetSession::PollConnecting', 'image': 'multiplayer', 'ova': 0x1000d8f0,
     'sym': '?PollConnecting@CPageNetSession@@QAEXH@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-02'],
     'entry': 'MP-02', 'follow': QUERY_FOLLOW, 'pops': {**PG_POPS, LOBVT + 0x800 + 16 * 11: 4, LOBVT + 0x800 + 16 * 9: 4},
     'off': lambda: [_pollconn(b'Wolfpack 7'), _pollconn(b'W' * 31)], 'trigger': _pollconn_trigger,
     'fix_spec': 'trigger: a long lobby session name is cut to the record\'s field'},
]


# =========================================================================== PageModes.cpp: CPageModeB::Start (MP-06, MP-07)
SIDM, SIDMVT, SMSG, SMSGVT, SRDR, SRDRVT, CONV, CONVVT, CNT, SPATHS = (obj(17), obj(18), obj(19), obj(20), obj(21), obj(22),
                                                                      obj(23), obj(24), obj(25), obj(26))
GETIDM = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
REPLAYOK = '?StabReplayFileOk@@YA_NPAD@Z'
# IReplayConverter::ConvertFile (slot 2) on the fake converter: counts its calls at CNT and answers [CNT + 4] for
# the second (the .rsf), 0 otherwise (thiscall, ret 8)
CONVERT_CODE = (b'\xa1' + struct.pack('<I', CNT) + b'\x40' + b'\xa3' + struct.pack('<I', CNT) + bytes.fromhex('83F802' '7508')
                + b'\xa1' + struct.pack('<I', CNT + 4) + bytes.fromhex('C20800' '33C0' 'C20800'))


def _start_calls(on):
    """While Start's checks run: the converter intrinsic; sprintf not compared (MP-06 formats the .isf name once
    more before StabReplayFileOk: a call 1.4b does not make; the stubbed sprintf writes no names anyway), nor MP-06's
    StabReplayFileOk itself (as the Stab helpers)."""
    import re
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(CONVVT, 2)] = CONVERT_CODE
        _start_calls.saved = emucheck.STAB_CALLS
        emucheck.STAB_CALLS = re.compile(emucheck.STAB_CALLS.pattern + '|msvcr71.dll!sprintf$|StabReplayFileOk')
    else:
        emucheck.INTRINSICS.pop(slot(CONVVT, 2), None)
        emucheck.STAB_CALLS = getattr(_start_calls, 'saved', emucheck.STAB_CALLS)


def _startb(rsf, isf_ok=1):
    """CPageModeB::Start(arg): GetC (page slot 2) 0; the master chain (QueryMaster), its CreateReader (slot 18) SRDR
    (vtable SRDRVT: Open, slot 5, 0: the .sav does not open, so Start ends there); the page's GetConverter (slot 23) CONV;
    the default ID manager / messenger fakes; arg SPATHS (m_pPath, m_pFile); the .rsf conversion answers rsf
    (0 copied, 1 no .rsf, 2 a copy error); StabReplayFileOk (MP-06) answers isf_ok."""
    ov, rets = _master_chain(True)
    ov.update({SIDM: P(SIDMVT), SMSG: P(SMSGVT), SRDR: P(SRDRVT), CONV: P(CONVVT), CNT: P(0) + P(rsf),
               SPATHS: P(SPATHS + 8) + P(SPATHS + 0x20) + b'data/SaveGames\0'.ljust(0x18, b'\0') + b'Patrol01\0'})
    for vt in (SIDMVT, SMSGVT, SRDRVT, CONVVT):
        ov.update(fake_vtable(vt, 30))
    rets.update({slot(PGVT, 2): 0, slot(MSTVT, 18): SRDR, slot(PGVT, 23): CONV, GETIDM: SIDM, GETMSGR: SMSG,
                 slot(SRDRVT, 5): 0, REPLAYOK: isf_ok})
    return regs(ecx=obj(0)), args(SPATHS), ov, rets


def _startb_trigger(pair, f):
    out = []
    rg, a, ov, rets = _startb(1)
    out += with_rets(rets, lambda: a_trigger([
        ('MP-07: a save without its .rsf (ConvertFile answers 1): the load goes on (the .psc converted, the .sav '
         'opened) (1.4b refuses the load there)', rg, a, ov,
         lambda rn, ro: wint(rn, CNT) == 3 and len(_called(rn, slot(SRDRVT, 5))) == 1 and wint(ro, CNT) == 2)])(pair, f))
    rg, a, ov, rets = _startb(0, 0)
    out += with_rets(rets, lambda: a_trigger([
        ('MP-06: a save whose .isf the replay reader would not open: false before any conversion (1.4b converts '
         'and plays the save with a dead reader as its clock)', rg, a, ov,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and not written(rn, CNT, 4) and
         wint(ro, CNT) == 3)])(pair, f))
    _start_calls(False)
    return out


CASES += [
    {'name': 'CPageModeB::Start', 'image': 'multiplayer', 'ova': 0x1000f320, 'sym': '?Start@CPageModeB@@QAE_NH@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-06', 'MP-07'], 'entry': 'MP-06', 'follow': QUERY_FOLLOW,
     'pops': {**PG_POPS, SRDRVT + 0x800 + 16 * 5: 4},
     'off': lambda: _start_calls(True) or [_startb(0), _startb(2)], 'trigger': _startb_trigger,
     'fix_spec': 'trigger: an unopenable .isf refuses the load (MP-06); a missing .rsf does not (MP-07)'},
]


# CPageModeC::Save: a mission whose save.tmp cannot be opened (A2-MP-07)
WRA, WRAVT, WRB, WRBVT, REC, RECVT = obj(27), obj(28), obj(29), obj(30), obj(31), obj(32)


def _savec(opened):
    """CPageModeC::Save(arg): GetC (page slot 2) 0, arg NULL; the master chain with CreateWriterA (slot 19) WRA,
    CreateWriterB (slot 20) WRB, CreateRecorder (slot 17) REC; the writers' Open (slot 5): A 1, B `opened` (save.tmp);
    the default messenger / ID manager fakes (SMSG, SIDM)."""
    ov, rets = _master_chain(True)
    ov.update({SIDM: P(SIDMVT), SMSG: P(SMSGVT), WRA: P(WRAVT), WRB: P(WRBVT), REC: P(RECVT)})
    for vt in (SIDMVT, SMSGVT, WRAVT, WRBVT, RECVT):
        ov.update(fake_vtable(vt, 30))
    rets.update({slot(PGVT, 2): 0, slot(MSTVT, 19): WRA, slot(MSTVT, 20): WRB, slot(MSTVT, 17): REC, GETIDM: SIDM,
                 GETMSGR: SMSG, slot(WRAVT, 5): 1, slot(WRBVT, 5): int(opened)})
    return regs(ecx=obj(0)), args(0), ov, rets


SAVEC_POPS = {**PG_POPS, PGVT + 0x800 + 16 * 24: 4, WRAVT + 0x800 + 16 * 5: 12, WRBVT + 0x800 + 16 * 5: 12,
              RECVT + 0x800 + 16 * 4: 4, RECVT + 0x800 + 16 * 5: 4, RECVT + 0x800 + 16 * 6: 4, SMSGVT + 0x800 + 16 * 10: 4,
              SIDMVT + 0x800 + 16 * 5: 4, SIDMVT + 0x800 + 16 * 15: 4, SIDMVT + 0x800 + 16 * 17: 4}

CASES += [
    {'name': 'CPageModeC::Save', 'image': 'multiplayer', 'ova': 0x1000fad0, 'sym': '?Save@CPageModeC@@QAE_NH@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['A2-MP-07'], 'entry': 'A2-MP-07', 'follow': QUERY_FOLLOW, 'pops': SAVEC_POPS,
     'off': lambda: [_savec(True)],
     'trigger': lambda pair, f: with_rets(_savec(False)[3], lambda: a_trigger([
         ('save.tmp cannot be opened (writer B\'s Open fails): the mission still starts (SetC(1), the recorder set) '
          'but Save answers false (1.4b answers true and later saves copy nothing)', *_savec(False)[:3],
          lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and len(_called(rn, slot(PGVT, 24))) == 1 and
          ro['regs']['eax'] & 0xff == 1)])(pair, f)),
     'partial': 'CPageModeC::Save\'s result (A2-MP-07\'s third part); the name / time taken before the first SaveAs and '
                'the reopen on the fail path are the CPageModeC::Load case',
     'fix_spec': 'trigger: an unopenable save.tmp makes Save answer false'},
]


# CGameClient::Poll_ReadTCPMessages: the fifo cannot take a received block (MP-203's second part)
GCVT, GCB, GCBVT = obj(1), obj(2), obj(3)


def _pollread(n, fifo_ok=True, pending=1):
    """CGameClient::Poll_ReadTCPMessages(): the client obj(0) (vtable GCVT: slot 5 Disconnect), m_pCallback +4 (GCB,
    vtable GCBVT: slot 4 OnDisconnected), m_Tcp +0xC (Recv answers n, IsPending pending), m_Packet +0x64E4; the
    fifo's Write answers fifo_ok (0: no memory)."""
    ov = {obj(0): P(GCVT) + P(GCB) + bytes(0x7600), GCB: P(GCBVT)}
    ov.update(fake_vtable(GCVT))
    ov.update(fake_vtable(GCBVT))
    rets = {'?Recv@CGSSocket@@QAEHPADH@Z': n & 0xffffffff, '?Write@SByteFifo@@QAE_NPADH@Z': int(fifo_ok),
            '?IsPending@CGSSocket@@QAE_NXZ': pending, slot(GCVT, 5): 0}
    return regs(ecx=obj(0)), args(), ov, rets


CASES += [
    {'name': 'CGameClient::Poll_ReadTCPMessages', 'image': 'multiplayer', 'ova': 0x10037ef0,
     'sym': '?Poll_ReadTCPMessages@CGameClient@@QAEFXZ', 'ret': 'short', 'switches': [], 'fixes': ['MP-203'],
     'entry': 'MP-203', 'off': lambda: [_pollread(0), _pollread(-1, True, 1)],
     'trigger': lambda pair, f: with_rets(_pollread(0x100, False)[3], lambda: a_trigger([
         ('a received block the fifo cannot take (no memory): the client disconnects and reports it (OnDisconnected), '
          'GSERR_NOMEM (1.4b only answers GSERR_NOMEM: the stream has lost bytes and the next Process reads on)',
          *_pollread(0x100, False)[:3],
          lambda rn, ro: returned(rn) and len(_called(rn, slot(GCVT, 5))) == 1 and len(_called(rn, slot(GCBVT, 4))) == 1
          and not _called(ro, slot(GCBVT, 4)))])(pair, f)),
     'partial': 'the fifo failure (normal inputs: a closed or pending connection); a block the fifo takes goes on to '
                'ReadMsg (its own case) and the message dispatch',
     'fix_spec': 'trigger: a lost block drops the connection'},
]


# CMessenger::Update with a full queue (MP-18)
CHUNKCNT, PKT = obj(21), obj(20)
UPD_FOLLOW = [(0x100033f0, '??$Serialize@E@CNetStream@MsgNet@@QAE_NAAE@Z'),
              (0x10003460, '??$Serialize@G@CNetStream@MsgNet@@QAE_NAAG@Z')]
# INetTransport::GetChunk (slot 2) on the fake transport: the first call answers the packet PKT (5 bytes, from
# machine 1), later calls none (thiscall, ret 12)
GETCHUNK_CODE = (b'\xa1' + struct.pack('<I', CHUNKCNT) + b'\x40' + b'\xa3' + struct.pack('<I', CHUNKCNT) +
                 bytes.fromhex('83F801' '751C' '8B442404') + b'\xc7\x00' + struct.pack('<I', PKT) + bytes.fromhex('8B442408') +
                 b'\xc7\x00' + struct.pack('<I', 5) + bytes.fromhex('8B44240C' 'C60001' 'C20C00' '8B442404' 'C70000000000' 'C20C00'))


def _getchunk(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(TRNVT, 2)] = GETCHUNK_CODE
    else:
        emucheck.INTRINSICS.pop(slot(TRNVT, 2), None)


def _update_full():
    """_update with m_maxQueue 0 (the queue counts as full) and a received packet: machine 1, a message of kind 0
    (by type), length 4, type 0x0101; IObjectCreator::Create (inline: the creator map's find) is a stub."""
    rg, a, ov, rets = _update(False, 0)
    this = ov[obj(0)]
    ov[obj(0)] = this[:0x1c] + P(0) + this[0x20:]
    ov[PKT] = b'\x01\x04\x04\x01\x01' + bytes(16)
    ov[CHUNKCNT] = P(0)
    return rg, a, ov, rets


def _update_full_trigger(pair, f):
    rg, a, ov, rets = _update_full()
    _getchunk(True)
    out = with_rets(rets, lambda: a_trigger([
        ('a packet received while the queue holds m_maxQueue messages: it is parsed (its message created by type) '
         '(1.4b leaves it unread: the load fast-forward stalls)', rg, a, ov,
         lambda rn, ro: returned(rn) and len(_called(rn, 'find@?$_Tree@V?$_Tmap_traits@GPAVIObjectCreator')) == 1 and
         not _called(ro, 'find@?$_Tree@V?$_Tmap_traits@GPAVIObjectCreator'))])(pair, f))
    _getchunk(False)
    _msglog_calls(False)
    return out


CASES += [
    {'name': 'CMessenger::Update (full queue)', 'image': 'messagenet', 'ova': 0x100045a0,
     'sym': '?Update@CMessenger@MsgNet@@UAEHXZ', 'ret': 'int', 'switches': [], 'fixes': ['MP-18'], 'entry': 'MP-18',
     'own_reads': UPD_OWN, 'pops': {TRNVT + 0x800 + 16 * 2: 12}, 'follow': UPD_FOLLOW,
     'off': lambda pair: _update_setup(pair) or [_update(False, 0)], 'trigger': _update_full_trigger,
     'partial': 'normal input: no packet (a parsed packet goes on into the creator map\'s find, the created message\'s '
                'own interface, Serialize and delivery: objects a stub cannot answer consistently); the trigger shows '
                'the full-queue packet parsed up to the creation by type',
     'fix_spec': 'trigger: a full queue no longer leaves a received packet unread'},
]


# CMessenger::Post: CheckFlags(3) only inside the save window (A2-MP-13)
POST_POPS = {**{MSGVT + 0x800 + 16 * k: 4 for k in (4, 5, 8, 10, 23, 24)}, TRNVT + 0x800 + 16 * 2: 12}


def _post(in_update):
    """CMessenger::Post(MSG, 0.0, 0) on _update's messenger (an empty queue, m_maxQueue 10000; m_bStabInUpdate
    `in_update`); the message MSG (vtable MSGVT: CheckFlags, slot 4, answers 0; the other slots 0); the save window
    closed (MP-13's static: no save running)."""
    rg, a, ov, rets = _update(in_update, 0)
    ov[MSG] = P(MSGVT)
    ov.update(fake_vtable(MSGVT, 40))
    rets.update({slot(MSGVT, 4): 0})
    return rg, args(MSG, 0, 0), ov, rets


def _checkflags3(r):
    return [c for c in _called(r, slot(MSGVT, 4)) if c['args'][:1] == [3]]


CASES += [
    {'name': 'CMessenger::Post', 'image': 'messagenet', 'ova': 0x10004a90,
     'sym': '?Post@CMessenger@MsgNet@@UAE_NPAVIMessage@2@MI@Z', 'ret': 'bool', 'switches': [], 'fixes': ['A2-MP-13'],
     'entry': 'A2-MP-13', 'own_reads': UPD_OWN, 'pops': POST_POPS,
     'off': lambda pair: _update_setup(pair) or [_post(False)],
     'trigger': lambda pair, f: (lambda out: (_msglog_calls(False), out)[1])(with_rets(_post(True)[3], lambda: a_trigger([
         ('a message posted by a handler inside Update (m_bStabInUpdate set) with no save running: queued without a '
          'CheckFlags(3) call, as 1.4b (A2-MP-13: the flags are asked only inside the save window)', *_post(True)[:3],
          lambda rn, ro: returned(rn) and not _checkflags3(rn) and not _checkflags3(ro) and
          len(_called(rn, 'push_back')) == 1)])(pair, f))),
     'partial': 'the order outside the save window (the window itself, MP-13, is test_msgnet_save\'s)',
     'fix_spec': 'trigger: no CheckFlags(3) call outside the save window'},
]


# CMessenger::Post: a message refused because the queue stays full is deleted (MP-119)
MSNVT = obj(14)         # the messenger's vtable: Update slot 5 (a stub answering the queue size after it)


def _post_full(after):
    """_post(False) with m_queue holding m_maxQueue (10000) messages; the messenger's Update (slot 5) answers `after`
    (>= 10000: the queue stays full); DeleteMe is the message's slot 25."""
    rg, a, ov, rets = _post(False)
    b = bytearray(ov[obj(0)])
    b[0:4] = P(MSNVT)
    b[0x18:0x1c] = P(10000)
    ov[obj(0)] = bytes(b)
    ov.update(fake_vtable(MSNVT, 8))
    rets[slot(MSNVT, 5)] = after
    return rg, a, ov, rets


def _deleteme(r):
    return _called(r, slot(MSGVT, 25))


def _post_full_trigger(pair, f):
    out = []
    for after, what, check in (
            (10000, 'the queue still full after Post\'s own Update: false, and the message deleted (DeleteMe) (1.4b '
                    'returns false and the caller\'s `new` message is lost)',
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and len(_deleteme(rn)) == 1 and
             not _deleteme(ro) and not _called(rn, 'push_back')),
            (12, 'Update drained the queue: the message queued, not deleted (as 1.4b)',
             lambda rn, ro: returned(rn) and not _deleteme(rn) and len(_called(rn, 'push_back')) == 1)):
        rg, a, ov, rets = _post_full(after)
        out += with_rets(rets, lambda: a_trigger([(what, rg, a, ov, check)])(pair, f))
    _msglog_calls(False)
    return out


CASES += [
    {'name': 'CMessenger::Post (full queue)', 'image': 'messagenet', 'ova': 0x10004a90,
     'sym': '?Post@CMessenger@MsgNet@@UAE_NPAVIMessage@2@MI@Z', 'ret': 'bool', 'switches': [], 'fixes': ['MP-119'],
     'entry': 'MP-119', 'own_reads': UPD_OWN, 'pops': POST_POPS,
     'off': lambda pair: _update_setup(pair) or [_post(False), _post_full(12), _post_full(10000)],
     'normal': lambda pair: _update_setup(pair) or [_post(False), _post_full(12)],
     'trigger': _post_full_trigger,
     'fix_spec': 'trigger: a message refused for a full queue is deleted'},
]


# =========================================================================== Master.cpp: Master::Action (MP-120)
WAITOBJ, RELMUTEX = 'WaitForSingleObject', 'ReleaseMutex'


def _master(mutex, lobby=False):
    """Master::Action(0.05) on obj(0): m_hMutex +0x2058 (0 outside a session), m_pLobby +0x205c (obj(1), vtable
    obj(2): Poll slot 3, a stub) or NULL; the server, client, writers, reader and remote lobby NULL; the pages' Poll
    calls stubs."""
    import emucheck
    for n in ('kernel32.dll!WaitForSingleObject', 'kernel32.dll!ReleaseMutex'):
        emucheck.IMPORT_POP.setdefault(n, 8 if 'Wait' in n else 4)
    m = bytearray(0x2080)
    m[0x2058:0x205c] = P(mutex)
    if lobby:
        m[0x205c:0x2060] = P(obj(1))
    ov = {obj(0): bytes(m), obj(1): P(obj(2))}
    ov.update(fake_vtable(obj(2), 8))
    return regs(ecx=obj(0)), args(struct.unpack('<I', struct.pack('<f', 0.05))[0]), ov, {}


# the pages Action polls (1.4b's globals unnamed): named as ours, so their Poll calls' this compare by name
MASTER_PAGES = ((0x1005b890, '?g_PageNetSession@@3VCPageNetSession@@A'), (0x1005f8fc, '?g_PageModeAObj@@3VCPageModeA@@A'),
                (0x1005f90c, '?g_PageModeCObj@@3VCPageModeC@@A'), (0x1005f91c, '?g_PageModeBMain@@3VCPageModeB@@A'))


def _master_names(pair):
    for ova, n in MASTER_PAGES:
        if n not in pair.orig.by_name:
            pair.orig.pe.add_name(ova, n)
            pair.orig.by_name[n] = ova
    pair.t.__dict__.pop('_dkey', None)


def _master_trigger(pair, f):
    rg, a, ov, rets = _master(0, True)
    return a_trigger([
        ('outside a session (m_hMutex NULL): neither WaitForSingleObject nor ReleaseMutex is called, the lobby still '
         'polled (1.4b passes the NULL handle to both: Application Verifier stop 0x303)', rg, a, ov,
         lambda rn, ro: returned(rn) and not _called(rn, WAITOBJ) and not _called(rn, RELMUTEX) and
         len(_called(rn, slot(obj(2), 3))) == 1 and _called(ro, WAITOBJ)[0]['args'][:1] == [0] and
         _called(ro, RELMUTEX)[0]['args'][:1] == [0]),
        ('in a session (m_hMutex set): waited on and released, as 1.4b', *_master(0x1234, True)[:3],
         lambda rn, ro: returned(rn) and [c['args'][:2] for c in _called(rn, WAITOBJ)] == [[0x1234, M32]] and
         [c['args'][:1] for c in _called(rn, RELMUTEX)] == [[0x1234]])])(pair, f)


M32 = 0xffffffff

CASES += [
    {'name': 'Master::Action', 'image': 'multiplayer', 'ova': 0x10007ee0, 'sym': '?Action@Master@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['MP-120'], 'entry': 'MP-120', 'pops': {obj(2) + 0x800 + 16 * 3: 4},
     'off': lambda pair: _master_names(pair) or [_master(0x1234), _master(0x1234, True), _master(0), _master(0, True)],
     'normal': lambda pair: _master_names(pair) or [_master(0x1234), _master(0x1234, True)],
     'trigger': _master_trigger,
     'partial': 'the session objects (server, client, replay writers / reader, remote lobby) NULL: their Action / '
                'Poll calls are not MP-120\'s',
     'fix_spec': 'trigger: no wait / release of a NULL mutex outside a session'},
]


# =========================================================================== PageModes.cpp: CPageModeC::Load (MP-04, MP-05,
# A2-MP-02, A2-MP-06, A2-MP-07): the running game's save; each fix is a check on one writer call's answer
LCNT, LNAME, LIDM, LIDMVT = obj(33), obj(34), obj(35), obj(36)
SAVETMP = '?StabSaveSetUsesTmp@@YAHPBD0@Z'
RECOVER, COMMIT, DISCARD = '?StabRecoverSaveSet@@YAHPBD0@Z', '?StabCommitSaveSet@@YAHPBD0@Z', '?StabDiscardSaveSet@@YAHPBD0@Z'


# the original imports SIDNet's constructor (id 0xFFFF, machine 0xFF), ours inlines it (codegen only): an unrecorded
# intrinsic doing the same (thiscall, returns this)
SIDNET_CTOR = 'imp:messagenet.dll!??0SIDNet@MsgNet@@QAE@XZ'
SIDNET_CTOR_CODE = bytes.fromhex('66C701FFFF' 'C64102FF' '8BC1' 'C3')


def _counted(cnt, thr, before, after, pop):
    """A thiscall intrinsic: counts its calls at cnt; answers `before` for the calls below the thr-th, `after` from it."""
    return (b'\xa1' + struct.pack('<I', cnt) + b'\x40' + b'\xa3' + struct.pack('<I', cnt) + b'\x3d' + struct.pack('<I', thr)
            + b'\x73\x08' + b'\xb8' + struct.pack('<I', before) + b'\xc2' + struct.pack('<H', pop)
            + b'\xb8' + struct.pack('<I', after) + b'\xc2' + struct.pack('<H', pop))


def _loadc_calls(on, state_thr=0, state_val=0, open_thr=0):
    """While Load's checks run: writer B's GetTime (slot 0) answers 0.0 on the x87 stack; in the triggers its
    StabState (slot 14) and Open (slot 5) are counted intrinsics (otherwise StabState 0, Open 1: the stubs); our own writer slots IsClosed (9), StabState (14), StabCapture
    (15) and the messenger's GetStat (14: MP-13's window and diagnostics) not compared, nor writer B's GetName (13)
    / GetTime (0) (A2-MP-07 takes them once more before the first SaveAs) and strcpy (the copy of that name)."""
    import re
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(WRBVT, 0)] = b'\xd9\xee\xc3'      # GetTime: fldz (0.0 on the x87 stack)
        emucheck.INTRINSICS[SIDNET_CTOR] = SIDNET_CTOR_CODE
        emucheck.SILENT.add(SIDNET_CTOR)
        if state_thr:
            emucheck.INTRINSICS[slot(WRBVT, 14)] = _counted(LCNT, state_thr, 0, state_val, 0)
        if open_thr:
            emucheck.INTRINSICS[slot(WRBVT, 5)] = _counted(LCNT + 4, open_thr, 0, 1, 12)
        if not hasattr(_loadc_calls, 'saved'):
            _loadc_calls.saved = emucheck.STAB_CALLS
            emucheck.STAB_CALLS = re.compile(emucheck.STAB_CALLS.pattern + '|' + '|'.join(re.escape(slot(vt, k)) for vt, k in (
                (WRBVT, 9), (WRBVT, 14), (WRBVT, 15), (WRAVT, 14), (SMSGVT, 14), (WRBVT, 13), (WRBVT, 0))) + '|msvcr71.dll!strcpy$|StabSaveSetUsesTmp|StabRecoverSaveSet|StabCommitSaveSet|StabDiscardSaveSet|StabMpPoll')
    else:
        for k in (14, 5, 0):
            emucheck.INTRINSICS.pop(slot(WRBVT, k), None)
        emucheck.INTRINSICS.pop(SIDNET_CTOR, None)
        emucheck.SILENT.discard(SIDNET_CTOR)
        if hasattr(_loadc_calls, 'saved'):
            emucheck.STAB_CALLS = _loadc_calls.saved
            del _loadc_calls.saved


def _loadc(tmp=0, closed=0, b_saveas=1, a_saveas=1, a_state=0, commit=1):
    """CPageModeC::Load(arg): GetC (page slot 2) 1; arg SPATHS (m_pPath, m_pFile); the master chain (QueryMaster: GetMode,
    slot 31, 0; CreateWriterB, 20, WRB; CreateWriterA, 19, WRA); writer B: IsClosed (9) `closed`, GetName (13) LNAME,
    SaveAs (11) `b_saveas`, StabState / Open counted (_loadc_calls); writer A: SaveAs `a_saveas`, StabState `a_state`;
    the page's GetConverter (23) CONV (ConvertFile 0: copied); the default ID manager LIDM (GetNumWorlds, slot 3, 0: no
    world to save) and messenger SMSG; the save set: StabSaveSetUsesTmp `tmp`, Recover 1, Commit `commit`."""
    ov, rets = _master_chain(True)
    ov.update({LIDM: P(LIDMVT), SMSG: P(SMSGVT), WRA: P(WRAVT), WRB: P(WRBVT), CONV: P(CONVVT), LCNT: bytes(8),
               LNAME: b'data/save.tmp\0', SPATHS: P(SPATHS + 8) + P(SPATHS + 0x20) + b'data/SaveGames\0'.ljust(0x18, b'\0') + b'Patrol01\0'})
    for vt in (LIDMVT, SMSGVT, WRAVT, WRBVT, CONVVT):
        ov.update(fake_vtable(vt, 30))
    rets.update({slot(PGVT, 2): 1, slot(PGVT, 23): CONV, slot(MSTVT, 31): 0, slot(MSTVT, 20): WRB, slot(MSTVT, 19): WRA,
                 GETIDM: LIDM, GETMSGR: SMSG, slot(LIDMVT, 3): 0, slot(WRBVT, 9): closed, slot(WRBVT, 13): LNAME,
                 slot(WRBVT, 11): b_saveas, slot(WRBVT, 5): 1, slot(WRBVT, 14): 0, slot(WRAVT, 11): a_saveas, slot(WRAVT, 14): a_state, slot(CONVVT, 2): 0,
                 SAVETMP: tmp, RECOVER: 1, COMMIT: commit, DISCARD: 1})
    return regs(ecx=obj(0)), args(SPATHS), ov, rets


def _ret(r):
    return r['regs']['eax'] & 0xff


def _loadc_trigger(pair, f):
    out = []

    def one(what, kw, check, **calls):
        nonlocal out
        _loadc_calls(False)
        _loadc_calls(True, **calls)
        rg, a, ov, rets = _loadc(**kw)
        out += with_rets(rets, lambda: a_trigger([(what, rg, a, ov, check)])(pair, f))

    def fmt_has(r, idx, text):
        """the sprintf calls' format strings (ours: read from our image) contain `text`"""
        sp = _called(r, 'msvcr71.dll!sprintf')
        if len(sp) <= idx:
            return False
        va = sp[idx]['args'][1]
        b = pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + 0x20]
        return text in b.split(b'\0')[0]

    one('A2-MP-02: writer C\'s running log closed (IsClosed): the save is refused before any SaveAs (1.4b copies '
        'the stopped log)', dict(closed=1),
        lambda rn, ro: returned(rn) and _ret(rn) == 0 and not _called(rn, slot(WRBVT, 11)) and _called(ro, slot(WRBVT, 11)))
    one('A2-MP-02: the running log lost data before the save (StabState 2 at the first check): refused before any '
        'SaveAs', dict(), lambda rn, ro: returned(rn) and _ret(rn) == 0 and not _called(rn, slot(WRBVT, 11)),
        state_thr=1, state_val=2)
    one('A2-MP-02: the .isf lost a chunk (StabState 2 after the worlds\' Update): Load answers false and the save set '
        'is discarded, not committed (1.4b answers true for the broken .isf)', dict(tmp=1),
        lambda rn, ro: returned(rn) and _ret(rn) == 0 and _called(rn, DISCARD) and not _called(rn, COMMIT) and
        _ret(ro) == 1, state_thr=3, state_val=2)
    one('MP-04: the save set written as temporaries (the .sav name formatted with the .sh3tmp suffix) and committed: '
        'a failed commit answers false and discards the temporaries (1.4b writes in place and answers true)',
        dict(tmp=1, commit=0),
        lambda rn, ro: returned(rn) and _ret(rn) == 0 and fmt_has(rn, 0, b'.sh3tmp') and len(_called(rn, COMMIT)) == 1
        and len(_called(rn, DISCARD)) == 1 and _ret(ro) == 1)
    one('MP-04: a temporary set that commits: true, the commit made once, nothing discarded', dict(tmp=1),
        lambda rn, ro: returned(rn) and _ret(rn) == 1 and len(_called(rn, COMMIT)) == 1 and not _called(rn, DISCARD))
    one('MP-05 / A2-MP-07: writer B\'s SaveAs fails after its file was closed (StabState 1 on the fail path): the '
        'running log is reopened (Open of the name taken before, append) (1.4b leaves the mission without its log)',
        dict(tmp=1, b_saveas=0),
        lambda rn, ro: returned(rn) and _ret(rn) == 0 and len(_called(rn, slot(WRBVT, 5))) == 1 and
        _called(rn, slot(WRBVT, 5))[0]['args'][1:3] == [0, 1] and _called(rn, DISCARD) and
        not _called(ro, slot(WRBVT, 5)), state_thr=2, state_val=1)
    one('MP-05: the .isf cannot be opened (writer B\'s first Open fails, StabState 1 then): the running log is '
        'reopened with the name and time it had (1.4b ends the recording there)', dict(),
        lambda rn, ro: returned(rn) and _ret(rn) == 0 and len(_called(rn, slot(WRBVT, 5))) == 2 and
        len(_called(rn, slot(WRBVT, 7))) == 1 and len(_called(ro, slot(WRBVT, 5))) == 1,     # (Open the intrinsic: no args recorded)
        state_thr=3, state_val=1, open_thr=2)
    one('A2-MP-06: writer A without a file (StabState 1) fails its .rsf SaveAs: not an error, the save goes on to the '
        '.psc (ConvertFile) (1.4b, whose SaveAs never refuses, sees the stub\'s failure as an error here)',
        dict(a_saveas=0, a_state=1),
        lambda rn, ro: returned(rn) and _called(rn, slot(CONVVT, 2)) and not _called(ro, slot(CONVVT, 2)))
    _loadc_calls(False)
    return out


# our slot reads: writer B's IsClosed (9), GetName (13), StabState (14), StabCapture (15), GetTime (0); writer A's
# StabState; the messenger's GetStat (14)
LOADC_OWN = [(WRBVT + 4 * k, WRBVT + 4 * k + 4) for k in (0, 9, 13, 14, 15)] + [(WRAVT + 0x38, WRAVT + 0x3c),
                                                                                (SMSGVT + 0x38, SMSGVT + 0x3c)]


def _loadc_own(pair):
    """+ the original's IAT slot of SIDNet's constructor (read by the original only: ours inlines it) and the
    name writer B's GetName answers (A2-MP-07 copies it once more before the first SaveAs)."""
    if len(LOADC_OWN) > 7:
        return
    iat = pair.orig.pe.iat
    for a, n in (iat.items() if hasattr(iat, 'items') else ()):
        if '??0SIDNet@MsgNet@@QAE@XZ' in str(n):
            LOADC_OWN.append((a, a + 4))
    LOADC_OWN.append((LNAME, LNAME + 0x10))


LOADC_POPS = {**PG_POPS, WRBVT + 0x800 + 16 * 5: 12, WRBVT + 0x800 + 16 * 7: 4, WRBVT + 0x800 + 16 * 8: 4,
              WRBVT + 0x800 + 16 * 11: 4, WRBVT + 0x800 + 16 * 15: 4, WRAVT + 0x800 + 16 * 11: 4,
              SMSGVT + 0x800 + 16 * 14: 4, CONVVT + 0x800 + 16 * 2: 8}

CASES += [
    {'name': 'CPageModeC::Load', 'image': 'multiplayer', 'ova': 0x1000fc40, 'sym': '?Load@CPageModeC@@QAE_NH@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['MP-04', 'MP-05', 'A2-MP-02', 'A2-MP-06', 'A2-MP-07'], 'entry': 'MP-04',
     'follow': QUERY_FOLLOW, 'pops': LOADC_POPS, 'own_reads': LOADC_OWN,
     'off': lambda pair: (_setsaveload_empty(pair, 0x1000fc40, '?Load@CPageModeC@@QAE_NH@Z'), _loadc_calls(True),
                          _loadc_own(pair)) and [_loadc(), _loadc(b_saveas=0), _loadc(a_saveas=0)],
     'trigger': _loadc_trigger,
     'partial': 'the writers, the converter, the ID manager and the save-set helpers are stubs answering each check\'s '
                'value (no world to save: the InstantSave walk is not run); writer B\'s GetName / GetTime and strcpy '
                'are not compared (A2-MP-07 takes them once more before the first SaveAs)',
     'fix_spec': 'trigger: each writer / save-set failure refuses, reopens or discards as the fix says'},
]


def _setsaveload_empty(pair, ova, sym):
    """Load's out path passes the literal "" to SetSaveLoadPath and SetSaveLoadFile (no characters: emucheck's
    literal matching needs 2): on each side the NUL-byte literal pushed twice in a row, each push followed by a call
    through an import (push lit; call [iat]; push lit; call [iat]), entered in the translator."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    found = []
    for side, va in ((pair.orig, ova), (pair.new, pair.new.by_name[sym])):
        b = side.image_bytes[va - side.lo:va - side.lo + 0x1000]
        ins = list(md.disasm(b, va))
        for i in range(len(ins) - 3):
            a, c, a2, c2 = ins[i:i + 4]
            if (a.mnemonic == a2.mnemonic == 'push' and a.op_str == a2.op_str and a.op_str.startswith('0x') and
                    c.mnemonic == c2.mnemonic == 'call' and c.op_str.startswith('dword ptr [0x') and
                    c2.op_str.startswith('dword ptr [0x')):
                v = int(a.op_str, 16)
                if side.in_image(v) and side.pe.read(v, 1) == b'\0':
                    found.append(v)
                    break
    if len(found) == 2:
        pair.t.__dict__.setdefault('_lits', {})[found[0]] = found[1]
    return found
