r"""prop_offsets.py [--apply] [--only SUBSTR] [--report FILE]: the property tables' literal offsets as `offsetof`.

The property tables (`new CCopyProp("Delay", "float=15", "...", (void *)0x40, 4, ...)`) give each property the offset
of its member in the class the table describes.  This rewrites a literal offset as `offsetof(T, member)` when the
member is known for certain, and puts an `ENG_ASSERT_OFFSET(T, member, 0x40);` (Kernel.h) after the function, so
the constant, i.e. the code and the data-file layout, stays the original's.

How a literal is resolved:
  * the owner T: the table is built in `TClass::TClass()` (the runtime-class constructor), so the owner is T;
  * the base of each property: the root chain and the children of a CGroupProp whose own offset is 0 are relative
    to T; the children of a CGroupProp with a nonzero offset, of a CArrayProp / CListProp / CAllocListProp (list
    elements) and of a CInstanceProp / CRuntimeProp are relative to something else and are left literal;
  * the member: cl's own layout of T (/d1reportSingleClassLayoutT, compiled with the TU's command line from the
    VS2022 build's tlog); only a member that starts exactly at the offset (not one inside an array or a struct
    member) and is named once in the layout is used.
Everything else stays literal and is listed in the report.  After --apply, each changed TU is compiled with /Zs
(its own command line) and the sites of a TU that fails (an inaccessible member) are put back.
"""
import argparse
import glob
import os
import re
import shlex
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
WT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
SRC = os.path.join(WT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
sys.path.insert(0, os.path.join(WT, 'vs'))
import vs_toolset  # noqa: E402

# offset argument indices, the child argument index (relative base), the next argument index
PROPS = {
    'CGroupProp': ((2,), 3, 4), 'CArrayProp': ((2,), 5, 6), 'CListProp': ((2, 3), 5, 6),
    'CAllocListProp': ((2, 3), 6, 7), 'CCopyProp': ((3,), None, 5), 'CAllocCopyProp': ((3, 4), None, 5),
    'CStrProp': ((2,), None, 4), 'CAllocStrProp': ((2,), None, 3), 'CInstanceProp': ((3,), 6, 7),
    'CRuntimeProp': ((1,), 4, None), 'CPropertyProp': ((1, 2), None, None),
}
NEW = re.compile(r'new\s*(?:\([^()]*\)\s*)?(C\w+Prop)\s*\(')
LIT = re.compile(r'^\(\s*((?:const\s+)?(?:void|char|unsigned int|int)\s*\*{1,2})\s*\)\s*(0x[0-9A-Fa-f]+|\d+)$')
FUNC = re.compile(r'^(?:[\w:<>,\s\*&~]+\s)?(?:(\w+)Class::(\w+)Class|TRuntime<\s*(\w+)\s*,[^\n]*>::RuntimeClass::'
                  r'RuntimeClass)\s*\(\s*(?:void)?\s*\)\s*(?::[^{]*)?$', re.M)


def scan_args(s, i):
    """s[i] == '(': the top-level argument spans and the index after ')'."""
    depth, start, spans, j = 0, i + 1, [], i
    while j < len(s):
        c = s[j]
        if c in '"\'':
            q = c
            j += 1
            while s[j] != q:
                j += 2 if s[j] == '\\' else 1
        elif c == '/' and s[j + 1] == '/':
            j = s.index('\n', j)
            continue
        elif c == '/' and s[j + 1] == '*':
            j = s.index('*/', j) + 2
            continue
        elif c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
            if depth == 0:
                spans.append((start, j))
                return spans, j + 1
        elif c == ',' and depth == 1:
            spans.append((start, j))
            start = j + 1
        j += 1
    raise ValueError('unbalanced')


def parse(s, pos):
    """the prop node at pos (a NEW match): (cls, [arg spans], [(arg index, node)], end)"""
    m = NEW.match(s, pos)
    cls = m.group(1)
    spans, end = scan_args(s, m.end() - 1)
    kids = []
    for k, (a, b) in enumerate(spans):
        t = s[a:b]
        mm = NEW.search(t)
        if mm and t[:mm.start()].strip() == '':
            kids.append((k, parse(s, a + mm.start())))
    return (cls, spans, kids, end)


def walk(s, node, base, out):
    """base: 0 (relative to the owner) or None (something else).  out: [(lit span, value, base, cls, why)]"""
    cls, spans, kids, end = node
    offs, child_i, next_i = PROPS.get(cls, ((), None, None))
    group_off = None
    for k in offs:
        if k >= len(spans):
            continue
        a, b = spans[k]
        t = s[a:b].strip()
        m = LIT.match(t)
        lead = len(s[a:b]) - len(s[a:b].lstrip())
        if m:
            v = int(m.group(2), 0)
            out.append(((a + lead, a + lead + len(t)), v, base, cls, m.group(1)))
            if cls == 'CGroupProp':
                group_off = v
        elif cls == 'CGroupProp' and t == '0':
            group_off = 0                       # a bare 0: the group's children are relative to the owner too
    for k, kid in kids:
        if k == next_i:
            walk(s, kid, base, out)
        elif cls == 'CGroupProp' and k == child_i:
            walk(s, kid, base if group_off == 0 else None, out)
        else:
            walk(s, kid, None, out)


CTOR = re.compile(r'^[ \t]*(?:(\w+)::)?(\w+)\s*\(\s*(?:void)?\s*\)\s*(?::[^{;]*)?\{?\s*$', re.M)
INST = re.compile(r'new\s*(?:\([^()]*\)\s*)?(\w+)\s*\(')


def created_by(s, rclass):
    """the classes `rclass`'s own members instantiate (new X(...)) outside its property tables"""
    found = set()
    # out-of-class members: 'rclass::Name(...)' up to the next '}' at column 0
    for m in re.finditer(r'^[^\n;]*\b%s::\w+\s*\([^;{]*\)[^;{]*\{' % re.escape(rclass), s, re.M):
        e = re.compile(r'^\}', re.M).search(s, m.end())
        found |= {x for x in INST.findall(s[m.end():e.start() if e else len(s)])}
    # the class body
    m = re.search(r'\b(?:class|struct)\s+%s\b[^;{]*\{' % re.escape(rclass), s)
    if m:
        e = re.compile(r'^\};', re.M).search(s, m.end())
        found |= {x for x in INST.findall(s[m.end():e.start() if e else len(s)])}
    return {x for x in found if not x.endswith('Prop') and x not in ('char', 'int', 'float', rclass)}


def owner_of(s, pos):
    best = None
    for m in FUNC.finditer(s, 0, pos):
        best = m
    if best and (best.group(3) or best.group(1) == best.group(2)):
        # the function must not have ended before pos: no line '}' at column 0 between
        if not re.search(r'^\}', s[best.end():pos], re.M):
            return best.group(3) or best.group(1), best
    # another runtime class: R::R() or an in-class R(); its owner is the one class it instantiates
    ctor = None
    for m in CTOR.finditer(s, 0, pos):
        if (m.group(1) is None or m.group(1) == m.group(2)) and m.group(2) not in ('if', 'for', 'while', 'switch'):
            ctor = m
    if ctor:
        made = created_by(s, ctor.group(2))
        if len(made) == 1:
            return made.pop(), ctor
    # the naming conventions of the other runtime classes: candidates, the first one cl knows is taken (main)
    head = None
    for m in RTHEAD.finditer(s, 0, pos):
        head = m
    if head and not re.search(r'^\}', s[head.end():pos], re.M):
        n, base = head.group(1), head.group(2)
        if base:
            return [n], head                                    # X::Base::RuntimeClass: TRuntime<X, ...>
        td = re.search(r'typedef\s+TRuntime\s*<\s*(\w+)\s*,[^;]*>\s*%s\s*;' % re.escape(n), s)
        if td:
            return [td.group(1)], head
        stem = n[:-4] if n.endswith('Base') else n
        return [stem, 'C' + stem], head
    for m in CTOR.finditer(s, 0, pos):
        ctor = m
    if ctor and not re.search(r'^\}', s[ctor.end():pos], re.M):
        n = ctor.group(2)
        for pre, alts in (('CRuntime', ('C', '')), ('sRuntime', ('s', ''))):
            if n.startswith(pre):
                return [a + n[len(pre):] for a in alts], ctor
    return None, best


RTHEAD = re.compile(r'^(?:template\s*<>\s*)?(\w+)(::Base)?::RuntimeClass::RuntimeClass\s*\(\s*\)\s*$', re.M)


_cmds = None


def commands():
    global _cmds
    if _cmds is None:
        _cmds = {}
        for t in glob.glob(os.path.join(WT, 'build', 'vs2022', 'Release', 'obj', '*', '*.tlog', 'CL.command.1.tlog')):
            b = open(t, 'rb').read()
            txt = b.decode('utf-16-le' if b[:2] == b'\xff\xfe' else 'latin-1').lstrip('﻿')
            lines = txt.splitlines()
            for i, l in enumerate(lines):
                if l.startswith('^') and i + 1 < len(lines):
                    for f in l[1:].split('|'):
                        _cmds[os.path.normcase(os.path.abspath(f))] = lines[i + 1]
    return _cmds


def cl(src, extra, tool):
    cmd = commands()[os.path.normcase(os.path.abspath(src))]
    args = []
    for p in shlex.split(cmd.split('  ')[0], posix=False):
        u = p.upper()
        if u.startswith(('/FO', '/FD')) or u in ('/ZI', '/C'):
            continue
        args.append(p.replace('"', ''))
    out = tempfile.mkdtemp(prefix='po')
    r = subprocess.run([tool['cl'], '/c', '/nologo', '/Fo' + out + '\\x.obj'] + args + extra + [src],
                       capture_output=True, text=True, errors='replace', env=tool['env'], cwd=os.path.dirname(src))
    return r.returncode, r.stdout + r.stderr


def layouts(src, classes, tool):
    rc, txt = cl(src, ['/Zs'] + ['/d1reportSingleClassLayout' + c for c in classes], tool)
    res = {}
    for c in classes:
        m = re.search(r'^class %s\tsize\((\d+)\):\n(.*?)\n\t\+---\n' % re.escape(c), txt, re.M | re.S)
        if not m:
            continue
        mem = {}
        names = {}
        for line in m.group(2).split('\n'):
            mm = re.match(r'^\s*(\d+)\t((?:\| )+)(\S.*)$', line)
            if not mm:
                continue
            off, name = int(mm.group(1)), mm.group(3).strip()
            if name.startswith('+---') or name.startswith('{') or name.startswith('<'):
                continue
            names[name] = names.get(name, 0) + 1
            mem.setdefault(off, []).append(name)
        res[c] = (mem, names)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--apply', action='store_true')
    ap.add_argument('--only')
    ap.add_argument('--report')
    args = ap.parse_args()
    tool = vs_toolset.toolset()
    files = sorted(p for p in glob.glob(os.path.join(SRC, '**', '*.cpp'), recursive=True)
                   if (not args.only or args.only.replace('/', os.sep) in p))
    report, total, done = [], 0, 0
    for path in files:
        raw = open(path, 'rb').read().decode('latin-1')
        if not NEW.search(raw) or os.path.normcase(os.path.abspath(path)) not in commands():
            continue
        crlf = '\r\n' in raw
        s = raw.replace('\r\n', '\n')
        sites, covered = [], -1
        for m in NEW.finditer(s):
            if m.start() < covered:
                continue
            node = parse(s, m.start())
            covered = node[3]
            owner, fm = owner_of(s, m.start())
            out = []
            walk(s, node, 0, out)
            for span, v, base, cls, cast in out:
                sites.append((span, v, base if owner else None, owner, cls, cast, fm))
        lit = [x for x in sites]
        total += len(lit)
        rel = os.path.relpath(path, SRC).replace('\\', '/')
        owners = sorted({c for _, _, b, o, *_ in sites if o and b == 0
                         for c in (o if isinstance(o, list) else [o])})
        lay = layouts(path, owners, tool) if owners else {}
        edits, asserts = [], {}
        for span, v, base, owner, cls, cast, fm in sites:
            if isinstance(owner, list):
                owner = next((c for c in owner if c in lay), owner[0])
            ln = s.count('\n', 0, span[0]) + 1
            why = None
            if owner is None:
                why = 'owner unknown'
            elif base is None:
                why = 'relative to an element / sub-object'
            elif owner not in lay:
                why = 'no layout of %s' % owner
            else:
                mem, names = lay[owner]
                cand = [n for n in mem.get(v, []) if names.get(n) == 1 and re.match(r'^[A-Za-z_]\w*$', n)]
                if len(cand) != 1:
                    why = 'no single member at 0x%x of %s (%s)' % (v, owner, ', '.join(mem.get(v, [])) or 'inside one')
                else:
                    member = cand[0]
                    edits.append((span, '(%s)offsetof(%s, %s)' % (cast, owner, member)))
                    asserts.setdefault(fm.start(), []).append((owner, member, v))
                    done += 1
            if why:
                report.append('%s:%d  %s 0x%x  %s' % (rel, ln, cls, v, why))
        if args.apply and edits:
            new = s
            # asserts after the end of each function (first line '}' at column 0 after its header)
            ins = []
            for fpos, items in asserts.items():
                e = re.compile(r'^\}[^\n]*\n', re.M).search(new, fpos)
                seen, lines = set(), []
                for o, mbr, v in items:
                    if (o, mbr) not in seen:
                        seen.add((o, mbr))
                        lines.append('ENG_ASSERT_OFFSET(%s, %s, 0x%x);\n' % (o, mbr, v))
                ins.append((e.end(), ''.join(lines)))
            for pos, text in sorted([(a, ('E', a, b, t)) for (a, b), t in edits] +
                                    [(p, ('I', p, p, t)) for p, t in ins], key=lambda x: -x[0]):
                _, a, b, t = text
                new = new[:a] + t + new[b:]
            out = new.replace('\n', '\r\n') if crlf else new
            open(path, 'wb').write(out.encode('latin-1'))
            rc, txt = cl(path, ['/Zs'], tool)
            if rc:
                open(path, 'wb').write(raw.encode('latin-1'))
                errs = [l for l in txt.splitlines() if ' error ' in l][:3]
                report.append('%s  REVERTED (%d sites): %s' % (rel, len(edits), ' | '.join(errs)))
                done -= len(edits)
            else:
                print('%-60s %3d of %3d' % (rel, len(edits), len(lit)))
        elif edits:
            print('%-60s %3d of %3d (dry run)' % (rel, len(edits), len(lit)))
    print('offsetof: %d of %d literal offsets' % (done, total))
    if args.report:
        open(args.report, 'w').write('\n'.join(report) + '\n')


if __name__ == '__main__':
    main()
