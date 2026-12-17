"""own_members.py CPP HEADER CLASS MACRO [options]: replace offset-macro reads of a TU's own class by member names
(cleanup C4).

MACRO is `NAME(T, off)` (the type is the first argument, e.g. PB_AT) or `NAME=T(off)` (a fixed type, e.g.
SUB_F=float).  The macro must read `*(T *)((char *)this + off)`.  The members come from cl's layout of CLASS in the
TU (/d1reportSingleClassLayout: base classes included, the TU's own #if branches), recursing into members of class
type (`m_358.m_p14`, `m_Planes[1].m_vPos[2]`); their types from the declarations in HEADER (or the TU).  For every
use whose offset is one hexadecimal literal:

* a member at exactly that offset with type T: the use becomes its name (the first element of an array);
* an element of an array member of type T: `name[i]` (also for a use `0xB + e * K` with K the element size);
* an offset inside a `_pad...` array declared in CLASS's own body, aligned for T (a scalar or pointer type of known
  size): the pad is split around a new member (--member-fmt), with an `ENG_ASSERT_OFFSET` after the class;
* anything else (another type at that offset, an unknown type, a misaligned offset, two types at one offset, an
  offset expression) stays and is listed (--report).

The header's offset comments are not trusted: with --apply the TU is compiled (/Zs, the VS2022 command line of the
last build) and the edit is reverted if that fails.  Other TUs that use a split pad are not looked at: build.
Line endings are kept per file.
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prop_offsets as po  # noqa: E402

sys.path.insert(0, os.path.join(po.WT, 'vs'))
import vs_toolset  # noqa: E402

SIZES = {'bool': 1, 'char': 1, 'signed char': 1, 'unsigned char': 1, 'short': 2, 'unsigned short': 2,
         'int': 4, 'unsigned int': 4, 'unsigned': 4, 'long': 4, 'unsigned long': 4, 'float': 4, 'double': 8,
         'DWORD': 4, 'WORD': 2, 'BYTE': 1, 'BOOL': 4}


def type_size(t):
    t = ' '.join(t.split())
    if t.endswith('*'):
        return 4
    return SIZES.get(t)


def norm_type(t):
    return re.sub(r'\s*\*', '*', ' '.join(t.split()))


def read(p):
    s = open(p, 'rb').read().decode('latin-1')
    return s, ('\r\n' if '\r\n' in s else '\n')


def class_body(L, cls):
    """(first, last) line of CLASS's definition, or None."""
    head = re.compile(r'^\s*(class|struct)\s+(?:[A-Z][A-Z0-9_]*\s+)?%s\b[^;]*$' % re.escape(cls))
    i = next((k for k, l in enumerate(L) if head.match(l)), None)
    if i is None:
        return None
    depth, j = 0, i
    while j < len(L):
        depth += L[j].count('{') - L[j].count('}')
        if depth == 0 and '}' in L[j] and j > i:
            return i, j
        j += 1
    return None


def dims_size(dims):
    n = 1
    for d in re.findall(r'\[([^\]]+)\]', dims):
        if not re.fullmatch(r'\s*(0x[0-9a-fA-F]+|\d+)(\s*-\s*(0x[0-9a-fA-F]+|\d+))?\s*', d):
            return None
        n *= int(eval(d, {}, {}))     # 0x44, 0xec - 0xc8: literals only
    return n


_layouts = {}


def class_layout(cpp, cls, tool):
    """(size, [(off, name)]) of cls as the TU sees it, or None."""
    if cls not in _layouts:
        rc, txt = po.cl(os.path.abspath(cpp), ['/Zs', '/d1reportSingleClassLayout' + cls], tool)
        m = re.search(r'^class %s\tsize\((\d+)\):\n(.*?)\n\t\+---\n' % re.escape(cls), txt, re.M | re.S)
        res = None
        if m:
            mem = []
            for line in m.group(2).split('\n'):
                mm = re.match(r'^\s*(\d+)\t((?:\| )+)(\S.*)$', line)
                if mm and not mm.group(3).startswith(('+---', '{', '<')):
                    mem.append((int(mm.group(1)), mm.group(3).strip()))
            bases = re.findall(r'\(base class (\w+)\)', m.group(2))
            res = (int(m.group(1)), mem, bases)
        _layouts[cls] = res
    return _layouts[cls]


