"""Image-level regression test: relink sh3.exe from blobs + real libraries and
compare with the vanilla image (re/layouts/sh3exe.py, docs/sh3exe-link.md).

Slow (one full link.exe run, about a minute).  Skipped when the inputs are
missing or SH3_SKIP_SLOW=1.

State (2026-10-22): 4,151 differing bytes.  The load order of all 651 imports
is exactly the original's (hint/name table identical); the residue is the IAT
and INT order and the [IAT] operands, which also depend on 61 imports that the
original link loaded and then discarded with /OPT:REF (docs/sh3exe-link.md).
test_byte_identical is therefore an expected failure; test_residue_bounded
guards against regressions until the residue is solved.  (That state is historical:
the current bound is KNOWN_RESIDUE below, 951 bytes, all in the IAT/INT order and the
[IAT] operands; see the top handover of docs/sh3exe-link.md.)

Run: python -m pytest re/tests/test_relink_sh3exe.py   (or python re/tests/test_relink_sh3exe.py)
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); SH3_SKIP_SLOW=1 skips;
RELINK_TMP / RELINK_KEEP (scratch root, see relinktmp.py).  The test sets SH3_HYBRID,
RELINK_BUILD and BUILDTUS_OUT itself, inside its private scratch directory.
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import struct
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'sh3exe.py')
VANILLA = r'E:\SH3\vanilla\sh3.exe.vanilla'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
KNOWN_RESIDUE = 951  # differing bytes of the best relink so far: IAT/INT order + [IAT] operands only
IAT = (0x51d000, 0x51da74)

_results = {}


def relink_once(hybrid=True):
    """Relink (cached per mode).  hybrid=False links pure blobs (SH3_HYBRID=0)."""
    if hybrid not in _results:
        import relink
        out = relinktmp.mkdtemp('sh3relink_')
        buf = io.StringIO()
        # everything the build writes stays in this process's private directory: the layout's
        # BUILD (insertion_order.json, implibs, coverage) and buildtus' compiled TU objects
        # (two runs compiling the same TU into one shared path raced: an empty .obj)
        env = {'SH3_HYBRID': '1' if hybrid else '0',
               'RELINK_BUILD': os.path.join(out, 'build'), 'BUILDTUS_OUT': os.path.join(out, 'tus')}
        old, old_env = sys.stdout, {k: os.environ.get(k) for k in env}
        sys.stdout = buf
        os.environ.update(env)
        import buildtus
        old_out, buildtus.OUT = buildtus.OUT, env['BUILDTUS_OUT']   # already imported: rebind too
        try:
            rc = relink.main([LAYOUT, '--out', out])
        finally:
            sys.stdout = old
            buildtus.OUT = old_out
            for k, v in old_env.items():
                if v is None:
                    os.environ.pop(k, None)
                else:
                    os.environ[k] = v
        _results[hybrid] = dict(out=out, rc=rc, report=buf.getvalue(), build=env['RELINK_BUILD'],
                                exe=os.path.join(out, os.path.basename(VANILLA)))
    return _results[hybrid]


@unittest.skipUnless(os.path.exists(VANILLA) and os.path.exists(LINK), 'inputs (vanilla image, link.exe) missing')
@unittest.skipIf(os.environ.get('SH3_SKIP_SLOW') == '1', 'slow test skipped (SH3_SKIP_SLOW=1)')
class RelinkSh3Exe(unittest.TestCase):
    def diff_bytes(self):
        r = relink_once()
        self.assertTrue(os.path.exists(r['exe']), r['report'])
        a = open(VANILLA, 'rb').read()
        b = open(r['exe'], 'rb').read()
        self.assertEqual(len(a), len(b))
        return a, b, [i for i in range(len(a)) if a[i] != b[i]]

    def test_hybrid_build(self):
        """Phase 2: every reconstructed TU's MATCH functions come from compiled source
        (pieces E, G, A, B), and the image is byte-for-byte the same as the pure-blob link."""
        from coff import CoffObject
        h = relink_once(True)
        texts = 0
        for tu in ('E.input', 'E.Timer'):
            obj = CoffObject.load(os.path.join(h['out'], tu + '.obj'))
            texts += len([s for s in obj.sections if s.name == '.text'])
        self.assertGreaterEqual(texts, 12, 'compiled functions were not spliced into E')
        import json
        # the private build's coverage (it used to read the shared build\relink\sh3exe copy)
        with open(os.path.join(h['build'], 'hybrid_coverage.json')) as f:
            cov = json.load(f)
        # 2026-11-10: 745,542-747,217 of 1,163,146 .text bytes from compiled source on fresh
        # objects (was "> 100000"); 2026-11-11: 754,128-754,212 (new MATCH functions from the
        # source agents), bound raised from 740000; it leaves room for a few KB of source churn.
        # 2026-11-11 (later): 842,025 (841,032 spliced MATCH functions; full members now count with their
        # whole .text range, +993 bytes of padding/unannotated code): bound raised to 835000
        # 2026-11-11 (evening): 868,647 (867,091 spliced) with 23 full members: bound raised to 860000
        # 2026-11-11 (late night): 878,484 (876,023 spliced, 87,026 in full members) with 33 full members:
        # bound raised to 870000 (still leaves ~8 KB for source churn)
        # 2026-11-12: 881,233 (878,429 spliced, 98,066 in full members) with 37 full members (+ Replay/
        # SaveInGame/SingleMission/PeriscopeState): bound raised to 873000 (~8 KB for source churn)
        # 2026-11-12 (later): 894,890 (892,086 spliced, 98,066 in full members), 37 members, after the source
        # passes pb20-pb26 (new MATCHes, the CareerUtils/CampaignUtils and Mission TU splits): bound 886000
        # 2026-11-13: 895,897 (893,093 spliced, 98,066 in full members), 37 members, after the vftable-override
        # and CMisUnitsConfig source fixes and CrewAI ComputeDeckGunAim's MATCH: bound 888000 (~8 KB for churn)
        # 2026-11-13 (later): 896,763 (893,959 spliced, 98,066 in full members), 37 members, after the MisTDC
        # SendCommand and MisUnits CDestroyedUnits/CMessageFinder source items: bound 889000 (~8 KB for churn)
        # 2026-11-13 (pb35): 897,933 (895,129 spliced, 98,066 in full members), 37 members, after pb34's +1,170 MATCH
        # bytes (the type-helper pass); pb35's alias renames left it unchanged: bound 890000 (~8 KB for churn)
        # 2026-11-14 (lk16): 914,120 (911,316 spliced, 98,066 in full members), 37 members, after the pb38 permuter
        # and the par* source rounds (MATCH 3834 -> 3853, +16,187 bytes: exactly the from-source gain): bound 906000
        # 2026-11-15 (fableC2): 938,676 on fresh objects after the fable round (MATCH 3859 -> 3876, 938,158 bytes):
        # bound 930000
        # 2026-11-15 (fableC3): 949,546 (946,742 spliced, 98,066 in full members) after the fable rounds 3 / 4:
        # bound 942000
        # 2026-11-15 (fableC4): 951,773 (948,969 spliced, 98,066 in full members) after the fable rounds 4 / 5:
        # bound 949000
        # 2026-11-15 (fableC5): 961,360 (958,556 spliced, 98,066 in full members) after the fable rounds 5 / 6
        # (EvaluateTarget, PageBarracks UpdateCrew ..): bound 958000
        # 2026-11-15 (fableC6): 965,723 (962,919 spliced, 98,066 in full members) after the fable rounds 6 / 7:
        # bound 962000
        # 2026-11-15 (fableL1): 973,757 after the X2 / S1 / S2 round: bound 970000
        # 2026-11-16 (fableL5): 987,294 (984,500 spliced, 98,066 in full members): bound 983000
        # 2026-11-17 (fableL6): 990,626 (987,832 spliced, 98,066 in full members; the other agents' MATCH bytes): bound 987000
        # 2026-11-17 (fableL7): 996,228 (993,434 spliced, 98,066 in full members; CSeaWaves::Update through the Sea
        # split and the other agents' MATCH bytes): bound 992000
        # 2026-11-17 (fableL10): 1,000,299 (997,505 spliced, 98,066 in full members; fableX11's MATCH bytes): bound 996000
        # 2026-11-17 (fableL12): 1,006,538 (1,003,744 spliced, 98,066 in full members; fableS12's / fableX13's MATCH bytes): bound 1002000
        # 2026-11-17 (fableL17): 1,012,829 (1,010,035 spliced, 98,066 in full members; fableS14's Serialize rows): bound 1008000
        self.assertGreater(cov['compiled_bytes'], 1008000)
        self.assertGreaterEqual(cov['compiled_bytes'], cov['spliced_bytes'])
        b = relink_once(False)
        self.assertEqual(open(h['exe'], 'rb').read(), open(b['exe'], 'rb').read())

    def test_atl_from_atls_lib(self):
        """The ATL code comes from the genuine ATL 7.1 atls.lib (atlbase.obj, atlstr.obj),
        and atlbase.obj's discarded COMDAT pulls the phantom import MSVCR71 realloc."""
        log = open(os.path.join(relink_once()['out'], 'link.log'), encoding='latin1').read()
        self.assertIn('Loaded atls.lib(atlbase.obj)', log)
        self.assertIn('Loaded atls.lib(atlstr.obj)', log)
        self.assertEqual(log.count('Loaded atls.lib('), 2)
        self.assertIn('Found _realloc', log)
        import phantomfit
        self.assertNotIn('realloc', phantomfit.image_iat(relink_once()['exe'])['MSVCR71.dll'])

    def test_per_tu_objects(self):
        """E is linked as its four command-line TU objects (Main.cpp, Window.cpp and input.cpp
        as their genuine compiled objects; input.obj gets its Kernel.dll phantom stub inserted right
        after its EngAlloc reference), and G/A/B/C as one library per TU member (address
        order); the image equals the unsplit, all-blob link.  2026-11-11: that phantom's name is a
        placeholder (sInput's operator=); ??_U is refuted, because Kernel.lib's ??_U member collides
        (LNK2005) with the inline ??_U COMDAT of Dials/KeyCmd/SH3Commands."""
        r = relink_once()
        rsp = open(os.path.join(r['out'], 'link.rsp')).read()
        for tu in ('E.input.obj', 'E.Timer.obj'):
            self.assertIn(tu, rsp)
        for tu in ('Main.obj', 'Window.obj'):
            self.assertIn(os.path.join('tus', 'silenthunter3', 'src', 'SH3', tu), rsp)
        from coff import CoffObject
        names = [x.name for x in CoffObject.load(os.path.join(r['out'], 'E.input.obj')).symbols]
        self.assertEqual(names.index('__imp_??4sInput@@QAEAAU0@ABU0@@Z'),
                         names.index('__imp_?EngAlloc@@YAPAXIPBDH@Z') + 1)
        self.assertNotIn('__imp_??_U@YAPAXIPBDH@Z', names)
        self.assertIn('$phantom_E_input_0', names)
        self.assertIn('G.Mission_MisNet.lib', rsp)
        # 2026-11-11: a data-only TU (no functions) is a member too (DATA_ONLY_MEMBERS): GunSightNames.cpp's
        # g_szShellNames table right after GunSight
        self.assertLess(rsp.index('G.Menu_GunSight.lib'), rsp.index('G.Menu_GunSightNames.lib'))
        self.assertLess(rsp.index('G.Menu_GunSightNames.lib'), rsp.index('G.Menu_ListModelCtl.lib'))
        self.assertGreater(rsp.count('\\G.'), 100)
        log = open(os.path.join(r['out'], 'link.log'), encoding='latin1').read()
        # ICF folds Main's empty IgnoreMessage into MenuGroup::OnClose at 0x4c4d80, as originally
        import relink
        out = relinktmp.mkdtemp('sh3relink_blob_')
        old = sys.stdout
        sys.stdout = io.StringIO()
        env = {'SH3_FULL': '0', 'SH3_SPLIT': '0',     # private dirs as in relink_once
               'RELINK_BUILD': os.path.join(out, 'build'), 'BUILDTUS_OUT': os.path.join(out, 'tus')}
        old_env = {k: os.environ.get(k) for k in env}
        os.environ.update(env)
        import buildtus
        old_out, buildtus.OUT = buildtus.OUT, env['BUILDTUS_OUT']
        try:
            relink.main([LAYOUT, '--out', out])
        finally:
            sys.stdout = old
            buildtus.OUT = old_out
            for k, v in old_env.items():
                if v is None:
                    os.environ.pop(k, None)
                else:
                    os.environ[k] = v
        a = open(r['exe'], 'rb').read()
        b = open(os.path.join(out, os.path.basename(VANILLA)), 'rb').read()
        ref = open(VANILLA, 'rb').read()
        diff = lambda x: sum(1 for i in range(len(ref)) if x[i] != ref[i])
        # the genuine Main.obj gets the WSOCK32 ordinal order right, so it is closer
        self.assertLessEqual(diff(a), diff(b))

    def test_phantom_imports(self):
        """The phantom imports (layouts/sh3exe_phantoms.json, plus atls.lib's realloc)
        are loaded and dropped: link.exe loads 712 import members (the original Rich
        header's Import0 count) for 651 IAT entries, and the model with the phantoms
        predicts the relink's IAT exactly."""
        import json
        import phantomfit
        r = relink_once()
        log = open(os.path.join(r['out'], 'link.log'), encoding='latin1').read()
        loaded = 0
        pending = None
        for line in log.split('Finished pass 1')[0].splitlines():
            if 'Found ' in line:
                pending = line.split('Found ', 1)[1]
            elif 'Loaded ' in line and pending is not None:
                member = line.rsplit('(', 1)[-1].rstrip(')').strip()
                if member.lower().endswith(('.dll', '.act')) and '__IMPORT_DESCRIPTOR' not in pending                         and '__NULL_IMPORT_DESCRIPTOR' not in pending and 'NULL_THUNK' not in pending:
                    loaded += 1
                pending = None
        self.assertEqual(loaded, 712)
        seq = phantomfit.sequence()
        spec = json.load(open(os.path.join(RE, 'layouts', 'sh3exe_phantoms.json')))
        ph = []
        for x in spec:
            i = seq.index(tuple(x['anchor']))
            ph.append((i + 1 if x['side'] > 0 else i, x['anchor'][0]))
        iat = phantomfit.image_iat(r['exe'])
        best = min(sum(phantomfit.mismatches(phantomfit.predict(ph, ms_null=m), iat).values())
                   for m in range(330, 375))
        self.assertEqual(best, 0)

    def test_insertion_order_pinned(self):
        r"""Every surviving import is still inserted by the same member (TU) as in the
        pinned snapshot, and the layout needs the same early references.  A source edit
        that changes which TU first references an import shows up here.  After an
        intended change, refresh the pin:
            copy build\relink\sh3exe\insertion_order.json tests\data\sh3exe_insertion_order.json
        (a plain `relink.py layouts/sh3exe.py` writes it there; the test reads its private copy)"""
        import json
        got = json.load(open(os.path.join(relink_once()['build'], 'insertion_order.json')))
        pin = json.load(open(os.path.join(HERE, 'data', 'sh3exe_insertion_order.json')))
        moved = [(a[0], a[1], a[2], b[2]) for a, b in zip(pin['imports'], got['imports']) if a != b]
        self.assertEqual(moved, [], 'imports now inserted by another member: %s' % moved[:10])
        self.assertEqual(got['early_refs'], pin['early_refs'])

    def test_full_member_keeps_early_refs(self):
        """2026-11-11: a full member keeps the layout's early references (FULL_EARLY_REFS) as plain
        undefined externals in its object's symbol table.  PageCareerMain inserted CxxThrowException ..
        fseek (code /OPT:REF dropped) before its own _itoa; without them _itoa came last in MSVCR71's IAT
        block when CareerMain was full.
        2026-11-17 (fableL8): PageCareerMain.cpp calls `itoa` (the old CRT name, oldnames.lib), as the original's
        object must have: sh3.exe's load order has `_itoa` first at MapGrid.obj, behind its fseek, so no page object
        in front of it names `__imp___itoa` (the exact-array link's import model, docs/sh3exe-link.md).  The object
        now names `__imp__itoa`; the early references still stand in front of it."""
        from coff import CoffObject
        p = os.path.join(relink_once()['out'], 'G.SH3_Pages_PageCareerMain.obj')
        names = [s.name for s in CoffObject.load(p).symbols if s.secnum == 0]
        self.assertNotIn('__imp___itoa', names)
        for a, b in (('__imp___CxxThrowException@8', '__imp__memmove'), ('__imp__memmove', '__imp__fseek'),
                     ('__imp__fseek', '__imp__itoa')):
            self.assertLess(names.index(a), names.index(b), (a, b))

    @staticmethod
    def _layout_value(name):
        """A top-level assignment of the layout, read from its source (loading the layout compiles every TU)."""
        import ast
        with open(LAYOUT, encoding='latin1') as f:
            tree = ast.parse(f.read())
        for node in tree.body:
            if isinstance(node, ast.Assign) and getattr(node.targets[0], 'id', None) == name:
                return ast.literal_eval(node.value)
        raise AssertionError('no %s in the layout' % name)

    def test_fitted_icf_nodes_match_the_array(self):
        """2026-11-18 (fableL23; docs/icf-rule.md): the layout's FITTED_ICF_NODES (FITTED link device) fit one ICF
        array only.  The fingerprint of the default link's `.text` array (owner, relocation count, size of every
        node in order, tools/icf_steer.fingerprint) must be the one the layout records.  It changes when a full
        member is added or removed or a code COMDAT of the link changes its size or relocation count: then every
        fold survivor is redrawn."""
        import icf_steer
        nodes = self._layout_value('FITTED_ICF_NODES')
        self.assertTrue(nodes and all(len(n) == 3 for v in nodes.values() for n in v), nodes)
        want = self._layout_value('FITTED_ICF_ARRAY')
        got = icf_steer.fingerprint(relink_once()['out'])
        self.assertEqual(got, want, (
            "\n\nThe default link's ICF array is not the one layouts/sh3exe.py FITTED_ICF_NODES were searched for "
            "(a full member was added / removed, or a code COMDAT of a full member changed its size or relocation "
            "count).\n  * If test_icf_survivors_with_fitted_nodes still passes and the relink is at the known "
            "residue, the survivors happened to hold: record the new fingerprint (FITTED_ICF_ARRAY = '%s').\n"
            "  * Otherwise RE-SEARCH the nodes: the three steps in the comment above FITTED_ICF_NODES "
            "(tools/run_members_frozen.py with SH3_FITTED_ICF=0, tools/icf_steer.py --nodes, relink, "
            "--fingerprint).\n" % got))

    def test_icf_survivors_with_fitted_nodes(self):
        """2026-11-18 (fableL23): since Sensors + WaterObject (39 full members), and then 13 more members that
        take part in no fold group (52), the default link has the FITTED steering nodes of the layout's
        FITTED_ICF_NODES again (the user's decision; docs/icf-rule.md); the 13 groups and survivors below are
        unchanged, and without the nodes seven of them flip.  If this fails after a
        change to a full member, re-search the nodes (see test_fitted_icf_nodes_match_the_array).
        History, when the test was `test_icf_survivors_without_fitted_nodes`:
        2026-11-11: with PageGuiReplay full (its Action/Draw overrides fold into the $icf_ carves of
        CPageFore::Action 0x476980 and the PageTDC Draw 0x47fab0), the default link needs no FITTED ICF
        steering node, and link's /OPT:ICF keeps the original's survivor in every fold group.  Later the
        same day: 9 full members (+ NetLogin/NetMissionSettings, + Main/NetGameSettings, each pair promoted
        together), 7 fold groups, still all with the original survivor.  Then 12 (+ PeriscopePage/CareerMain/
        Help, promoted as a set): the same 7 groups and survivors.  16 (+ 20mmGun/Campaign/Logs/NetFinal):
        9 groups, the two new ones with the original copies as survivors."""
        log = open(os.path.join(relink_once()['out'], 'link.log'), encoding='latin1').read().splitlines()
        groups = {}
        for i, line in enumerate(log):
            if 'Selected symbol' in line:
                sel, rep, j = log[i + 1].strip(), [], i + 3
                while j < len(log) and log[j].strip() and 'Selected symbol' not in log[j]:
                    rep.append(log[j].strip())
                    j += 1
                groups[sel] = rep
        want = [('?OnClose@MenuGroup@@UAEXXZ) from G.Mission_MisNet.lib', ["'.text' from Main.obj"]),
                ('__setargv from msvcrt.lib(dllargv.obj)', ['__matherr from msvcrt.lib(merr.obj)']),
                ('$icf_516bd0 from B.sh3commands_InOutCmd_AI_SM_Actions.lib', ['?SetFont@MenuText@@UAEXH@Z']),
                ('$icf_4af2b0 from G.Menu_ListModelCtl.lib', ['?GetFont@MenuText@@UAEHXZ']),
                ('$icf_47fab0 from G.SH3_Pages_PageTDC.lib', ['?Draw@CPageGuiReplay@@', '?Draw@CPageSpectator@@']),
                ('$icf_476980 from G.SH3_Pages_PageMissionOrder.lib', ['?Action@CPageGuiReplay@@',
                                                                       '?Action@CPageNetGameSettings@@',
                                                                       '?Action@CPageBinocular@@']),
                # 2026-11-11: PageNetLogin + PageNetMissionSettings full (promoted together); the latter's
                # Refresh folds into the original's copy, CPageCareerHist::Refresh's twin in NetClassament
                ('$icf_48f060 from G.SH3_Pages_PageNetClassament.lib', ['?Refresh@CPageNetMissionSettings@@']),
                # 2026-11-11 (later): + 20mmGun/Campaign/Logs/NetFinal (promoted together); 20mmGun's Refresh folds
                # into 37mmGun's original copy, NetFinal's Action into NetLogin's (0x486a30)
                # 2026-11-11 (evening, 29 members): + GunSight/MenuUtils/Binocular/Deckgun/Interior/PatrolHist:
                # Deckgun's Refresh and Binocular's Action join these two groups (original survivors)
                ('$icf_478a60 from G.SH3_Pages_Page37mmGun.lib', ['?Refresh@CPage20mmGun@@', '?Refresh@CPageDeckgun@@']),
                # 2026-11-11 (evening): + Dials/TerrainPal/UnitUtils/Credits/Exterior/SetPlayerName/Settings
                # (promoted together): Credits' Action joins NetLogin's copy, SetPlayerName's Refresh folds
                # into CPageSettingsMenu::Refresh (0x451f30, the original survivor)
                ('(?Action@CPageNetLogin@@UAEXM@Z) from G.SH3_Pages_PageNetLogin.lib', ['?Action@CPageNetFinal@@',
                                                                                         '?Action@CPageCredits@@']),
                ('(?Refresh@CPageSettingsMenu@@UAEXXZ) from G.SH3_Pages_PageSettingsMenu.lib',
                 # 2026-11-11 (late night, 33 members): + MisSelection/GameplaySettings/NetMain/Videosettings:
                 # Videosettings' Refresh joins this group too (0x451f30, the original survivor)
                 ['?Refresh@CPageSetPlayerName@@', '?Refresh@CPageVideosettings@@']),
                # 2026-11-12 (37 members): + Replay/SaveInGame/SingleMission/PeriscopeState (promoted together):
                # the {-1, IsKindOf(-1)} slot pair folds into the original copies (Logging 0x4b7940, PageUboat
                # 0x456ee0), ~CMissionUnitList into ~CReplayList (0x4708c0)
                ('$icf_4b7940 from G.Mission_Logging.lib', ['?GetClassID@CReplayEntry@@']),
                ('$icf_456ee0 from G.SH3_Pages_PageUboat.lib', ['?IsKindOf@CReplayEntry@@']),
                ('(??1CReplayList@@QAE@XZ) from G.SH3_Pages_PageReplay.lib', ['??1CMissionUnitList@@'])]
        # the merr pair (one body; the image is the same whichever name link.log reports as selected:
        # __setargv on the 33-member layout, __matherr on the 37-member one, both at 0x517af6)
        for k in list(groups):
            if '__matherr from msvcrt.lib(merr.obj)' in k and any('__setargv' in r for r in groups[k]):
                groups['__setargv from msvcrt.lib(dllargv.obj)'] = ['__matherr from msvcrt.lib(merr.obj)']
                del groups[k]
        self.assertEqual(len(groups), len(want), groups)
        for sel, reps in want:
            hit = [k for k in groups if sel in k]
            self.assertEqual(len(hit), 1, (sel, groups))
            got = groups[hit[0]]
            self.assertEqual(len(got), len(reps), (sel, got))
            for r in reps:
                self.assertTrue(any(r in g for g in got), (sel, r, got))

    def test_type_helper_fold_groups(self):
        """2026-11-13 (pb35): the fold groups of PageMuseum's type helpers (tools/icf_compose.py TYPE_HELPER_GROUPS).
        Only PageMuseum defines IsSubmarineType/IsSurfaceType/IsAirType (out of line, selection NODUPLICATES,
        0 relocations); MisEvTrigObj's and MisContacts' differently named inlines (selection ANY) have the same
        bytes and key, so link's /OPT:ICF folds them (the original survivors are Museum's 0x4672e0/0x467300/
        0x467320; ours depend on the whole array's qsort) and no object defines one name both ways (LNK2005,
        DropShadowedComdat)."""
        import ast
        import glob
        import coff
        import linkicf
        from coff import CoffObject
        src = open(os.path.join(RE, 'tools', 'icf_compose.py')).read()
        node = next(n for n in ast.parse(src).body if isinstance(n, ast.Assign)
                    and getattr(n.targets[0], 'id', '') == 'TYPE_HELPER_GROUPS')
        groups = ast.literal_eval(node.value)
        defs = {}
        for p in glob.glob(os.path.join(relink_once()['out'], 'tus', '**', '*.obj'), recursive=True):
            o = CoffObject.load(p)
            for s in o.sections:
                if not s.chars & 0x20:
                    continue
                for cs in o.symbols:
                    if cs.secnum == s.index and cs.sclass == coff.SYM_CLASS_EXTERNAL and cs.value == 0:
                        defs.setdefault(cs.name, []).append(
                            (os.path.basename(p), s.comdat_sel if s.is_comdat else 0, bytes(s.data), len(s.relocs)))
        secs = []
        for surv, (va, size, inl) in groups.items():
            self.assertEqual([(d[0], d[1], len(d[2]), d[3]) for d in defs.get(surv, [])],
                             [('PageMuseum.obj', 1, size, 0)], surv)
            body = defs[surv][0][2]
            secs.append({'name': surv, 'data': body, 'relocs': []})
            for n in inl:
                for obj, sel, data, nrel in defs.get(n, []):
                    self.assertEqual((sel, data, nrel), (2, body, 0), (n, obj))
                    secs.append({'name': n, 'data': data, 'relocs': []})
        # one group per helper; which copy survives is link's qsort choice over the whole array (a race: the real
        # link of members + PageMuseum + MisEvTrigObj selects MisEvTrigObj's IsSubmarineClass/IsWarshipClass), so
        # only the grouping is asserted here, not the survivor
        fm = linkicf.fold(secs)
        for surv, (va, size, inl) in groups.items():
            for n in inl:
                if n in fm:
                    self.assertEqual(fm[n], fm[surv], n)
                    self.assertIn(fm[n], [surv] + inl, n)

    @unittest.expectedFailure
    def test_byte_identical(self):
        a, b, diffs = self.diff_bytes()
        self.assertEqual(len(diffs), 0, relink_once()['report'])

    def test_residue_bounded(self):
        # at most KNOWN_RESIDUE differing bytes; headers, import directory and the named
        # imports' load order exact
        a, b, diffs = self.diff_bytes()
        self.assertLessEqual(len(diffs), KNOWN_RESIDUE, relink_once()['report'])
        # headers (Rich header, timestamp, section table) are exact
        self.assertEqual(a[:0x1000], b[:0x1000])
        # the import directory (descriptor order) and per-DLL counts are exact
        import pefile
        pa, pb = pefile.PE(data=a), pefile.PE(data=b)
        self.assertEqual([(d.dll, len(d.imports)) for d in pa.DIRECTORY_ENTRY_IMPORT],
                         [(d.dll, len(d.imports)) for d in pb.DIRECTORY_ENTRY_IMPORT])
        # the surviving imports are pulled in exactly the original load order
        # (hint/name table order); only the 61 discarded-COMDAT imports are missing
        # Ordinal imports have no hint/name entry, so their load order is not
        # observable (hint_name_order derives it from INT order, which is the
        # still-unsolved IAT sort); compare the named imports only.
        from iatfit import hint_name_order
        named = lambda order: [e for e in order if not e[1].startswith('#')]
        self.assertEqual(named(hint_name_order(VANILLA)), named(hint_name_order(relink_once()['exe'])))


