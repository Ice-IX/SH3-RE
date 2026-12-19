r"""layout/run_tests.py: TEST_PLAN.md T5 "x64 layout" -- the sizes and offsets of every structure that is saved to disk,
sent on the network or shared across a DLL / mod boundary, as a table of the x86 build checked on every run, and the
same headers compiled for x64 (VS2022 x64 cl only) so stage 3c sees what moves.  Plus the two known x64 blockers'
tests (test_x64_blockers.cpp: SubTorpedoSys kept pointers and torpedo types in int fields; GetPlayerPlatformValue
returned a pointer as an int; both fixed with typed members / a char * return), on x86 and x64.

Usage: python run_tests.py [--vs2022] [--write] | --status
  * the rows: every ENG_ASSERT_SIZE / ENG_ASSERT_OFFSET / ENG_ASSERT_ARCH of the boundary headers (HEADERS) and the
    EXTRA rows (saved or shared structures without an assertion in their header; the x86 value from the header's
    documented offsets).  D10 (STAGE3C_WORKPLAN): ENG_ASSERT_SIZE / _OFFSET are the in-memory x86 layout (checked on
    x86 only); ENG_ASSERT_ARCH(sizeof(T) or offsetof(T, m), x86, x64) is checked on both: its x64 value must equal
    the x64 probe's (save / network / mod structures, the interfaces between our own modules);
  * a probe program per header (the assertions compiled out, every row printed as sizeof / offsetof) built by the
    toolchain of the run (VC7.1, or VS2022 x86 with --vs2022) and run: each x86 value must equal the asserted one and
    the committed table (LAYOUT_TABLE.tsv); a difference fails;
  * --vs2022 also builds every probe with the VS2022 x64 compiler (x64 programs of our own, run here): the x64 column;
    a header that does not compile for x64 is 'n/c' with the first error in the log.  An x64 value that differs from
    the committed table fails (regenerate with --write when 3c changes a layout on purpose); an x86 / x64 difference
    in a saved or shared structure is reported (it is what 3c must resolve), not a failure;
  * --write: (re)writes LAYOUT_TABLE.tsv from this run (x86 from this toolchain, x64 from --vs2022);
  * --status: writes src/tests/invariants/status/layout.tsv from LAYOUT_TABLE.tsv and NOTES (no build).
"""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, TESTS)
import thistree  # noqa: E402,F401
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import vs2022  # noqa: E402

GAME = os.path.normpath(os.path.join(TESTS, '..', r'silenthunter_root\silenthunter3\src'))
LIBINC = os.path.normpath(os.path.join(GAME, '..', '..', 'lib', 'include'))
TABLE = os.path.join(HERE, 'LAYOUT_TABLE.tsv')

# The boundary headers: (header below GAME, what crosses the boundary).  Every assertion in them is a row.
HEADERS = [
    ('Kernel/Kernel.h', 'dll'),                 # Kernel.dll's exported classes, used by every image
    ('MessageNet/IMessageNet.h', 'dll+net'),    # MessageNet.dll; CMessage is the base of every network / save message
    ('SimData/SimData.h', 'dll'),
    ('FileManager/FileManager.h', 'dll'),
    ('Utils/UtilsDefs.h', 'dll'),
    ('Utils/GameplaySettings.h', 'dll'),
    ('Utils/utlString.h', 'dll'),
    ('StateMachine/StateMachine.h', 'dll'),
    ('MissionEngine/MissionEngine.h', 'dll'),
    ('DrawLib/DrawingBase.h', 'dll'),
    ('DrawLib/DrawingObjects.h', 'dll'),
    ('movietex/movietex.h', 'dll'),
    ('BezierWaypoint/BezierWaypoint.h', 'dll'),
    ('EventCamera/EventCamera.h', 'dll'),
    ('Particles/ParticleGenerator.h', 'dll'),
    ('Particles/FastParticleGenerator.h', 'dll'),
    ('camera/CameraManager.h', 'dll'),
    ('camera/GameCameras.h', 'dll'),
    ('game/GameSim.h', 'mod'),                  # sh3.exe's simulation object (H.sie / Stiebler patches read it)
    ('game/gameinfo.h', 'save'),                # CGameInfo::Serialize (the .isf), the crew and message records
    ('SH3/Pages/PageBarracks.h', 'save'),       # CPageNetObject (the barracks' instant-save message)
    ('CommunityPatches/CPInterface.h', 'mod'),  # the exe <-> plugin interface (ENG_ASSERT_ARCH: per architecture)
]
FM_DEFINES = ['FM_USE_ARCHIVE', 'FM_USE_BIGFILEMANAGER', 'FM_USE_CFGCRYPT', 'FM_USE_FOLDERMANAGER', 'FM_USE_INIFILE',
              'FM_USE_LOCALPROTO', 'FM_USE_STDFILE', 'FM_USE_STRUCTS', 'FM_USE_TEXTFILE']

