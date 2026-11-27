"""sh3match: annotations of one TU never bind (by similarity) a compiled function that another
TU of the same image owns, or one identical to the original at another annotated address.

Key case: game\\Locations.cpp's ??_Gout_of_range (0x50b660) calls ??1logic_error, whose surviving
copy is sh3.exe 0x480ff0 (annotated in SH3\\Pages\\PageNetLobby.cpp).  sh3match used to bind
Locations' compiled ??1logic_error to the CNets::Load STUB 0x50c6c0 by similarity, so the call
was checked against 0x50c6c0 and ??_Gout_of_range stayed DIFF.

Run: python -m unittest E:/SH3/re/tests/test_sh3match_crosstu.py -v
Note: the Locations.cpp case runs sh3match normally, so it rewrites that TU's report in the
progress tree (sh3match.PROGRESS, i.e. SH3MATCH_PROGRESS or re/progress) and reads it back; the
SimData cases write their reports into temporary directories under sh3match.TMP_ROOT.
"""
import io
import json
import os
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import sh3match  # noqa: E402

LOCATIONS = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root', 'silenthunter3', 'src', 'game', 'Locations.cpp')
LOCATIONS_TU = r'silenthunter3\src\game\Locations.cpp'
NETLOBBY_TU = r'silenthunter3\src\SH3\Pages\PageNetLobby.cpp'
HAVE_REAL = (os.path.exists(LOCATIONS) and os.path.exists(sh3match.IMAGES['sh3exe'])
             and os.path.exists(os.path.join(sh3match.VC, 'bin', 'cl.exe')))
LOGIC_DTOR = '??1logic_error@std@@UAE@XZ'


class _Reloc:
    def __init__(self, offset, symidx=0, type_=0x14):
        self.offset, self.symidx, self.type = offset, symidx, type_


class _Sec:
    def __init__(self, data, relocs=()):
        self.data, self.relocs = bytes(data), list(relocs)


class _Img:
    """Flat fake image: bytes at base."""
    def __init__(self, base, data):
        self.base, self.data = base, bytes(data)

    def section_of(self, va):
        return None

    def read(self, va, n):
        o = va - self.base
        return self.data[o:o + n]


class _Sym:
    def __init__(self, name):
        self.name = name


class _Obj:
    def __init__(self, names):
        self.symbol_by_index = {i: _Sym(n) for i, n in enumerate(names)}


