"""p12d.py [FUNC-ADDR...]: package P12's emucheck sets for CLobbyRemote::Download and the CLobbyRemote constructor
(Multiplayer.act; docs/dll-rebuild/P12.md).  WinINet / CRT / MSVCP71 / FileManager imports stubbed (pops: p12emu.py);
InternetReadFile is a stand-in that delivers 0x10 bytes once and then 0 (a counter in fixed memory).
P12_RECORD=1 records."""
import sys
import p12lib as L
from p12lib import d, w, b, cstr, mem, obj, vt, SLOT

LOG = L.P12_OUT + '/cov/p12d.jsonl'
ONLY = set(a.lower() for a in sys.argv[1:])
T = 0x20000000
URL = 0x20100000
CNT = 0x20200000
STR = 0x20300000


def want(a):
    return not ONLY or a in ONLY


def readfile(ok):
    # inc dword [CNT]; mov eax,[esp+16]; cmp dword [CNT],1; jne +8; mov dword [eax],0x10; jmp +6; mov dword [eax],0
    # mov eax, ok; ret 16
    return ('ff05' + d(CNT) + '8b442410' + '833d' + d(CNT) + '01' + '7508' + 'c70010000000' + 'eb06' + 'c70000000000' +
            'b8' + d(ok) + 'c21000')


# ---------------------------------------------------------------- 10005460 CLobbyRemote::Download(char *)
if want('10005460'):
    base = dict(url=URL, io=0x30000001, iou=0x30000002, rf=1)
    vs = [base, dict(base, url=0), dict(base, io=0), dict(base, iou=0), dict(base, rf=0)]
    V = []
    for v in vs:
        V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d' % v['url'], '--ret-of', 'imp:wininet.dll!InternetOpenA=%d' % v['io'],
                  '--ret-of', 'imp:wininet.dll!InternetOpenUrlA=%d' % v['iou'],
                  '--code', 'imp:wininet.dll!InternetReadFile=' + readfile(v['rf']),
                  '--ret-of', 'imp:filemanager.dll!?GetDataPath@@YAPADXZ=%d' % (STR + 0x100),
                  '--ret-of', 'imp:msvcr71.dll!fopen=%d' % 0x30000003] +
                 mem(URL, cstr('http://x/y')) + mem(CNT, d(0)) + mem(STR + 0x100, cstr('data')) + L.EMPTY_STR())
    L.run_set(LOG, '10005460', V, cases=2)

# ---------------------------------------------------------------- 10006510 CLobbyRemote::CLobbyRemote(char *)
if want('10006510'):
    S_ = '?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@'
    base = dict(ini=URL, f1=10, f2=20, sock=7, ioc=0)
    vs = [base, dict(base, ini=0), dict(base, f1=-1), dict(base, f2=-1), dict(base, sock=-1), dict(base, ioc=-1)]
    V = []
    for v in vs:
        # find: first call -> f1, second -> f2 (a stand-in with a call counter)
        find = ('ff05' + d(CNT) + '833d' + d(CNT) + '01' + '7507' + 'b8' + d(v['f1']) + 'eb05' + 'b8' + d(v['f2']) +
                'c20800')
        V.append(['--ecx', 'k:%d' % T, '--args', 'k:%d' % v['ini'],
                  '--code', 'imp:msvcp71.dll!?find@%sQBEIPBDI@Z=%s' % (S_, find),
                  '--ret-of', 'imp:ws2_32.dll!socket=%d' % (v['sock'] & 0xffffffff),
                  '--ret-of', 'imp:ws2_32.dll!ioctlsocket=%d' % (v['ioc'] & 0xffffffff),
                  '--ret-of', 'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z=18800',
                  '--ret-of', 'imp:msvcp71.dll!?c_str@%sQBEPBDXZ=%d' % (S_, STR)] + mem(URL, cstr('cfg.ini')) + L.EMPTY_STR() +
                 # the vftables (MATCH functions name them) and the SDK base constructor (our stand-in)
                 ['--pair-statics', '--name', '??0CGSLobbyRemote@@QAE@XZ=10012440,%08x' % L.mapaddr('??0CGSLobbyRemote@@QAE@XZ')] +
                 mem(CNT, d(0)))
    L.run_set(LOG, '10006510', V, cases=2)

sys.exit(L.finish(__file__))