# Saved / shared structures whose header asserts nothing (or only the size): (header, pre-includes, category,
# [(type, member or '' for the size, the x86 value from the header's documented offset, as the expression to check)]).
EXTRA = [
    ('game/CrewRec.h', ['game/gameinfo_types.h'], 'save+mod', [
        # the crew record: the crew file's fields, and H.sie's / Stiebler's record-1 store (GROUNDWORK.md 2.5)
        ('SCrewRec', '', 0xe4), ('SCrewRec', 'name', 0x00), ('SCrewRec', 'm_renown', 0x3c),
        ('SCrewRec', 'm_patrols', 0x40), ('SCrewRec', 'm_type', 0x44), ('SCrewRec', 'm_grade', 0x48),
        ('SCrewRec', 'm_healthStatus', 0x58), ('SCrewRec', 'm_rank', 0x64), ('SCrewRec', 'm_head', 0xb0),
        ('SCrewRec', 'm_medal', 0xd1), ('SCrewRec', 'm_qualFlag', 0xda)]),
    ('Mission/MisContacts.h', [], 'save+net', [
        # written raw by 1.4b's sUnitContact::Serialize (SerializeBlock: vftable pointer and padding go to the
        # stream); TD-13 (FixContactSampleFields) writes the same 0xc0-byte x86 form field by field
        ('ContactSample', '', 0x40), ('ContactSample', 'm_time', 0x04), ('ContactSample', 'm_pos', 0x08),
        ('ContactSample', 'm_dir', 0x28), ('ContactSample', 'm_fHeading', 0x34), ('ContactSample', 'm_fSpeed', 0x38)]),
    ('Sim/SubTorpedoSys.h', [], 'dll', [
        # SH3Sim's torpedo room, read and written by sh3.exe (the torpedo page, the TDC, the orders); its state is
        # saved field by field (CSimSubTorpedoNet::SerializeState: types and tube indices, no pointer).  The x64
        # blockers (pointers and torpedo types kept in ints) are typed members now: test_x64_blockers.cpp
        ('STorpTube', '', 0x38), ('STorpTube', 'm_nOpenWord', 0x04), ('STorpTube', 'm_pBlocked', 0x08),
        ('STorpTube', 'm_vPos', 0x0c), ('STorpTube', 'm_anPosBits', 0x0c), ('STorpTube', 'm_pDoor', 0x18),
        ('STorpTube', 'm_pRoom', 0x20), ('STorpTube', 'm_pNext', 0x24), ('STorpTube', 'm_fLoad', 0x28),
        ('STorpTube', 'm_anLoadBits', 0x28), ('STorpTube', 'm_fLaunch', 0x30), ('STorpTube', 'm_fGyro', 0x34),
        ('STorpBank', '', 0x20), ('STorpBank', 'm_ppSlots', 0x04), ('STorpBank', 'm_fLoadTime', 0x08),
        ('STorpBank', 'm_pCrew', 0x10), ('STorpBank', 'm_pLoadingTube', 0x18), ('STorpBank', 'm_fLaunchWait', 0x1c),
        ('STorpPair', '', 0x0c), ('STorpPair', 'm_ppTypes', 0x04), ('STorpPair', 'm_pfProgress', 0x08),
        ('wpn_SubTorpedoSys', '', 0x14c), ('wpn_SubTorpedoSys', 'm_pTubes', 0xac),
        ('wpn_SubTorpedoSys', 'm_Banks', 0xb4), ('wpn_SubTorpedoSys', 'm_Pairs', 0xf4),
        ('wpn_SubTorpedoSys', 'm_anTdcInBits', 0x10c), ('wpn_SubTorpedoSys', 'm_pEjectEffect', 0x13c),
        ('wpn_SubTorpedoSys', 'm_nPending', 0x148)]),
    ('Sim/Cannon.h', [], 'dll', [
        # SH3Sim's gun, read by sh3.exe (the gun pages, the crew AI, the career's ammunition): the ammo_storage
        # groups (C11: the shell prototype a pointer, no longer an int; sh3.exe's int view reads the rounds)
        ('SCannonAmmoStore', '', 0x08), ('SCannonAmmoStore', 'm_pShell', 0x00), ('SCannonAmmoStore', 'm_nRounds', 0x04),
        ('SCannonAmmo', '', 0x0c), ('wpn_Cannon', 'm_AmmoStore', 0x138),
        ('wpn_Cannon', 'm_nGunType', 0x134), ('wpn_Cannon', 'm_pAmmo', 0x190), ('wpn_Cannon', 'm_nAmmoType', 0x1a0)]),
    ('CommunityPatches/CPInterface.h', [], 'mod', [
        # the exe <-> plugin interface (the sizes: the header's ENG_ASSERT_ARCH; the offsets are H.sie's .pdata layout)
        ('CPLiveState', 'sh3simTorpedoes', 0x004),
        ('CPLiveState', 'guiDials', 0x008), ('CPLiveState', 'windSpeed', 0x104),
        ('CPLiveState', 'periscopeVibration', 0x138), ('CPLiveState', 'wolfpackTargets', 0x174),
        ('CPLiveState', 'smokeSpeechPending', 0x1002), ('CPLiveState', 'asdicMinSurface', 0x103b),
        ('CPLiveState', 'fidoSpeechPending', 0x108a), ('CPInterface', 'live', 0x0c)]),
    ('Menu/SaveDate.h', ['<stdio.h>'], 'save', [
        # <save>.dte: SSaveDate::Write writes the five ints raw
        ('SSaveDate', '', 0x14), ('SSaveDate', 'm_minute', 0x10)]),
    ('Multiplayer/Replay.h', [], 'save', [
        # the replay / save log's stream state (the file itself is written field by field, big-endian)
        ('SReplayStream', '', 0x24), ('SReplayStream', 'error', 0x18), ('CReplayWriter', 'm_bClosed', 0x8134)]),
    ('SH3Collisions/RayHit.h', [], 'dll', [
        # SH3Collisions' hit record, also read by SH3Sim's ammunition (Trace, OnHitTarget); DamageEffects' explosion
        # record is one too (cleanup C11: was the SExplosionHit view with the pointers in ints)
        ('SRayHit', '', 0x60), ('SRayHit', 'm_pObject', 0x3c), ('SRayHit', 'm_pHit', 0x40), ('SRayHit', 'm_pSource', 0x44),
        ('SRayHit', 'm_pZone', 0x50), ('SRayHit', 'm_pZoneType', 0x54), ('SRayHit', 'm_pBody', 0x58),
        ('SRayHit', 'm_pColObj', 0x5c)]),
    ('Sim/SimUnit.h', [], 'dll', [
        # SIMMSG_QUERYKIND's SSimFound answer (SH3Sim's units), read by SH3Collisions' ApplyDamage and sh3.exe's PageGame;
        # its CUnit's network id (SimData) is the attacker id (cleanup C11: was *(short *)(*r + 0x3C))
        ('SSimFound', 'm_p', 0x00)]),
    ('SimData/SimData.h', [], 'dll', [
        ('CUnit', 'm_ID', 0x3c)]),   # (as above: the attacker id SH3Collisions reads; SimData.h asserts no CUnit offset there)
    ('SH3Collisions/ShipDamageState.h', [], 'mod', [
        # the player's ColisionableObject as the community patches reach it (CPCollisions.cpp; CPPlayerHull.h and
        # CPHsieCrew.cpp read the same +0x4c of the world's first controller)
        ('CShipDamageState', 'm_pColObject', 0x4c)]),
]