@unittest.skipUnless(os.path.exists(VANILLA), 'vanilla image missing')
class PhantomFitModel(unittest.TestCase):
    def test_fitted_phantoms_give_the_original_iat(self):
        """docs/sh3exe-link.md "IAT: three fitted phantoms" (FITTED, opt-in SH3_PHANTOM_FIT=1):
        the layout's 57 object-evidenced phantoms (PageNetSession 55, PageComMain 2), atls'
        realloc and the three fitted ones (a round-1 MSVCR71, a round-2 StateMachine in SoundSM,
        a round-3 Kernel in piece C) are 61 = the Rich Import0 surplus, and phantomfit's model
        predicts the original IAT exactly.  No link run (fast)."""
        import json
        import phantomfit
        seq = phantomfit.sequence()
        spec = json.load(open(os.path.join(RE, 'layouts', 'sh3exe_phantoms.json')))
        fit = json.load(open(os.path.join(RE, 'layouts', 'sh3exe_phantoms_fit.json')))
        spec = [x for x in spec if x['symbol'] not in fit['replace']] + fit['add']
        ph = []
        for x in spec:
            i = seq.index(tuple(x['anchor']))
            ph.append((i + 1 if x['side'] > 0 else i, x.get('dll', x['anchor'][0])))
        self.assertEqual(len(ph) + len(phantomfit.KNOWN_PHANTOMS), 61)
        mm = phantomfit.mismatches(phantomfit.predict(ph), phantomfit.image_iat(VANILLA))
        self.assertEqual(sum(mm.values()), 0, mm)


