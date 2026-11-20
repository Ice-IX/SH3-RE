"""Generate the C++ text of a Particles.act runtime-class constructor's ExportClass(...) expression
from the tree recovered by pt_props.py, with every `new(__FILE__, __LINE__)` on its original line.

Usage: pt_gen.py <ctor-va> --first-line N --cls Ctl [--list Name=Struct ...] [--members]
  --first-line   line number of the first output line (the line holding `ExportClass(`)
  --cls          struct of the top-level offsets; --list maps a CListProp name to its element struct
  --members      print the members per struct (offset, name, size, type) instead of the code

Offsets are written as OFS(Struct, member) (member names m_<Group><Name>, see name_of); the
element CCopyProp of an array has offset 0.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pt_props  # noqa: E402


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def sval(a, k):
    v = a.get(k)
    if isinstance(v, dict):
        return v['str']
    return None


# groups laid out as {Value, Variation, ScaleKey OverLife[n]} (ParticleParam in ParticleGenerator.h)
PARAM_GROUPS = {'Creation': 'Rate', 'Velocity': 'Velocity', 'Weight': 'Weight', 'Size': 'Size',
                'Opacity': 'Opacity', 'Spin': 'SpinAngle'}


def name_of(group, name):
    if group in PARAM_GROUPS:
        if name == PARAM_GROUPS[group]:
            return 'm_%s.Value' % group
        if name in ('Variation', 'OverLife'):
            return 'm_%s.%s' % (group, name)
    return 'm_' + name


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('va')
    ap.add_argument('--image', default=pt_props.DEFAULT)
    ap.add_argument('--first-line', type=int, required=True)
    ap.add_argument('--cls', required=True)
    ap.add_argument('--list', action='append', default=[])
    ap.add_argument('--members', action='store_true')
    ap.add_argument('--indent', default='    ')
    a = ap.parse_args(argv)
    lists = dict(x.split('=') for x in a.list)
    nodes, root = pt_props.run(a.image, int(a.va, 16))
    members = {}

    lines = ['']
    cur = [a.first_line]

    def put(s):
        lines[-1] += s

    def goto(line):
        if line < cur[0]:
            raise SystemExit('line %d after %d' % (line, cur[0]))
        while cur[0] < line:
            lines.append(a.indent * 2)
            cur[0] += 1

    def val(v):
        if isinstance(v, dict):
            return None
        return v

    def node(i, struct, group, inarray):
        # emit `new(__FILE__, __LINE__) Cls(...)` for node i, on its EngAlloc line (goto)
        n = nodes[i]
        x = n['args']
        goto(n['line'])
        cls = n['cls']
        name = sval(x, 'name')
        put('new(__FILE__, __LINE__) %s(' % cls)
        args = []

        def ofs():
            off = x['offset']
            if inarray or (cls == 'CGroupProp' and off == 0) or name is None:
                if off:
                    raise SystemExit('offset %#x in array/group at line %d' % (off, n['line']))
                return '0'
            m = name_of(group, name)
            members.setdefault(struct, {})[off] = (m, n.get('size'), cls, sval(x, 'type'), x.get('size'))
            return 'OFS(%s, %s)' % (struct, m)

        def s(k):
            v = sval(x, k)
            return cstr(v) if v is not None else 'NULL'

        if cls == 'CCopyProp':
            args = [s('name'), s('type'), s('comment'), ofs(), str(x['size'])]
        elif cls == 'CInstanceProp':
            lst = x['list']
            lst = '(sRuntimeInstance **)&%s::globallist' % lst[1].split('@')[1] if isinstance(lst, (list, tuple)) else str(lst)
            args = [s('name'), s('type'), s('comment'), ofs(), lst, 'NULL', 'NULL']
            members.setdefault(struct, {})[x['offset']] = (name_of(group, name), None, cls, sval(x, 'type'), 4)
        elif cls == 'CGroupProp':
            args = [s('name'), s('comment'), ofs()]
        elif cls == 'CArrayProp':
            args = [s('name'), s('comment'), ofs(), str(x['count']), '%#x' % x['elemSize']]
            members[struct][x['offset']] = members[struct][x['offset']][:4] + (x['count'] * x['elemSize'],)
        elif cls == 'CListProp':
            el = lists[name]
            m = name_of(group, name)
            args = [s('name'), s('comment'), 'OFS(%s, %s)' % (struct, 'm_p' + name),
                    'OFS(%s, %s)' % (struct, 'm_n' + name), 'sizeof(%s)' % el]
            members.setdefault(struct, {})[x['offset']] = ('m_p' + name, None, cls, el, 4)
            members.setdefault(struct, {})[x['countOffset']] = ('m_n' + name, None, 'count', 'int', 4)
        put(', '.join(args) + ', ')
        if cls in ('CGroupProp', 'CArrayProp', 'CListProp'):
            c = x['child']
            if isinstance(c, dict):
                if cls == 'CListProp':
                    node(c['node'], lists[name], '', False)
                elif cls == 'CArrayProp':
                    node(c['node'], struct, group, True)
                else:
                    node(c['node'], struct, name or group, False)
            else:
                put('NULL')
            put(', ')
        nx = x['next']
        if isinstance(nx, dict):
            node(nx['node'], struct, group, inarray)
        else:
            put('NULL')
        put(')')

    put('ExportClass(%s, %s, (RuntimeCategory)%d,' % (cstr(root['name']), cstr(root['comment']), root['category']))
    node(root['props'], a.cls, '', False)
    put(');')
    if a.members:
        for st, ms in members.items():
            print('struct %s' % st)
            for off in sorted(ms):
                print('  +%#05x %-28s %s' % (off, ms[off][0], ms[off][2:]))
        return
    for ln in lines:
        print(ln.rstrip())


if __name__ == '__main__':
    main(sys.argv[1:])
