"""Multiplayer.act game-service library: provisional object map (eighth pass).

Segments the library code (0x100100e0-0x100461e6 and the late object 0x10046884-0x1004d6e0) into
object candidates.  An object's code is contiguous, so functions tied together by evidence belong
to one object and so does everything between them:
  * members of one vftable (functions that several vftables share, i.e. ICF survivors such as the
    empty bodies, are ignored when their users lie far apart);
  * functions referencing the same .data/.bss item (the security cookie excluded);
  * functions referencing the same .rdata item that is not a vftable (literals and constants are
    pooled across objects, so only items with at most MAXUSE users within SPAN bytes count);
  * the six __FILE__ strings anchor GameClient, GameLobbyLan, GameLobbyRemote, GameServer,
    ClientPlayerList and ServerPlayer.
Connected functions are merged into spans, overlapping spans into segments.  A segment is a lower
bound of an object (two objects whose evidence overlaps merge; an object without evidence stays
"loose").  Prints one line per segment: range, function count, bytes, vftables, the first strings.

Usage: python re/tools/mp8_gsmap.py [--loose] [--summary]
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mp2_tumap  # noqa: E402

RANGES = [(0x100100e0, 0x100461e6), (0x10046884, 0x1004d6e0)]
COOKIE = 0x10059200
MAXUSE = 6
SPAN = 0x3000
FILES = {0x10037e90: 'GameClient.cpp', 0x10038d20: 'GameLobbyLan.cpp', 0x10039c50: 'GameLobbyRemote.cpp',
         0x1003b8b0: 'GameServer.cpp', 0x100407b0: 'ClientPlayerList.cpp', 0x100456b0: 'ServerPlayer.cpp'}


def inlib(a):
    return any(lo <= a < hi for lo, hi in RANGES)


def cstr(img, ib, a):
    try:
        s = img[a - ib:a - ib + 48].split(b'\0')[0]
    except Exception:
        return None
    if len(s) >= 4 and all(32 <= c < 127 for c in s):
        return s.decode()
    return None


def main(argv):
    pe, ib, funcs, refs = mp2_tumap.load()
    img = pe.get_memory_mapped_image()
    lib = [f for f in funcs if inlib(f[0])]
    idx = {f[0]: i for i, f in enumerate(lib)}
    parent = list(range(len(lib)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    def union(a, b):
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[max(ra, rb)] = min(ra, rb)

    vft = mp2_tumap.vftables(pe, ib, [f[0] for f in funcs])
    vft_addrs = set()
    users = {}
    for a, ents in vft:
        vft_addrs.add(a)
        mem = sorted(set(e for e in ents if e in idx))
        for e in mem:
            users.setdefault(e, set()).add(a)
    vftof = {}
    for a, ents in vft:
        mem = sorted(set(e for e in ents if e in idx and len(users[e]) == 1))
        if not mem:
            continue
        for e in mem:
            vftof.setdefault(e, []).append(a)
        for e in mem[1:]:
            if e - mem[0] < SPAN * 4:
                union(idx[mem[0]], idx[e])
    byref = {}
    for e, _, _ in lib:
        for t in refs.get(e, ()):
            if t == COOKIE or t in vft_addrs:
                continue
            if mp2_tumap.DATA[0] <= t < mp2_tumap.DATA[1] or mp2_tumap.RDATA[0] <= t < mp2_tumap.RDATA[1]:
                byref.setdefault(t, []).append(e)
    for t, us in byref.items():
        us = sorted(set(us))
        isdata = mp2_tumap.DATA[0] <= t < mp2_tumap.DATA[1]
        if len(us) < 2 or (not isdata and len(us) > MAXUSE) or us[-1] - us[0] > SPAN:
            continue
        for e in us[1:]:
            union(idx[us[0]], idx[e])
    comps = {}
    for i, (e, h, _) in enumerate(lib):
        comps.setdefault(find(i), []).append(i)
    spans = sorted((min(lib[i][0] for i in c), max(lib[i][1] for i in c), c) for c in comps.values())
    segs = []
    for lo, hi, c in spans:
        if segs and lo < segs[-1][1]:
            segs[-1][1] = max(segs[-1][1], hi)
            segs[-1][2].extend(c)
        else:
            segs.append([lo, hi, list(c)])
    loose = '--loose' in argv
    nseg = nloose = 0
    for lo, hi, c in segs:
        fs = [lib[i] for i in range(len(lib)) if lo <= lib[i][0] < hi]
        evid = len(c) > 1 or any(f[0] in vftof or f[0] in FILES for f in fs)
        if not evid:
            nloose += 1
            if not loose:
                continue
        nseg += evid
        strs, vfs, anchor = [], set(), ''
        for e, _, _ in fs:
            vfs.update(vftof.get(e, []))
            if e in FILES:
                anchor = FILES[e]
            for t in sorted(refs.get(e, ())):
                s = cstr(img, ib, t) if mp2_tumap.RDATA[0] <= t < mp2_tumap.RDATA[1] else None
                if s and s not in strs:
                    strs.append(s)
        if '--summary' not in argv:
            print('%x-%x %3d %6d %s%s%s %s' % (lo, hi, len(fs), hi - lo, '*' if evid else ' ',
                                              (' [' + anchor + ']') if anchor else '',
                                              (' vft=' + ','.join('%x' % v for v in sorted(vfs)[:4])) if vfs else '',
                                              ' | '.join(strs[:3])[:90]))
    print('library functions %d; segments with evidence %d; loose segments %d' % (len(lib), nseg, nloose))


if __name__ == '__main__':
    main(sys.argv[1:])
