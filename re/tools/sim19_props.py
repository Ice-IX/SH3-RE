r"""SH3Sim.act: recover the property tree of a runtime-class constructor (all-allocations-succeed path,
symbolic execution as tools/pt_props.py) and print the C++ `ExportClass(...)` expression in the style of
the written SH3Sim class ctors (nested `new CxxxProp(..., next)`, raw `(void *)0xNN` offsets).

SH3Sim's class ctors allocate with `EngAlloc(size, 0, 0)` (EngOperators' plain `new`) and may first call
the base class ctor (a direct call, reported).  Usage:

    python re/tools/sim19_props.py <ctor-va> [--tree]
"""
import argparse
import os
import re
import sys

import capstone
import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\SH3Sim.act'

CTORS = {
    'CCopyProp': ['name', 'type', 'comment', 'offset', 'size', 'next'],
    'CArrayProp': ['name', 'comment', 'offset', 'count', 'elemSize', 'child', 'next'],
    'CGroupProp': ['name', 'comment', 'offset', 'child', 'next'],
    'CListProp': ['name', 'comment', 'offset', 'countOffset', 'elemSize', 'child', 'next'],
    'CAllocListProp': ['name', 'comment', 'offset', 'countOffset', 'elemSize', 'child', 'next'],
    'CInstanceProp': ['name', 'type', 'comment', 'offset', 'list', 'resolved', 'child', 'next'],
    'CAllocStrProp': ['name', 'comment', 'offset', 'next'],
    'CStrProp': ['name', 'comment', 'offset', 'size', 'next'],
}


def run(path, start):
    """Symbolically execute the class constructor at `start` (allocations succeed); collects one
    node per `new CxxxProp(...)` and the ExportClass root."""
    pe = pefile.PE(path)
    img = Image(path)
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            if i.name:
                iat[i.address] = i.name.decode()

    def cstr(va):
        b = img.read(va, 600)
        return b[:b.find(b'\0')].decode('latin1')

    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    regs = {'esp': 0}
    for r in ('eax', 'ebx', 'ecx', 'edx', 'esi', 'edi', 'ebp'):
        regs[r] = ('in', r)
    mem = {}
    nodes = []
    pc = start
    base_calls = []

    def val(s):
        s = s.strip()
        if s in regs:
            return regs[s]
        m = re.match(r'dword ptr \[esp(?: \+ (0x[0-9a-f]+|\d+))?\]$', s)
        if m:
            return mem.get(regs['esp'] + (int(m.group(1), 0) if m.group(1) else 0))
        m = re.match(r'dword ptr \[(0x[0-9a-f]+)\]$', s)
        if m:
            a = int(m.group(1), 16)
            return ('imp', iat[a]) if a in iat else ('mem', a)
        if re.match(r'^(0x[0-9a-f]+|\d+)$', s):
            return int(s, 0)
        m = re.match(r'dword ptr \[(e[a-z]{2})\]$', s)
        if m and isinstance(regs.get(m.group(1)), tuple) and regs[m.group(1)][0] == 'imp':
            return ('val', regs[m.group(1)][1])
        return ('?', s)

    def setv(d, v):
        d = d.strip()
        if re.match(r'^e[a-z]{2}$', d):
            regs[d] = v
            return
        m = re.match(r'dword ptr \[esp(?: \+ (0x[0-9a-f]+|\d+))?\]$', d)
        if m:
            mem[regs['esp'] + (int(m.group(1), 0) if m.group(1) else 0)] = v

    steps = 0
    while True:
        steps += 1
        if steps > 40000:
            raise SystemExit('runaway')
        ins = next(md.disasm(img.read(pc, 16), pc))
        pc = ins.address + ins.size
        mn, ops = ins.mnemonic, ins.op_str
        if mn == 'push':
            regs['esp'] -= 4
            mem[regs['esp']] = val(ops)
        elif mn == 'pop':
            regs[ops] = mem.get(regs['esp'])
            regs['esp'] += 4
        elif mn == 'sub' and ops.startswith('esp,'):
            regs['esp'] -= int(ops.split(',')[1], 0)
        elif mn == 'add' and ops.startswith('esp,'):
            regs['esp'] += int(ops.split(',')[1], 0)
        elif mn == 'mov':
            d, s = [x.strip() for x in ops.split(',', 1)]
            setv(d, val(s))
        elif mn == 'lea':
            d, s = [x.strip() for x in ops.split(',', 1)]
            regs[d] = ('lea', s)
        elif mn == 'xor':
            d, s = [x.strip() for x in ops.split(',', 1)]
            if d == s:
                regs[d] = 0
        elif mn in ('cmp', 'test', 'nop') or (mn.startswith('j') and mn != 'jmp'):
            pass
        elif mn == 'jmp':
            pc = int(ops, 16)
        elif mn == 'call':
            f = val(ops)
            name = f[1] if isinstance(f, tuple) and f[0] == 'imp' else None
            if name == '?EngAlloc@@YAPAXIPBDH@Z':
                size = mem[regs['esp']]
                nodes.append({'id': len(nodes), 'size': size, 'cls': None, 'args': None})
                regs['eax'] = ('node', len(nodes) - 1)
            elif name and name.startswith('??0') and name[3:].split('@')[0] in CTORS:
                cls = name[3:].split('@')[0]
                pars = CTORS[cls]
                args = [mem[regs['esp'] + 4 * k] for k in range(len(pars))]
                regs['esp'] += 4 * len(pars)
                o = regs['ecx']
                if not (isinstance(o, tuple) and o[0] == 'node'):
                    raise SystemExit('ctor on %r at %08x' % (o, ins.address))
                nodes[o[1]]['cls'] = cls
                nodes[o[1]]['args'] = dict(zip(pars, args))
                regs['eax'] = o
            elif name == '??0CRuntimeProps@@QAE@XZ':
                base_calls.append((ins.address, name))
            elif name and name.startswith('?ExportClass'):
                args = [mem[regs['esp'] + 4 * k] for k in range(4)]
                return nodes, {'name': cstr(args[0]), 'comment': cstr(args[1]), 'category': args[2],
                               'props': args[3]}, base_calls, cstr
            elif name is None and re.match(r'^0x[0-9a-f]+$', ops):
                base_calls.append((ins.address, int(ops, 16)))
                regs['esp'] += 0   # base ctor: this on the stack, `ret 4`
                regs['esp'] += 4
            else:
                raise SystemExit('unknown call %s at %08x' % (ops, ins.address))
        elif mn == 'ret':
            raise SystemExit('ret before ExportClass')
        else:
            raise SystemExit('unhandled %s %s at %08x' % (mn, ops, ins.address))


