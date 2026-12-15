"""Recover the property tree built by a Particles.act runtime-class constructor
(FastParticleGeneratorClass 0x10001000, ParticleGeneratorClass 0x100046c0) by symbolic execution of
its all-allocations-succeed path: every `new(__FILE__, __LINE__) CxxxProp(...)` gives one node with
its EngAlloc line, class (from the imported constructor) and arguments; the final ExportClass call
gives the root.

Usage: pt_props.py <ctor-va> [--image path] [--tree] [--json out.json]
  --tree   print the tree (default)
The JSON form (list of nodes, root last) is the input of pt_gen.py.
"""
import argparse
import json
import os
import re
import struct
import sys

import capstone
import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402

DEFAULT = r'E:\SH3\vanilla\steam\Particles.act'

# imported constructor -> (class, parameter names in declaration order)
CTORS = {
    'CCopyProp': ['name', 'type', 'comment', 'offset', 'size', 'next'],
    'CArrayProp': ['name', 'comment', 'offset', 'count', 'elemSize', 'child', 'next'],
    'CGroupProp': ['name', 'comment', 'offset', 'child', 'next'],
    'CListProp': ['name', 'comment', 'offset', 'countOffset', 'elemSize', 'child', 'next'],
    'CInstanceProp': ['name', 'type', 'comment', 'offset', 'list', 'resolved', 'child', 'next'],
    'CAllocStrProp': ['name', 'comment', 'offset', 'next'],
    'CStrProp': ['name', 'comment', 'offset', 'size', 'next'],
}


class Node:
    def __init__(self, nid, line, size):
        self.id, self.line, self.size = nid, line, size
        self.cls = None
        self.args = None
        self.vft = None


