r"""FileManager.dll relink: /OPT:ICF survivors, ours vs the original (docs/filemanager.md).

  fm_icf.py [--refresh] [--set NAME=SIZE[:NRELOC]] [--add OBJ:NAME=SIZE[:NRELOC]] [--drop NAME]

Builds the linkicf model input from the relinked objects of a FileManager relink (a fresh
private relink made by freshbuild.Lazy, or the directory in $FM_ICF_BUILD; code COMDATs in
link order, /OPT:REF discards from link.log) plus the CRT members' (size, relocation count)
keys of the real link (dumped once with icfcheck.real_icf_array, cached in fm_icf_lib2.json
next to the objects; --refresh re-dumps), runs linkicf.fold and prints every
fold group with the object of its survivor and the object the original keeps (WANT, from the
original addresses).

Model edits (what-if; names may be given as a unique substring):
  --set NAME=SIZE[:N]       change a node's size (and relocation count), e.g. a DIFF function
                            whose original size differs
  --add OBJ:NAME=SIZE[:N]   insert an extra (dead) node at the end of OBJ's COMDATs
  --drop NAME               remove a node
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icfcheck  # noqa: E402
import linkicf  # noqa: E402

import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('filemanager', 'FM_ICF_BUILD')   # a fresh private relink unless $FM_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\filemanager)
OBJS = ['Placeholder.obj', 'BigFile.obj', 'CfgCrypt.obj', 'FileManager.obj', 'fmutil.obj', 'FolderManager.obj', 'IniFile.obj',
        'Archive.obj', 'LocalProto.obj', 'StdFile.obj', 'UserPath.obj']
# original .text ranges of the objects (TU_MAP.md)
RANGES = [('BigFile', 0x10001000, 0x10002720), ('CfgCrypt', 0x10002720, 0x10002b50),
          ('FileManager', 0x10002b50, 0x10003410), ('fmutil', 0x10003410, 0x100038a0),
          ('FolderManager', 0x100038a0, 0x10003ed0), ('IniFile', 0x10003ed0, 0x10006500),
          ('Archive', 0x10006500, 0x10006b20), ('LocalProto', 0x10006b20, 0x10007070),
          ('StdFile', 0x10007070, 0x10007940), ('UserPath', 0x10007940, 0x10007b2c)]


# survivors of the original (from where the kept copy sits), by a substring of any member's name;
# overrides the annotation bindings (sh3match binds some identical copies to the wrong address)
WANT = {'??1logic_error@std@@UAE@XZ': 'BigFile',  # (survivor must be ~out_of_range: fm_icfsearch.py)
        '??4CArchiveProto@@': 'FileManager', '??0_Node@': 'BigFile',
        '?_Inc@': 'BigFile', '?_Lrotate@': 'IniFile', '?_Max@': 'BigFile', '?_Min@': 'BigFile',
        '?_Rrotate@': 'IniFile', '?erase@?$_Tree@V?$_Tmap_traits@HPAUstrSection@CIniFile@@U?$less@H@std@@V?$allocator@U?$pair@$$CBHPAUstrSection@CIniFile@@@std@@@4@$00@std@@@std@@QAE?AViterator@12@V312@@Z': 'BigFile',
        '??2@YAPAXI@Z': 'BigFile', '??_U@YAPAXI@Z': 'BigFile'}


def obj_of_addr(a):
    for n, lo, hi in RANGES:
        if lo <= a < hi:
            return n
    return '?'


def lib_array(refresh=False):
    """Per ICF bucket ('.text', '.text$x'), the (size, relocation count) keys of the library
    members' COMDATs (the CRT's), dumped once from the real link (icfcheck.real_icf_array)."""
    path = os.path.join(BUILD, 'fm_icf_lib2.json')
    if refresh or not os.path.exists(path):
        real = icfcheck.real_icf_array(BUILD)
        secs = icfcheck.model_input(BUILD, OBJS, [])
        extra = []
        for b, arr in zip(icfcheck.BUCKETS, real + [[]] * (len(icfcheck.BUCKETS) - len(real))):
            n = len([x for x in secs if x['bucket'] == b])
            extra.append(arr[n:])
        json.dump(extra, open(path, 'w'))
    return [[tuple(x) for x in ex] for ex in json.load(open(path))]


def find(secs, pat):
    hits = [s for s in secs if s['name'] == pat] or [s for s in secs if pat in s['name']]
    if len(hits) != 1:
        raise SystemExit('%r matches %d nodes' % (pat, len(hits)))
    return hits[0]


def model(sets=(), adds=(), drops=(), refresh=False, fold=True):
    """(sections, owner, fold map, aux).  Edits apply to the '.text' bucket."""
    extra = lib_array(refresh)
    secs = icfcheck.model_input(BUILD, OBJS, extra)
    aux = icfcheck.aux_sections(BUILD, OBJS)
    owner = {}
    for obj in OBJS:
        for s in icfcheck.code_comdats(os.path.join(BUILD, obj)):
            owner.setdefault(s['name'], obj[:-4])
    for pat in drops:
        secs.remove(find(secs, pat))
    for spec in sets:
        pat, val = spec.rsplit('=', 1)
        s = find(secs, pat)
        size, _, n = val.partition(':')
        size = int(size, 0)
        s['data'] = (s['data'] + b'\xcc' * size)[:size]
        if n:
            s['relocs'] = [(4 * j, 6, '<set %s %d>' % (s['name'], j)) for j in range(int(n))]
    for spec in adds:
        where, val = spec.split(':', 1)
        name, val = val.rsplit('=', 1)
        size, _, n = val.partition(':')
        size = int(size, 0)
        node = {'name': name, 'data': (name.encode() * size)[:size], 'removed': True, 'bucket': '.text',
                'relocs': [(4 * j, 6, '<add %s %d>' % (name, j)) for j in range(int(n or 0))]}
        idx = max(i for i, s in enumerate(secs) if owner.get(s['name']) == where) + 1
        secs.insert(idx, node)
        owner[name] = where
    m = linkicf.fold(secs, aux=aux) if fold else None
    return secs, owner, m, aux


def original_addrs():
    """{symbol: original address} from the sh3match annotation bindings."""
    import fm_relink
    return {v[0]: k for k, v in fm_relink.annotations().items() if v[0]}


def report(owner, m, quiet=False):
    """Print every fold group (survivor, wanted object, folded members) and return the number of
    groups whose survivor sits in the wrong object."""
    orig = original_addrs()
    groups = {}
    for k, v in m.items():
        if k != v and not k.startswith('<'):
            groups.setdefault(v, []).append(k)
    bad = 0
    for v, ks in sorted(groups.items(), key=lambda kv: kv[0]):
        members = [v] + ks
        if all(owner.get(x) == 'UserPath' for x in members):
            continue        # model artefact: same .bss section, different offsets (no real fold)
        want = sorted({obj_of_addr(orig[x]) for x in members if x in orig})
        for pat, o in WANT.items():
            if any(pat in x for x in members):
                want = [o]
        got = owner.get(v, '?')
        ok = got in want if want else None
        bad += ok is False
        if not quiet:
            print('%-4s survivor %-12s want %-22s %s' % ({True: 'ok', False: 'BAD', None: '?'}[ok], got,
                                                       ','.join(want) or '-', v[:80]))
            for k in ks:
                print('        <- %-12s %s' % (owner.get(k, '?'), k[:80]))
    return bad


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--refresh', action='store_true')
    ap.add_argument('--set', action='append', default=[])
    ap.add_argument('--add', action='append', default=[])
    ap.add_argument('--drop', action='append', default=[])
    a = ap.parse_args(argv)
    secs, owner, m, aux = model(a.set, a.add, a.drop, a.refresh)
    bad = report(owner, m)
    print('%d groups with the wrong survivor' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