def lit(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t') + '"'


def gen(nodes, root, cstr, indent='    '):
    """C++ text of the nested `new CxxxProp(..., next)` expression for the tree under root."""
    def s(v):
        if v == 0 or v is None:
            return '""' if v == 0 else '0'
        return lit(cstr(v))

    def strarg(v):
        return lit(cstr(v)) if isinstance(v, int) and v else ('0' if v == 0 else repr(v))

    def off(v, cast='(void *)'):
        if v == 0:
            return '0'
        return '%s0x%X' % (cast, v) if isinstance(v, int) else repr(v)

    def lst(v):
        if isinstance(v, tuple) and v[0] == 'imp':
            m = re.match(r'\?(\w+)@(\w+)@@', v[1])
            return '(sRuntimeInstance **)&%s::%s' % (m.group(2), m.group(1)) if m else v[1]
        if isinstance(v, tuple) and v[0] == 'val':
            m = re.match(r'\?(\w+)@(\w+)@@', v[1])
            return '(sRuntimeInstance **)%s::%s' % (m.group(2), m.group(1)) if m else v[1]
        if isinstance(v, tuple) and v[0] == 'lea':
            return 'LEA(%s)' % v[1]
        return repr(v) if v else '0'

    def rec(v, depth):
        if v == 0 or v is None:
            return '0'
        if not (isinstance(v, tuple) and v[0] == 'node'):
            return repr(v)
        n = nodes[v[1]]
        a, c = n['args'], n['cls']
        pad = indent * depth
        if c == 'CCopyProp':
            head = 'new CCopyProp(%s, %s, %s, %s, %d,' % (strarg(a['name']), strarg(a['type']), strarg(a['comment']),
                                                          off(a['offset']), a['size'])
            return '\n%s%s%s)' % (pad, head, rec(a['next'], depth))
        if c == 'CStrProp':
            head = 'new CStrProp(%s, %s, %s, %d,' % (strarg(a['name']), strarg(a['comment']), off(a['offset']), a['size'])
            return '\n%s%s%s)' % (pad, head, rec(a['next'], depth))
        if c == 'CAllocStrProp':
            head = 'new CAllocStrProp(%s, %s, %s,' % (strarg(a['name']), strarg(a['comment']), off(a['offset'], '(char **)'))
            return '\n%s%s%s)' % (pad, head, rec(a['next'], depth))
        if c == 'CGroupProp':
            head = 'new CGroupProp(%s, %s, %s,' % (strarg(a['name']), strarg(a['comment']), off(a['offset']))
            return '\n%s%s%s,%s)' % (pad, head, rec(a['child'], depth + 1), rec(a['next'], depth))
        if c in ('CListProp', 'CAllocListProp'):
            head = 'new %s(%s, %s, %s, %s, %d,' % (c, strarg(a['name']), strarg(a['comment']), off(a['offset']),
                                                  off(a['countOffset']), a['elemSize'])
            return '\n%s%s%s,%s)' % (pad, head, rec(a['child'], depth + 1), rec(a['next'], depth))
        if c == 'CArrayProp':
            head = 'new CArrayProp(%s, %s, %s, %d, %d,' % (strarg(a['name']), strarg(a['comment']), off(a['offset']),
                                                          a['count'], a['elemSize'])
            return '\n%s%s%s,%s)' % (pad, head, rec(a['child'], depth + 1), rec(a['next'], depth))
        if c == 'CInstanceProp':
            head = 'new CInstanceProp(%s, %s, %s, %s,' % (strarg(a['name']), strarg(a['type']), strarg(a['comment']),
                                                         off(a['offset']))
            return '\n%s%s\n%s    %s, %s, %s,%s)' % (pad, head, pad, lst(a['list']), lst(a['resolved']),
                                                   rec(a['child'], depth + 1), rec(a['next'], depth))
        return '/* %s %r */' % (c, a)

    return 'ExportClass(%s, %s, (RuntimeCategory)%d,%s);' % (lit(root['name']), lit(root['comment']),
                                                            root['category'], rec(root['props'], 2))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('va')
    ap.add_argument('--image', default=IMAGE)
    a = ap.parse_args(argv)
    nodes, root, base, cstr = run(a.image, int(a.va, 16))
    for at, to in base:
        print('// base call at %08x -> %s' % (at, to if isinstance(to, str) else '%08x' % to))
    print('// %d nodes' % len(nodes))
    print(gen(nodes, root, cstr))


if __name__ == '__main__':
    main(sys.argv[1:])
