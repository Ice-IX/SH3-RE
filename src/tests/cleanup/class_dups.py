"""class_dups.py [--image NAME] [--class NAME] [--layouts]: the classes defined in more than one file of one image's
sources (cleanup C5: one declaration per class).

The TUs of an image come from the last VS2022 build (build/vs2022/Release/obj/<project>/*.tlog); a definition is
`class|struct [EXPORT_MACRO] NAME [: bases] {` in any file those TUs include from the source tree (headers found by
a scan of the #include lines, relative to the including file).  --class lists one class's definitions with the
members each declares; --layouts adds cl's layout of the class as each defining TU sees it (size and the
offset/name lines), to see whether the copies agree.
"""
import argparse
import collections
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prop_offsets as po  # noqa: E402

sys.path.insert(0, os.path.join(po.WT, 'vs'))
import vs_toolset  # noqa: E402

SRC = os.path.normcase(os.path.join(po.WT, 'src', 'silenthunter_root', 'silenthunter3', 'src'))
HEAD = re.compile(r'^[ \t]*(?:template\s*<[^>]*>\s*)?(class|struct)\s+(?:[A-Z][A-Z0-9_]*\s+)?(\w+)\s*(?::[^;{]*)?\{?\s*'
                  r'(?://.*)?$')
ONE = re.compile(r'^[ \t]*(class|struct)\s+(?:[A-Z][A-Z0-9_]*\s+)?(\w+)\s*(?::[^;{]*)?\{.*\}\s*;')   # one-line definition
INC = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)


def image_tus():
    """{project: [TU paths]} from the tlogs."""
    out = collections.defaultdict(list)
    for t in glob.glob(os.path.join(po.WT, 'build', 'vs2022', 'Release', 'obj', '*', '*.tlog', 'CL.command.1.tlog')):
        proj = os.path.basename(os.path.dirname(os.path.dirname(t)))
        b = open(t, 'rb').read()
        txt = b.decode('utf-16-le' if b[:2] == b'\xff\xfe' else 'latin-1').lstrip('﻿')
        for l in txt.splitlines():
            if l.startswith('^'):
                out[proj] += [os.path.normcase(os.path.abspath(f)) for f in l[1:].split('|')]
    return out


_inc = {}


def includes(path, seen):
    """path and every source-tree file it includes, transitively."""
    if path in seen or not os.path.exists(path):
        return
    seen.add(path)
    if path not in _inc:
        try:
            txt = open(path, 'rb').read().decode('latin-1')
        except OSError:
            txt = ''
        res = []
        for name in INC.findall(txt):
            p = os.path.normcase(os.path.abspath(os.path.join(os.path.dirname(path), name)))
            if p.startswith(SRC) and os.path.exists(p):
                res.append(p)
        _inc[path] = res
    for p in _inc[path]:
        includes(p, seen)


_defs = {}


def definitions(path):
    """[(name, line)] of the class definitions with a body in path."""
    if path not in _defs:
        L = open(path, 'rb').read().decode('latin-1').split('\n')
        out = []
        for i, l in enumerate(L):
            m = HEAD.match(l)
            if not m:
                m1 = ONE.match(l)
                if m1:
                    out.append((m1.group(2), i + 1))
                continue
            nxt = l if '{' in l else (L[i + 1] if i + 1 < len(L) else '')
            if '{' in l or nxt.strip().startswith('{'):
                if l.rstrip().endswith(';'):
                    continue
                out.append((m.group(2), i + 1))
        _defs[path] = out
    return _defs[path]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--image', default='sh3', help='project name (default sh3)')
    ap.add_argument('--class', dest='cls')
    ap.add_argument('--layouts', action='store_true')
    ap.add_argument('--top', type=int, default=40)
    a = ap.parse_args()

    tus = image_tus()
    projs = [p for p in tus if p.lower() == a.image.lower()]
    if not projs:
        sys.exit('no project %s; have: %s' % (a.image, ', '.join(sorted(tus))))
    files = set()
    for tu in tus[projs[0]]:
        includes(tu, files)
    by_name = collections.defaultdict(list)
    for f in sorted(files):
        for name, line in definitions(f):
            by_name[name].append((f, line))
    dups = {n: d for n, d in by_name.items() if len({f for f, _ in d}) > 1}

    if not a.cls:
        print('%s: %d TUs, %d files, %d classes defined, %d in more than one file (%d definitions)' % (
            projs[0], len(tus[projs[0]]), len(files), len(by_name), len(dups), sum(len(d) for d in dups.values())))
        for n, d in sorted(dups.items(), key=lambda kv: -len(kv[1]))[:a.top]:
            print('  %3d  %s' % (len(d), n))
        return 0

    d = by_name.get(a.cls, [])
    print('%s: %d definitions' % (a.cls, len(d)))
    tool = vs_toolset.toolset() if a.layouts else None
    for f, line in d:
        rel = os.path.relpath(f, SRC)
        print('== %s:%d' % (rel, line))
        if a.layouts:
            users = [tu for tu in tus[projs[0]] if f == tu or f in _closure(tu)]
            if not users:
                print('   (no TU)')
                continue
            rc, txt = po.cl(users[0], ['/Zs', '/d1reportSingleClassLayout' + a.cls], tool)
            m = re.search(r'^class %s\tsize\((\d+)\):\n(.*?)\n\t\+---\n' % re.escape(a.cls), txt, re.M | re.S)
            print('   via %s (%d TUs): %s' % (os.path.relpath(users[0], SRC), len(users),
                                            'size %s' % m.group(1) if m else 'no layout (rc %d)' % rc))
            if m:
                for l in m.group(2).split('\n'):
                    mm = re.match(r'^\s*(\d+)\t((?:\| )+)(\S.*)$', l)
                    if mm and not mm.group(3).startswith(('+---', '{', '<')) and len(mm.group(2)) == 2:
                        print('     %6x %s' % (int(mm.group(1)), mm.group(3)))
    return 0


_clos = {}


def _closure(tu):
    if tu not in _clos:
        s = set()
        includes(tu, s)
        _clos[tu] = s
    return _clos[tu]


if __name__ == '__main__':
    sys.exit(main())
