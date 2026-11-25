"""p12a.py [FUNC-ADDR...]: package P12's emucheck sets for the small Multiplayer.act DIFF functions (docs/dll-rebuild/
P12.md): CMPStream::WriteString, GSParseSection, CGSAddress::GetLocalIp, CGameClient::Send, CGameServer::ReadPlayers,
CGSLinkService::Dispatch, CLobby::Init.  Every flag / branch input takes both values (one factor at a time around a
base); objects the code calls through get hand-made vftables with the real pops (p12lib.vt).  P12_RECORD=1 records."""
import sys
import p12lib as L
from p12lib import d, w, b, cstr, mem, obj, vt, SLOT

LOG = L.P12_OUT + '/cov/p12a.jsonl'
ONLY = set(a.lower() for a in sys.argv[1:])
T = 0x20000000          # this
A = 0x20100000          # argument objects
B = 0x20200000


def want(a):
    return not ONLY or a in ONLY


# ---------------------------------------------------------------- 100036c0 CMPStream::WriteString(char *)
if want('100036c0'):
    V = []
    for err in (0, 1):
        for n in (0, 5, 255, 256):
            for pos, size in ((10, 0x400), (10, 11), (11, 11)):
                if err and (n, pos) != (5, 10):
                    continue
                V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d' % A] +
                         obj(T, [(4, d(B)), (8, d(size)), (0xc, d(pos)), (0x10, b(1)), (0x18, b(err))]) +
                         mem(A, cstr('x' * n)))
    L.run_set(LOG, '100036c0', V, cases=3)

# ---------------------------------------------------------------- 100103b0 GSParseSection(line, name)
if want('100103b0'):
    V = []
    for s in ('[abc]', '  \t [Servers]x', 'abc', '[]', '', '\t[abc', ' x[a]', '[a b]', '[[x]]', '[', ' \t['):
        V.append(['--args', 'k:%d,k:%d' % (A, B)] + mem(A, cstr(s)) + mem(B, '55' * 16))
    L.run_set(LOG, '100103b0', V, cases=2)

# ---------------------------------------------------------------- 1003e920 CGSAddress::GetLocalIp()
if want('1003e920'):
    HOST = 0x20300000       # hostent: +0xc h_addr_list -> [ptr] -> ip
    hostent = obj(HOST, [(0xc, d(HOST + 0x40)), (0x40, d(HOST + 0x80)), (0x80, d(0x0a000001))])

    def gethostname(rc, first):
        # mov eax,[esp+4]; mov byte [eax], first; mov eax, rc; ret 8
        return '8b442404c600%02xb8%sc20800' % (first, d(rc))
    V = []
    for rc, first, ia, hb in ((1, 0x61, 0, HOST), (0, 0, 0, HOST), (0, 0x61, 0x0100007f, HOST),
                              (0, 0x61, -1, HOST), (0, 0x61, -1, 0)):
        V.append(['--code', 'imp:ws2_32.dll!gethostname=' + gethostname(rc, first),
                  '--ret-of', 'imp:ws2_32.dll!inet_addr=%d' % (ia & 0xffffffff),
                  '--ret-of', 'imp:ws2_32.dll!gethostbyname=%d' % hb] + hostent)
    L.run_set(LOG, '1003e920', V, cases=2)

# ---------------------------------------------------------------- 10035780 CGameClient::Send(CStaticMessage *)
if want('10035780'):
    V = []
    for rel in (0, 1):
        for wm, sent in ((-1, 0), (0, 0), (40, 40), (40, 39)):
            V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d' % A,
                      '--ret-of', '?WriteMsg@CStaticMessage@@QAEHPADH_NPAVCSimpleCrypt@@@Z=%d' % (wm & 0xffffffff),
                      '--ret-of', '?Send@CGSSocket@@QAEHPADH@Z=%d' % sent] + obj(A, [(0xb, b(rel))]))
    L.run_set(LOG, '10035780', V, cases=2)

# ---------------------------------------------------------------- 1003ba80 CGameServer::ReadPlayers()
if want('1003ba80'):
    P1, P2 = A, A + 0x1000
    V = []
    for count, players, act, rd, poll in ((0, (P1,), 1, 1, 1), (2, (0, P2), 1, 1, 1), (2, (P1, P2), 0, 1, 1),
                                         (2, (P1, P2), 1, 0, 1), (2, (P1, P2), 1, 1, 0), (2, (P1, P2), 1, 1, 2),
                                         (2, (P1, P2), 1, 1, 3), (2, (P1, P2), 1, 1, 4), (3, (P1, 0, P2), 1, 1, 1)):
        o = obj(T, [(0x1858, d(count))] + [(0x185c + 4 * i, d(p)) for i, p in enumerate(players)])
        for p in (P1, P2):
            o += obj(p, [(0xb4, d(act)), (0x40, d(p + 0x200)), (0xbe, cstr('player'))])
        V.append(['--ecx', 'k:%d' % T, '--ret-of', '?IsReadable@CGSSelect@@QAE_NPAVCGSSocket@@@Z=%d' % rd,
                  '--ret-of', '?Poll@ServerPlayer@@QAEHXZ=%d' % poll,
                  '--ret-of', '?DropPlayer@CGameServer@@QAE_NPAVServerPlayer@@@Z=1'] + o)
    L.run_set(LOG, '1003ba80', V, cases=2)