class ForeignOwners(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        d = os.path.join(self.tmp, 'sh3exe', 'x')
        os.makedirs(d)

        def rep(name, tu, fns):
            with open(os.path.join(d, name), 'w') as f:
                json.dump({'tu': tu, 'image': 'sh3exe', 'functions': fns}, f)
        rep('Lobby.json', r'a\Lobby.cpp', [
            {'address': '00480ff0', 'symbol': LOGIC_DTOR, 'status': 'MATCH'},
            {'address': '00481010', 'symbol': '?what@logic_error@std@@UBEPBDXZ', 'status': 'DIFF'},
            {'address': '00490000', 'symbol': '?Stale@@YAXXZ', 'status': 'MATCH'},     # no longer annotated
            {'address': '00490010', 'symbol': '_$E1', 'status': 'MATCH'}])            # TU-local name
        rep('Loc.json', r'b\Loc.cpp', [{'address': '0050c6c0', 'symbol': LOGIC_DTOR, 'status': 'MATCH'}])
        self.annots = {os.path.normcase(r'a\Lobby.cpp'): {0x480ff0, 0x481010, 0x490010},
                       os.path.normcase(r'b\Loc.cpp'): {0x50c6c0}}

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_other_tus_matches_only(self):
        own = sh3match.foreign_owners('sh3exe', r'b\Loc.cpp', self.annots, self.tmp)
        # only MATCHes at addresses the other TU still annotates, never this TU's own report
        self.assertEqual(own, {LOGIC_DTOR: {0x480ff0}})

    def test_from_the_other_side(self):
        own = sh3match.foreign_owners('sh3exe', r'a\Lobby.cpp', self.annots, self.tmp)
        self.assertEqual(own, {LOGIC_DTOR: {0x50c6c0}})


class ForeignTwins(unittest.TestCase):
    def test_identical_at_other_annotation(self):
        dtor = bytes([0x56, 0x8b, 0xf1, 0xc7, 0x06, 0, 0, 0, 0, 0x5e, 0xc3])   # vftable store: reloc @5
        img = _Img(0x1000, b'\xcc' * 0x10 + bytes([0x56, 0x8b, 0xf1, 0xc7, 0x06, 1, 2, 3, 4, 0x5e, 0xc3]) +
                   b'\xcc' * 0x15 + bytes([0x55, 0x8b, 0xec, 0x83, 0xec, 0x10, 0x56, 0x57, 0x8b, 0xf9, 0xc3]))
        funcs = [('??1length_error@std@@UAE@XZ', _Sec(dtor, [_Reloc(5)])),
                 ('?Load@CNets@@QAEXXZ', _Sec(bytes([0x55, 0x8b, 0xec, 0x90, 0x90])))]
        names = {n for n, s in funcs}
        tw = sh3match.foreign_twins(funcs, names, img, [0x1010, 0x1030])
        self.assertEqual(tw, {'??1length_error@std@@UAE@XZ': {0x1010}})
        # restricted to the given names
        self.assertEqual(sh3match.foreign_twins(funcs, {'?Load@CNets@@QAEXXZ'}, img, [0x1010, 0x1030]), {})


class ImpliedAddresses(unittest.TestCase):
    def test_call_from_exact_binding(self):
        # caller at 0x2000: e8 <rel32> c3, calls the callee at 0x2100
        rel = (0x2100 - (0x2000 + 5)) & 0xFFFFFFFF
        img = _Img(0x2000, bytes([0xe8]) + rel.to_bytes(4, 'little') + b'\xc3')
        obj = _Obj(['caller', 'callee'])
        funcs = [('caller', _Sec(b'\xe8\x00\x00\x00\x00\xc3', [_Reloc(1, symidx=1)])),
                 ('callee', _Sec(b'\xc3'))]
        self.assertEqual(sh3match.implied_addresses(obj, funcs, [(0x2000, 0)], img), {'callee': {0x2100}})


class _DB:
    def address_of(self, name):
        return None


def _rel(src_end, dst):
    return ((dst - src_end) & 0xFFFFFFFF).to_bytes(4, 'little')


def _resolve(funcs, sites, known_foreign=None, max_rounds=8):
    """Bind annotations at `sites` (addresses into a flat image) among byte-identical exact
    candidates: every pair gets the same (phase 0, similarity 1.0, no line distance), so only
    resolve_ties decides.  `funcs` = [(name, bytes, [(reloc offset, target name)])]."""
    names = sorted({t for n, d, rs in funcs for o, t in rs} | {n for n, d, rs in funcs})
    idx = {n: i for i, n in enumerate(names)}
    obj = _Obj(names)
    fl = [(n, _Sec(d, [_Reloc(o, idx[t]) for o, t in rs])) for n, d, rs in funcs]
    base = min(sites)
    size = max(sites) - base + 0x40
    data = bytearray(b'\xcc' * size)
    annots = []
    for addr, code in sorted(sites.items()):
        data[addr - base:addr - base + len(code)] = code
        annots.append(('FUNCTION', addr, 0))
    img = _Img(base, data)
    pairs = []
    for ai, (k, addr, ln) in enumerate(annots):
        for fi, (n, sec) in enumerate(fl):
            if sh3match.similarity(sec, img.read(addr, len(sec.data))) == 1.0:
                pairs.append((0, -1.0, 10 ** 6, ai, fi))
    pairs.sort()
    taken, _ = sh3match.resolve_ties(pairs, annots, fl, obj, img, _DB(), {}, known_foreign or {},
                                     max_rounds=max_rounds)
    return {annots[ai][1]: fl[fi][0] for ai, (fi, s) in taken.items()}


CALL = bytes([0xe8, 0, 0, 0, 0, 0xc3])                       # call <dtor>; ret   (reloc @1)
THUNK38 = bytes([0x83, 0xe9, 0x38, 0xe9, 0, 0, 0, 0])        # sub ecx,0x38; jmp <??_E>  (reloc @4)
THUNK8 = bytes([0x83, 0xe9, 0x08, 0xe9, 0, 0, 0, 0])
DTOR = bytes([0x33, 0xc0, 0xc3])


class TieBreakRounds(unittest.TestCase):
    """SimData RandomUnits.cpp 0x10010960/70: `sub ecx,0x38; jmp 0x100108c0` adjustor thunks.
    The jmp target ??_ECRandomUnitGroup is itself a byte-identical tie, decided only by the
    first reloc-consistency pass; the thunks need a second one (ENGINE_HEADERS.md, 'sh3match
    cross-TU ownership')."""

    FUNCS = [
        ('??_ECOther@@UAEPAXI@Z', CALL, [(1, '??1COther@@UAE@XZ')]),                     # object order: first
        ('??_ECRandomUnitGroup@@UAEPAXI@Z', CALL, [(1, '??1CRandomUnitGroup@@UAE@XZ')]),
        ('??_ECUnit@@WDI@AEPAXI@Z', THUNK38, [(4, '??_ECUnit@@UAEPAXI@Z')]),           # owned elsewhere
        ('??_ECRandomUnitGroup@@WDI@AEPAXI@Z', THUNK38, [(4, '??_ECRandomUnitGroup@@UAEPAXI@Z')]),
        ('??1CRandomUnitGroup@@UAE@XZ', DTOR, []),
    ]
    SITES = {0x1000: CALL[:1] + _rel(0x1005, 0x1100) + CALL[5:],      # ??_E: calls the dtor at 0x1100
             0x1040: THUNK38[:4] + _rel(0x1048, 0x1000),              # thunk: jmp 0x1000
             0x1100: DTOR}
    FOREIGN = {'??_ECUnit@@UAEPAXI@Z': 0x5000}                       # StdAfx's 0x10015640

    def test_fixed_point(self):
        b = _resolve(self.FUNCS, self.SITES, self.FOREIGN)
        self.assertEqual(b[0x1000], '??_ECRandomUnitGroup@@UAEPAXI@Z')
        self.assertEqual(b[0x1040], '??_ECRandomUnitGroup@@WDI@AEPAXI@Z')
        self.assertEqual(b[0x1100], '??1CRandomUnitGroup@@UAE@XZ')

    def test_single_pass_was_wrong(self):
        # the old binder (one reloc pass on first-pass bindings) let object order pick ??_ECUnit's thunk
        b = _resolve(self.FUNCS, self.SITES, self.FOREIGN, max_rounds=1)
        self.assertEqual(b[0x1000], '??_ECRandomUnitGroup@@UAEPAXI@Z')
        self.assertEqual(b[0x1040], '??_ECUnit@@WDI@AEPAXI@Z')


class TieBreakForeignTwin(unittest.TestCase):
    """SimData StdAfx.cpp 0x100156f0 / 0x10017110: StdAfx's ??_ECAirGroup is byte- and
    reloc-identical to ??_ECUnitGroup (both call ~CUnitGroup), but the real ??_ECAirGroup is
    Equipment's 0x100060f0; with it at 0x100156f0 the W7 thunk `sub ecx,8; jmp 0x100156f0` had
    no reloc credit and object order gave it ??_ECTrigClassDestroyed's thunk."""

    FUNCS = [
        ('??_ECAirGroup@@UAEPAXI@Z', CALL, [(1, '??1CUnitGroup@@UAE@XZ')]),
        ('??_ECUnitGroup@@UAEPAXI@Z', CALL, [(1, '??1CUnitGroup@@UAE@XZ')]),
        ('??_ECTrigClassDestroyed@@W7AEPAXI@Z', THUNK8, [(4, '??_ECTrigClassDestroyed@@UAEPAXI@Z')]),
        ('??_ECUnitGroup@@W7AEPAXI@Z', THUNK8, [(4, '??_ECUnitGroup@@UAEPAXI@Z')]),
        ('??1CUnitGroup@@UAE@XZ', DTOR, []),
    ]
    SITES = {0x1000: CALL[:1] + _rel(0x1005, 0x1100) + CALL[5:],
             0x1040: THUNK8[:4] + _rel(0x1048, 0x1000),
             0x1100: DTOR}
    FOREIGN = {'??_ECAirGroup@@UAEPAXI@Z': 0x6000,                   # Equipment's 0x100060f0
               '??_ECTrigClassDestroyed@@UAEPAXI@Z': 0x7000}         # MissionObjects' 0x10002180

    def test_owned_twin_yields(self):
        b = _resolve(self.FUNCS, self.SITES, self.FOREIGN)
        self.assertEqual(b[0x1000], '??_ECUnitGroup@@UAEPAXI@Z')
        self.assertEqual(b[0x1040], '??_ECUnitGroup@@W7AEPAXI@Z')

    def test_reloc_consistency_outranks_ownership(self):
        # OrdnanceUnit 0x1000d0f0: ?Save@COrdnanceUnit@@WCA is also claimed by StdAfx (a CONFLICT);
        # its jmp agrees with this TU's ?Save binding, so it must keep the site
        funcs = [('?Load@CUnit@@WCA@AEXPAXPAD@Z', THUNK8, [(4, '?Load@CUnit@@UAEXPAXPAD@Z')]),
                 ('?Save@COrdnanceUnit@@WCA@AEXPAXPAD@Z', THUNK8, [(4, '?Save@COrdnanceUnit@@UAEXPAXPAD@Z')]),
                 ('?Save@COrdnanceUnit@@UAEXPAXPAD@Z', DTOR, [])]
        sites = {0x1040: THUNK8[:4] + _rel(0x1048, 0x1100), 0x1100: DTOR}
        b = _resolve(funcs, sites, {'?Save@COrdnanceUnit@@WCA@AEXPAXPAD@Z': 0x9000})
        self.assertEqual(b[0x1040], '?Save@COrdnanceUnit@@WCA@AEXPAXPAD@Z')


SIMDATA = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root', 'silenthunter3', 'src', 'SimData')
HAVE_SIMDATA = (os.path.exists(os.path.join(SIMDATA, 'RandomUnits.cpp')) and os.path.exists(sh3match.IMAGES['simdata'])
                and os.path.exists(os.path.join(sh3match.VC, 'bin', 'cl.exe')))


@unittest.skipUnless(HAVE_SIMDATA, 'needs cl 13.10, SimData.dll and the source tree')
class SimDataThunksReal(unittest.TestCase):
    """Real case: the live SimData sources and progress reports (reports of this run go to a
    scratch directory, the live ones are only read)."""

    def run_tu(self, name):
        """sh3match one SimData TU with its report in a scratch dir; {address: report row}."""
        os.makedirs(sh3match.TMP_ROOT, exist_ok=True)
        tmp = tempfile.mkdtemp(prefix='t_crosstu.', dir=sh3match.TMP_ROOT)
        old = sh3match.REPORT_DIR
        sh3match.REPORT_DIR = tmp
        try:
            with redirect_stdout(io.StringIO()):
                sh3match.main([os.path.join(SIMDATA, name + '.cpp')])
            rep = sh3match.load_json(os.path.join(tmp, 'simdata', 'silenthunter3', 'src', 'SimData', name + '.json'))
        finally:
            sh3match.REPORT_DIR = old
            shutil.rmtree(tmp, ignore_errors=True)
        return {int(f['address'], 16): f for f in rep['functions']}

    def need(self, name, addrs):
        ann = {ad for k, ad, ln in sh3match.annotations(os.path.join(SIMDATA, name + '.cpp'))}
        if not addrs <= ann:
            self.skipTest('%s.cpp no longer annotates %s' % (name, ', '.join(map(hex, sorted(addrs - ann)))))

    def test_randomunits_thunks(self):
        self.need('RandomUnits', {0x100108c0, 0x10010960, 0x10010970})
        by = self.run_tu('RandomUnits')
        self.assertEqual(by[0x100108c0].get('symbol'), '??_ECRandomUnitGroup@@UAEPAXI@Z')
        for ad in (0x10010960, 0x10010970):
            self.assertTrue(by[ad].get('symbol', '').startswith('??_ECRandomUnitGroup@@W'), by[ad])
            self.assertEqual(by[ad].get('status'), 'MATCH')

    def test_stdafx_unitgroup(self):
        self.need('StdAfx', {0x100156f0, 0x10017110})
        if sh3match.foreign_owners('simdata', r'silenthunter3\src\SimData\StdAfx.cpp').get(
                '??_ECAirGroup@@UAEPAXI@Z') != {0x100060f0}:
            self.skipTest("Equipment.cpp has no MATCH for ??_ECAirGroup at 0x100060f0 in progress")
        by = self.run_tu('StdAfx')
        self.assertEqual(by[0x100156f0].get('symbol'), '??_ECUnitGroup@@UAEPAXI@Z')
        self.assertEqual(by[0x10017110].get('symbol'), '??_ECUnitGroup@@W7AEPAXI@Z')
        self.assertEqual(by[0x10017110].get('status'), 'MATCH')


@unittest.skipUnless(HAVE_REAL, 'needs cl 13.10, sh3.exe.vanilla and the source tree')
class LocationsOutOfRange(unittest.TestCase):
    """Real case (depends on the live source tree and PageNetLobby's progress report)."""

    def setUp(self):
        ann = {ad for k, ad, ln in sh3match.annotations(LOCATIONS)}
        if not {0x50b660, 0x50c6c0} <= ann:
            self.skipTest('Locations.cpp no longer annotates 0x50b660 / 0x50c6c0')
        owners = sh3match.foreign_owners('sh3exe', LOCATIONS_TU)
        if owners.get(LOGIC_DTOR) != {0x480ff0}:
            self.skipTest('PageNetLobby.cpp has no MATCH for ~logic_error at 0x480ff0 in progress')

    def test_logic_error_dtor_owned_by_pagenetlobby(self):
        self.assertIn(0x480ff0, sh3match.image_annotations('sh3exe')[os.path.normcase(NETLOBBY_TU)])

    def test_binding_and_call_target(self):
        with redirect_stdout(io.StringIO()):
            sh3match.main([LOCATIONS])
        with open(os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.dirname(LOCATIONS_TU), 'Locations.json')) as f:
            rep = json.load(f)
        by = {int(f['address'], 16): f for f in rep['functions']}
        # ~logic_error is never bound to the CNets::Load STUB
        self.assertNotEqual(by[0x50c6c0].get('symbol'), LOGIC_DTOR)
        self.assertNotIn(LOGIC_DTOR, {f.get('symbol') for f in rep['functions']})
        # and the scalar deleting dtor's call resolves to 0x480ff0: no reloc error, MATCH
        g = by[0x50b660]
        self.assertEqual(g.get('symbol'), '??_Gout_of_range@std@@UAEPAXI@Z')
        self.assertEqual(g.get('reloc_errors'), [])
        self.assertEqual(g.get('status'), 'MATCH')