DECL_LINE = re.compile(r'^(\s*)(?:mutable\s+)?((?:const\s+|unsigned\s+|signed\s+)*[A-Za-z_][\w:<>]*)\s*([^;(){}=]*?);'
                       r'(.*)$')


def find_decl(texts, owner, name):
    """The declaration of member `name` of `owner`: dict(type, dims, line, single, indent, rest, text) or None.
    texts: [(path, lines)]; the owner's body first, else (an inherited or a FITTED twin) anywhere."""
    found = []
    for path, L in texts:
        body = class_body(L, owner)
        ranges = [range(body[0], body[1])] if body else []
        for k in (x for r in ranges for x in r):
            m = DECL_LINE.match(L[k])
            if not m or m.group(2) in ('return', 'typedef', 'friend', 'using', 'virtual', 'static', 'enum'):
                continue
            parts = [p.strip() for p in m.group(3).split(',')]
            for p in parts:
                d = re.fullmatch(r'(\**)\s*(\w+)\s*((?:\[[^\]]+\])*)', p)
                if d and d.group(2) == name:
                    found.append(dict(type=norm_type(m.group(2) + d.group(1)), dims=d.group(3), line=k,
                                      single=len(parts) == 1, indent=m.group(1), rest=m.group(4), text=path))
        if found:
            return found[0] if len(found) == 1 else None
    return None


