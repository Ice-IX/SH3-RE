"""p12b.py [FUNC-ADDR...]: package P12's emucheck sets for CFileMessage::Serialize, CReplayWriter::Open and
CReplayWriter::SendNetChunk (Multiplayer.act; docs/dll-rebuild/P12.md).  The stream helpers SerializeByte /
SerializeShort run for real (--follow: our Serialize relies on SerializeByte keeping ecx, a same-TU fact cl uses);
Close (vftable slot 6) through a hand-made vftable.  P12_RECORD=1 records."""
import sys
import p12lib as L
from p12lib import d, w, b, cstr, mem, obj, vt, SLOT

LOG = L.P12_OUT + '/cov/p12b.jsonl'
ONLY = set(a.lower() for a in sys.argv[1:])
T = 0x20000000
S = 0x20100000          # the stream
BUF = 0x20200000        # its buffer
DATA = 0x20300000


def want(a):
    return not ONLY or a in ONLY


# ---------------------------------------------------------------- 10003f50 CFileMessage::Serialize(CMsgStream *)
if want('10003f50'):
    FOLLOW = ['--follow', '?SerializeByte@CMPStream@@QAE_NPAE@Z', '--follow', '?SerializeShort@CMPStream@@QAE_NPAF@Z']
    V = []
    cases = []
    for st in (0, 1, 3, 4):
        for wr in (0, 1):
            cases.append((st, wr, 100, 50, 0x400, DATA))
    cases += [(1, 1, 100, 50, 0x400, 0)]
    for wr in (0, 1):
        for size, sent, room, data in ((100, 50, 0x400, DATA), (100, 50, 0x20, DATA), (100, 100, 0x400, DATA),
                                       (100, 120, 0x400, DATA), (100, 50, 0x34, DATA), (0, 0, 0x400, DATA)):
            cases.append((2, wr, size, sent, room, data))
    for st, wr, size, sent, room, data in cases:
        pos = 0x10
        # reading: the buffer holds the status byte and a big-endian chunk length
        buf = '00' * pos + b(st) + '0030' + '41' * 0x40
        o = obj(S, [(4, d(BUF)), (8, d(pos + room + 2)), (0xc, d(pos)), (0x10, b(wr)), (0x18, b(0))]) + \
            mem(BUF, buf) + obj(T, [(0x1d, b(0xff)), (0x24, b(st)), (0x25, b(1)), (0x28, d(size)), (0x2c, d(sent)),
                                    (0x634, d(data))])
        V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d' % S] + FOLLOW + o)
    L.run_set(LOG, '10003f50', V, cases=2)

# ---------------------------------------------------------------- 1000bb20 CReplayWriter::Open(char *, int, bool)
if want('1000bb20'):
    VT = 0x20400000
    NAME = 0x20500000
    SER_ERR = '8b442404c6401801c20400'      # SReplayFileHead::Serialize stand-in: stream error
    SER_OK = 'c20400'
    V = []
    for app in (0, 1):
        for ser, fo, fw in ((SER_OK, DATA, 1), (SER_ERR, DATA, 1), (SER_OK, 0, 1), (SER_OK, DATA, 0)):
            if app and ser == SER_ERR:
                continue
            V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d,i:0:100,k:%d' % (NAME, app),
                      '--code', '?Serialize@SReplayFileHead@@QAEXPAVCMPStream@@@Z=' + ser,
                      '--ret-of', 'imp:msvcr71.dll!fopen=%d' % fo, '--ret-of', 'imp:msvcr71.dll!fwrite=%d' % fw,
                      '--deref', '44'] + obj(T, [(0, d(VT))]) + vt(VT, [4, 16, 12, 4, 4, 12, 0, 4]) +
                     mem(NAME, cstr('save\\a.rep')))
    L.run_set(LOG, '1000bb20', V, cases=2)

# ---------------------------------------------------------------- 1000bc20 CReplayWriter::SendNetChunk(...)
if want('1000bc20'):
    IDM = 0x20600000
    VT = 0x20610000
    SER_ERR = '8b442404c6401801c20400'
    SER_OK = 'c20400'
    V = []
    for closed, f, mach, ser, fw in ((1, DATA, 3, SER_OK, 1), (0, 0, 3, SER_OK, 1), (0, DATA, 3, SER_OK, 1),
                                     (0, DATA, 0xff, SER_OK, 1), (0, DATA, 3, SER_ERR, 1), (0, DATA, 3, SER_OK, 0)):
        V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d,i:1:200,i:0:1,k:%d' % (DATA + 0x100, mach),
                  '--code', '?Serialize@SChunkData@@QAEXPAVCMPStream@@@Z=' + ser,
                  '--ret-of', 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ=%d' % IDM,
                  '--ret-of', 'indirect:0x%08x=7' % SLOT(VT, 16),
                  '--ret-of', 'imp:msvcr71.dll!fwrite=%d' % fw, '--deref', '16'] +
                 obj(T, [(4, f32hex) for f32hex in []] + [(4, L.f32(12.5)), (8, L.f32(2.25)), (0xc, d(f)),
                                                         (0x8134, b(closed))]) +
                 obj(IDM, [(0, d(VT))]) + vt(VT, [0] * 20))
    L.run_set(LOG, '1000bc20', V, cases=2)

sys.exit(L.finish(__file__))