class FullRdataHead(unittest.TestCase):
    """layouts/sh3exe.py _fit_full_rdata_head (2026-11-11, night) on a synthetic partition: an unreferenced
    plain-.rdata head the full object emits itself moves from the blob before it to the full member (PageBinocular's
    5.0f at 0x524538), and nothing moves when the bytes differ, carry evidence or the member before is full."""
    @classmethod
    def setUpClass(cls):
        import ast
        src = open(LAYOUT).read()
        fn = next(n for n in ast.parse(src).body if isinstance(n, ast.FunctionDef) and n.name == '_fit_full_rdata_head')
        cls.ns = {'FULL_RDATA_HEAD': {}, 'FULL_MEMBERS': ['B']}
        exec(compile(ast.Module([fn], []), LAYOUT, 'exec'), cls.ns)

    class Img:
        def __init__(self, base, data):
            self.base, self.data = base, data

        def read(self, va, n):
            return self.data[va - self.base:va - self.base + n]

    def fit(self, img_data, ev, prev_full=False, head=struct.pack('<f', 5.0)):
        self.ns['FULL_RDATA_HEAD'] = {'B': (head, set())}
        self.ns['FULL_MEMBERS'] = ['A', 'B'] if prev_full else ['B']
        out = {'A': {'.rdata': (0x100, 0x10c)}, 'B': {'.rdata': (0x10c, 0x140)}}
        self.ns['_fit_full_rdata_head'](out, ['A', 'B'], [0x100, 0x108, 0x10c], ev, self.Img(0x100, img_data))
        return out

    def test_moves_unreferenced_head(self):
        img = b'\x11' * 8 + struct.pack('<f', 5.0) + b'\0' * 0x34
        out = self.fit(img, [{0: 1}, {}, {1: 1}])
        self.assertEqual(out, {'A': {'.rdata': (0x100, 0x108)}, 'B': {'.rdata': (0x108, 0x140)}})

    def test_keeps_when_bytes_differ_or_referenced_or_prev_full(self):
        img = b'\x11' * 8 + struct.pack('<f', 5.0) + b'\0' * 0x34
        want = {'A': {'.rdata': (0x100, 0x10c)}, 'B': {'.rdata': (0x10c, 0x140)}}
        self.assertEqual(self.fit(b'\x11' * 0x40, [{0: 1}, {}, {1: 1}]), want)
        self.assertEqual(self.fit(img, [{0: 1}, {0: 1}, {1: 1}]), want)
        self.assertEqual(self.fit(img, [{0: 1}, {}, {1: 1}], prev_full=True), want)


