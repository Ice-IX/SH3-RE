"""unify_class.py HEADER CLASS [CLASS ...] [--apply] [--keep FILE ...]: replace every other definition of the
classes (cleanup C5) by an `#include` of HEADER, the one declaration.

The definitions come from class_dups.py's scan (the files the sh3 TUs include; --image for another image).  In each
file, the first removed block is replaced by `#include "<relative path to HEADER>"`, later ones are dropped.  The
comment lines right above a block are printed (dry run) so stale ones can be taken out by hand; they are not
touched.  Member names that differ from HEADER's are not handled here: the build shows them.  Line endings are
kept per file.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import class_dups as cd  # noqa: E402


def block(L, i):
    depth, j = 0, i
    while j < len(L):
        depth += L[j].count('{') - L[j].count('}')
        if depth == 0 and j > i and '}' in L[j]:
            return j
        if depth == 0 and j > i + 1 and L[j].strip().endswith(';') and '{' not in ''.join(L[i:j + 1]):
            return None
        j += 1
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('header')
    ap.add_argument('classes', nargs='+')
    ap.add_argument('--image', default='sh3')
    ap.add_argument('--apply', action='store_true')
    ap.add_argument('--keep', action='append', default=[], help='a file whose definition stays (relative to src)')
    a = ap.parse_args()

    header = os.path.normcase(os.path.abspath(a.header))
    tus = cd.image_tus()
    proj = [p for p in tus if p.lower() == a.image.lower()][0]
    files = set()
    for tu in tus[proj]:
        cd.includes(tu, files)
    keep = {os.path.normcase(os.path.abspath(os.path.join(cd.SRC, k))) for k in a.keep}
    todo = {}
    for f in sorted(files):
        if f == header or f in keep:
            continue
        for name, line in cd.definitions(f):
            if name in a.classes:
                todo.setdefault(f, []).append((line - 1, name))
    for f, blocks in sorted(todo.items()):
        raw = open(f, 'rb').read().decode('latin-1')
        nl = '\r\n' if '\r\n' in raw else '\n'
        L = raw.split(nl)
        # the real-case header path: the scan's paths are normcased (lower case on Windows)
        inc = os.path.relpath(os.path.abspath(a.header), os.path.dirname(f)).replace('\\', '/')
        spans = []
        for i, name in sorted(blocks):
            j = block(L, i)
            if j is None:
                sys.exit('%s:%d: no block end for %s' % (f, i + 1, name))
            k = i
            while k > 0 and L[k - 1].lstrip().startswith('//'):
                k -= 1
            print('%s:%d-%d %s  (include "%s")' % (os.path.relpath(f, cd.SRC), i + 1, j + 1, name, inc))
            for c in L[k:i]:
                print('      above: %s' % c.strip()[:130])
            spans.append((i, j))
        if not a.apply:
            continue
        first = spans[0][0]
        for i, j in sorted(spans, reverse=True):
            if i == first:
                L[i:j + 1] = ['#include "%s"' % inc]
            else:
                del L[i:j + 1]
        open(f, 'wb').write(nl.join(L).encode('latin-1'))
    print('%d files' % len(todo))
    return 0


if __name__ == '__main__':
    sys.exit(main())
