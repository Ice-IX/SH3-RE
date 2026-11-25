"""p12emu.py emucheck-args... : re/tools/emucheck.py for package P12 (Multiplayer.act; copied from
re/experiments/p2/p2emu.py) with two harness additions:
  * FUNC may be ORIGVA=NEW[#SYMBOL] (NEW: our address or map symbol), for originals the sh3match report binds
    to the wrong compiled function;
  * the callee pops of the WS2_32 imports.  The Platform SDK's WS2_32.Lib has no decorated `_name@N` members
    (the DLL exports by ordinal), so emucheck.import_pop takes the undecorated names for cdecl (pop 0, args
    "unknown"): every stdcall socket call then leaves esp 4*n bytes low and both sides run on with a shifted
    frame (a false result either way; reported to the coordinator, emucheck is frozen).  The pops below are
    winsock2.h's prototypes (WSAAPI = __stdcall), written into emucheck.IMPORT_POP before the run."""
import os, re, sys
sys.path.insert(0, 'E:/SH3/re/tools')
import emucheck

WS2_POPS = {'accept': 12, 'bind': 12, 'closesocket': 4, 'connect': 12, 'gethostbyname': 4, 'gethostname': 8,
            'getpeername': 12, 'getsockname': 12, 'getsockopt': 20, 'htonl': 4, 'htons': 4, 'inet_addr': 4,
            'inet_ntoa': 4, 'ioctlsocket': 12, 'listen': 8, 'ntohl': 4, 'ntohs': 4, 'recv': 16, 'recvfrom': 24,
            'select': 20, 'send': 16, 'sendto': 24, 'setsockopt': 20, 'shutdown': 8, 'socket': 12,
            'WSAStartup': 8, 'WSACleanup': 0, 'WSAGetLastError': 0, 'WSAIoctl': 36, '__WSAFDIsSet': 8}
for _n, _p in WS2_POPS.items():
    emucheck.IMPORT_POP['ws2_32.dll!' + _n] = _p
    emucheck.IMPORT_POP['WS2_32.dll!' + _n] = _p

# MSVCP71's basic_string<char> members the lobby calls through their imports (thiscall: the callee pops its
# arguments; our build has no MSVCP71 to read them from): pops from the decorated signatures
_STR = '?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@'
MSVCP_POPS = {'??1%sQAE@XZ' % _STR: 0, '??0%sQAE@ABV01@@Z' % _STR: 4, '?c_str@%sQBEPBDXZ' % _STR: 0,
              '??0%sQAE@PBD@Z' % _STR: 4, '?replace@%sQAEAAV12@IIPBD@Z' % _STR: 12,
              '?find@%sQBEIPBDI@Z' % _STR: 8, '??4%sQAEAAV01@PBD@Z' % _STR: 4, '??0%sQAE@XZ' % _STR: 0}
for _n, _p in MSVCP_POPS.items():
    emucheck.IMPORT_POP['msvcp71.dll!' + _n] = _p
    emucheck.IMPORT_POP['MSVCP71.dll!' + _n] = _p

_orig_find = emucheck.find_function


def find_function(func, orig, new, image):
    m = re.fullmatch(r'(?:0x)?([0-9a-fA-F]{8})=([^#]+)(?:#(.+))?', func)
    if not m:
        return _orig_find(func, orig, new, image)
    ova = int(m.group(1), 16)
    n = m.group(2)
    nva = int(n, 16) if re.fullmatch(r'(0x)?[0-9a-fA-F]{8}', n) else new.by_name[n]
    sym = m.group(3) or (n if not re.fullmatch(r'(0x)?[0-9a-fA-F]{8}', n) else None)
    status = None
    import progress
    for p, rep in progress.select_reports(image):
        for f in rep['functions']:
            if int(f['address'], 16) == ova:
                status = f.get('status')
                sym = sym or f.get('symbol')
    return ova, nva, sym, status


emucheck.find_function = find_function
sys.exit(emucheck.main(sys.argv[1:]))