class FullDataAligned(unittest.TestCase):
    """layouts/sh3exe.py _fit_full_sizes with FULL_DATA_ALIGNED (2026-11-12) on a synthetic partition: a full
    member's .bss starts at its object section's alignment (PageMuseum: the fit gave it 0x5472ec, g_MuseumIni is
    at 0x5472f0, 8-aligned, 0x12c bytes); the unreferenced bytes below go to the member before, the end then
    follows the object size.  Nothing moves when the member's own code references the bytes below."""
    @classmethod
    def setUpClass(cls):
        import ast
        src = open(LAYOUT).read()
        fn = next(n for n in ast.parse(src).body if isinstance(n, ast.FunctionDef) and n.name == '_fit_full_sizes')
        cls.ns = {'FULL_DATA_SIZES': {'B': {'.bss': 0x12c}}, 'FULL_DATA_ALIGN': {'B': {'.bss': 8}},
                  'FULL_DATA_ALIGNED': True, 'FULL_DATA_ANCHOR': True, 'FULL_DATA_ANCHORS': {}, 'FULL_MEMBERS': ['B']}
        exec(compile(ast.Module([fn], []), LAYOUT, 'exec'), cls.ns)

    def fit(self, ev_by):
        out = {'A': {'.bss': (0x5472e8, 0x5472ec)}, 'B': {'.bss': (0x5472ec, 0x547420)},
               'C': {'.bss': (0x547420, 0x5475b8)}}
        self.ns['_fit_full_sizes'](out, ['A', 'B', 'C'], '.bss', ev_by)
        return out

    def test_aligned_start(self):
        out = self.fit({0x5472e8: {0: 1}, 0x5472f0: {1: 1}, 0x547420: {2: 1}})
        self.assertEqual(out, {'A': {'.bss': (0x5472e8, 0x5472f0)}, 'B': {'.bss': (0x5472f0, 0x54741c)},
                               'C': {'.bss': (0x54741c, 0x5475b8)}})

    def test_referenced_below_keeps_start(self):
        out = self.fit({0x5472e8: {0: 1}, 0x5472ec: {1: 1}, 0x547420: {2: 1}})
        self.assertEqual(out['B']['.bss'][0], 0x5472ec)


