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
    """SPlayerId::Serialize(s): m_nId +0, m_nSlot +2, m_Name[0x11] +3, m_nPing +0x14, m_n18 +0x18, m_bMaster +0x1C;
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
        extra[ova] = pair.new.by_name[sym]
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
