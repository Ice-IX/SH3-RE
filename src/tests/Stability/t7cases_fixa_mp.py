r"""t7cases_fixa_mp.py: emulator cases (run_t7_fixa.py) of round 2's slice "fix_a", part MP (Multiplayer.act,
MessageNet.dll, the game-service library): the category A fixes whose check sits inside one function, run as
run_t7.py's shape (off = 1.4b, Enabled=1 normal = 1.4b, the FIX_STATUS trigger: no fault and the fallback).
Object layouts are those of our headers (named in each helper); the off check verifies them against 1.4b.
"""
import struct

from t7emu import obj, wint, written
from t7cases import P, regs, a_trigger, a_normal, returned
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