# per-header defines: the assertions of movietex.h's CAnimatedTexture are inside its DLL-only part
PROBE_DEFINES = {'movietex/movietex.h': ['MOVIETEX_EXPORTS']}
PROBE_PRE = {'movietex/movietex.h': ['property/property.h']}   # (as movietex.cpp includes it)

ASSERT = re.compile(r'\bENG_ASSERT_(SIZE|OFFSET|ARCH)\(')
ARCH_VALUE = re.compile(r'^(sizeof|offsetof)\s*\((.*)\)$', re.S)


def split_args(s):
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch in '(<[':
            depth += 1
        elif ch in ')>]':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    out.append(cur.strip())
    return out


def balanced(text, i):
    """The text from i (just after an opening parenthesis) to its closing one."""
    depth = 1
    for j in range(i, len(text)):
        if text[j] == '(':
            depth += 1
        elif text[j] == ')':
            depth -= 1
            if not depth:
                return text[i:j]
    return text[i:]


def header_rows(rel):
    """[(type, member or '', the asserted value as an expression, checked on x64 too)]"""
    text = open(os.path.join(GAME, rel), encoding='latin1').read()
    text = re.sub(r'//[^\n]*', '', text)
    text = re.sub(r'^\s*#[^\n]*', '', text, flags=re.M)      # (the macros' own definitions)
    rows = []
    for m in ASSERT.finditer(text):
        a = split_args(balanced(text, m.end()))
        if m.group(1) == 'SIZE' and len(a) == 2:
            rows.append((a[0], '', a[1], False))
        elif m.group(1) == 'OFFSET' and len(a) == 3:
            rows.append((a[0], a[1], a[2], False))
        elif m.group(1) == 'ARCH' and len(a) == 3:
            v = ARCH_VALUE.match(a[0].strip())
            va = split_args(v.group(2))
            asserted = '(sizeof(void *) == 4 ? (%s) : (%s))' % (a[1], a[2])
            rows.append((va[0], va[1] if v.group(1) == 'offsetof' else '', asserted, True))
    return rows