def flatten(cpp, cls, texts, tool, base=0, prefix='', depth=0):
    """[(line or None, indent, type, path, off, dims, rest)]; line only for a one-name declaration in CLASS's body
    in HEADER (texts[0]) at depth 0."""
    lay = class_layout(cpp, cls, tool)
    if lay is None:
        return []
    out = []
    for off, name in lay[1]:
        nm = name.split()[-1]
        if not re.fullmatch(r'\w+', nm):
            continue
        d = find_decl(texts, cls, nm)
        if d is None:
            # an inherited member: declared in one of the base classes cl names in the layout
            d = next((x for x in (find_decl(texts, b, nm) for b in lay[2]) if x), None)
            if d is None:
                continue
            d = dict(d, line=None)
        if dims_size(d['dims']) is None:
            continue
        line = d['line'] if (depth == 0 and d['single'] and d['text'] == texts[0][0]) else None
        path = prefix + nm
        out.append((line, d['indent'], d['type'], path, base + off, d['dims'], d['rest']))
        t = d['type']
        if t.endswith('*') or type_size(t) or depth >= 3:
            continue
        sub = class_layout(cpp, t.split('::')[-1], tool)
        if sub is None:
            continue
        if not d['dims']:
            out += flatten(cpp, t.split('::')[-1], texts, tool, base + off, path + '.', depth + 1)
        elif d['dims'].count('[') == 1:
            for i in range(dims_size(d['dims'])):
                out += flatten(cpp, t.split('::')[-1], texts, tool, base + off + i * sub[0],
                               '%s[%d].' % (path, i), depth + 1)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('header')
    ap.add_argument('cls')
    ap.add_argument('macro')
    ap.add_argument('--apply', action='store_true')
    ap.add_argument('--report', action='store_true')
    ap.add_argument('--upcast', help='a base pointer type (e.g. MenuItem*) whose uses may read a member of a derived '
                    'pointer type (V1 must then show the code unchanged)')
    ap.add_argument('--exclude', default='', help='offsets to leave, comma separated (hex)')
    ap.add_argument('--member-fmt', default='m_%x', help="a new member's name (default m_%%x)")
    ap.add_argument('--pad-fmt', default='_pad_%x', help="a split pad's name (default _pad_%%x)")
    ap.add_argument('--also', action='append', default=[],
                    help='another file with definitions of member types (e.g. Sim/Hydro.h), repeatable')
    ap.add_argument('--include', action='append', default=[],
                    help="a folder appended to INCLUDE (the build's IncludePath additions, e.g. <tools>/dxsdk_jun10/Include)")
    ap.add_argument('--prefix', default='', help='put before each member name (a macro on another object, e.g. '
                    '"CareerB()->" for PB_CAREER)')
    ap.add_argument('--scope', help='only the uses inside member functions of this class (default: all)')
    a = ap.parse_args()

    if '=' in a.macro:
        name, rest = a.macro.split('=', 1)
        fixed_t = rest[:rest.index('(')]
        use_re = re.compile(r'\b%s\(\s*(0x[0-9a-fA-F]+|[^()]*?)\s*\)' % re.escape(name))
    else:
        name, fixed_t = a.macro.split('(')[0], None
        use_re = re.compile(r'\b%s\(\s*([^,()]+?)\s*,\s*(0x[0-9a-fA-F]+|[^()]*?)\s*\)' % re.escape(name))

    same = os.path.normcase(os.path.abspath(a.cpp)) == os.path.normcase(os.path.abspath(a.header))
    src, src_nl = read(a.cpp)
    hdr, hdr_nl = read(a.header)
    HL = hdr.split(hdr_nl)
    if class_body(HL, a.cls) is None:
        sys.exit('no definition of %s in %s' % (a.cls, a.header))
    tool = vs_toolset.toolset()
    for d in a.include:
        tool['env']['INCLUDE'] = tool['env'].get('INCLUDE', '') + ';' + d
    texts = [(a.header, HL)] + ([] if same else [(a.cpp, src.split(src_nl))])
    for f in a.also:
        t, nl = read(f)
        texts.append((f, t.split(nl)))
    decl = [d for d in flatten(a.cpp, a.cls, texts, tool) if not (d[3].startswith('_pad') and d[0] is None)]
    if not decl:
        sys.exit('cl reports no layout of %s' % a.cls)

    def is_pad(d):
        return d[3].split('.')[-1].startswith('_pad')

    # the member functions of --scope: [start, end) character spans
    spans = None
    if a.scope:
        spans, cur, pos = [], None, 0
        for line in src.split('\n'):
            m = re.match(r'^[\w\s\*&:<>,]*?\b(\w+)::~?\w+\s*\(', line)
            if m and not line[:1].isspace():
                cur = m.group(1)
            elif re.match(r'^[A-Za-z_][\w\s\*&<>,]*\b\w+\s*\(', line) and '::' not in line.split('(')[0]:
                cur = None
            if cur == a.scope:
                spans.append((pos, pos + len(line) + 1))
            pos += len(line) + 1

    # the uses
    uses = []          # (start, end, T, off or None, text)
    for m in use_re.finditer(src):
        line_start = src.rfind('\n', 0, m.start()) + 1
        if src[line_start:m.start()].lstrip().startswith(('#define', '//')):
            continue
        if spans is not None and not any(x <= m.start() < y for x, y in spans):
            continue
        if fixed_t:
            t, o = fixed_t, m.group(1)
        else:
            t, o = m.group(1), m.group(2)
        off = int(o, 16) if re.fullmatch(r'0x[0-9a-fA-F]+', o) else None
        uses.append((m.start(), m.end(), norm_type(t), off, m.group(0)))

    by_off = {}
    for u in uses:
        if u[3] is not None:
            by_off.setdefault(u[3], set()).add(u[2])

    plan, new_members, left, mtype = {}, {}, [], {}
    upcast = norm_type(a.upcast) if a.upcast else None
    excl = {int(x, 16) for x in a.exclude.split(',') if x}
    for off, types in sorted(by_off.items()):
        if off in excl:
            left.append((off, 'excluded'))
            continue
        hits = [d for d in decl if d[4] == off and not is_pad(d)]
        ptr_hits = [d for d in hits if norm_type(d[2]).endswith('*')]
        if upcast and upcast in types:
            if ptr_hits and types <= {upcast, norm_type(ptr_hits[0][2])}:
                types = {norm_type(ptr_hits[0][2])}
            elif not hits and len(types) == 2:
                types = types - {upcast}
        if len(types) != 1:
            left.append((off, 'types %s' % sorted(types)))
            continue
        t = next(iter(types))
        if upcast and t == upcast and ptr_hits:
            t = norm_type(ptr_hits[0][2])
        if hits:
            exact = [d for d in hits if norm_type(d[2]) == t and not d[5]]
            first = [d for d in hits if norm_type(d[2]) == t and d[5].count('[') == 1]
            if exact:
                plan[off], mtype[off] = exact[-1][3], t
            elif first:
                plan[off], mtype[off] = first[-1][3] + '[0]', t
            else:
                d = hits[-1]
                left.append((off, 'member %s %s%s' % (d[2], d[3], d[5])))
            continue
        # an element of an array member of type T (one dimension)
        if upcast and t == upcast:
            cand = [d for d in decl if not is_pad(d) and d[5].count('[') == 1
                    and norm_type(d[2]).endswith('*') and d[4] <= off < d[4] + dims_size(d[5]) * 4]
            if cand:
                t = norm_type(cand[0][2])
        arr = [d for d in decl if not is_pad(d) and d[5] and d[5].count('[') == 1
               and norm_type(d[2]) == t and type_size(t)
               and d[4] <= off < d[4] + dims_size(d[5]) * type_size(t)]
        if arr:
            d = arr[-1]
            if (off - d[4]) % type_size(t) == 0:
                plan[off] = '%s[%d]' % (d[3], (off - d[4]) // type_size(t))
                mtype[off] = t
            else:
                left.append((off, 'inside an element of %s' % d[3]))
            continue
        inside = [d for d in decl if not is_pad(d) and d[4] < off and type_size(d[2])
                  and off < d[4] + dims_size(d[5]) * type_size(d[2])]
        if inside:
            left.append((off, 'inside member %s %s%s' % (inside[-1][2], inside[-1][3], inside[-1][5])))
            continue
        pads = [d for d in decl if is_pad(d) and d[0] is not None and d[4] <= off < d[4] + dims_size(d[5])]
        sz = type_size(t)
        if not pads:
            left.append((off, 'no pad or member (%s)' % t))
        elif same:
            left.append((off, 'in a pad of the class (the TU is the header: split by hand)'))
        elif sz is None:
            left.append((off, 'type size unknown (%s)' % t))
        elif off % min(sz, 8) or off + sz > pads[0][4] + dims_size(pads[0][5]):
            left.append((off, 'misaligned or past the pad (%s)' % t))
        else:
            new_members.setdefault(pads[0][3], []).append((off, t, sz))
            plan[off] = a.member_fmt % off
            mtype[off] = t

    # overlapping new members in one pad
    for p, ms in list(new_members.items()):
        ms.sort()
        for (o1, t1, s1), (o2, t2, s2) in zip(ms, ms[1:]):
            if o1 + s1 > o2:
                for o, _, _ in ms:
                    plan.pop(o, None)
                    left.append((o, 'overlaps another new member in %s' % p))
                del new_members[p]
                break

    # indexed uses: 0xB + e * K on an array member of T with element size K
    expr_plan, expr_type = {}, {}
    for u in uses:
        if u[3] is not None:
            continue
        o = u[4][u[4].index(',') + 1:-1].strip() if not fixed_t else u[4][u[4].index('(') + 1:-1].strip()
        m = re.fullmatch(r'(0x[0-9a-fA-F]+)\s*\+\s*(.+?)(?:\s*\*\s*(\d+))?', o)
        if not m:
            continue
        b, e, k = int(m.group(1), 16), m.group(2), int(m.group(3) or 1)
        arr = [d for d in decl if not is_pad(d) and d[5].count('[') == 1
               and (norm_type(d[2]) == u[2] or (upcast and u[2] == upcast and norm_type(d[2]).endswith('*')))
               and type_size(u[2]) == k and d[4] <= b < d[4] + dims_size(d[5]) * k and (b - d[4]) % k == 0]
        if arr:
            i0 = (b - arr[-1][4]) // k
            ix = e if re.fullmatch(r'[\w.\[\]]+', e) else '(%s)' % e
            expr_plan[u[0]] = '%s[%s]' % (arr[-1][3], ix if not i0 else '%d + %s' % (i0, ix))
            expr_type[u[0]] = norm_type(arr[-1][2])

    n_uses = sum(1 for u in uses if u[3] in plan)
    n_new = sum(len(v) for v in new_members.values())
    print('%s: %d uses, %d replaced (%d offsets: %d existing members, %d new), %d left' % (
        name, len(uses), n_uses, len(plan), len(plan) - n_new, n_new, len(uses) - n_uses))
    print('  indexed uses replaced: %d' % len(expr_plan))
    if a.report:
        for off, why in sorted(left):
            print('  left 0x%x: %s' % (off, why))
        for off in sorted(plan):
            print('  0x%x -> %s' % (off, plan[off]))
        for u in uses:
            if u[3] is None and u[0] not in expr_plan:
                print('  left (expression): %s' % u[4])
    if not a.apply:
        return 0

    # header: split the pads
    asserts = []
    for p in sorted(new_members, key=lambda p: -[d for d in decl if d[3] == p][0][0]):
        d = [x for x in decl if x[3] == p][0]
        k, indent, end = d[0], d[1], d[4] + dims_size(d[5])
        lines, pos = [], d[4]
        for off, t, sz in sorted(new_members[p]):
            if off > pos:
                lines.append('%schar %s[0x%x];' % (indent, a.pad_fmt % pos, off - pos))
            lines.append('%s%-44s// +0x%x' % (indent, '%s %s;' % (t, a.member_fmt % off), off))
            asserts.append((off, a.member_fmt % off))
            pos = off + sz
        if end > pos:
            lines.append('%schar %s[0x%x];' % (indent, a.pad_fmt % pos, end - pos))
        HL[k:k + 1] = lines
    if asserts:
        b0, b1 = class_body(HL, a.cls)
        HL[b1 + 1:b1 + 1] = ['ENG_ASSERT_OFFSET(%s, %s, 0x%x);' % (a.cls, n, o) for o, n in sorted(asserts)]

    out, last = [], 0
    for u in uses:
        if u[3] in plan or u[0] in expr_plan:
            out.append(src[last:u[0]])
            out.append(a.prefix + (plan[u[3]] if u[3] in plan else expr_plan[u[0]]))
            last = u[1]
            mt = mtype.get(u[3]) if u[3] in plan else expr_type.get(u[0])
            asg = re.match(r'\s*=(?!=)\s*', src[u[1]:])
            if upcast and u[2] == upcast and mt and mt != upcast and asg:
                # a MenuItem* stored into a slot of a derived type: the cast the rest of the code writes
                out.append(asg.group(0) + '(%s)' % mt)
                last = u[1] + asg.end()
    out.append(src[last:])
    new_src = ''.join(out)

    old_hdr = hdr
    if not same:
        open(a.header, 'wb').write(hdr_nl.join(HL).encode('latin-1'))
    open(a.cpp, 'wb').write(new_src.encode('latin-1'))
    rc, txt = po.cl(os.path.abspath(a.cpp), ['/Zs'], tool)
    if rc:
        if not same:
            open(a.header, 'wb').write(old_hdr.encode('latin-1'))
        open(a.cpp, 'wb').write(src.encode('latin-1'))
        print('compile FAILED, reverted:\n' + '\n'.join(l for l in txt.splitlines() if 'error' in l)[:3000])
        return 1
    print('applied; /Zs compile OK')
    return 0


if __name__ == '__main__':
    sys.exit(main())
