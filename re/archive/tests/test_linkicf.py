"""Replay randomized links through link.exe 7.10 and check tools/linkicf.py (the /OPT:ICF model).

Each case builds synthetic objects with COMDAT functions (some identical, some with
relocations to other functions, so folds cascade), optional read-only data COMDATs
(vftable-like) and unreferenced sections, links them as a DLL and compares, for every
section, which section it was folded into (the survivor) with linkicf.fold.  Survivors
are identified by unique marker functions placed before every candidate.
Skipped when link.exe is missing.  docs/link710-icf.md.

Run: python -m pytest re/tests/test_linkicf.py   (links in system temporary directories)
"""
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import coff  # noqa: E402
from coff import CoffObject, Section, Reloc  # noqa: E402
import linkicf  # noqa: E402

LINK = r'E:\tools\vc71\bin\link.exe'
TEXT = coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ | coff.align_flag(16) | coff.SCN_LNK_COMDAT
RDATA = coff.SCN_CNT_INITIALIZED_DATA | coff.SCN_MEM_READ | coff.align_flag(4) | coff.SCN_LNK_COMDAT


def mkobj(path, specs):
    """Write an object of COMDAT sections; specs: [(kind 'code'|'data', name, bytes, [(offset, target)])]."""
    obj = CoffObject()
    secs = []
    for kind, name, data, relocs in specs:
        sec = obj.add_section(Section('.text' if kind == 'code' else '.rdata', TEXT if kind == 'code' else RDATA,
                                      bytes(data)))
        obj.add_section_symbol(sec, comdat_sel=2)
        secs.append((sec, name, relocs, kind))
    syms = {}
    for sec, name, relocs, kind in secs:
        syms[name] = obj.add_symbol(name, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20 if kind == 'code' else 0)
    for sec, name, relocs, kind in secs:
        for off, target in relocs:
            if target not in syms:
                syms[target] = obj.add_symbol(target, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            sec.relocs.append(Reloc(off, syms[target], coff.IMAGE_REL_I386_DIR32))
    obj.save(path)


def link(objs, exports, flags):
    """Link the objects as a DLL in a temporary directory; returns {symbol: address} from the map."""
    d = tempfile.mkdtemp(prefix='icf_')
    try:
        paths = []
        for i, specs in enumerate(objs):
            p = os.path.join(d, 'o%d.obj' % i)
            mkobj(p, specs)
            paths.append(p)
        args = [LINK, '/nologo', '/DLL', '/NOENTRY', '/MACHINE:X86', '/NODEFAULTLIB', '/INCREMENTAL:NO',
                '/BASE:0x10000000', '/OUT:' + os.path.join(d, 't.dll'), '/MAP:' + os.path.join(d, 't.map')] + \
            list(flags) + ['/EXPORT:' + n.lstrip('_') for n in exports] + paths
        r = subprocess.run(args, capture_output=True, text=True, cwd=d)
        if r.returncode:
            raise RuntimeError(r.stdout + r.stderr)
        addr = {}
        for line in open(os.path.join(d, 't.map')):
            m = re.match(r'\s*000[12]:([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8})', line)
            if m:
                addr[m.group(2)] = int(m.group(3), 16)
        return addr
    finally:
        shutil.rmtree(d, ignore_errors=True)


def gen(seed, with_data, with_dead):
    """A random case: (objects for link, the same sections for linkicf.fold, candidate names,
    unreferenced names left out of the exports).  Every candidate follows a unique marker."""
    rnd = random.Random(seed)
    objs = [[] for _ in range(rnd.randint(1, 3))]
    secs, cand, k = [], [], 0
    templates = []
    for _ in range(rnd.randint(2, 6)):
        nrel = rnd.choice([0, 0, 1, 1, 2, 3])
        templates.append((nrel, rnd.choice([6, 11, 16, 21]) if nrel == 0 else 5 * nrel + 1))
    plan = []
    for o in range(len(objs)):
        for _ in range(rnd.randint(2, 9)):
            plan.append((o, 'code') + rnd.choice(templates))
        if with_data:
            for _ in range(rnd.randint(0, 5)):
                plan.append((o, 'rdata', rnd.choice([1, 2, 3]), 0))
    funcs = ['_f%d' % i for i, p in enumerate(plan) if p[1] == 'code']

    def add(o, kind, name, data, relocs):
        objs[o].append((kind, name, data, relocs))
        secs.append({'name': name, 'data': data, 'relocs': [(a, 6, t) for a, t in relocs], 'kind': kind})

    for i, (o, kind, nrel, size) in enumerate(plan):
        k += 1
        if kind == 'code':
            add(o, 'code', '_m%d' % k, b'\xb8' + struct.pack('<I', 100000 + k) + b'\xc3', [])
            if nrel == 0:
                data, relocs = b'\xb8' + struct.pack('<I', rnd.choice([1, 2])) + b'\xc3' + b'\x90' * (size - 6), []
            else:
                data = b'\xb8\0\0\0\0' * nrel + b'\xc3'
                relocs = [(1 + 5 * r, rnd.choice(funcs + ['_m1'])) for r in range(nrel)]
            name = '_f%d' % i
        else:
            add(o, 'rdata', '_r%d' % k, struct.pack('<I', 200000 + k), [])
            data, relocs = bytes(4 * nrel), [(4 * r, rnd.choice(funcs[:4])) for r in range(nrel)]
            name = '_v%d' % i
        add(o, kind, name, data, relocs)
        cand.append(name)
    referenced = {t for s in secs for _, _, t in s['relocs']}
    dead = [n for n in cand if with_dead and n not in referenced and rnd.random() < 0.3]
    for s in secs:
        if s['name'] in dead:
            s['removed'] = True
    return objs, secs, cand, dead


@unittest.skipUnless(os.path.exists(LINK), 'link.exe missing')
class TestICFModel(unittest.TestCase):
    def run_cases(self, seeds, with_data, with_dead, flags):
        # the real survivor of each candidate is the section after the last marker before its
        # map address; the model must name the same one, and some case must actually fold
        folds = 0
        for seed in seeds:
            objs, secs, cand, dead = gen(seed, with_data, with_dead)
            order = [s[1] for o in objs for s in o]
            model = linkicf.fold(secs, data_too='/OPT:ICF' in flags)
            addr = link(objs, [n for n in order if n not in dead], flags)
            for n in cand:
                if n in dead:
                    continue
                pref = '_m' if n.startswith('_f') else '_r'
                marks = sorted((addr[x], x) for x in order if x.startswith(pref))
                prev = max(x for x in marks if x[0] < addr[n])[1]
                real = order[order.index(prev) + 1]
                self.assertEqual(model[n], real, 'seed %d %s' % (seed, n))
                folds += real != n
        self.assertGreater(folds, 0)

    def test_code_opt_ref(self):
        self.run_cases(range(0, 40), False, False, ('/OPT:REF',))

    def test_unreferenced_sections(self):
        self.run_cases(range(100, 140), False, True, ('/OPT:REF',))

    def test_data_explicit_icf(self):
        self.run_cases(range(200, 230), True, False, ('/OPT:REF', '/OPT:ICF'))

    def test_data_not_folded_without_explicit_icf(self):
        self.run_cases(range(300, 320), True, False, ('/OPT:REF',))

    def test_structural_comparison_of_non_candidate_targets(self):
        """Functions whose relocations point at *different* plain non-candidate sections (here
        rdata COMDATs under /OPT:REF) do not fold even when those sections are equal: only
        another bucket's candidates (EH funclets) and associative COMDATs (.xdata$x) are
        compared structurally (link 0x4496e0); other targets must be identical."""
        for seed in range(400, 420):
            rnd = random.Random(seed)
            objs, secs, cand = [[]], [], []
            k = 0
            for i in range(rnd.randint(3, 8)):
                k += 1
                m = '_m%d' % k
                md = b'\xb8' + struct.pack('<I', 100000 + k) + b'\xc3'
                objs[0].append(('code', m, md, []))
                secs.append({'name': m, 'data': md, 'relocs': [], 'kind': 'code'})
                dn = '_t%d' % i
                dd = struct.pack('<I', rnd.choice([1, 2]))
                objs[0].append(('rdata', dn, dd, []))
                secs.append({'name': dn, 'data': dd, 'relocs': [], 'kind': 'rdata'})
                fn = '_f%d' % i
                fd = b'\xb8\0\0\0\0\xc3'
                objs[0].append(('code', fn, fd, [(1, dn)]))
                secs.append({'name': fn, 'data': fd, 'relocs': [(1, 6, dn)], 'kind': 'code'})
                cand.append(fn)
            order = [s[1] for s in objs[0]]
            aux = {s['name']: s for s in secs}
            model = linkicf.fold(secs, aux=aux)
            addr = link(objs, [n for n in order if not n.startswith('_t')], ('/OPT:REF',))
            for n in cand:
                marks = sorted((addr[x], x) for x in order if x.startswith('_m'))
                prev = max(x for x in marks if x[0] < addr[n])[1]
                self.assertEqual(model[n], order[order.index(prev) + 2], 'seed %d %s' % (seed, n))


if __name__ == '__main__':
    unittest.main()