def all_groups():
    """[(header, pre-includes, category, rows)]"""
    groups = [(h, PROBE_PRE.get(h, []), cat, header_rows(h)) for h, cat in HEADERS]
    return groups + [(h, pre, cat, [(t, m, v, False) for t, m, v in rows]) for h, pre, cat, rows in EXTRA]


def probe_source(header, pre, rows):
    lines = ['// generated by src/tests/layout/run_tests.py: the layout rows of %s' % header,
             '#define ENG_STATIC_ASSERT(c)', '#define ENG_ASSERT_SIZE(t, n)', '#define ENG_ASSERT_OFFSET(t, m, n)',
             '#define ENG_ASSERT_ARCH(v, x86, x64)',
             '#define _CRT_SECURE_NO_WARNINGS']
    lines += ['#define %s' % d for d in FM_DEFINES]
    lines += ['#include <stddef.h>', '#include <stdio.h>', '#include <windows.h>']
    for p in pre:
        lines.append('#include %s' % (p if p.startswith('<') else '"%s"' % os.path.join(GAME, p).replace('\\', '/')))
    for d in PROBE_DEFINES.get(header, []):
        lines.append('#define %s' % d)
    lines.append('#include "%s"' % os.path.join(GAME, header).replace('\\', '/'))
    # the header's own namespaces (its assertions name the types unqualified, inside them)
    text = open(os.path.join(GAME, header), encoding='latin1').read()
    for ns in sorted(set(re.findall(r'^namespace\s+(\w+)\s*\{', text, re.M))):
        lines.append('using namespace %s;' % ns)
    lines.append('int main()\n{')
    for t, m, asserted, _ in rows:  # (the asserted value is an expression in some headers: the probe evaluates it)
        expr = '(unsigned)sizeof(%s)' % t if not m else '(unsigned)offsetof(%s, %s)' % (t, m)
        lines.append('    printf("%%s\\t%%s\\t%%u\\t%%u\\n", "%s", "%s", %s, (unsigned)(%s));' % (
            t, m.replace('"', ''), expr, asserted))
    lines.append('    return 0;\n}')
    return '\n'.join(lines) + '\n'


def x64_tools():
    t = vs2022.tools()
    b64 = os.path.join(t['msvc'], 'bin', 'Hostx64', 'x64')
    env = dict(t['env'])
    env['LIB'] = ';'.join([os.path.join(t['msvc'], 'lib', 'x64')] +
                          [os.path.join(t['sdk_root'], 'Lib', t['sdk'], x, 'x64') for x in ('ucrt', 'um')])
    env['PATH'] = b64 + ';' + env.get('PATH', '')
    return os.path.join(b64, 'cl.exe'), env