class FullDataAnchor(unittest.TestCase):
    """layouts/sh3exe.py _fit_full_sizes with FULL_DATA_ANCHOR (2026-11-12, later) on a synthetic partition modelled
    on the sh3commands link variables: CameraCmd.obj's .bss (0x18 bytes) starts with g_CameraCmdLink, which only
    SH3Commands' .data table points to, so the isotonic split gave 0x630cd0 to SoundCmd (the member before) and
    CameraCmd 0x630cd4..0x630cec (the right size, 4 bytes late).  CameraCmd's code references place the object's
    section at 0x630cd0: the start moves down, the end follows the size (VoiceCmd from 0x630ce8).  Nothing moves
    when the member before references the bytes, or when it is full itself."""
    @classmethod
    def setUpClass(cls):
        import ast
        src = open(LAYOUT).read()
        fn = next(n for n in ast.parse(src).body if isinstance(n, ast.FunctionDef) and n.name == '_fit_full_sizes')
        cls.code = compile(ast.Module([fn], []), LAYOUT, 'exec')

    def fit(self, ev_by, full=('B',)):
        ns = {'FULL_DATA_SIZES': {'B': {'.bss': 0x18}}, 'FULL_DATA_ALIGN': {'B': {'.bss': 4}},
              'FULL_DATA_ALIGNED': True, 'FULL_DATA_ANCHOR': True, 'FULL_DATA_ANCHORS': {'B': {'.bss': 0x630cd0}},
              'FULL_MEMBERS': list(full)}
        exec(self.code, ns)
        out = {'A': {'.bss': (0x630cbc, 0x630cd4)}, 'B': {'.bss': (0x630cd4, 0x630cec)},
               'C': {'.bss': (0x630cec, 0x630d0c)}}
        ns['_fit_full_sizes'](out, ['A', 'B', 'C'], '.bss', ev_by)
        return out

    def test_anchored_start(self):
        out = self.fit({0x630cbc: {0: 1}, 0x630cd4: {1: 1}, 0x630cec: {2: 1}})
        self.assertEqual(out, {'A': {'.bss': (0x630cbc, 0x630cd0)}, 'B': {'.bss': (0x630cd0, 0x630ce8)},
                               'C': {'.bss': (0x630ce8, 0x630d0c)}})

    def test_referenced_by_member_before_keeps_start(self):
        out = self.fit({0x630cbc: {0: 1}, 0x630cd0: {0: 1}, 0x630cd4: {1: 1}, 0x630cec: {2: 1}})
        self.assertEqual(out['B']['.bss'], (0x630cd4, 0x630cec))

    def test_full_member_before_keeps_start(self):
        out = self.fit({0x630cbc: {0: 1}, 0x630cd4: {1: 1}, 0x630cec: {2: 1}}, full=('A', 'B'))
        self.assertEqual(out['B']['.bss'], (0x630cd4, 0x630cec))

    def run_norange(self, a_end, full=('B',)):
        # NetSettings: its object's .bss (0x80 bytes, anchored at 0x547000) had no range; the split gave the bytes
        # to the end of G.SH3_Game's .bss
        ns = {'FULL_DATA_SIZES': {'B': {'.bss': 0x80}}, 'FULL_DATA_ALIGN': {'B': {'.bss': 4}},
              'FULL_DATA_ALIGNED': True, 'FULL_DATA_ANCHOR': True, 'FULL_DATA_ANCHORS': {'B': {'.bss': 0x547000}},
              'FULL_MEMBERS': list(full)}
        exec(self.code, ns)
        out = {'A': {'.bss': (0x544998, a_end)}, 'B': {}, 'C': {'.bss': (a_end, 0x5471b8)}}
        ns['_fit_full_sizes'](out, ['A', 'B', 'C'], '.bss', {0x547000: {0: 1, 1: 1}})
        return out

    def test_no_range_takes_the_anchored_tail(self):
        self.assertEqual(self.run_norange(0x547080), {'A': {'.bss': (0x544998, 0x547000)},
                                                      'B': {'.bss': (0x547000, 0x547080)},
                                                      'C': {'.bss': (0x547080, 0x5471b8)}})

    def test_no_range_not_a_tail_stays(self):
        self.assertEqual(self.run_norange(0x5470a0)['B'], {})
        self.assertEqual(self.run_norange(0x547080, full=('A', 'B'))['B'], {})


