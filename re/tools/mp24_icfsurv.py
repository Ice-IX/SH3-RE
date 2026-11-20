"""mp24_icfsurv.py MAP [LO HI]: annotated Multiplayer functions whose ICF survivor sits in another object than in the original (twenty-fourth pass)."""
import glob, json, os, re, sys, bisect
mp = sys.argv[1]
addr, objof, owners = {}, {}, {}
for line in open(mp, errors='replace'):
    m = re.match(r'\s*([0-9a-f]{4}):[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)', line)
    if m and m.group(1) == '0001':
        a = int(m.group(3), 16)
        addr.setdefault(m.group(2), a)
        objof.setdefault(m.group(2), m.group(4))
        owners.setdefault(a, set()).add(m.group(4))
ostart = {}
for a, s in owners.items():
    if len(s) == 1:
        o = next(iter(s)); ostart[o] = min(ostart.get(o, a), a)
starts = sorted((a, o) for o, a in ostart.items())
def ourobj(a):
    i = bisect.bisect_right([x[0] for x in starts], a) - 1
    return starts[i][1] if i >= 0 else '?'
rows = []
for p in glob.glob(r'E:\SH3\re\progress\multiplayer\**\*.json', recursive=True):
    r = json.load(open(p))
    tu = os.path.splitext(os.path.basename(p))[0] + '.obj'
    for f in r.get('functions', []):
        s = f.get('symbol')
        if s:
            rows.append((int(f['address'], 16), s, tu, f.get('size')))
# original object of an address: the TU whose annotated functions span it
span = {}
for a, s, tu, sz in rows:
    lo, hi = span.get(tu, (a, a)); span[tu] = (min(lo, a), max(hi, a))
OS = [(0x10001000,'Client.obj'),(0x10002e20,'FileTransfer.obj'),(0x10005350,'LobbyRemote.obj'),(0x10006bb0,'LobbyLan.obj'),
 (0x10007850,'Lobby.obj'),(0x10007ea0,'Master.obj'),(0x10008b10,'NetworkMonitor.obj'),(0x100091e0,'NetworkTester.obj'),
 (0x1000a770,'SessionInfo.obj'),(0x1000abf0,'Replay.obj'),(0x1000c070,'Pages.obj'),(0x1000c540,'PageNetSession.obj'),
 (0x1000ee40,'PageModes.obj'),(0x10010060,'es_sdk.obj'),(0x10035660,'GameClient.obj'),(0x100381d0,'rest')]
def origobj(a):
    i = bisect.bisect_right([x[0] for x in OS], a) - 1
    return OS[i][1]
lo, hi = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x10001000, int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x10046000
seen = set()
for a, s, tu, sz in sorted(rows):
    if s not in addr or not (lo <= a < hi):
        continue
    oa = addr[s]
    oo, go = ourobj(oa), origobj(a)
    if oo != go and (a, oa) not in seen:
        seen.add((a, oa))
        if True: print('orig %08x %-22s ours %08x %-22s %s' % (a, go[:22], oa, oo[:22], s[:60]))