def build_probe(src, exe, arch, out):
    """Compiles and links one probe; returns (ok, first error line)."""
    common = ['/nologo', '/EHsc', '/DWIN32', '/DNDEBUG', '/I', GAME, '/I', LIBINC, '/I', os.path.join(GAME, 'MessageNet'),
              '/I', os.path.join(GAME, 'Utils'), '/I', os.path.join(GAME, 'Sim'), '/I', os.path.join(GAME, 'game'),
              '/I', os.path.join(GAME, 'menubase'), '/wd4996', '/wd4291', '/Fo' + exe[:-4] + '.obj', '/Fe' + exe, src]
    # (link: the probe calls nothing of the engine; references from the headers' inlines (operator new -> EngAlloc
    #  and the like) stay unresolved and are never reached)
    tail = ['/link', '/FORCE:UNRESOLVED']
    if arch == 'vc71':
        env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
                   PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        r = subprocess.run([os.path.join(VC, 'bin', 'cl.exe'), '/MT'] + common + ['kernel32.lib'] + tail, cwd=out, env=env,
                           capture_output=True, text=True, errors='replace')
    elif arch == 'x86':
        r = vs2022.run([vs2022.cl(), '/MT'] + [f for f in vs2022.vs_toolset.FLAGS_3A] + common + tail, out)
    else:
        cl64, env = x64_tools()
        flags = [f for f in vs2022.vs_toolset.FLAGS_3A if not f.startswith('/arch')]
        r = subprocess.run([cl64, '/MT'] + flags + common + tail, cwd=out, env=env, capture_output=True, text=True,
                           errors='replace')
    if r.returncode:
        err = [ln.strip() for ln in (r.stdout + r.stderr).splitlines() if ' error ' in ln or 'error C' in ln]
        return False, (err[0] if err else (r.stdout + r.stderr).strip().splitlines()[-1])[:300]
    return True, ''


def run_probe(exe):
    r = subprocess.run([exe], capture_output=True, text=True, errors='replace')
    vals = {}
    for ln in r.stdout.splitlines():
        p = ln.split('\t')
        if len(p) == 4:
            vals[(p[0], p[1])] = (int(p[2]), int(p[3]))
    return vals


def read_table():
    tab = {}
    if os.path.exists(TABLE):
        for ln in open(TABLE, encoding='utf-8'):
            if ln.startswith('header\t') or not ln.strip():
                continue
            p = ln.rstrip('\n').split('\t')
            tab[(p[0], p[1], p[2])] = p
    return tab


def run_blockers(use_vs):
    """test_x64_blockers.cpp (x86; with --vs2022 also x64: both must pass) and the GetPlayerPlatformValue program
    (the real Mission/MisUnitsConfig.cpp, through the formats runner's stub linker; x86)."""
    bad = 0
    out = os.path.join(HERE, 'build', 'vs2022' if use_vs else 'vc71')
    os.makedirs(out, exist_ok=True)
    src = os.path.join(HERE, 'test_x64_blockers.cpp')
    for arch in (['x86', 'x64'] if use_vs else ['vc71']):
        exe = os.path.join(out, 'test_x64_blockers_%s.exe' % arch)
        ok, err = build_probe(src, exe, arch, out)
        if not ok:
            print('test_x64_blockers (%s): BUILD FAILED: %s' % (arch, err))
            bad += 1
            continue
        r = subprocess.run([exe], capture_output=True, text=True, errors='replace')
        sys.stdout.write(r.stdout)
        bad += r.returncode != 0
    # the real GetPlayerPlatformValue (x86 only: sh3.exe's TUs do not compile for x64 yet)
    sys.path.insert(0, os.path.join(TESTS, 'formats'))
    import importlib.util
    spec = importlib.util.spec_from_file_location('formats_runner', os.path.join(TESTS, 'formats', 'run_tests.py'))
    fr = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(fr)
    fr.VS = use_vs
    prog = (['Mission\\MisUnitsConfig.cpp'], 'test_x64_platformvalue.cpp',
            dict(fr.ENG, **{'?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PAVCUnit@@@Z': '@lay_FindPlatform@12'}),
            ['Mission', 'MessageNet', 'Utils', 'game', 'menubase', '..\\..\\lib\\include'])
    bad += fr.build_and_run('test_x64_platformvalue', out, prog=prog, test_dir=HERE)
    return bad