@unittest.skipUnless(os.path.exists(LINK), 'link.exe missing')
class DropShadowedComdat(unittest.TestCase):
    """link 7.10 and a NODUPLICATES (/Gy out-of-line) definition plus a same-named selection-ANY COMDAT (an
    inline copy): LNK2005 in either object order, and for library members when both are pulled (2026-11-13;
    PageMuseum's IsSubmarineType 0x4672e0 vs MisEvTrigObj's SimExternalData.h copy).  The FITTED device that
    dropped the ANY copy (SH3_FIT_DROP_SHADOWED) is retired (pb35): the sources now define the helpers only in
    PageMuseum; this rule stays as the reason two objects may never define one name both ways."""
    SRC = {'strong': 'bool IsSub(int t) { if (t >= 100 && t <= 104) return true; return false; }\n',
           'inl': 'inline bool IsSub(int t) { return t >= 100 && t <= 104; }\nbool (*volatile g_p)(int) = &IsSub;\n'
                  'int other(int x) { return IsSub(x) ? 1 : 2; }\n',
           'main': 'bool IsSub(int);\nint other(int);\nextern "C" int start() { return IsSub(4) + other(3); }\n'}

    @classmethod
    def setUpClass(cls):
        import subprocess
        cls.d = relinktmp.mkdtemp('dropshadow_')
        cls.bin = os.path.dirname(LINK)
        env = dict(os.environ, PATH=cls.bin + os.pathsep + os.environ.get('PATH', ''))
        for n, s in cls.SRC.items():
            open(os.path.join(cls.d, n + '.cpp'), 'w').write(s)
            subprocess.run([os.path.join(cls.bin, 'cl.exe'), '/nologo', '/c', '/O2', '/Gy', n + '.cpp'], cwd=cls.d,
                           env=env, capture_output=True)
        cls.env = env

    def link(self, *objs):
        import subprocess
        p = subprocess.run([LINK, '/nologo', '/NODEFAULTLIB', '/ENTRY:start', '/SUBSYSTEM:CONSOLE', '/OPT:REF',
                            '/OPT:ICF', '/OUT:t.exe', 'main.obj'] + list(objs), cwd=self.d, env=self.env,
                           capture_output=True, text=True)
        return p.returncode, p.stdout

    def test_both_orders_lnk2005(self):
        for objs in (('strong.obj', 'inl.obj'), ('inl.obj', 'strong.obj')):
            rc, out = self.link(*objs)
            self.assertNotEqual(rc, 0)
            self.assertIn('LNK2005', out)


if __name__ == '__main__':
    unittest.main()