# ---------------------------------------------------------------- 100448a0 CGSLinkService::Dispatch()
if want('100448a0'):
    VT_H = 0x20400000          # the handler at +0x2288 (slot 1: no arguments)
    VT_C = 0x20410000          # the callback at +0x2284 (slot 0: (this, msg), slot 2: (this))
    CB = 0x20500000
    # SByteFifo::Read stand-in: empties the fifo (count +0xc = 0) and returns true; GetCount / GetBuffer run
    READ = 'c7410c00000000b001c20800'
    READ_FAIL = '32c0c20800'
    V = []
    for conn, run, cnt, rm, rd, typ, cb in ((0, 1, 5, 5, 1, 1, CB), (1, 0, 5, 5, 1, 1, CB), (1, 1, 0, 5, 1, 1, CB),
                                            (1, 1, -1, 5, 1, 1, CB), (1, 1, -1, 5, 1, 1, 0), (1, 1, 5, -1, 1, 1, CB),
                                            (1, 1, 5, 0, 1, 1, CB), (1, 1, 5, 5, 0, 1, CB), (1, 1, 5, 5, 1, 1, CB),
                                            (1, 1, 5, 5, 1, 2, CB), (1, 1, 5, 5, 1, 2, 0)):
        o = obj(T, [(0x21, b(conn)), (0x24, b(run)), (0x1028, d(VT_H + 0x800)), (0x102c, d(B)),
                    (0x1034, d(cnt & 0xffffffff)), (0x1074 + 6, w(typ)), (0x2284, d(cb)), (0x2288, d(VT_H))])
        o += vt(VT_H, [0, 0, 0, 0]) + vt(VT_C, [8, 0, 4, 0]) + obj(CB, [(0, d(VT_C))])
        V.append(['--ecx', 'k:%d' % T, '--follow', '?GetCount@SByteFifo@@QAEHXZ',
                  '--code', '?Read@SByteFifo@@QAE_NPADH@Z=' + (READ if rd else READ_FAIL),
                  '--ret-of', '?ReadMsg@CGSLinkMsg@@QAEHPADHPAVCSimpleCrypt@@@Z=%d' % (rm & 0xffffffff),
                  '--ret-of', '?Disconnect@CGSLinkService@@QAEFXZ=0'] + o)
    L.run_set(LOG, '100448a0', V, cases=2)

# ---------------------------------------------------------------- 10007a60 CLobby::Init(char *)
if want('10007a60'):
    VT_T = 0x20400000          # CLobby's own vftable: slot 2 = Close (no arguments)
    LOB = 0x20500000           # the library lobby at this+8: vptr, vbptr (+4) -> virtual base at +0x14
    VT_P = 0x20410000          # primary: 0 SetCallback(cb) 1 Start() 4 Refresh(int)
    VT_V = 0x20420000          # virtual base: 0 Configure(settings) 1 Open()
    VB = 0x20430000
    o = obj(T, [(0, d(VT_T)), (8, d(LOB))]) + vt(VT_T, [4, 0, 0, 0]) + vt(VT_P, [4, 0, 0, 0, 4]) + \
        vt(VT_V, [4, 0]) + obj(LOB, [(0, d(VT_P)), (4, d(VB)), (0x14, d(VT_V))]) + obj(VB, [(0, d(0)), (4, d(0x10))])
    steps = [SLOT(VT_V, 0), SLOT(VT_P, 0), SLOT(VT_V, 1), SLOT(VT_P, 1), SLOT(VT_P, 4)]
    V = []
    for addr in (0, A):
        for cr in (-5, 0):
            for fail in ([None] + steps if cr == 0 else [None]):
                ro = []
                for s in steps:
                    ro += ['--ret-of', 'indirect:0x%08x=%d' % (s, 0xffffff9c if s == fail else 0)]
                lib = '?CreateGameLobbyRemote@@YAFPAPAVIGSLobby@@@Z' if addr else '?CreateGameLobbyLan@@YAFPAPAVIGSLobby@@@Z'
                V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d' % addr, '--ret-of', '%s=%d' % (lib, cr & 0xffffffff)]
                         + ro + o + mem(A, cstr('10.0.0.1')) + L.EMPTY_STR())
    L.run_set(LOG, '10007a60', V, cases=2)

sys.exit(L.finish(__file__))