# ---------------------------------------------------------------------------------------------- status/layout.tsv
# `--status` writes src/tests/invariants/status/layout.tsv from LAYOUT_TABLE.tsv: one row per structure, `test` when
# its x86 rows are checked on both toolchains and its x64 rows are in the table (an x64 change fails the --vs2022
# run), `open` while x64 does not compile it or when NOTES marks a decision for the user (USER:).  TEST_PLAN T5: a
# saved / network / mod structure whose x64 layout differs is a finding; the note says whether the difference reaches
# a file or a peer (most saved structures are serialised field by field: the offsets stay in memory).
STATUS = os.path.join(TESTS, 'invariants', 'status', 'layout.tsv')
_FIELDS = 'serialised field by field, so the in-memory offsets do not reach the file: x86 <-> x64 saves unaffected'
NOTES = {
    'CPLiveState': 'exe <-> plugin block (in-process: both sides are one architecture) at H.sie\'s x86 offsets with '
                   'pointers inside (sh3simTorpedoes +0x004, guiDials +0x008, wolfpackTargets +0x174): on x64 every '
                   'later field moves by 8 (by 0x10 after wolfpackTargets) and the block is 0x2010; nothing reads the '
                   'fixed addresses since v1.3 and it is never saved.  Recommendation for 3c: keep the field order, '
                   'drop the fixed-offset padding on x64 (or move the pointers behind the ints); the header\'s size '
                   'check is ENG_ASSERT_ARCH (D10: 0x2000 on x86, 0x2010 on x64)',
    'CPInterface': 'exe <-> plugin interface (in-process; `size` is the exe\'s sizeof, the plugin refuses a smaller '
                   'one): two pointers, 0x18 bytes on x64; consistent within one architecture, never saved',
    'CPPluginOptions': 'exe <-> plugin options (ints and floats only): the same on x64',
    'CGameSim': 'H.sie\'s / Stiebler\'s binary patches read it at x86 offsets (x86 sh3.exe only: they cannot apply '
                'to an x64 exe; our native plugins use this header); in memory only, never saved',
    'CSceneLoader': 'as CGameSim (mod readers on x86 only); in memory only',
    'CGameInfo': 'the .isf is CGameInfo::Serialize (gameinfo.cpp), every value one by one (big-endian ints / floats, '
                 'strings): ' + _FIELDS + '; on x64 the members move from m_msgTemplates (+0xec: the message lists\' '
                 'vftable and head pointers) on',
    'CMsgRecord': 'the crew reports\' ini (CMsgList::Save / Load, key by key): ' + _FIELDS + ' (x64: sAutoList\'s '
                  'vftable and next pointers)',
    'CPageBarracks': 'the barracks\' instant save is CPageNetObject::Serialize (PageBarracks.cpp), value by value: '
                     + _FIELDS + '; the page object itself is never written (x64: the control pointers)',
    'SReplayStream': 'the replay / save log\'s in-memory stream state; the file is written value by value, '
                     'big-endian (Replay.cpp): x86 <-> x64 logs unaffected',
    'CReplayWriter': 'as SReplayStream: in memory only',
    'SCrewRec': 'crew record (crew file fields; H.sie / Stiebler record-1 store): the same on x64',
    'SSaveDate': '<save>.dte: five ints written raw: the same on x64',
    'CMessage': 'MessageNet\'s message base: the framing (Message.cpp: dest, header, type, id) and every body are '
                'serialised value by value; the object layout is not on the wire or in a save',
    'ContactSample': '1.4b writes it RAW into saves and network messages (sUnitContact::Serialize: SerializeBlock '
                     'of ContactSample[3], 0xc0 bytes, sh3.exe 0x4b3c41/0x4b3c48, incl. CEarthCoords\' vftable pointer '
                     'at +0x08 of each sample); since TD-13 (FixContactSampleFields, default 1; always on x64) the '
                     'samples are written field by field in the same 0xc0-byte x86 form (vftable slot: the object\'s '
                     'own pointer on x86, 0 on x64), and every build reads that form whatever the switch (the user\'s '
                     'decision 2026-12-16: the switch only chooses the x86 writer; the stored vftable slot is ignored), '
                     'so x86 and x64 saves and messages load in either build (t7cases_fixa_dec.py TD-13)',
    'STorpTube': 'x64 blocker fixed (CLEANUP_WORKPLAN 6.13): the door flag pointer, compartment and next torpedo type '
                 'are typed members (were int slots m_n04[1], m_n20[0..1]); the initial type in m_pTorpedo is read '
                 'with TorpTypeOf; the same x86 code (v1_compare) and layout; layout/test_x64_blockers.cpp on x86 '
                 '(both toolchains) and x64; saved value by value (CSimSubTorpedoNet::SerializeState: types, tube '
                 'indices, no pointer)',
    'STorpBank': 'x64 blocker fixed: m_pLoadingTube is a STorpTube * (was the int m_nLoadingTube), the storage places '
                 'are read as amun_Torpedo ** (were int *) and their element size in the .sim property is '
                 'sizeof(amun_Torpedo *); test_x64_blockers.cpp; saved as types and a tube index',
    'STorpPair': 'the reserve\'s places are amun_Torpedo ** (were read as int * by Reload and RadioReports); '
                 'test_x64_blockers.cpp; saved as types',
    'SCannonAmmoStore': 'wpn_Cannon\'s ammo_storage group (C11): the shell prototype is an sObject * (was an int); 0x10 '
                        'bytes on x64, so sh3.exe\'s int view m_nAmmoStore[2k + 1] (the rounds) wrote into the shell pointer\'s '
                        'high half on x64 (the deck gun crash of 2026-12-19); removed, every user reads '
                        'm_AmmoStore[k].m_nRounds; in memory only (the career keeps rounds as values)',
    'wpn_SubTorpedoSys': 'm_pEjectEffect is an sObject * (was the int m_nEjectEffect holding the property\'s object); '
                         'the .sim properties\' offsets are offsetof (were x86 constants); test_x64_blockers.cpp',
}
EXTRA_STATUS = [
    ('GetPlayerPlatformValue (Mission/MisUnitsConfig.cpp)', 'test', 'layout/test_x64_platformvalue.cpp',
     'x64 blocker fixed (CLEANUP_WORKPLAN 6.13): returns the interior name as a char * (was an int; game/scene.cpp:681 '
     'no longer casts it back); the same x86 code (v1_compare); the real function linked (x86 only: the formats '
     'runner\'s stub linker is x86\'s; MisUnitsConfig.cpp and scene.cpp compile for x64 with the x86 layout asserts '
     'off)'),
]