class UnreferencedTwinLast(unittest.TestCase):
    """PageNetResults 0x48dae0: `_Copy_backward_opt` (an unreferenced ANY COMDAT, kept as a
    candidate by the annotation-line rule) and `copy_backward` (called by _Insert_n) are
    byte-identical; the binding goes to the referenced copy, the one link keeps."""

    def _sec(self, data, relocs=(), sel=2):
        s = _Sec(data, relocs)
        s.is_comdat, s.comdat_sel, s.name = True, sel, '.text'
        return s

    def test_referenced_copy_wins(self):
        body = bytes([0x8b, 0x44, 0x24, 0x04, 0xc3])
        obj = _Obj(['leaf_opt', 'copy_backward', 'insert_n'])
        leaf, cb = self._sec(body), self._sec(body)
        caller = self._sec(b'\xe8\x00\x00\x00\x00\xc3', [_Reloc(1, symidx=1)])
        obj.sections = [leaf, cb, caller]
        funcs = [('leaf_opt', leaf), ('copy_backward', cb)]   # object order: the leaf first
        img = _Img(0x3000, body)
        annots = [('FUNCTION', 0x3000, 0)]
        pairs = sorted((0, -1.0, 10 ** 6, 0, fi) for fi in range(2))
        taken, _ = sh3match.resolve_ties(pairs, annots, funcs, obj, img, _DB(), {}, {})
        self.assertEqual(funcs[taken[0][0]][0], 'copy_backward')

    def test_both_unreferenced_keeps_order(self):
        body = bytes([0x33, 0xc0, 0xc3])
        obj = _Obj(['a', 'b'])
        a, b = self._sec(body), self._sec(body)
        obj.sections = [a, b]
        funcs = [('a', a), ('b', b)]
        taken, _ = sh3match.resolve_ties(sorted((0, -1.0, 10 ** 6, 0, fi) for fi in range(2)),
                                         [('FUNCTION', 0x3000, 0)], funcs, obj, _Img(0x3000, body), _DB(), {}, {})
        self.assertEqual(funcs[taken[0][0]][0], 'a')


if __name__ == '__main__':
    unittest.main()
