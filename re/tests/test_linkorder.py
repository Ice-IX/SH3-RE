"""Replay randomized links through link.exe 7.10 and check tools/linkorder.py.

Run: python -m unittest E:/SH3/re/tests/test_linkorder.py -v
Each case builds synthetic import libraries (link /lib /def), static libraries
whose members reference imports and each other (forcing several search
rounds), and command-line objects with duplicate references; it then compares
the real image's per-DLL IAT order, DLL IAT order, import-directory order and
.text order (objects, static members, import thunks) with linkorder.predict.
Skipped when link.exe is missing.  Each case links in its own tempfile.mkdtemp() directory (so
TEMP/TMP decide where; point them at a private directory to keep the system temp clean).
"""
import os
import random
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
import linkorder  # noqa: E402

LINK = r'E:\tools\vc71\bin\link.exe'
HAVE_LINK = os.path.exists(LINK)
TEXT = coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ | coff.align_flag(4)
MARK = b'\x0fOB'
MODULES = ['KERNEL32.dll', 'Kernel.dll', 'USER32.dll', 'Utils.dll', 'MissionEngine.dll', 'MessageNet.dll',
           'movietex.act', 'ADVAPI32.dll', 'SimData.dll']


def mkobj(path, syms, oid):
    """Write an object whose .text starts with marker `oid` and calls / jumps through every
    undefined symbol of syms [(name, defined)], so its position and references show in the image."""
    obj = CoffObject()
    code = bytearray(MARK + struct.pack('<H', oid))
    sec = obj.add_section(Section('.text', TEXT, b''))
    obj.add_section_symbol(sec)
    for name, defined in syms:
        if defined:
            obj.add_symbol(name, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        else:
            s = obj.add_symbol(name, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            if name.startswith('__imp_'):
                code += b'\xff\x15'
                sec.relocs.append(Reloc(len(code), s, coff.IMAGE_REL_I386_DIR32))
            else:
                code += b'\xe8'
                sec.relocs.append(Reloc(len(code), s, coff.IMAGE_REL_I386_REL32))
            code += b'\0' * 4
    code += b'\xc3'
    sec.data = bytearray(code)
    sec.size = len(code)
    coff.comp_id_symbol(obj, 96, 3077)
    obj.save(path)


def run(args, cwd):
    r = subprocess.run([LINK] + args, capture_output=True, text=True, cwd=cwd)
    if r.returncode:
        raise RuntimeError(r.stdout[-2000:])
    return r.stdout


class Case:
    """One randomized link experiment."""

    def __init__(self, seed, d):
        """Draw the DLLs and their exports, static libraries with cross-referencing members,
        command-line objects, an optional static member merged into an import library, and the
        library order."""
        self.rng = rng = random.Random(seed)
        self.d = d
        self.oid = {}            # model id -> marker id
        self.opt_ref = rng.random() < 0.3
        big = seed % 3 == 0       # larger cases exercise the quicksort path
        mods = rng.sample(MODULES, rng.randint(2, 5))
        self.imports = {}        # module -> [func names]
        for m in mods:
            tag = linkorder.dll_base(m).lower()[:3]
            self.imports[m] = ['%s_f%d' % (tag, i) for i in range(rng.randint(5, 40 if big else 14))]
        all_imps = [(m, f) for m in mods for f in self.imports[m]]

        def imp_ref():
            m, f = rng.choice(all_imps)
            return ('__imp__' + f) if rng.random() < 0.5 else ('_' + f)

        # static libraries
        nstat = rng.randint(1, 3)
        self.statics = []        # [(libname, [(member_id, syms)])]
        stat_syms = []
        for s in range(nstat):
            members = []
            for j in range(rng.randint(2, 6)):
                defs = ['_S%d_%d_%d' % (s, j, k) for k in range(rng.randint(1, 2))]
                members.append([('S%d' % s, j), defs])
                stat_syms += defs
            self.statics.append(('S%d' % s, members))
        # member references (filled after all static symbols exist)
        for lname, members in self.statics:
            for m in members:
                mid, defs = m
                syms = [(n, True) for n in defs]
                for _ in range(rng.randint(0, 4)):
                    if rng.random() < 0.55:
                        syms.append((imp_ref(), False))
                    else:
                        t = rng.choice(stat_syms)
                        if t not in defs:
                            syms.append((t, False))
                rng.shuffle(syms)
                m[1] = syms
        # objects
        nobj = rng.randint(1, 4)
        self.objects = []
        for i in range(nobj):
            syms = [('_entry', True)] if i == 0 else []
            for _ in range(rng.randint(2, 45 if big else 9)):
                if rng.random() < 0.6:
                    syms.append((imp_ref(), False))
                else:
                    syms.append((rng.choice(stat_syms), False))
            if i > 0:
                syms.append(('_obj%d' % i, True))
            self.objects.append(syms)
        if self.opt_ref:          # keep every object alive under /opt:ref
            for i in range(1, nobj):
                self.objects[0].append(('_obj%d' % i, False))
        # one static member may be merged into an import library (msvcrt-style)
        self.merge = None
        if rng.random() < 0.4:
            s = rng.randrange(nstat)
            members = self.statics[s][1]
            if len(members) > 1:
                self.merge = (rng.choice(mods), members.pop())
        # library order
        self.libs = [('imp', m) for m in mods] + [('stat', i) for i in range(nstat)]
        rng.shuffle(self.libs)

    # ------------------------------------------------------------------ build
    def model_libraries(self):
        out = []
        for kind, x in self.libs:
            if kind == 'imp':
                lib = linkorder.import_library(x, ['_' + f for f in self.imports[x]])
                if self.merge and self.merge[0] == x:
                    mid, syms = self.merge[1]
                    lib.update(linkorder.static_library([(mid, syms)]))
            else:
                lib = linkorder.static_library([(mid, syms) for mid, syms in self.statics[x][1]])
            out.append(lib)
        return out

    def build_and_link(self):
        """Write the objects, make the import libraries (/lib /def) and static libraries, link,
        and return read(exe)."""
        d = self.d
        n = 1
        objpaths = []
        for i, syms in enumerate(self.objects):
            p = os.path.join(d, 'o%d.obj' % i)
            mkobj(p, syms, n)
            self.oid[('obj', i)] = n
            n += 1
            objpaths.append(p)

        def member_obj(mid, syms):
            nonlocal n
            p = os.path.join(d, '%s_m%d.obj' % mid)
            mkobj(p, syms, n)
            self.oid[tuple(mid)] = n
            n += 1
            return p

        libpaths = {}
        for m, funcs in self.imports.items():
            base = linkorder.dll_base(m)
            deff = os.path.join(d, base + '.def')
            with open(deff, 'w') as f:
                f.write('LIBRARY "%s"\nEXPORTS\n' % m)
                for fn in funcs:
                    f.write('  %s\n' % fn)
            lib = os.path.join(d, base + '.lib')
            run(['/lib', '/nologo', '/machine:x86', '/def:' + deff, '/out:' + lib], d)
            if self.merge and self.merge[0] == m:
                mo = member_obj(*self.merge[1])
                lib2 = os.path.join(d, base + '_x.lib')
                run(['/lib', '/nologo', '/out:' + lib2, lib, mo], d)
                lib = lib2
            libpaths[('imp', m)] = lib
        for i, (lname, members) in enumerate(self.statics):
            paths = [member_obj(mid, syms) for mid, syms in members]
            lib = os.path.join(d, lname + '.lib')
            run(['/lib', '/nologo', '/out:' + lib] + paths, d)
            libpaths[('stat', i)] = lib
        exe = os.path.join(d, 't.exe')
        run(['/nologo', '/entry:entry', '/subsystem:console', '/fixed',
             '/opt:ref' if self.opt_ref else '/opt:noref', '/out:' + exe] + objpaths +
            [libpaths[l] for l in self.libs], d)
        return self.read(exe)

    def read(self, exe):
        """The observed orders: per-DLL IAT names, DLLs by IAT position, import descriptors, and
        the .text sequence of object markers and import thunks."""
        import pefile
        pe = pefile.PE(exe)
        iat, addr, desc, ft = {}, {}, [], {}
        for dsc in pe.DIRECTORY_ENTRY_IMPORT:
            m = dsc.dll.decode()
            desc.append(m)
            ft[m] = dsc.struct.FirstThunk
            iat[m] = [i.name.decode() for i in dsc.imports]
            for i in dsc.imports:
                addr[i.address] = (m, i.name.decode())
        mods = sorted(ft, key=ft.get)
        s = pe.sections[0]
        text = s.get_data()[:s.Misc_VirtualSize]
        seq, i = [], 0
        while i < len(text):
            if text[i:i + 3] == MARK:
                seq.append(struct.unpack_from('<H', text, i + 3)[0])
                i += 5
            elif text[i:i + 2] == b'\xff\x25':
                seq.append(('thunk',) + addr[struct.unpack_from('<I', text, i + 2)[0]])
                i += 6
            else:
                i += 1
        pe.close()
        return {'iat': iat, 'iat_modules': mods, 'descriptors': desc, 'text': seq}

    def predicted(self):
        p = linkorder.predict(self.objects, self.model_libraries(), opt_ref=self.opt_ref)
        text = []
        for t in p['text']:
            if t[0] == 'thunk':
                text.append(('thunk', t[1], t[2][1:]))
            else:
                text.append(self.oid[tuple(t)])
        iat = {m: [f[1:] for f in fs] for m, fs in p['iat'].items()}
        return {'iat': iat, 'iat_modules': p['iat_modules'], 'descriptors': p['descriptors'], 'text': text,
                'rounds': max(r for r, _, _ in p['pulls'])}


SEEDS = list(range(1000, 1020))


@unittest.skipUnless(HAVE_LINK, 'link.exe 7.10 not available')
class LinkOrderReplay(unittest.TestCase):
    def test_randomized(self):
        rounds = []
        for seed in SEEDS:
            with self.subTest(seed=seed):
                d = tempfile.mkdtemp(prefix='linkorder%d_' % seed)
                try:
                    case = Case(seed, d)
                    real = case.build_and_link()
                    pred = case.predicted()
                    rounds.append(pred['rounds'])
                    self.assertEqual(pred['iat'], real['iat'])
                    self.assertEqual(pred['iat_modules'], real['iat_modules'])
                    self.assertEqual(pred['descriptors'], real['descriptors'])
                    self.assertEqual(pred['text'], real['text'])
                finally:
                    shutil.rmtree(d, ignore_errors=True)
        self.assertGreaterEqual(sum(1 for r in rounds if r > 1), 3, 'too few multi-round cases')

    def test_known_orders(self):
        """Hand-measured single-DLL / two-DLL permutations (synthetic AA/BB)."""
        def iat(pulls):
            seq = []
            for mod, n in pulls:
                seq += [(mod, i) for i in range(n)] + [(mod, None)]
            return linkorder.iat_from_pull_order(seq)
        self.assertEqual(iat([('AA', 6)])['AA'], [1, 2, 3, 4, 5, 0])
        self.assertEqual(iat([('AA', 8)])['AA'], list(range(8)))
        self.assertEqual(iat([('BB', 3), ('AA', 6)])['AA'], [1, 5, 4, 3, 0, 2])
        self.assertEqual(iat([('BB', 3), ('CC', 3), ('AA', 6)])['AA'], [1, 0, 3, 5, 4, 2])
        self.assertEqual(iat([('BB', 3), ('CC', 3), ('AA', 6)])['CC'], [1, 0, 2])
        self.assertEqual(iat([('BB', 2), ('AA', 4)])['AA'], [3, 2, 0, 1])

    def test_invert_iat(self):
        rng = random.Random(7)
        seq = []
        for r in range(3):
            for m in ['Kernel.dll', 'KERNEL32.dll', 'Utils.dll', 'movietex.act']:
                seq += [(m, '%s%d_%d' % (m, r, i)) for i in range(rng.randint(0, 60))]
                if r == 0:
                    seq.append((m, None))
        real = linkorder.iat_from_pull_order(seq)
        keys = [m if f else (m, None) for m, f in seq]
        self.assertEqual(linkorder.invert_iat(keys, real), seq)


if __name__ == '__main__':
    unittest.main()