def write_status():
    tab = read_table()
    structs = {}
    for (header, t, m), p in tab.items():
        structs.setdefault((header, t), []).append((m, p[3], p[4], p[5]))
    lines = ['id\tstatus\twhere\tnote']
    for (header, t) in sorted(structs, key=lambda k: (k[0].lower(), k[1].lower())):
        rows = structs[(header, t)]
        cat = rows[0][3]
        size = [r for r in rows if not r[0]]
        x86 = size[0][1] if size else '-'
        nc = [r for r in rows if r[2] == 'n/c']
        moved = sorted([r for r in rows if r[0] and r[2] != r[1] and r[2] != 'n/c'], key=lambda r: int(r[1], 16))
        note = NOTES.get(t, '')
        tail = '[%s] x86 size %s, %d row(s) checked by the probe on both toolchains; ' % (cat, x86, len(rows))
        if nc:
            tail += 'x64: not compiled'
            status = 'open'
        else:
            x64 = size[0][2] if size else '-'
            tail += 'x64 size %s' % x64
            if moved:
                tail += ', %d field(s) move: %s' % (len(moved), ', '.join('%s %s->%s' % (r[0], r[1], r[2]) for r in moved))
            elif x64 == x86:
                tail += ', no field moves'
            if x64 != x86 or moved:
                tail += ' (pointers / vftable pointers: 8 bytes on x64)'
            status = 'open' if note.startswith('USER:') else 'test'
        lines.append('%s (%s)\t%s\tlayout/run_tests.py, LAYOUT_TABLE.tsv\t%s' % (
            t, header, status, (note + '; ' if note else '') + tail))
    for row in EXTRA_STATUS:
        lines.append('\t'.join(row))
    with open(STATUS, 'w', newline='\n', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    print('wrote %s (%d rows)' % (STATUS, len(lines) - 1))


def main(argv):
    if '--status' in argv:
        write_status()
        return 0
    use_vs = '--vs2022' in argv
    write = '--write' in argv
    out = os.path.join(HERE, 'build', 'vs2022' if use_vs else 'vc71')
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    arches = ['x86', 'x64'] if use_vs else ['vc71']
    groups = all_groups()
    results = {}            # (header, type, member) -> {arch: value or None}
    errors = {}
    for i, (header, pre, cat, rows) in enumerate(groups):
        src = os.path.join(out, 'probe_%02d.cpp' % i)
        with open(src, 'w', newline='\n') as f:
            f.write(probe_source(header, pre, rows))
        for arch in arches:
            exe = os.path.join(out, 'probe_%02d_%s.exe' % (i, arch))
            ok, err = build_probe(src, exe, arch, out)
            vals = run_probe(exe) if ok else {}
            if not ok:
                errors[(header, arch)] = err
            for t, m, _, both in rows:
                v = vals.get((t, m))
                r = results.setdefault((header, t, m), {'cat': cat})
                r[arch] = v[0] if v else None
                if v and arch != 'x64':
                    r['asserted'] = v[1]
                elif v and both:
                    r['asserted64'] = v[1]      # ENG_ASSERT_ARCH's x64 value
    tab = read_table()
    bad = 0
    x86key = 'x86' if use_vs else 'vc71'
    for (header, arch), err in sorted(errors.items()):
        print('%s (%s): does not compile: %s' % (header, arch, err))
        if arch != 'x64':
            bad += 1
    moved = []
    for key, r in sorted(results.items()):
        v = r.get(x86key)
        if v is None:
            continue
        if v != r.get('asserted', v):
            print('x86 %s %s %s: %#x, asserted %#x' % (key[0], key[1], key[2] or '(size)', v, r['asserted']))
            bad += 1
        t = tab.get(key)
        if t and not write and t[3] != '%#x' % v:
            print('x86 %s %s %s: %#x, the table has %s' % (key[0], key[1], key[2] or '(size)', v, t[3]))
            bad += 1
        if use_vs:
            v64 = r.get('x64')
            s64 = 'n/c' if v64 is None else '%#x' % v64
            if v64 is not None and v64 != r.get('asserted64', v64):
                print('x64 %s %s %s: %#x, asserted %#x' % (key[0], key[1], key[2] or '(size)', v64, r['asserted64']))
                bad += 1
            if t and not write and t[4] != s64:
                print('x64 %s %s %s: %s, the table has %s' % (key[0], key[1], key[2] or '(size)', s64, t[4]))
                bad += 1
            if v64 is not None and v64 != v:
                moved.append((r['cat'], key))
    if not write:
        missing = [k for k in results if k not in tab]
        for k in missing:
            print('not in LAYOUT_TABLE.tsv (run with --write): %s %s %s' % k)
        bad += len(missing)
    n = len(results)
    print('layout: %d rows from %d headers; x86 (%s) checked against the assertions and the table' % (
        n, len(groups), 'VS2022' if use_vs else 'VC7.1'))
    if use_vs:
        nc = sum(1 for r in results.values() if r.get('x64') is None)
        print('layout: x64: %d rows differ from x86 (%d in saved / network / mod structures), %d not compiled' % (
            len(moved), sum(1 for c, k in moved if c != 'dll'), nc))
    if write:
        old = read_table()
        with open(TABLE, 'w', newline='\n', encoding='utf-8') as f:
            f.write('header\ttype\tmember\tx86\tx64\tcategory\n')
            for key, r in sorted(results.items()):
                v = r.get(x86key)
                x86 = '%#x' % v if v is not None else 'n/c'
                if use_vs:
                    x64 = '%#x' % r['x64'] if r.get('x64') is not None else 'n/c'
                else:
                    x64 = old[key][4] if key in old else '?'
                f.write('%s\t%s\t%s\t%s\t%s\t%s\n' % (key[0], key[1], key[2], x86, x64, r['cat']))
        print('wrote %s' % TABLE)
    bad += run_blockers(use_vs)
    print('layout: %s' % ('FAILED (%d)' % bad if bad else 'passed'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