def run(path, start):
    """Symbolically execute the constructor at `start`; returns (node dicts, root node id)."""
    pe = pefile.PE(path)
    img = Image(path)
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            iat[i.address] = i.name.decode()

    def cstr(va):
        b = img.read(va, 400)
        return b[:b.find(b'\0')].decode('latin1')

    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    regs = {'esp': 0}
    for r in ('eax', 'ebx', 'ecx', 'edx', 'esi', 'edi', 'ebp'):
        regs[r] = ('in', r)
    mem = {}
    nodes = []
    pc = start
    root = None
    steps = 0

    def val(op_str):
        op_str = op_str.strip()
        if op_str in regs:
            return regs[op_str]
        m = re.match(r'dword ptr \[esp(?: \+ (0x[0-9a-f]+|\d+))?\]$', op_str)
        if m:
            off = int(m.group(1), 0) if m.group(1) else 0
            return mem.get(regs['esp'] + off)
        m = re.match(r'dword ptr \[(0x[0-9a-f]+)\]$', op_str)
        if m:
            a = int(m.group(1), 16)
            if a in iat:
                return ('imp', iat[a])
            return ('mem', a)
        if re.match(r'^(0x[0-9a-f]+|\d+)$', op_str):
            return int(op_str, 0)
        raise ValueError(op_str)

    def setv(dst, v):
        dst = dst.strip()
        if dst in regs or re.match(r'^e[a-z]{2}$', dst):
            regs[dst] = v
            return
        m = re.match(r'dword ptr \[esp(?: \+ (0x[0-9a-f]+|\d+))?\]$', dst)
        if m:
            off = int(m.group(1), 0) if m.group(1) else 0
            mem[regs['esp'] + off] = v
            return
        m = re.match(r'dword ptr \[(e[a-z]{2})(?: \+ (0x[0-9a-f]+))?\]$', dst)
        if m:   # vftable store into an object
            o = regs.get(m.group(1))
            if isinstance(o, tuple) and o[0] == 'node' and not m.group(2):
                nodes[o[1]].vft = v
            return
        raise ValueError(dst)

    while True:
        steps += 1
        if steps > 20000:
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
        elif mn == 'xor':
            d, s = [x.strip() for x in ops.split(',', 1)]
            if d == s:
                regs[d] = 0
        elif mn in ('cmp', 'test', 'je', 'jne', 'nop', 'lea') or mn.startswith('j') and mn != 'jmp':
            pass
        elif mn == 'jmp':
            pc = int(ops, 16)
        elif mn == 'call':
            f = val(ops)
            name = f[1] if isinstance(f, tuple) and f[0] == 'imp' else None
            if name == '?EngAlloc@@YAPAXIPBDH@Z':
                size, _file, line = (mem[regs['esp'] + k] for k in (0, 4, 8))
                n = Node(len(nodes), line, size)
                nodes.append(n)
                regs['eax'] = ('node', n.id)
            elif name and name.startswith('??0') and name[3:].split('@')[0] in CTORS:
                cls = name[3:].split('@')[0]
                pars = CTORS[cls]
                args = [mem[regs['esp'] + 4 * k] for k in range(len(pars))]
                regs['esp'] += 4 * len(pars)
                o = regs['ecx']
                if not (isinstance(o, tuple) and o[0] == 'node'):
                    raise SystemExit('ctor on %r at %08x' % (o, ins.address))
                n = nodes[o[1]]
                n.cls = cls
                n.args = dict(zip(pars, args))
                regs['eax'] = o
            elif name == '??0CRuntimeProps@@QAE@XZ':
                pass
            elif name and name.startswith('?ExportClass'):
                args = [mem[regs['esp'] + 4 * k] for k in range(4)]
                root = {'name': cstr(args[0]), 'comment': cstr(args[1]), 'category': args[2],
                        'props': args[3][1]}
                break
            else:
                raise SystemExit('unknown call %s at %08x' % (ops, ins.address))
        elif mn == 'ret':
            raise SystemExit('ret before ExportClass')
        else:
            raise SystemExit('unhandled %s %s at %08x' % (mn, ops, ins.address))

    def conv(k, v):
        if isinstance(v, tuple) and v[0] == 'node':
            return {'node': v[1]}
        if k in ('name', 'type', 'comment') and isinstance(v, int) and v:
            return {'str': cstr(v), 'va': v}
        if k == 'resolved' or k == 'list':
            return v
        return v

    out = []
    for n in nodes:
        out.append({'id': n.id, 'line': n.line, 'size': n.size, 'cls': n.cls, 'vft': n.vft,
                    'args': {k: conv(k, v) for k, v in n.args.items()}})
    return out, root


def show(nodes, root):
    """Print the tree from root: one line per node (EngAlloc line, class, name, offset, comment)."""
    def rec(i, depth, base):
        n = nodes[i]
        a = n['args']
        extra = ''
        if n['cls'] in ('CArrayProp',):
            extra = ' [%d x %#x]' % (a['count'], a['elemSize'])
        elif n['cls'] == 'CListProp':
            extra = ' list(count@%#x, elem %#x)' % (a['countOffset'], a['elemSize'])
        elif n['cls'] in ('CCopyProp', 'CInstanceProp'):
            extra = ' %r size %s' % (a['type']['str'] if isinstance(a['type'], dict) else a['type'], a.get('size'))
        cm = a['comment']['str'][:60] if isinstance(a['comment'], dict) else a['comment']
        print('%s%4d %-13s %-22s +%#x%s  /* %s */' % ('  ' * depth, n['line'], n['cls'], a['name']['str'] if isinstance(a['name'], dict) else a['name'],
                                                       a['offset'], extra, cm))
        if isinstance(a.get('child'), dict):
            rec(a['child']['node'], depth + 1, 0)
        if isinstance(a.get('next'), dict):
            rec(a['next']['node'], depth, base)

    print('%s %r category %d' % (root['name'], root['comment'], root['category']))
    rec(root['props'], 1, 0)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('va')
    ap.add_argument('--image', default=DEFAULT)
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    nodes, root = run(a.image, int(a.va, 16))
    show(nodes, root)
    if a.json:
        json.dump({'nodes': nodes, 'root': root}, open(a.json, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
