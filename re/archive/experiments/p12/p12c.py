"""p12c.py [FUNC-ADDR...]: package P12's emucheck sets for the session page's DIFF functions (Multiplayer.act;
docs/dll-rebuild/P12.md): CPageNetSession::PollJoining, PollConnecting and CPageBase::StartGame.  A hand-made world:
sRuntimeClass::GetRuntimeClass("Multiplayer.Master") -> runtime class (slot 5 CreateInstance) -> instance (slot 3
Message) -> the master interface (Pages.h IMasterView) -> the remote / LAN lobby, the connection, the replay
writer, the converter; every vftable hand-made with the real pops.  One factor at a time around a passing base.
P12_RECORD=1 records."""
import sys
import p12lib as L
from p12lib import d, w, b, cstr, mem, obj, vt, SLOT

LOG = L.P12_OUT + '/cov/p12c.jsonl'
ONLY = set(a.lower() for a in sys.argv[1:])
T = 0x20000000
RC, INST, MST, REM, LOB, CONN, MSGR, WRT, CONV, LS, REC, ARG = (0x20100000 + 0x100000 * i for i in range(12))
VT_T, VT_RC, VT_INST, VT_M, VT_R, VT_L, VT_C, VT_MSGR, VT_W, VT_CV = (0x21000000 + 0x10000 * i for i in range(10))
PAGE_POPS = [4, 4, 0, 0, 8, 0, 4, 0, 4, 4, 0, 4, 8, 8, 0, 4, 0, 4, 0, 4, 0, 4, 0, 0, 4, 4, 0]
RC_POPS = [4, 0, 4, 12, 8, 12, 0, 12, 12]
INST_POPS = [4, 0, 4, 12, 8, 0, 0, 8, 8, 4, 0, 0, 0, 12]
M_POPS = [0, 4, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 4]
R_POPS = [0, 0, 0, 0, 0, 4, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
L_POPS = [0, 0, 0, 0, 0, 0, 4, 0, 0, 4, 0, 4]
C_POPS = [0, 0, 20, 0, 0, 0, 0, 0, 4, 8]
W_POPS = [0] * 11 + [4, 0, 0]
CV_POPS = [4, 8, 8]

GRC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'


def world(master=True, rc=True, inst=True):
    o = obj(T, [(0, d(VT_T))]) + vt(VT_T, PAGE_POPS)
    o += obj(RC, [(0, d(VT_RC))]) + vt(VT_RC, RC_POPS) + obj(INST, [(0, d(VT_INST))]) + vt(VT_INST, INST_POPS)
    o += obj(MST, [(0, d(VT_M))]) + vt(VT_M, M_POPS) + obj(REM, [(0, d(VT_R))]) + vt(VT_R, R_POPS)
    o += obj(LOB, [(0, d(VT_L))]) + vt(VT_L, L_POPS) + obj(CONN, [(0, d(VT_C))]) + vt(VT_C, C_POPS)
    o += obj(MSGR, [(0, d(VT_MSGR))]) + vt(VT_MSGR, [0] * 10 + [4] + [0] * 5) + obj(WRT, [(0, d(VT_W))]) + vt(VT_W, W_POPS)
    o += obj(CONV, [(0, d(VT_CV))]) + vt(VT_CV, CV_POPS)
    r = ['--ecx', 'k:%d' % T, '--ret-of', '%s=%d' % (GRC, RC if rc else 0),
         '--ret-of', 'indirect:0x%08x=%d' % (SLOT(VT_RC, 5), INST if inst else 0),
         '--ret-of', 'indirect:0x%08x=%d' % (SLOT(VT_INST, 3), MST if master else 0)]
    return r + o


def ret(vtab, slot, v):
    return ['--ret-of', 'indirect:0x%08x=%d' % (SLOT(vtab, slot), v & 0xffffffff)]


def want(a):
    return not ONLY or a in ONLY


# ---------------------------------------------------------------- 1000c900 CPageNetSession::PollJoining(int)
if want('1000c900'):
    rem = obj(REM, [(0x1be, cstr('user')), (0x3ec, cstr('pw')), (0x40c, w(18800)), (0x4f0, cstr('10.0.0.2')),
                    (0x571, cstr('1.2.3.4'))])
    base = dict(master=True, rem=REM, state=9, err=0x1390, init=1, cc=0, conn=0)
    vs = [base, dict(base, master=False), dict(base, rc=False), dict(base, inst=False), dict(base, rem=0),
          dict(base, state=7), dict(base, state=8),
          dict(base, init=0), dict(base, cc=-1), dict(base, conn=-1100), dict(base, conn=-1106),
          dict(base, conn=-1103), dict(base, conn=-1099), dict(base, conn=-1107), dict(base, conn=-5)]
    V = []
    for v in vs:
        V.append(['--args', 'i:0:50'] + world(v['master'], v.get('rc', True), v.get('inst', True)) + rem + ret(VT_M, 12, v['rem']) + ret(VT_R, 16, v['state']) +
                 ret(VT_R, 17, v['err']) + ret(VT_M, 7, v['cc']) + ret(VT_M, 16, 0x1234) + ret(VT_C, 2, v['conn']) +
                 ['--ret-of', '?InitNet@CPageBase@@QAE_NEE_N@Z=%d' % v['init'],
                  '--ret-of', 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ=%d' % MSGR,
                  '--ret-of', '?GetConnection@@YAHPAUsRuntimeInstance@@@Z=%d' % CONN])
    L.run_set(LOG, '1000c900', V, cases=2)

# ---------------------------------------------------------------- 1000d8f0 CPageNetSession::PollConnecting(int)
if want('1000d8f0'):
    RECS = [REC + 0x1000 * i for i in range(3)]

    def ls(n160, ver, sid):
        return obj(LS, [(0, d(sid)), (4, cstr('session', 0x31)), (0x35, cstr('host', 0x81)), (0xb6, cstr('1 2 3 $a$b$', 0x80)),
                        (0x136, cstr(ver, 0x22)), (0x158, d(18800)), (0x15c, d(7)), (0x160, d(n160)), (0x164, d(1)),
                        (0x168, d(3)), (0x16c, d(8))])
    base = dict(master=True, lob=LOB, ch=1, n=2, n160=0, ver='SH3PC1.4', sid=0x55, nsess=3, ids=(0x11, 0x55, 0x22),
                parse=1)
    vs = [base, dict(base, master=False), dict(base, rc=False), dict(base, inst=False), dict(base, lob=0),
          dict(base, ch=0), dict(base, n=0), dict(base, n160=1),
          dict(base, ver='SH3PC1.3'), dict(base, ver='SH3PC1.4x'), dict(base, sid=0x77), dict(base, nsess=0),
          dict(base, ids=(0x55, 0, 0)), dict(base, parse=0)]
    V = []
    for v in vs:
        sess = [(0x4010, d(v['nsess']))]
        for i in range(3):
            sess.append((0x10 + 4 * i, d(RECS[i] if v['ids'][i] else 0)))
        o = obj(T, sess)
        for i in range(3):
            o += obj(RECS[i], [(0x1a4, d(v['ids'][i]))])
        V.append(['--args', 'i:0:50'] + world(v['master'], v.get('rc', True), v.get('inst', True)) + o + ls(v['n160'], v['ver'], v['sid']) +
                 ret(VT_M, 3, v['lob']) + ret(VT_L, 10, v['ch']) + ret(VT_L, 8, v['n']) + ret(VT_L, 9, LS) +
                 ['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v.get('alloc', REC + 0x8000),
                  '--ret-of', '??0CPageRecord@@QAE@XZ=%d' % (REC + 0x8000),
                  '--ret-of', '?Parse@CPageRecord@@QAE_NXZ=%d' % v['parse']])
    L.run_set(LOG, '1000d8f0', V, cases=2)

# ---------------------------------------------------------------- 1000c2a0 CPageBase::StartGame(int)
if want('1000c2a0'):
    args = obj(ARG, [(0, d(ARG + 0x100)), (4, d(ARG + 0x200)), (0x100, cstr('save\\dir')), (0x200, cstr('game1'))])
    base = dict(master=True, mode=1, rdr=WRT, save=1, conv=0, n=2, fo=ARG + 0x800, fw=1)
    vs = [base, dict(base, master=False), dict(base, mode=0), dict(base, mode=2), dict(base, rdr=0),
          dict(base, save=0), dict(base, conv=1), dict(base, n=0), dict(base, n=12), dict(base, fo=0),
          dict(base, fw=0), dict(base, mode=0, n=3), dict(base, rc=False), dict(base, inst=False),
          dict(base, conv='third')]
    CNT = 0x2f800000
    # ConvertFile stand-in: the first two calls succeed (0), the third (player 1's file) fails (1)
    conv3 = 'ff05' + d(CNT) + '833d' + d(CNT) + '03' + '7208' + 'b801000000' + 'c20800' + '31c0c20800'
    V = []
    for v in vs:
        cv = (['--code', 'indirect:0x%08x=%s' % (SLOT(VT_CV, 2), conv3)] + mem(CNT, d(0)) if v['conv'] == 'third'
              else ret(VT_CV, 2, v['conv']))
        V.append(['--args', 'k:%d' % ARG] + world(v['master'], v.get('rc', True), v.get('inst', True)) + args +
                 ret(VT_M, 31, v['mode']) +
                 ret(VT_M, 20, v['rdr']) + ret(VT_M, 19, WRT) + ret(VT_W, 11, v['save']) + ret(VT_T, 23, CONV) +
                 cv + ret(VT_T, 22, T) + ret(VT_T, 11, v['n']) +
                 ['--ret-of', 'imp:filemanager.dll!?GetDataPath@@YAPADXZ=%d' % (ARG + 0x300),
                  '--ret-of', 'imp:msvcr71.dll!fopen=%d' % v['fo'], '--ret-of', 'imp:msvcr71.dll!fwrite=%d' % v['fw']] +
                 mem(ARG + 0x300, cstr('data')) + L.EMPTY_STR())
    L.run_set(LOG, '1000c2a0', V, cases=2)

sys.exit(L.finish(__file__))
