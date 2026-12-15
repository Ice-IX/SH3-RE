"""Relink layout for sh3.exe (Silent Hunter III 1.4b, as shipped in the GWX install).

Link model (recovered from the image, see docs/sh3exe-link.md):
  * piece E = the command-line objects (input.cpp, Main.cpp, Timer.cpp,
    Window.cpp: 0x401000-0x4028a0)
  * pieces G, A, B, ATL, C = static-library code pulled during the library
    search (G = the game libraries loaded in round 1 before MessageNet.lib;
    C is only loaded in round 2)
  * msvcrt.lib/oldnames.lib members (CRT startup, helpers, old-name aliases)
    and import thunks are pulled by link.exe itself, as in the original build.
  * LIB_ORDER, OLDNAME_IMPORTS and the reference order (sh3exe_pullorder.json,
    STATIC_TRIGGERS) reproduce the original library search; POST sets the
    timestamp and the Rich header.
Unreconstructed code/data stay verbatim in Blob pieces; references that cross
pieces become relocations so that the library search behaves like the original.
Phase 2 (hybrid): the MATCH functions of every sh3.exe TU are spliced into their
piece; FULL_TUS / FULL_MEMBERS replace whole pieces or library members by the
compiled object (the "from compiled source" share of docs/sh3exe-link.md).

Usage: python re/tools/relink.py re/layouts/sh3exe.py [--out DIR]
       (the public from-source build is tools/build_sh3exe.py, which links from the recorded
       inputs in tools/data/sh3exe_build instead of importing this layout)
Tested by re/tests/test_relink_sh3exe.py (and test_section_order.py, test_fullarray.py).

Environment (defaults are the shipped configuration; most are experiment switches, each
documented in a comment where it is read):
  RELINK_BUILD       build directory (default <SH3_ROOT>\\build\\relink\\sh3exe;
                     tools/header_guard.py and the tests set a private one)
  SH3_HYBRID=0       pure blob relink (no spliced functions, no full members)
  SH3_FULL=0         no full TUs/members;  SH3_FULL_MEMBERS=a,b,..  replaces the member list
  SH3_FULL_INPUT=0 / SH3_FULL_TIMER=1   drop / add a command-line object as a full TU
  SH3_PARTITION_OUT  partition JSON to read (default layouts/sh3exe_partition.json)
  SH3_PHANTOMS=0, SH3_PHANTOM_FIT=1|plain|data, SH3_PHANTOM, SH3_OLDNAMES, SH3_LIB_ORDER
                     IAT / library-search experiment hooks
  SH3_POST_RICH=0    keep link's own Rich header;  SH3_OPT_ICF=1  explicit /OPT:ICF
  SH3_SPLIT*, SH3_BSS_TAIL, SH3_DATA_*, SH3_INIT_DATA_*, SH3_FULL_DATA_*, SH3_FULL_RDATA_*,
  SH3_FIRSTDEF_*, SH3_*_ICF_CARVES, SH3_FITTED_ICF(_OLD), SH3_FOLDED_CARVES, SH3_FULL_*_NAMES,
  SH3_FULL_EARLY_REFS, SH3_FULL_HOME_ALIASES, SH3_DEAD_FULL_ORDER, SH3_SECTION_ORDER,
  SH3_VFTABLE_FULL_SYMS, SH3_DATA_ONLY, HYBRID_CHUNK_COMDAT, HYBRID_DEAD_DUPS
                     on/off switches of individual link devices (=0 restores the older
                     behaviour, =1 enables an opt-in one); see the comment at each.
Paths come from tools/toolpaths.py (SH3_ROOT, SH3_TOOLS, SH3_VC71).
"""
import bisect
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), 'tools')
sys.path.insert(0, TOOLS)
sys.path.insert(0, HERE)
import coff  # noqa: E402
from delink import Delinker, PieceMap  # noqa: E402
from iatrefs import iat_sites  # noqa: E402
from image import Image  # noqa: E402
from layoututil import ordered_imports, place_member_symbols  # noqa: E402
from relink import Blob, FullObj, Lib, Obj  # noqa: E402
from coff import CoffObject  # noqa: E402
import hybrid  # noqa: E402
import sh3exe_partition as P  # noqa: E402

import toolpaths  # noqa: E402  (SH3_TOOLS / SH3_ROOT; the defaults are E:\tools / E:\SH3)

IMAGE = os.path.join(toolpaths.VANILLA, 'sh3.exe.vanilla')   # see tools/mkvanilla_sh3exe.py
BUILD = os.environ.get('RELINK_BUILD') or os.path.join(toolpaths.BUILD, 'relink', 'sh3exe')   # header_guard sets a private dir
VC7LIB = toolpaths.VC7LIB      # SH3_TOOLS\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib
PSDK = os.path.join(toolpaths.PSDK_ROOT, 'common', 'Lib')
IMPLIB = os.path.join(toolpaths.BUILD, 'implib')
MSVCRT = os.path.join(VC7LIB, 'msvcrt.lib')
EXPORT = os.path.join(os.path.dirname(HERE), 'analysis', 'sh3exe')

PSDK_KERNEL32 = os.path.join(toolpaths.VC71, 'lib', 'kernel32.lib')
IMPORT_LIBS = {
    'Kernel': os.path.join(IMPLIB, 'Kernel.lib'),
    'WSock32': os.path.join(PSDK, 'WSock32.Lib'),
    'Intro': os.path.join(IMPLIB, 'Intro.lib'),
    'kernel32': os.path.join(BUILD, 'implib', 'kernel32.lib'),   # comp.id 93/2067, see comp_id_implib
    'user32': os.path.join(BUILD, 'implib', 'user32.lib'),       # comp.id 25/9210
    'MessageNet': os.path.join(IMPLIB, 'MessageNet.lib'),
    'MissionEngine': os.path.join(IMPLIB, 'MissionEngine.lib'),
    'SimData': os.path.join(IMPLIB, 'SimData.lib'),
    'FileManager': os.path.join(IMPLIB, 'FileManager.lib'),
    'movietex': os.path.join(IMPLIB, 'movietex.lib'),
    'Utils': os.path.join(IMPLIB, 'Utils.lib'),
    'DrawLib': os.path.join(IMPLIB, 'DrawLib.lib'),
    'msvcrt': MSVCRT,
    'msvcprt': os.path.join(IMPLIB, 'msvcprt.lib'),
    'oldnames': os.path.join(VC7LIB, 'oldnames.lib'),
    # the genuine ATL 7.1 static library (VS.NET 2003 ISO, Vc7/atlmfc/lib); sh3.exe links
    # its atlbase.obj and atlstr.obj members
    'ATL': toolpaths.ATLS_LIB,
    'StateMachine': os.path.join(IMPLIB, 'StateMachine.lib'),
    'version': os.path.join(PSDK, 'Version.Lib'),
    'advapi32': os.path.join(PSDK, 'AdvAPI32.Lib'),
    'shell32': os.path.join(IMPLIB, 'shell32.lib'),
}

# Library search order of the original link.  Static-library pieces are
# packaged as <piece>.lib in BUILD.
LIB_ORDER = ['Kernel', 'StateMachine', 'version', 'WSock32', 'Intro', 'kernel32', 'user32', 'advapi32', 'shell32',
             'C', 'G', 'MessageNet', 'MissionEngine', 'SimData', 'FileManager', 'movietex', 'A', 'Utils', 'B', 'DrawLib',
             'msvcrt', 'oldnames', 'msvcprt', 'ATL']
STATIC_PIECES = ['G', 'A', 'B', 'C']
# MSVCR71 functions that (some) pieces call by their old POSIX names
# (getcwd, stricmp, ...).  OLDNAMES.lib aliases them to the real import, which
# link.exe therefore only pulls in the next search round.
# {decorated import symbol: None (every piece) or set of pieces}
OLDNAME_IMPORTS = {'__chdir': {'E.input'}, '__getcwd': None, '__cprintf': None, '__strcmpi': None, '__stricmp': None}
if os.environ.get('SH3_OLDNAMES') is not None:  # experimentation hook: "__stricmp,__itoa:G+A"
    OLDNAME_IMPORTS = {}
    for item in filter(None, os.environ['SH3_OLDNAMES'].split(',')):
        sym, _, who = item.partition(':')
        OLDNAME_IMPORTS[sym] = set(who.split('+')) if who else None
# Import references a piece makes without any surviving code or data (e.g.
# from COMDATs that /OPT:REF or COMDAT selection discarded).  They only show in
# the original IAT order, which needs these imports pulled earlier.
# {piece: [decorated symbol, ...]}
PHANTOM_REFS = {}
if os.environ.get('SH3_PHANTOM'):  # experimentation hook: "E:sym1+sym2;G:sym3"
    for item in os.environ['SH3_PHANTOM'].split(';'):
        piece, _, syms = item.partition(':')
        PHANTOM_REFS[piece] = syms.split('+')
if os.environ.get('SH3_LIB_ORDER'):  # experimentation hook
    LIB_ORDER = os.environ['SH3_LIB_ORDER'].split(',')

# Phase 2 (hybrid build): reconstructed TUs compiled from source whose MATCH
# functions replace the blob bytes of their piece; STUB/DIFF functions and all
# data stay original bytes.  SH3_HYBRID=0 links pure blobs.
# Every TU with a build.json for this image takes part (tools/buildtus.py); each
# spliced function goes to the piece that owns its address.
import buildtus  # noqa: E402
HYBRID_TUS = buildtus.all_tus('sh3exe')
# Pieces replaced by the full compiled object of their TU (every function MATCH and the
# object's sections reproduce the piece's ranges exactly).  SH3_FULL=0 disables.
SRC_SH3 = os.path.join(buildtus.SRC, 'silenthunter3', 'src', 'SH3')
# Main.cpp: all functions MATCH but the reconstruction lacks Main's .data (32 bytes) and
# globals other pieces use (0x51dacc, 0x54469c, g_crew); input/Timer still have STUBs;
# Sensors (piece C) has a DIFF.  Main links with SH3_FULL_MAIN=1 to see the gaps.
FULL_TUS = {'E.Main': os.path.join(SRC_SH3, 'Main.cpp'), 'E.Window': os.path.join(SRC_SH3, 'Window.cpp')}
if os.environ.get('SH3_FULL_INPUT') != '0':     # 14/14 MATCH; carries the Kernel phantom stub (placeholder name, was ??_U)
    FULL_TUS['E.input'] = os.path.join(SRC_SH3, 'input.cpp')
if os.environ.get('SH3_FULL_TIMER') == '1':     # not yet all MATCH (4/5)
    FULL_TUS['E.Timer'] = os.path.join(SRC_SH3, 'Timer.cpp')
# Library members (G/A/B/C per-TU members) linked as their genuine compiled object instead of a
# (hybrid) blob: FULL_MEMBERS below, or SH3_FULL_MEMBERS="G.SH3_Pages_PageCredits,..." to try more.
# The member name is the piece letter + the TU path below silenthunter3/src with '_' for '/'.
FULL_MEMBERS = ['G.Mission_MisUnitsDestroyed', 'C.Sensors_SensorParams', 'G.SH3_Pages_PageSpectator',
                'G.SH3_Pages_PageGuiReplay',   # no FITTED_ICF_NODES needed since PageGuiReplay (2026-11-11)
                'G.SH3_Pages_PageSettingsMenu',   # 2026-11-11: its FindGameObjectC/L fold into the AUTO_ICF_CARVES
                                                  # carve of G.SH3_Game's GetGameObject (0x4028a0); no fit
                # 2026-11-11, promoted together (alone each flips fold groups; the pair keeps all six and
                # adds NetMissionSettings' Refresh -> $icf_48f060, the original's copy): found by the
                # composed ICF model of single-candidate links (docs/sh3exe-link.md "Set promotion")
                'G.SH3_Pages_PageNetLogin', 'G.SH3_Pages_PageNetMissionSettings',
                # the same way on the 7-member base (alone: Main flips 5 groups, NetGameSettings 2); the
                # pair keeps all seven, and CPageNetGameSettings::Action joins $icf_476980
                'G.SH3_Pages_PageMain', 'G.SH3_Pages_PageNetGameSettings',
                # 2026-11-11 (later), the same way on the 9-member base (alone: PeriscopePage flips OnClose/
                # SetFont/Draw/Action, CareerMain GetFont/Draw, Help OnClose/merr/Draw/Action); the three keep
                # all seven groups.  CareerMain needs FULL_EARLY_REFS (its _itoa import order)
                'G.Menu_PeriscopePage', 'G.SH3_Pages_PageCareerMain', 'G.SH3_Pages_PageHelp',
                # then on the 12-member base (alone: 20mmGun flips Draw/Action, Campaign, Logs merr/Action,
                # NetFinal merr); the four keep all seven groups and add two whose survivors are the original
                # copies: CPage20mmGun::Refresh -> $icf_478a60 (37mmGun's), CPageNetFinal::Action ->
                # CPageNetLogin::Action (0x486a30)
                'G.SH3_Pages_Page20mmGun', 'G.SH3_Pages_PageCampaign', 'G.SH3_Pages_PageLogs',
                'G.SH3_Pages_PageNetFinal',
                # 2026-11-11 (evening), on the 16-member base: a zero set of the composed search (beam 80,
                # depth 7; alone each flips 3..7 groups); real link 951, the nine groups kept and two new
                # ones on the original copies: CPageSetPlayerName::Refresh -> CPageSettingsMenu::Refresh
                # (0x451f30), CPageCredits::Action -> CPageNetLogin::Action (0x486a30)
                'G.Menu_Gui_Dials', 'G.Menu_TerrainPal', 'G.Mission_UnitUtils', 'G.SH3_Pages_PageCredits',
                'G.SH3_Pages_PageExterior', 'G.SH3_Pages_PageSetPlayerName', 'G.SH3_Pages_PageSettings',
                # then on that 23-member base (beam 80, depth 10; alone each flips 3..6 groups): real link 951,
                # the ten groups kept; CPageBinocular::Action joins $icf_476980 and CPageDeckgun::Refresh
                # $icf_478a60 (the original copies)
                'G.Menu_GunSight', 'G.SH3_Pages_MenuUtils', 'G.SH3_Pages_PageBinocular', 'G.SH3_Pages_PageDeckgun',
                'G.SH3_Pages_PageInterior', 'G.SH3_Pages_PagePatrolHist',
                # 2026-11-11 (late night), on the 29-member base after the GunTargets.h / MenuCtlFactory /
                # CReplayEntry source items: a zero set of the composed search (beam 240, depth 4; alone each
                # flips 5..8 groups); real link 951, the ten groups kept with the original survivors
                'G.Mission_MisSelection', 'G.SH3_Pages_PageGameplaySettings', 'G.SH3_Pages_PageNetMain',
                'G.SH3_Pages_PageVideosettings',
                # 2026-11-12, on the 33-member base (after the PeriscopeState split and the Game/NetSettings
                # boundary move): a score-1 set of the composed search (beam 240, depth 4; alone they flip
                # 3..6 groups); real link 951, the image byte-identical to the 33-member link.  New groups,
                # all on the original copies: CReplayEntry::GetClassID -> $icf_4b7940 (Logging's copy),
                # CReplayEntry::IsKindOf -> $icf_456ee0 (PageUboat's), ~CMissionUnitList -> ~CReplayList
                # (0x4708c0).  The model's one point was the merr pair: link.log now names __matherr as the
                # selected symbol (__setargv before), at 0x517af6 in both maps, the image unchanged
                'G.SH3_Pages_PageReplay', 'G.SH3_Pages_PageSaveInGame', 'G.SH3_Pages_PageSingleMission',
                'G.SH3_Pages_PeriscopeState',
                # 2026-11-18 (fableL23, the user's decision): promoted with the FITTED steering nodes below
                # (FITTED_ICF_NODES).  Without them the pair flips Draw, Action, Refresh48f, ActionNL, RefreshSM,
                # GetClassID (785,944 bytes); with them the real link is 951 bytes, 13 groups, 0 flipped.
                'C.Sensors_Sensors', 'A.game_WaterObject',
                # 2026-11-18 (fableL23, bulk trial): the candidates that take part in no fold group and bring no
                # `.rdata` / `.data` shift of their own (docs/icf-rule.md 5.6).  Unsteered 1,064,550 bytes and 7
                # flipped groups; with the nodes below 951 bytes, 13 groups, 0 flipped
                'G.SH3_Pages_PageCareer', 'G.SH3_Pages_PageCareerMenu', 'G.SH3_Pages_PageFinal',
                'G.SH3_Pages_PageRecognitionManual', 'G.Menu_MenuCtlFactory', 'G.Menu_Menu', 'G.Menu_GunSightNames',
                'G.Menu_PeriscopeView', 'G.Mission_PlatformsInfo', 'G.Mission_MisEvTrigObj', 'G.Mission_MisTDC',
                'A.game_ConfigureMan', 'A.game_TerrainMaps',
                # 2026-11-18 (fableL24, stage A): no fold group; their `.rdata` shifts in the hybrid layout were
                # the layout's (DATA_OWNERS 0x52a0c8 / 0x52a948, DATA_OWNER_RANGES 0x528f68).  Unsteered 1,066,814
                # bytes and 4 flipped groups; with the nodes below 951 bytes, 13 groups, 0 flipped
                'G.Menu_MapQuad', 'G.Mission_MisUnitsConfig', 'G.Mission_ContactSettings',
                'B.sh3commands_SH3Commands']
# FITTED LINK DEVICE (the user's decision, 2026-11-18, fableL23; docs/icf-rule.md, docs/sh3exe-link.md fableL23):
# ICF steering nodes, {a full member that must be linked: [(host blob member, size, relocation count)]}.
# What it is.  link's /OPT:ICF keeps, of every group of identical COMDATs, the copy that stands first after its
# unstable qsort of ALL code COMDATs by (relocation count, size), the /OPT:REF-discarded ones included.  The sort
# sees keys only, so which copy survives is a function of the whole key sequence; every full member added to the
# link redraws all groups (13 groups: all kept once in 82,944).  Each entry is one dead COMDAT (0xcc bytes, only
# its key matters) emitted in front of the host blob's own COMDATs (hybrid.py `dead_after`); together they stand
# for the discarded COMDATs of the objects that are still blobs, which the image does not show.
# What it encodes.  Which copy survives in the 13 fold groups (16.3 bits).  It is one of very many solutions and
# no evidence about the original objects.  The compiled objects are linked untouched.
# How to regenerate (about a minute of model search and two links, private directories):
#   1. run_members_frozen.py OUT <extra members or -> SH3_FITTED_ICF=0     (BUILDTUS_OUT = a private object tree)
#   2. icf_steer.py OUT - --nodes 8 --hosts G.SH3_Game,G.SH3_Pages_PageNetLobby,G.Mission_MisNet,A.game_scene,
#      B.sh3commands_InOutCmd_AI_SM_Actions --seeds 6   -> the list for this dict (hosts must be blobs of the set)
#   3. relink with the list (default build: 951 bytes, 13 groups, 0 flipped), then
#      icf_steer.py <relink dir> --fingerprint       -> FITTED_ICF_ARRAY below
# When it must be re-searched.  Whenever the key sequence of the link's `.text` ICF array changes: a full member
# added or removed, a code COMDAT of a full member (or a carve / stub of a blob, or a CRT / ATL member) changing
# its size or relocation count, appearing or disappearing.  tests/test_relink_sh3exe.py fails loudly then
# (test_fitted_icf_nodes_match_the_array: the array's fingerprint; test_icf_survivors_with_fitted_nodes: the
# survivors).  Edits to TUs that are not full members cannot change it.  SH3_FITTED_ICF=0 links without nodes.
FITTED_ICF_NODES = {
    # the 56-member set (fableL24 stage A; every set needs its own nodes: docs/icf-rule.md 5.2, 5.7).
    # 2026-11-20 (rdataA, coordinator-approved): re-searched after Game.cpp's `new CIniFile` (Game.obj's
    # ??0CPageIniFile node gone, ??_GCIniFile at another place in its section table; unsteered: 9 flipped
    # groups); 352 model evaluations, seed 1.  Was: ('G.SH3_Game', 85, 2), ('G.SH3_Pages_PageNetLobby', 116, 0),
    # ('G.SH3_Pages_PageNetLobby', 78, 1), ('G.Mission_MisNet', 89, 0), ('A.game_scene', 70, 2),
    # ('A.game_scene', 34, 0), ('A.game_scene', 63, 2), ('B.sh3commands_InOutCmd_AI_SM_Actions', 51, 2)
    'C.Sensors_Sensors': [('G.SH3_Pages_PageNetLobby', 39, 0), ('G.SH3_Pages_PageNetLobby', 42, 2),
                          ('G.Mission_MisNet', 35, 0), ('G.Mission_MisNet', 22, 2), ('G.Mission_MisNet', 80, 1),
                          ('A.game_scene', 41, 0), ('B.sh3commands_InOutCmd_AI_SM_Actions', 15, 2),
                          ('B.sh3commands_InOutCmd_AI_SM_Actions', 7, 1)],
}
# sha256 of the default link's `.text` ICF array (owner, relocation count, size of every node in order) the
# nodes were searched for and verified on (tools/icf_steer.py --fingerprint on the relink's directory)
FITTED_ICF_ARRAY = '012646c02f867813587c0084603e940a8d5e852a790159971e740e3db3810c0c'   # rdataA 2026-11-20; was d56c5ce2..17162
# History.  2026-11-04: four nodes found one at a time (tools/icf_promote.py fit).  Retired 2026-11-11: with
# PageGuiReplay full (its CPageGuiReplay::Action/Draw overrides are real
# COMDATs that fold into the $icf_ carves at 0x476980/0x47fab0) every fold group kept the
# original survivor with NO steering node, and the member set grew to 37 by searching for sets that need none
# (128,000 sets tried by fableC3; every later candidate flipped 5..10 groups).  The four former nodes, kept for
# reference (SH3_FITTED_ICF_OLD=1 restores them; they then flip SetFont):
FITTED_ICF_NODES_OLD = {
    'G.Mission_MisUnitsDestroyed': [('G.Mission_MisNet', 7, 1)],
    'C.Sensors_SensorParams': [('G.Mission_CampaignRadioMessages', 1, 0)],
    'G.SH3_Pages_PageSpectator': [('G.SH3_Pages_PageComLobby', 46, 0), ('G.SH3_Pages_PageNetLogin', 22, 1)],
}
if os.environ.get('SH3_FITTED_ICF_OLD') == '1':
    FITTED_ICF_NODES = dict(FITTED_ICF_NODES_OLD)
if os.environ.get('SH3_FULL_MEMBERS') is not None:
    FULL_MEMBERS = [m for m in os.environ['SH3_FULL_MEMBERS'].split(',') if m]

# FITTED link device (the user's decision, wired by fableL18; docs/sh3exe-link.md fableL17 item 5 / fableL18):
# the order of the listed COMDAT sections of a member's compiled object, {member: [COMDAT symbols in sh3.exe's
# address order]}.  MisNet only.  cl writes MisNet.obj's fourteen `??_E?$TMisNetMsg<N>` adjustor thunks into
# consecutive section slots in an order that is a hash of c1xx heap addresses (docs/cl-emission-order.md,
# fableL16: 399 neutral paddings give 399 orders; stopping record), and link lays an object's COMDATs out in
# section-table order (fableL17).  section_ordered() gives a link that takes the object WHOLE a copy in which
# the 40-byte headers of the listed sections are permuted among their own slots (tools/permsec.py: bytes,
# relocations, symbol-table order, string table and file length are the compiled object's); BUILDTUS_OUT and
# the hybrid splice (which places functions by address) never see it.  The list is sh3.exe's 0x4c55b0 ..
# 0x4c5680 (class ids 77 71 70 7c 72 7b 78 7d 76 79 75 74 7a 73; 0x6f's thunk is MisUnits.obj's and keeps its
# slot).  tests/test_section_order.py checks the copy with permsec.check.  SH3_SECTION_ORDER=0 turns it off.
FULL_SECTION_ORDER = {
    'G.Mission_MisNet': ['??_E?$TMisNetMsg@$0%s@@@W3AEPAXI@Z' % k for k in
                         'HH HB HA HM HC HL HI HN HG HJ HF HE HK HD'.split()],
}
if os.environ.get('SH3_SECTION_ORDER') == '0':
    FULL_SECTION_ORDER = {}


def section_ordered(member, obj):
    """The object a link takes for `member` as a whole: `obj`, or for a member of FULL_SECTION_ORDER a copy
    below BUILD with the listed sections in the listed order (FITTED link device, see there).  Raises if the
    copy is anything but the compiled object with those section headers permuted (permsec.check)."""
    names = FULL_SECTION_ORDER.get(member)
    if not names or not obj:
        return obj
    import permsec
    with open(obj, 'rb') as f:
        data = f.read()
    perm = permsec.permute(data, names)
    bad = permsec.check(data, perm, names)
    if bad:
        raise ValueError('FULL_SECTION_ORDER %s: %s' % (member, '; '.join(bad[:5])))
    out = os.path.join(BUILD, 'secorder')
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, member + '.obj')
    with open(path, 'wb') as f:
        f.write(perm)
    return path


def member_cpp(member):
    """silenthunter3/src/<project>/<...>/<tu>.cpp of a library member name (G.SH3_Pages_PageCredits)."""
    if '.' not in member:
        raise ValueError('no TU for the unsplit piece %s' % member)
    want = member.split('.', 1)[1]
    root = os.path.join(buildtus.SRC, 'silenthunter3', 'src')
    for cpp in buildtus.all_tus('sh3exe'):
        rel = os.path.splitext(os.path.relpath(cpp, root))[0].replace(os.sep, '_').replace('/', '_')
        if rel == want:
            return cpp
    raise ValueError('no TU for member %s' % member)


if os.environ.get('SH3_FULL') == '0':
    FULL_TUS = {}
    FULL_MEMBERS = []
if os.environ.get('SH3_HYBRID') == '0':
    FULL_MEMBERS = []    # full library members need the hybrid ICF model (HYBRID_*_COMDAT, HYBRID_DEAD_DUPS)
if os.environ.get('SH3_HYBRID') == '0':
    HYBRID_TUS = []

WINMAIN = 0x401e90
CRT_MEMBERS = ['atonexit.obj', 'crtexew.obj', 'ftol2.obj', 'chkstk.obj', 'ti_inst.obj', 'lldiv.obj', 'llmul.obj',
               'initsect.obj', 'fp8.obj', 'merr.obj', 'sehprolg.obj', 'ehvecdtr.obj', 'secchk.obj', 'seccinit.obj',
               'cinitexe.obj', 'xncommod.obj', 'xtxtmode.obj', 'wildcard.obj', 'dllargv.obj', '_newmode.obj',
               'seccook.obj', 'loadcfg.obj']
# atls.lib members linked into sh3.exe and where their code/constants lie
ATL_MEMBERS = ['atlbase.obj', 'atlstr.obj']
ATL_WINDOWS = [(0x517c18, 0x517f64), (0x51bd1a, 0x51bd80), (0x51cf6b, 0x51cf8a), (0x532e64, 0x532ec8)]
MANUAL_NAMES = {0x543b00: '___security_cookie', 0x532e20: '??_7type_info@@6B@', WINMAIN: '_WinMain@16',
                # the game's own global operator delete (input.cpp), which the CRT objects bind to
                0x401640: '??3@YAXPAX@Z',
                # ATL globals the game code uses (atls.lib atlbase.obj / atlstr.obj)
                0x6310ac: '?_AtlBaseModule@ATL@@3VCAtlBaseModule@1@A',
                0x6310f4: '?g_strmgr@ATL@@3VCAtlStringMgr@1@A'}

# Game data that no compiled TU defines (still blob .data/.bss) but that source
# references by name; the blob holding it exports the name so a hybrid TU can bind
# to it.  Add an entry when a reconstructed TU needs a blob global (the delinker only
# names data referenced from MATCH functions).
DATA_NAMES = {
    0x5fcdfc: '?g_nOfficers@@3HA',      # int g_nOfficers (game/gameinfo_decls.h)
}
MANUAL_NAMES.update(DATA_NAMES)

# msvcrt members pulled by the pieces, in original .text order, with the
# MSVCR71 import whose thunk follows them (sh3.exe 0x5175e0-0x517c18).
# (trigger symbol, MSVCR71 import, -1 = just before it / +1 = just after it)
STATIC_TRIGGERS = [('_atexit', '_purecall', -1), ('__ftol2', '_CIpow', -1), ('__chkstk', '_CIpow', -1),
                   ('??_R0?AVtype_info@@@8', '_CxxThrowException', -1),
                   ('??_7type_info@@6B@', '_CxxThrowException', -1),
                   ('__alldiv', '_CIacos', 1), ('__allmul', '_CIacos', 1),
                   ('___security_cookie', 'memset', -1), ('@__security_check_cookie@4', 'memset', -1)]

# Linker-generated import thunk runs in .text (not owned by any piece).
THUNK_RUNS = [
    (0x4d6640, 0x4d68ec), (0x50ecb4, 0x50ed4a), (0x517590, 0x5175d2), (0x5175e0, 0x5175e6),
    (0x51781e, 0x517824), (0x5178de, 0x5178ea), (0x517936, 0x517954), (0x517a44, 0x517a56),
    (0x517ade, 0x517ae4), (0x517b48, 0x517b4e), (0x517c0c, 0x517c18), (0x517f64, 0x5180f6),
    (0x519ff2, 0x51a00a), (0x51a04a, 0x51a050), (0x51a0b6, 0x51a0bc),
]
SAFESEH_HANDLERS = list(range(0x51a0c0, 0x51a250, 0x10))  # 25 __ehhandler stubs (from the load config)
IAT = (0x51d000, 0x51da74)

with open(os.environ.get('SH3_PARTITION_OUT', os.path.join(HERE, 'sh3exe_partition.json'))) as f:
    PART = json.load(f)['ranges']
# ATL registers its initializers through .CRT$XCL (init_seg(lib)), ahead of XCU.
XCL_ATL = (0x53b008, 0x53b014)
PART['.CRT$XCU']['E'] = [XCL_ATL[1], PART['.CRT$XCU']['E'][1]]
# .rdata$r 0x5330a0-0x5330f0 is type_info's RTTI, contributed by msvcrt's ti_inst.obj
PART['.rdata$r'] = {'CRT1': [0x5330a0, 0x5330f0]}
# ATL's .rdata starts with IID_IAtlStringMgr at 0x532e64 (the msvcrt members' EH tables end there)
PART['.rdata']['CRT1'][1] = PART['.rdata']['ATL'][0] = 0x532e64
# Piece boundaries fixed from evidence the isotonic partition misses:
#  * A's dynamic initializers start at 0x51b6e0 ($yc), 0x51cce0 ($yd), XCU entry 0x53b1fc;
#    A's $yd range itself starts two thunks earlier, at 0x51ccc0: 0x51ccc0 / 0x51ccd0 are the atexit
#    destructors of two function statics of scene.cpp (A's first member; 0x566648, and DrawMuseum's
#    s_overlay 0x5667e0), referenced by scene's code only (2026-11-15, fableX1: with them in G's range a
#    full menubase.obj left scene's reference to 0x51ccd0 unresolved)
#    they construct A's globals (A .bss/.data/.rdata).  The original pull order shows
#    it: Kernel's ??0sRuntimeClass is first referenced by A, not G.
#  * A's .data starts at 0x541c70 (object constructed by A's initializer 0x51b970).
#  * E's .bss runs to 0x544998: Main.cpp's function statics and Timer.cpp's g_Timer
#    (0x5447c8-0x544884) are E's; G's first object uses 0x544998.
#  * 2026-11-15 (fableL4): the G / A boundary of .data and .bss is where scene.obj (A's first object) begins:
#    .data 0x53d250 (scene's file-extension table; gameinfo.obj's .data runs 0x53d2d0-0x541c70), .bss 0x5661b0
#    (scene 0x5661b0-0x566898: g_ctlType, the file static g_bLoadErrors 0x5661b4, the loader strings ..;
#    menucontrols.obj's own .bss is 0x18 bytes and ends at 0x5661ac; gameinfo 0x566898-0x5fefb4: fableL3 measured both ranges on the compiled
#    gameinfo.obj, every symbol at its original address).  Before, A's .data began at 0x541c70 and its .bss at
#    the partition's 0x5fd920, and the split gave everything in between to G's last member (menucontrols);
#    see DATA_OWNER_RANGES for the two objects' ranges inside A.
for sec, left, right, va in (('.text$yc', 'G', 'A', 0x51b6e0), ('.text$yd', 'G', 'A', 0x51ccc0),
                             ('.CRT$XCU', 'G', 'A', 0x53b1fc), ('.data', 'G', 'A', 0x53d250),
                             ('.bss', 'G', 'A', 0x5661b0), ('.bss', 'E', 'G', 0x544998),
                             # A's .rdata begins with the string literals of scene.cpp's namespace-scope tables
                             # ("byte" 0x52d588 .. "*.dat" 0x52d5f0: cl writes those at the head of the object's
                             # .rdata, last definition first); menucontrols' last vftable ends at 0x52d588
                             ('.rdata', 'G', 'A', 0x52d588)):
    PART[sec][left][1] = PART[sec][right][0] = va
# C's .rdata starts with an unreferenced 8-byte constant (float -1000.0 + pad) at
# 0x532ec0; atls.lib's atlbase/atlstr .rdata end there (genuine ATL objects)
PART['.rdata']['ATL'][1] = PART['.rdata']['C'][0] = 0x532ec0
# .bss ends with the CRT's communal variables (__adjust_fdiv, __onexitend, __onexitbegin)
PART['.bss']['C'][1] = 0x63111c

TEXT = {name: ranges for name, ranges in P.PIECES}
# Game.cpp (G's first object) starts with CGame::GetClassID at 0x402890
TEXT['E'] = [(0x401000, 0x402890)]
TEXT['G'] = [(0x402890, 0x4d6640)]

# ---- per-TU objects -------------------------------------------------------
# The command-line objects, in command-line order, with their .text ranges (match
# reports of src/silenthunter_root/silenthunter3/src/SH3/*.cpp).  Their other
# sections are split from E's ranges by which TU's code references each item.
CMDLINE_TUS = [('input', 0x401000, 0x401690), ('Main', 0x401690, 0x4023e0),
               ('Timer', 0x4023e0, 0x402530), ('Window', 0x402530, 0x402890)]
# TU-owned functions outside .text (dynamic initializers / atexit dtors), from the reports
TU_EXTRA_CODE = {'Main': [(0x51a250, 0x51a2a0), (0x51bd90, 0x51bdd0)], 'Timer': [(0x51a2a0, 0x51a2b0)]}


def _refs_tsv():
    out = []
    with open(os.path.join(EXPORT, 'refs.tsv')) as f:
        for line in f:
            p = line.split(chr(9))
            try:
                out.append((int(p[0], 16), int(p[1], 16)))
            except ValueError:
                pass
    return out


_REFS = None
# .bss tail to the last member of a piece (split_piece); SH3_BSS_TAIL=0 restores the plain fit
BSS_TAIL_TO_LAST = os.environ.get('SH3_BSS_TAIL') != '0'
# split_piece evidence (2026-11-11): data targets refs.tsv lacks, from a linear sweep of .text (e.g.
# PageLayout's function statics 0x553fc8/0x554070, which the fit gave to GuiEventCamera), and the
# .text$yc/$yd functions no report covers as items of their own (PeriscopeView's atexit dtor
# 0x51ca20, which sat inside GunSight's 0x51ca10 item).  SH3_SPLIT_SWEEP=0 restores the old split.
SPLIT_SWEEP = os.environ.get('SH3_SPLIT_SWEEP') != '0'


def _sweep_data_refs(tsv):
    """(from, to) of DIR32 operands in .text whose data target refs.tsv does not have."""
    known = {b for a, b in tsv}
    img = Image(IMAGE)
    lo, hi = P.SECTIONS['.rdata'][0], P.SECTIONS['.bss'][1]
    return [(a, b) for a, b, k in P.sweep_refs(img, 0x401000, P.SECTIONS['.text$x'][0])
            if k == 'abs' and lo <= b < hi and b not in known]


# SPLIT_DATA_TABLES (2026-11-11; SH3_SPLIT_DATA_TABLES=0 off): a .rdata item no code references but
# a pointer in a member's .data does goes to that member (VoiceCmd's phrase strings, see split_piece)
SPLIT_DATA_TABLES = os.environ.get('SH3_SPLIT_DATA_TABLES') != '0'
# DATA_PTR_EVIDENCE (2026-11-11; SH3_DATA_PTR_EVIDENCE=0 off): the converse for .data: a .data pointer to
# .rdata that no code references is evidence for that .rdata's owner (split_piece)
DATA_PTR_EVIDENCE = os.environ.get('SH3_DATA_PTR_EVIDENCE') != '0'
# DATA_TABLE_RUNS (2026-11-11, later; SH3_DATA_TABLE_RUNS=0 off): a pointer run's evidence covers the whole run
DATA_TABLE_RUNS = os.environ.get('SH3_DATA_TABLE_RUNS') != '0'
# INIT_DATA_EVIDENCE (2026-11-11, later; SH3_INIT_DATA_EVIDENCE=0 off): an unreported initializer/atexit dtor is
# the member's whose code alone uses the data it touches (split_piece, .text$yc/$yd)
INIT_DATA_EVIDENCE = os.environ.get('SH3_INIT_DATA_EVIDENCE') != '0'
# INIT_DATA_POSITION (2026-11-12; SH3_INIT_DATA_POSITION=0 off): such an initializer whose data no member's code
# uses either goes to the member that owns the data's position (nearest code-referenced item at or below it),
# not to the member whose $yc item precedes it (PageMuseum swallowed PageEffects' 0x547510 initializer)
INIT_DATA_POSITION = os.environ.get('SH3_INIT_DATA_POSITION') != '0'
_DATA_PTRS = None
_CODED_DATA = {}


def _coded_data(code):
    """sorted [(data va, {code member indices})] of the .data/.bss targets the members' code references."""
    key = tuple(code)
    if key not in _CODED_DATA:
        dlo, dhi = P.SECTIONS['.data'][0], P.SECTIONS['.bss'][1]
        rs = sorted((a, b, i) for i, a, b in code)
        starts = [a for a, b, i in rs]
        refd = {}
        for frm, to in _REFS:
            if dlo <= to < dhi:
                k = bisect.bisect_right(starts, frm) - 1
                if k >= 0 and frm < rs[k][1]:
                    refd.setdefault(to, set()).add(rs[k][2])
        _CODED_DATA.clear()
        _CODED_DATA[key] = sorted(refd.items())
    return _CODED_DATA[key]


# DATA_ONLY_MEMBERS (2026-11-11, later; SH3_DATA_ONLY=0 off): TUs with no function, so report_members (one member
# per match report's code) has no place for them.  [(member, member it follows, {section: (start, end)})].
# Menu/GunSightNames.cpp holds only g_szShellNames: .data 0x53d078..0x53d087 (no code reference) and its four
# string literals 0x529978..0x5299a7 (SS/AA/HE/AP_shell, newest first), after GunSight's own plain-.rdata 5.0f
# (0x529974): cl 13.10 emits a TU's .data-initializer literals before its plain-.rdata objects, so the table is
# not GunSight.obj's.  The ranges are checked against the compiled object (_check_data_only).
# SH3/Pages/PageNetSession_pch.cpp (2026-11-17, fableL14; empty ranges): the object that creates PageNetSession.cpp's
# precompiled header, linked behind PageNetSession.obj.  Nothing of it is in the image: its COMDATs are the header's
# inline functions, all discarded, but their references make link load the 52 msvcp71 imports sh3.exe's import
# table has at the net pages' place (the exact-array link's IAT 278 -> 260 slots off, with the session model's
# GetRowText in the c_str import form).  The hybrid build does not chain it (link_chain) and is unchanged.
DATA_ONLY_MEMBERS = [('G.Menu_GunSightNames', 'G.Menu_GunSight',
                      {'.data': (0x53d078, 0x53d088), '.rdata': (0x529978, 0x5299a8)}),
                     ('G.SH3_Pages_PageNetSession_pch', 'G.SH3_Pages_PageNetSession', {})]
if os.environ.get('SH3_DATA_ONLY') == '0':
    DATA_ONLY_MEMBERS = []


def _insert_data_only(piece, members):
    """members (report_members) with each DATA_ONLY_MEMBERS entry of this piece after its predecessor."""
    out = list(members)
    for name, after, ranges in DATA_ONLY_MEMBERS:
        if name.split('.', 1)[0] != piece:
            continue
        k = next((i for i, m in enumerate(out) if m[0] == after), None)
        if k is None:
            raise ValueError('DATA_ONLY_MEMBERS: %s follows %s, which is not a member' % (name, after))
        out.insert(k + 1, (name, [], []))
    return out


def _carve_data_only(out, names, name, ranges):
    """Give a data-only member its ranges; the members that held them lose them at an edge (members before it
    keep what lies below, members after it what lies above)."""
    pos = names.index(name)
    for sec, (a, b) in ranges.items():
        for m in names:
            if m == name or sec not in out[m]:
                continue
            s, e = out[m][sec]
            if e <= a or b <= s:
                continue
            if a <= s and e <= b:
                del out[m][sec]
            elif s < a and e <= b and names.index(m) < pos:
                out[m][sec] = (s, a)
            elif a <= s and b < e and names.index(m) > pos:
                out[m][sec] = (b, e)
            else:
                raise ValueError('DATA_ONLY_MEMBERS: %s %s %#x..%#x splits %s %#x..%#x' % (name, sec, a, b, m, s, e))
        out[name][sec] = (a, b)


def _check_data_only(name, ranges, img):
    """The compiled object's .data size and .rdata contents must fit the declared ranges."""
    if not ranges:      # a PCH-creating object: dead COMDATs only, nothing to place
        return
    try:
        obj = buildtus.compile_one(member_cpp(name))
    except ValueError:
        return
    if not obj or not os.path.exists(obj) or not os.path.getsize(obj):
        return
    o = CoffObject.load(obj)
    if any(s.name == '.text' and s.data for s in o.sections):
        raise ValueError('DATA_ONLY_MEMBERS: %s has code' % name)
    dsize = sum(len(s.data) for s in o.sections if s.name == '.data')
    if '.data' in ranges and dsize != ranges['.data'][1] - ranges['.data'][0]:
        raise ValueError('DATA_ONLY_MEMBERS: %s .data is %d bytes, range %#x..%#x' % ((name, dsize) + ranges['.data']))
    if '.rdata' in ranges:
        a, b = ranges['.rdata']
        data = img.read(a, b - a)
        for s in o.sections:
            if s.name == '.rdata' and s.data and bytes(s.data) not in data:
                raise ValueError('DATA_ONLY_MEMBERS: %s .rdata item %r not in %#x..%#x' % (name, bytes(s.data), a, b))


def _data_pointer_refs():
    global _DATA_PTRS
    if _DATA_PTRS is None:
        _DATA_PTRS = [(a, b) for a, b, k in P.pointer_refs(Image(IMAGE), *P.SECTIONS['.data'])]
    return _DATA_PTRS


def split_piece(part, piece, members, start_override=None):
    """Split a piece's non-.text sections among its members (in link order).

    members: [(name, [.text ranges], [extra code ranges ($yc/$yd/$x functions)])].
    Items of each section go to the member whose code references them (first
    referencer for .rdata COMDAT constants; a member's dynamic initializers own the
    globals they construct; $yc/$yd/XCU follow the initializer functions), labels kept
    monotone in link order (partition.isotonic_labels).
    Returns {member: {section: (start, end)}}."""
    global _REFS
    from partition import isotonic_labels
    if _REFS is None:
        _REFS = _refs_tsv()
        if SPLIT_SWEEP:
            _REFS = _REFS + _sweep_data_refs(_REFS)
    names = [m[0] for m in members]
    code = [(i, a, b) for i, m in enumerate(members) for a, b in m[1]]
    extra = [(i, a, b) for i, m in enumerate(members) for a, b in m[2]]
    allcode = code + extra
    img = Image(IMAGE)

    def tu_of(va, ranges=allcode):
        for i, a, b in ranges:
            if a <= va < b:
                return i
        return None

    tu_default = allcode
    out = {n: {} for n in names}
    # .data before .rdata: with SPLIT_DATA_TABLES, a .rdata item that only a member's .data table
    # points to belongs to that member (the .data split uses code references only)
    secs = ('.text$x', '.text$yc', '.text$yd', '.CRT$XCU', '.xdata$x', '.data', '.rdata', '.bss') \
        if SPLIT_DATA_TABLES else ('.text$x', '.text$yc', '.text$yd', '.CRT$XCU', '.xdata$x', '.rdata', '.data', '.bss')
    if SPLIT_DATA_TABLES and DATA_PTR_EVIDENCE:
        # a first .rdata pass (code evidence only) gives the owners DATA_PTR_EVIDENCE reads for .data
        secs = ('.text$x', '.text$yc', '.text$yd', '.CRT$XCU', '.xdata$x', '.rdata', '.data', '.rdata', '.bss')
    rdata_code = None   # .rdata items some code references (first .rdata pass)
    init_extra = []     # INIT_DATA_EVIDENCE items: (member, start, end)
    for sec in secs:
        r = part.get(sec, {}).get(piece)
        if not r or r[1] <= r[0]:
            continue
        lo = (start_override or {}).get(sec, SECTION_START.get((sec, piece), r[0]))
        hi = r[1]
        if sec in ('.text$yc', '.text$yd'):
            items = {a for i, a, b in extra if lo <= a < hi} | {lo}
            byref = {}
            if SPLIT_SWEEP:
                # a function no report covers is an item of its own, owned by the member whose
                # code references it (an initializer registers its atexit dtor)
                # (Ghidra misses some of these, e.g. 0x51ca10/0x51ca20: every referenced address counts)
                for frm, to in _REFS:
                    if lo <= to < hi and tu_of(to) is None:
                        t = tu_of(frm)
                        if t is not None:
                            byref.setdefault(to, {}).setdefault(t, 0)
                            byref[to][t] += 1
                items |= set(byref)
            items = sorted(items)
            ev = [{tu_of(a): 1} if tu_of(a) is not None else byref.get(a, {}) for a in items]
            if INIT_DATA_EVIDENCE:
                # an initializer (an XCU entry's target) or atexit dtor (pushed by one) that no report
                # covers and no member's code references belongs to the member whose code alone uses the
                # .data/.bss it touches.  MenuUtils' g_MarkerMaterial: its $E1 0x51b270 and atexit dtor
                # 0x51c890 lay inside G.SH3_Game's $yc/$yd ranges, so with MenuUtils full both copies
                # were linked (.text$yc/$yd +0x30, one XCU entry too many)
                xr = part.get('.CRT$XCU', {}).get(piece)
                starts = {img.u32(x) for x in range(*xr, 4)} if xr and sec == '.text$yc' else set()
                if sec == '.text$yd':
                    starts = {to for frm, to in _REFS if lo <= to < hi and tu_of(frm) is None
                              and P.SECTIONS['.text$yc'][0] <= frm < P.SECTIONS['.text$yc'][1]}
                cand = sorted(a for a in starts if lo <= a < hi and a not in items)
                dlo, dhi = P.SECTIONS['.data'][0], P.SECTIONS['.bss'][1]
                bounds = sorted(set(items) | set(cand)) + [hi]
                added = []
                for a in cand:
                    end = bounds[bounds.index(a) + 1]
                    tg = {to for frm, to in _REFS if a <= frm < end and dlo <= to < dhi}
                    votes = {}
                    for frm, to in _REFS:
                        if to in tg and not (a <= frm < end):
                            t = tu_of(frm, code)
                            if t is not None:   # other initializers/dtors (the partner dtor) do not vote
                                votes[t] = votes.get(t, 0) + 1
                    if tg and not votes and INIT_DATA_POSITION:
                        # no member's code uses the data either (PageEffects' 0x547510, constructed by
                        # 0x51b2c0 / destroyed by 0x51c8b0, XCU 0x53b17c): the data's position decides.
                        # The owner is the member of the nearest code-referenced item at or below it in
                        # the same section, as the isotonic .data/.bss split assigns an unreferenced item
                        own = set()
                        cd = _coded_data(code)
                        cva = [va for va, ts in cd]
                        for d in tg:
                            slo = P.SECTIONS['.bss' if d >= P.SECTIONS['.bss'][0] else '.data'][0]
                            k = bisect.bisect_right(cva, d) - 1
                            if k >= 0 and cva[k] >= slo and len(cd[k][1]) == 1:
                                own |= cd[k][1]
                            else:
                                own.add(None)
                        if len(own) == 1 and None not in own:
                            votes = {own.pop(): 1}
                    if tg and len(votes) == 1:
                        added.append((next(iter(votes)), a, end))
                if added:
                    for t, a, end in added:
                        k = bisect.bisect_left(items, a)
                        items.insert(k, a)
                        ev.insert(k, {t: 1})
                        init_extra.append((t, a, end))
        elif sec == '.CRT$XCU':
            items = list(range(lo, hi, 4))
            ev = []
            for a in items:
                t = tu_of(img.u32(a))
                ev.append({t: 1} if t is not None else {})
        else:
            ev_by = {}
            for frm, to in _REFS:
                if lo <= to < hi:
                    t = tu_of(frm)
                    if t is not None:
                        w = 100 if tu_of(frm, extra) is not None and sec in ('.data', '.bss') else 1
                        ev_by.setdefault(to, {}).setdefault(t, 0)
                        ev_by[to][t] += w
            if sec == '.rdata' and rdata_code is None:
                rdata_code = set(ev_by)
            if sec == '.data' and DATA_PTR_EVIDENCE and rdata_code is not None:
                # a .data item no code references whose pointers go to .rdata no code references either
                # (GunSight's g_szShellNames 0x53d078 -> its "AP_shell".. strings; MisContacts' flag/name
                # table 0x53d088..0x53d0c0 -> its strings at 0x529c80..): the pointer site is evidence
                # for the owner of those strings (first .rdata pass)
                # A table some code references is its referencer's (VoiceCmd's s_voicePhrases 0x5437b8, whose
                # strings the first pass gave to CameraCmd): a run of pointer sites at one stride (4: a
                # pointer array; 8: {id, pointer} records) is skipped when a code-referenced item lies in
                # [run start - 4, run end] (VoiceCmd's code reads 0x5437b8, the record before 0x5437bc).
                rranges = [(names.index(n), *out[n]['.rdata']) for n in names if '.rdata' in out[n]]
                sites = sorted(f for f, t in _data_pointer_refs() if lo <= f < hi)
                coded, skip, run, runs = sorted(ev_by), set(), [], []
                for f in sites + [None]:
                    stride = run[1] - run[0] if len(run) > 1 else None
                    if run and (f is None or f - run[-1] > 8 or (stride is not None and f - run[-1] != stride)):
                        k = bisect.bisect_left(coded, run[0] - 4)
                        if k < len(coded) and coded[k] <= run[-1]:
                            skip.update(run)
                        else:
                            runs.append(run)
                        run = []
                    if f is not None:
                        run.append(f)
                ptr_ev = set()
                for frm, to in _data_pointer_refs():
                    if lo <= frm < hi and frm not in ev_by and frm not in skip and to not in rdata_code:
                        t = tu_of(to, rranges)
                        if t is not None:
                            ev_by[frm] = {t: 1}
                            ptr_ev.add(frm)
                if DATA_TABLE_RUNS:
                    # a table is one object: when the evidenced sites of a run agree on one owner, every
                    # site of the run is that owner's, and so is each {flag, pointer} record's head
                    # (stride 8).  MisContacts' {flag, letter} table 0x53d088..0x53d0bf: its "V"/"M"
                    # entries point at strings pooled in earlier objects (no evidence), the others at
                    # MisContacts' "R".."D" (0x529c80..0x529c93); the first record went to GunSight
                    for rn in runs:
                        own = {next(iter(ev_by[f])) for f in rn if f in ptr_ev}
                        if len(own) != 1 or len(rn) < 2:
                            continue
                        t = own.pop()
                        heads = [f - 4 for f in rn] if rn[1] - rn[0] == 8 else []
                        for f in rn + heads:
                            if lo <= f < hi and f not in coded:
                                ev_by[f] = {t: 1}
            if sec == '.rdata' and SPLIT_DATA_TABLES:
                # pointers in a member's .data (VoiceCmd's s_voicePhrases table 0x5437b8.. -> its
                # phrase strings 0x532504..0x5328d4, which no code references and which therefore
                # went to CameraCmd, the member before)
                dranges = [(names.index(n), *out[n]['.data']) for n in names if '.data' in out[n]]
                for frm, to in _data_pointer_refs():
                    if lo <= to < hi and not ev_by.get(to):
                        t = tu_of(frm, dranges)
                        if t is not None:
                            ev_by[to] = {t: 1}
            for _a, _own in DATA_OWNERS.items():   # measured owners of items no member's own code references
                if lo <= _a < hi and _own in names:
                    ev_by[_a] = {names.index(_own): 100}
            for _a, _b, _own in DATA_OWNER_RANGES:   # ... and of whole runs (an object's plain section)
                if lo <= _a and _b <= hi and _own in names:
                    for _x in [x for x in ev_by if _a <= x < _b] + [_a]:
                        ev_by[_x] = {names.index(_own): 100}
            items = sorted(set(ev_by) | {lo})
            if sec == '.bss' and BSS_TAIL_TO_LAST:
                # the piece's .bss ends in a block whose items are not in member order (globals
                # of many members interleaved, e.g. G 0x5657cc..0x5fd920 after menucontrols);
                # once the last member's own .bss has begun, nothing later can belong to an
                # earlier member: the rest goes to the last member, not to the fit
                last = len(names) - 1
                tail = [a for a in items if set(ev_by.get(a, {})) == {last}]
                if tail and last > 0:
                    for a in items:
                        if a >= tail[0]:
                            ev_by[a] = {last: 1}
            ev = []
            for a in items:
                d = ev_by.get(a, {})
                if sec == '.rdata' and d:
                    d = {min(d): sum(d.values())}
                ev.append(d)
        labels = isotonic_labels(ev, len(names))
        if init_extra:   # the INIT_DATA_EVIDENCE functions count as their member's code from now on
            extra.extend(init_extra)
            tu_default.extend(init_extra)   # the list tu_of's default argument is bound to
            if allcode is not tu_default:
                allcode.extend(init_extra)
            del init_extra[:]
        starts = {}
        for a, lab in zip(items, labels):
            starts.setdefault(lab, a)
        order = sorted(starts)
        for k, lab in enumerate(order):
            end = starts[order[k + 1]] if k + 1 < len(order) else hi
            out[names[lab]][sec] = (lo if k == 0 else starts[lab], end)
        if sec in ('.data', '.bss') and FULL_DATA_SIZES:
            _fit_full_sizes(out, names, sec, ev_by)
        if sec == '.rdata' and FULL_RDATA_TAIL and FULL_RDATA_ITEMS:
            _fit_full_rdata_tail(out, names, items, ev, img)
        if sec == '.rdata' and FULL_RDATA_HEAD_FIT and FULL_RDATA_HEAD:
            _fit_full_rdata_head(out, names, items, ev, img)
        if sec == '.text$x':   # $x stubs now count as their member's code for .xdata$x
            extra += [(names.index(n), *out[n][sec]) for n in names if sec in out[n]]
            allcode = code + extra
    return out


# Data items whose owner no code of the owner shows (2026-11-15, fableC3).  0x5540a0: an int that only CGame's ctor
# (0x408dac, G.SH3_Game) writes; it is the first plain .bss item of SoundSM.obj (cl writes a TU's namespace-scope
# .bss ahead of the COMDAT .bss of function statics, and PageLoading's GetSoundMgrClass static 0x554098 / guard
# 0x55409c come first; Menu/SoundSM.cpp defines it as g_soundSMUnused).  Without the entry the split gives it to
# PageLoading (SoundSM's first referenced item is 0x5540a4) and a full PageLoading or SoundSM fails LNK2019 / LNK2005.
DATA_OWNERS = {0x5540a0: 'G.Menu_SoundSM',
               # 2026-11-15 (fableL4): g_bShowSensors, GameInfoSensor.obj's first .bss item (its .bss is 56 bytes,
               # 0x5fefbc-0x5feff4); only gameinfo.obj's .data table 0x53d2d0 points to it, so the split left it
               # with ConfigureMan (whose two statics are 0x5fefb4 / 0x5fefb8)
               0x5fefbc: 'A.game_GameInfoSensor',
               # PageEffects.obj's .data: g_FadeQuadPtrs (four pointers into its .bss quad) at 0x53cbb0, which no
               # code reads through a relocation of its own; the split left it at the end of PageBackground's
               # .data (the 256-byte file name buffer 0x53cab0, PageBackground.cpp's g_maskFile)
               0x53cbb0: 'G.SH3_Pages_PageEffects',
               # 2026-11-18 (fableL24): unreferenced plain-.rdata heads of objects that are still blobs, behind a
               # member that can be linked whole.  The compiled objects have them (an object's plain .rdata heads
               # its contribution): MisUnits.obj's `kContactUnknown` (-1000.0f, 4 bytes) at 0x52a0c8, behind
               # MisUnitsConfig.obj's last string "FLG"; CrewAI.obj's four constants (-1000, 3, 30, -1000) at
               # 0x52a948, behind ContactSettings.obj's "Data/Cfg/Contacts.cfg".  _fit_full_rdata_tail kept each
               # with the full member before it, because the bytes c47a0000 also occur in that member's object
               # (its own -1000.0f head): MisUnitsConfig / ContactSettings as full members were 4 / 16 bytes long
               0x52a0c8: 'G.Mission_MisUnits', 0x52a948: 'G.Mission_CrewAI'}
# Runs owned by one object although other members' code references them (2026-11-15, fableX1).  The three menubase
# objects' plain .bss, from the compiled objects' section sizes: menumanagers.obj 0x1320 bytes = 0x564d38..0x566058
# (g_MenuInputLocked .. g_MenuInput; from g_MenuOverControl 0x565540 on only menucontrols' and menubase's code reads
# them, so the split began menucontrols there), menubase.obj 0x13c bytes = g_MenuStrings 0x566058..0x566194,
# menucontrols.obj 0x18 bytes from 0x566194 (g_MenuLastNavKey).  Without the entries a full menubase.obj met its own
# g_MenuStrings in the menucontrols blob (LNK2005).
DATA_OWNER_RANGES = [(0x565540, 0x566058, 'G.menubase_menumanagers'), (0x566058, 0x566194, 'G.menubase_menubase'),
                     (0x566194, 0x5661ac, 'G.menubase_menucontrols'),
                     # 2026-11-15 (fableL4): piece A's first two objects.  Their globals are used by the pages (G)
                     # and by every later member of A, so reference evidence cannot place them: scene.obj's .data
                     # (loader strings and tables) and .bss (g_quad, DrawMuseum's function statics), then
                     # gameinfo.obj's (.data: boat names .. the option variables; .bss: g_reportIdx .. g_nbCareer
                     # and the 19 CIniFile objects), from the compiled gameinfo.obj's symbol offsets (fableL3)
                     # (scene's .data ends with DrawMuseum's function static s_quadPoints 0x53d2c0; the unreferenced
                     # table 0x53d2d0 {&g_bShowSensors, 0} is gameinfo.obj's first .data: its section is 8-aligned)
                     (0x53d250, 0x53d2d0, 'A.game_scene'), (0x53d2d0, 0x541c70, 'A.game_gameinfo'),
                     (0x5661b0, 0x566898, 'A.game_scene'), (0x566898, 0x5fefb4, 'A.game_gameinfo'),
                     # Locations.obj's only .data: the type descriptor of std::out_of_range (a COMDAT; the other
                     # exception classes' descriptors are selected from earlier objects), behind Terrain.obj's 68 bytes
                     (0x541d24, 0x541d48, 'A.game_Locations'),
                     # 2026-11-18 (fableL24): MapQuad.obj's .rdata (fableL5): its plain section (3.0f and 0.0872665f
                     # padded to 8, the five map colours NavMap's code reads, 14.377f: 100 bytes from 0x528f68) and
                     # WrapAngle's -pi 0x528fcc.  The colours' references are NavMap's, so the split gave the run to
                     # NavMap and a full MapQuad.obj linked it a second time (.rdata +100)
                     (0x528f68, 0x528fd0, 'G.Menu_MapQuad')]
FULL_DATA_SIZES = {}   # full member -> {'.data'/'.bss': size of its object's one plain section}
FULL_DATA_ALIGN = {}   # full member -> {'.data'/'.bss': that section's alignment (COFF characteristics)}
# FULL_DATA_ALIGNED (2026-11-12; SH3_FULL_DATA_ALIGNED=0 off): a full member's .data/.bss starts at its section's
# alignment; the bytes below it with no reference from the member stay with the member before (_fit_full_sizes)
FULL_DATA_ALIGNED = os.environ.get('SH3_FULL_DATA_ALIGNED') != '0'
# FULL_DATA_ANCHOR (2026-11-12, later; SH3_FULL_DATA_ANCHOR=0 off): a full member's .data/.bss starts where its
# own code's references place the object's section: every absolute reference (DIR32) of a reported function to
# a symbol of the object's one plain section gives start = original target - symbol offset - addend.  When all
# agree and the start lies below the partition's start, the bytes in between (no reference from the member
# before) are the full member's.  Case: the sh3commands link variables (g_CameraCmdLink 0x630cd0, first in
# CameraCmd.obj's .bss) are referenced only by SH3Commands' .data table, so the isotonic split gave each to the
# member before (SoundCmd); with CameraCmd and SH3Commands full the SoundCmd blob and CameraCmd.obj both
# defined g_CameraCmdLink (LNK2005) and nothing defined g_VoiceCmdLink (_fit_full_sizes)
FULL_DATA_ANCHOR = os.environ.get('SH3_FULL_DATA_ANCHOR') != '0'
FULL_DATA_ANCHORS = {}   # full member -> {'.data'/'.bss': section start its code's references give}
# FULL_RDATA_TAIL (2026-11-11; SH3_FULL_RDATA_TAIL=0 off): unreferenced .rdata after a full member's last
# own item goes to the next member when that one is a blob (_fit_full_rdata_tail)
FULL_RDATA_TAIL = os.environ.get('SH3_FULL_RDATA_TAIL') != '0'
FULL_RDATA_ITEMS = {}  # full member -> [bytes of each .rdata section (plain and COMDAT) of its object]
# FULL_RDATA_VFRUN (2026-11-11, later; SH3_FULL_RDATA_VFRUN=0 off): a full object's vftables (all zero in the
# object) count for its content end as the image's code-pointer run from a referenced item (_fit_full_rdata_tail)
FULL_RDATA_VFRUN = os.environ.get('SH3_FULL_RDATA_VFRUN') != '0'
FULL_RDATA_VFT = {}    # full member -> sizes of its object's vftable (??_7) .rdata sections
# FULL_RDATA_HEAD (2026-11-11, night; SH3_FULL_RDATA_HEAD=0 off): an unreferenced plain-.rdata head that a
# full object emits itself goes to that member, not to the blob before it (_fit_full_rdata_head)
FULL_RDATA_HEAD_FIT = os.environ.get('SH3_FULL_RDATA_HEAD') != '0'
FULL_RDATA_HEAD = {}   # full member -> (bytes, relocated offsets) of its object's plain .rdata, in section order


def _fit_full_rdata_head(out, names, items, ev, img):
    """The converse of _fit_full_rdata_tail.  A TU's plain .rdata precedes its COMDATs, so a full object's
    plain .rdata section is the first thing in its contribution.  When nothing references it (PageBinocular's
    `extern const float g_binocularHead = 5.0f` at 0x524538, before its MenuText vftable 0x52453c) the
    isotonic split gives it to the member before, and with that one a blob the bytes were linked twice
    (the blob's copy and the object's: .rdata +4 from 0x524558 on).  Rule: when the member before is a blob
    whose range ends at the full member's start s, and the image holds the object's plain .rdata bytes
    (relocated dwords masked) at a 4-aligned t in [s - len, s) with no reference evidence in [t, s), the
    full member starts at t (the smallest such t).  An object without a plain .rdata section changes nothing."""
    for k, n in enumerate(names):
        head = FULL_RDATA_HEAD.get(n)
        if not head or '.rdata' not in out[n]:
            continue
        b, rel = head
        s, e = out[n]['.rdata']
        prv = next((m for m in reversed(names[:k]) if '.rdata' in out[m]), None)
        if prv is None or prv in FULL_MEMBERS or out[prv]['.rdata'][1] != s:
            continue
        ps = out[prv]['.rdata'][0]
        lo = max(ps + 4, (s - len(b) + 3) & ~3)
        if lo >= s:
            continue
        data = img.read(lo, s - lo + len(b))
        for t in range(lo, s, 4):
            o = t - lo
            if o + len(b) > len(data) or t + len(b) > e:
                continue
            if all(data[o + i] == b[i] for i in range(len(b)) if i not in rel) and \
                    not any(t <= x < s and d for x, d in zip(items, ev)):
                out[prv]['.rdata'] = (ps, t)
                out[n]['.rdata'] = (t, e)
                break


def _fit_full_rdata_tail(out, names, items, ev, img):
    """The isotonic split gives items no code references to the member before them.  After a full
    member that is wrong when they are not in its object: Dials' .rdata (all COMDAT constants) ends with
    "data/menu/cfg/Dials.cfg" at 0x528f50..0x528f68, and 0x528f68..0x528f78 (3.0f and 0.0872665f, each
    padded to 8, no reference at all) went to Dials, so the next blob, NavMap, started 16 bytes late in
    the link and every later .rdata item moved.  Rule: the object's content ends at the furthest
    occurrence of one of its .rdata sections' bytes in the range (rounded to 4); when nothing in
    [end, partition end) carries reference evidence and the next member is a blob, the blob (verbatim
    bytes) starts at end."""
    for k, n in enumerate(names):
        objitems = FULL_RDATA_ITEMS.get(n)
        if not objitems or '.rdata' not in out[n]:
            continue
        s, e = out[n]['.rdata']
        nxt = next((m for m in names[k + 1:] if '.rdata' in out[m]), None)
        if nxt is None or nxt in FULL_MEMBERS or out[nxt]['.rdata'][0] != e:
            continue
        # the end of the object's content: the furthest 4-aligned occurrence in the range of any of its
        # .rdata sections (all-zero ones excepted: they match padding).  Conservative: a tail byte
        # pattern the object holds keeps the tail (GunSight's unreferenced "AP_shell".. strings, which its
        # g_szShellNames table points to, stay GunSight's)
        if not any(k in d for a, d in zip(items, ev) if s <= a < e):
            continue
        data = img.read(s, e - s)
        end = s
        for b in objitems:
            if not b or not any(b):
                continue
            p = data.find(b)
            while p >= 0:
                if (s + p) % 4 == 0:
                    end = max(end, s + p + len(b))
                p = data.find(b, p + 1)
        if FULL_RDATA_VFRUN and FULL_RDATA_VFT.get(n):
            # vftables are all zero in the object (only relocations), so the byte search cannot see them:
            # in the image a vftable is a run of code pointers, so the object's content reaches at least the
            # end of the code-pointer run that starts at one of its referenced items.  PageUZO's .rdata ends
            # with its sRefTarget vftable at 0x524538; the unreferenced 5.0f there is plain .rdata (a COMDAT
            # 5.0f would be the pooled copy 0x51fcec), and an object's plain .rdata precedes its COMDATs, so it
            # is PageBinocular's head (likewise PageGuiEventCamera -> PageLayout's 1.5f/5.0f/5.0f 0x524cc0)
            k_ = names.index(n)
            for x, d in zip(items, ev):
                if s <= x < e and k_ in d:
                    y = x
                    while y + 4 <= e and 0x401000 <= img.u32(y) < P.SECTIONS['.text$x'][0]:
                        y += 4
                    if y > x:
                        end = max(end, y)
        end = (end + 3) & ~3
        if end >= e or any(end <= x < e and d for x, d in zip(items, ev)):
            continue
        out[n]['.rdata'] = (s, end)
        out[nxt]['.rdata'] = (end, out[nxt]['.rdata'][1])


def _fit_full_sizes(out, names, sec, ev_by):
    """A full member's object replaces its partition of `sec`, so the range must have the object's
    size.  The isotonic split can be off by items no code references (SH3Commands' .bss took
    MenuCmd's g_MenuCmdLink at 0x630c70, which only SH3Commands' .data table points to).  Move the
    member's end (else its start) to the object size, rounded up to 4, when the items that change
    hands carry no reference evidence from the side that loses them."""
    for k, n in enumerate(names):
        want = FULL_DATA_SIZES.get(n, {}).get(sec)
        if want is not None and sec not in out[n] and FULL_DATA_ANCHOR and want:
            # FULL_DATA_ANCHOR, no range at all: the object defines the section and its code's references put
            # it at anc; when [anc, anc + size) is exactly the tail of the member before (a blob), it is this
            # member's.  NetSettings' .bss 0x547000..0x54707f (0x80 bytes) sat at the end of G.SH3_Game's
            # (the Game/NetSettings boundary): with NetSettings full the object's .bss was linked on top of it
            # (+0x80, every later .bss address shifted)
            anc = FULL_DATA_ANCHORS.get(n, {}).get(sec)
            prv = next((m for m in reversed(names[:k]) if sec in out[m]), None)
            size = (want + 3) & ~3
            if anc is not None and prv is not None and prv not in FULL_MEMBERS \
                    and out[prv][sec][0] < anc and out[prv][sec][1] == anc + size:
                out[prv][sec] = (out[prv][sec][0], anc)
                out[n][sec] = (anc, anc + size)
            continue
        if want is None or sec not in out[n]:
            continue
        s, e = out[n][sec]
        size = (want + 3) & ~3
        anc = FULL_DATA_ANCHORS.get(n, {}).get(sec) if FULL_DATA_ANCHOR else None
        if e - s == size and (anc is None or anc == s):
            continue
        nxt = next((m for m in names[k + 1:] if sec in out[m]), None)
        prv = next((m for m in reversed(names[:k]) if sec in out[m]), None)

        def clean(a, b, who):
            j = names.index(who)
            return not any(a <= va < b and j in d for va, d in ev_by.items())
        if anc is not None and prv is not None and prv not in FULL_MEMBERS and out[prv][sec][1] == s \
                and out[prv][sec][0] < anc < s and clean(anc, s, prv):
            out[n][sec] = (anc, e)
            out[prv][sec] = (out[prv][sec][0], anc)
            s = anc
            if e - s == size:
                continue
        al = FULL_DATA_ALIGN.get(n, {}).get(sec, 1)
        if FULL_DATA_ALIGNED and al > 1:
            # the object's section is placed at its alignment: bytes below the aligned start that carry no
            # reference from this member are the previous member's (PageMuseum's .bss 0x5472ec: the fit
            # gave it 0x5472ec..0x5472ef, which nothing references; g_MuseumIni is at 0x5472f0, 8-aligned)
            sa = (s + al - 1) & ~(al - 1)
            if sa != s and prv is not None and out[prv][sec][1] == s and sa < e and clean(s, sa, n):
                out[n][sec] = (sa, e)
                out[prv][sec] = (out[prv][sec][0], sa)
                s = sa
            if e - s == size:
                continue
        ne = s + size
        if nxt is not None and s < ne < out[nxt][sec][1] and (clean(ne, e, n) if ne < e else clean(e, ne, nxt)):
            out[n][sec] = (s, ne)
            out[nxt][sec] = (ne, out[nxt][sec][1])
            continue
        ns = e - size
        if prv is not None and out[prv][sec][0] < ns < e and (clean(s, ns, n) if ns > s else clean(ns, s, prv)):
            out[n][sec] = (ns, e)
            out[prv][sec] = (out[prv][sec][0], ns)


def split_cmdline(part, text):
    members = [('E.' + t, [(a, b)], TU_EXTRA_CODE.get(t, [])) for t, a, b in CMDLINE_TUS]
    out = split_piece(part, 'E', members)
    for (n, rs, ex) in members:
        out[n]['.text'] = rs[0]
    return out


_STARTS = None


def known_function_starts():
    """Sorted function entry addresses from the Ghidra export."""
    global _STARTS
    if _STARTS is None:
        out = set()
        with open(os.path.join(EXPORT, 'functions.jsonl')) as f:
            for line in f:
                r = json.loads(line)
                if not r.get('external') and not r.get('thunk'):
                    out.add(int(r['entry'], 16))
        _STARTS = sorted(out)
    return _STARTS


def tu_map_ranges():
    """{tu basename (lower case): (code start, code end)} from the TU map tables
    (rows like  | `Pages/X.cpp` | 0x4093c0-0x40a637 | ...)."""
    import glob
    import re as _re
    out = {}
    row = _re.compile(r'^[|]\s*`?([^`|]+?[.]cpp)(?:/[.]h)?`?[^|]*[|]\s*~?(0x[0-9a-fA-F]+)\s*-\s*~?(0x[0-9a-fA-F]+)')
    for p in glob.glob(os.path.join(buildtus.SRC, '**', 'TU_MAP*.md'), recursive=True):
        with open(p, encoding='utf-8', errors='replace') as f:
            for line in f:
                m = row.match(line)
                if m:
                    base = os.path.splitext(m.group(1).replace(chr(92), '/').split('/')[-1])[0].lower()
                    out[base] = (int(m.group(2), 16), int(m.group(3), 16) + 1)
    return out


def report_members(piece, lo, hi):
    """Members of a library piece from the match reports: one per TU (its functions'
    .text span), plus 'gap' members for code no report covers (recorded, not guessed).
    Returns [(name, [.text ranges], [extra code ranges])] in address order."""
    import sh3match
    tus = []
    for cpp in buildtus.all_tus('sh3exe'):     # project TUs only (not work folders)
        try:
            sh3match.find_build_json(cpp)
        except SystemExit:
            continue
        tu = os.path.relpath(cpp, os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        p = os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(tu)[0] + '.json')
        try:
            with open(p) as f:
                rep = json.load(f)
        except (ValueError, OSError):
            continue
        fs = [(int(r['address'], 16), r.get('size') or 1) for r in rep.get('functions', []) if r.get('address')]
        main = sorted((a, n) for a, n in fs if lo <= a < hi)
        if not main:
            continue
        allfs = list(main)
        # a report also binds inline functions it shares with other TUs (the copy the
        # linker kept, often in an earlier TU's range): the TU's own code is its main
        # cluster -- the run of functions with gaps below 16 KB holding the most bytes
        clusters = [[main[0]]]
        for a, n in main[1:]:
            if a - (clusters[-1][-1][0] + clusters[-1][-1][1]) > 0x4000:
                clusters.append([])
            clusters[-1].append((a, n))
        main = max(clusters, key=lambda c: sum(n for a, n in c))
        ext = [(a, a + n) for a, n in fs if 0x51a0c0 <= a < 0x51cf8a]
        # unique member name: path below silenthunter3/src, e.g. 'game_gameinfo'
        name = os.path.splitext(tu)[0].replace('\\', '/').split('silenthunter3/src/')[-1].replace('/', '_')
        tus.append((min(a for a, n in main), max(a + n for a, n in main), name, ext, allfs))
    # second pass: a TU owns all its functions that do not lie in another TU's core
    # (sparse TUs with big unreconstructed functions have gaps wider than a cluster)
    cores = [(a, b, name) for a, b, name, ext, allfs in tus]
    widened = []
    for a, b, name, ext, allfs in tus:
        own = [(x, n) for x, n in allfs
               if not any(ca <= x < cb for ca, cb, cn in cores if cn != name)]
        if own:
            a, b = min(x for x, n in own), max(x + n for x, n in own)
        widened.append((a, b, name, ext))
    tus = sorted(widened)
    # TU maps (src/**/TU_MAP*.md) give each TU's full code range, including unannotated
    # functions at its start/end: let a member grow over adjacent code its map assigns it
    maps = tu_map_ranges()
    grown = []
    for a, b, name, ext in tus:
        r = maps.get(name.split('_')[-1].lower())
        if r and r[0] <= a < r[1]:
            a = min(a, r[0])
            b = max(b, r[1])
        grown.append((a, b, name, ext))
    tus = sorted(grown)
    starts = known_function_starts()
    out, cur = [], lo
    for k, (a, b, name, ext) in enumerate(tus):
        if a < cur:   # overlapping reports (shared inline bound twice): keep the earlier TU
            continue
        # code no report covers: a gap member from the first known function entry on
        # (bytes before it are the previous TU's tail: a draft's size may be short)
        g = next((f for f in starts if cur <= f < a), None)
        if out and g is not None and g > cur:
            out[-1][1][-1] = (out[-1][1][-1][0], g)
            cur = g
        if g is not None:
            out.append(('%s.gap_%06x' % (piece, cur), [(cur, a)], []))
        elif out and a > cur:
            out[-1][1][-1] = (out[-1][1][-1][0], a)
        elif not out and a > cur:
            a = cur
        nxt = tus[k + 1][0] if k + 1 < len(tus) else hi
        end = min(max(b, a), nxt)
        out.append(('%s.%s' % (piece, name), [(a, end)], ext))
        cur = end
    if cur < hi:
        if hi - cur >= 16 or not out:
            out.append(('%s.gap_%06x' % (piece, cur), [(cur, hi)], []))
        else:
            out[-1][1][-1] = (out[-1][1][-1][0], hi)
    # padding between a TU's last function and the next member goes to the TU
    fixed = []
    for i, (n, rs, ex) in enumerate(out):
        a, b = rs[0]
        if i + 1 < len(out) and out[i + 1][1][0][0] > b:
            b = out[i + 1][1][0][0]
        if b > a:      # a TU whose only code here is an inline also bound in another TU
            fixed.append((n, [(a, b)], ex))
    return fixed


def low_align(va, cap=16):
    a = 1
    while a < cap and va % (a * 2) == 0:
        a *= 2
    return a


# Piece section starts that differ from the partition boundary: the bytes in
# between are alignment padding of the section group, not piece data.
# (E's first .rdata item is 8-aligned at 0x51da78, after the IAT ends at 0x51da74.)
SECTION_START = {('.rdata', 'E'): 0x51da78}
# A section group starts at the largest alignment of its contributions, so the
# blobs must not claim more than the original group starts allow.
# (.bss has no cap since fableL17: the group starts at 0x543b10, 12 bytes behind .data's end 0x543b04, i.e.
# at a 16-byte boundary: SeaFFT.obj's 16-aligned buffers.  The cap 8 needed an invented 8-byte variable
# at 0x543b08 in input.cpp.)
ALIGN_CAP = {'.rdata': 8, '.xdata$x': 8, '.CRT$XCU': 4}

CMDLINE = ['E.' + t for t, a, b in CMDLINE_TUS]
for _name, _secs in split_cmdline(PART, TEXT).items():
    TEXT[_name] = [_secs.pop('.text')]
    for _sec, _r in _secs.items():
        PART.setdefault(_sec, {})[_name] = list(_r)

# Library pieces as per-TU members (report_members; 'gap' members where no report
# covers the code).  SH3_SPLIT=0 links each piece as one member.
LIB_MEMBERS = {}


def _full_data_sizes():
    """FULL_DATA_SIZES for the full library members: the object's plain .data/.bss size, when it
    has exactly one plain section of that name and no COMDAT one (compiled here; full_object
    reuses the object)."""
    out = {}
    for m in FULL_MEMBERS:
        try:
            obj = buildtus.compile_one(member_cpp(m))
        except ValueError:
            continue
        if not obj or not os.path.exists(obj) or not os.path.getsize(obj):
            continue
        o = CoffObject.load(obj)
        FULL_RDATA_ITEMS[m] = [bytes(s.data) for s in o.sections if s.name == '.rdata' and s.data]
        FULL_RDATA_VFT[m] = [len(s.data) for s in o.sections if s.name == '.rdata' and s.data and s.is_comdat
                             and any(x.secnum == s.index and x.name.startswith('??_7') for x in o.symbols)]
        plain = [s for s in o.sections if s.name == '.rdata' and not s.is_comdat and s.data]
        if plain:
            hb, hrel, off = bytearray(), set(), 0
            for s in plain:   # sections of one name keep their order in the contribution
                off = (len(hb) + 3) & ~3
                hrel.update(range(len(hb), off))   # padding between sections: any byte
                hb += b'\0' * (off - len(hb)) + bytes(s.data)
                for r in s.relocs:
                    hrel.update(range(off + r.offset, off + r.offset + 4))
            FULL_RDATA_HEAD[m] = (bytes(hb), hrel)
        for sec in ('.data', '.bss'):
            plain = [s for s in o.sections if s.name == sec and not s.is_comdat]
            if len(plain) == 1 and not any(s.name == sec and s.is_comdat for s in o.sections):
                out.setdefault(m, {})[sec] = len(plain[0].data) if plain[0].data else plain[0].size
                n = (plain[0].chars >> 20) & 0xf
                FULL_DATA_ALIGN.setdefault(m, {})[sec] = 1 << (n - 1) if n else 16
                anc = _full_data_anchor(m, o, plain[0])
                if anc is not None:
                    FULL_DATA_ANCHORS.setdefault(m, {})[sec] = anc
    return out


def _full_data_anchor(m, o, dsec):
    """FULL_DATA_ANCHOR: the start of the object's plain section dsec in the original image, from the DIR32
    references of the member's reported functions (all must agree), or None."""
    import sh3match
    try:
        rel = os.path.relpath(member_cpp(m), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        with open(os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(rel)[0] + '.json')) as f:
            rep = json.load(f)
    except (ValueError, OSError):
        return None
    addr = {r['symbol']: int(r['address'], 16) for r in rep.get('functions', [])
            if r.get('symbol') and r.get('address') and r.get('status') == 'MATCH'}
    img = Image(IMAGE)
    starts = set()
    for s in o.sections:
        if not (s.chars & 0x20) or not s.data:
            continue
        fns = sorted((x.value, x.name) for x in o.symbols if x.secnum == s.index and x.name in addr)
        if not fns:
            continue
        for r in s.relocs:
            if r.type != 6:   # IMAGE_REL_I386_DIR32
                continue
            t = o.symbol_by_index.get(r.symidx)
            if t is None or t.secnum != dsec.index:
                continue
            k = bisect.bisect_right([v for v, nm in fns], r.offset) - 1
            if k < 0:
                continue
            v, nm = fns[k]
            add = struct.unpack_from('<I', s.data, r.offset)[0]
            starts.add(img.u32(addr[nm] + r.offset - v) - t.value - add)
    return starts.pop() if len(starts) == 1 else None


if os.environ.get('SH3_SPLIT') != '0':
    if SPLIT_SWEEP:
        FULL_DATA_SIZES.update(_full_data_sizes())
    for _piece in STATIC_PIECES:
        (_lo, _hi), = TEXT[_piece]
        _members = _insert_data_only(_piece, report_members(_piece, _lo, _hi))
        _split = split_piece(PART, _piece, _members)
        for _name, _after, _ranges in DATA_ONLY_MEMBERS:
            if _name in _split:
                _check_data_only(_name, _ranges, Image(IMAGE))
                _carve_data_only(_split, [n for n, rs, ex in _members], _name, _ranges)
        for _name, _secs in _split.items():
            TEXT[_name] = next(rs for n, rs, ex in _members if n == _name)
            for _sec, _r in _secs.items():
                PART.setdefault(_sec, {})[_name] = list(_r)
        LIB_MEMBERS[_piece] = [n for n, rs, ex in _members]
ALL_PIECES = list(CMDLINE) + [m for p in STATIC_PIECES for m in LIB_MEMBERS.get(p, [p])]
for _m in FULL_MEMBERS:
    if _m not in ALL_PIECES:
        raise ValueError('SH3_FULL_MEMBERS: no member %s' % _m)
    FULL_TUS[_m] = member_cpp(_m)


def piece_sections(name):
    """[(coff section, start, end, align)] for a piece, primary .text first."""
    out = [('.text', a, b, low_align(a)) for a, b in TEXT[name]]
    for sec in ('.text$x', '.text$yc', '.text$yd', '.rdata', '.rdata$r', '.xdata$x', '.CRT$XCU', '.data', '.bss'):
        r = PART.get(sec, {}).get(name)
        if r and r[1] > r[0]:
            start = SECTION_START.get((sec, name), r[0])
            out.append((sec, start, r[1], low_align(start, ALIGN_CAP.get(sec, 16))))
    if name == 'ATL':
        out.append(('.CRT$XCL', XCL_ATL[0], XCL_ATL[1], 4))
    return out


def comp_id_implib(src, dst, prod, build):
    """Copy an import library with the @comp.id of its descriptor / null-thunk / null-
    descriptor members set to (prod, build).  The original linked kernel32 from a
    7.10.2067 implib and user32 from a 7.00.9210 one (Rich header 93/2067, 25/9210);
    only the PSDK Feb 2003 copies (93/2179) are at hand, and the import members
    themselves are identical short imports."""
    from arlib import members
    data = bytearray(open(src, 'rb').read())
    value = struct.pack('<I', (prod << 16) | build)
    for m in members(src):
        if m.is_short_import:
            continue
        try:
            obj = CoffObject.parse(m.data)
        except Exception:
            continue
        for sym in obj.symbols:
            if sym.name == '@comp.id':
                symptr = struct.unpack_from('<I', m.data, 8)[0]
                off = m.offset + 60 + symptr + sym.index * 18 + 8   # 60: archive member header
                data[off:off + 4] = value
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, 'wb') as f:
        f.write(data)
    return dst


def build_pieces():
    """Delink the image into its pieces: name every original address (import thunks, CRT and
    ATL members, reports), turn cross-piece references into relocations, splice the hybrid TUs
    and substitute the full members.  Returns (BLOBS, DELINK)."""
    comp_id_implib(PSDK_KERNEL32, IMPORT_LIBS['kernel32'], 93, 2067)
    comp_id_implib(os.path.join(IMPLIB, 'user32.lib'), IMPORT_LIBS['user32'], 25, 9210)
    img = Image(IMAGE)
    libs = [IMPORT_LIBS[k] for k in LIB_ORDER if k in IMPORT_LIBS]
    imports = ordered_imports(IMAGE, libs)
    iat_symbol = {iat: '__imp_' + sym for dll, name, iat, sym, is_code in imports}
    names = dict(MANUAL_NAMES)
    by_iat = {iat: sym for dll, name, iat, sym, is_code in imports}
    for a, b in THUNK_RUNS:
        for va in range(a, b, 6):
            names[va] = by_iat[struct.unpack_from('<I', img.read(va + 2, 4))[0]]
    crt_windows = [(a, b) for n, rs in P.PIECES if n.startswith('CRT') for a, b in rs]
    crt_windows += [tuple(r) for s in PART.values() for k, r in s.items() if k.startswith('CRT')]
    crt_windows.append((0x5330a0, 0x5330f0))
    crt_syms, _ = place_member_symbols(img, MSVCRT, CRT_MEMBERS, crt_windows)
    for va, n in crt_syms.items():
        names.setdefault(va, n)
    # atls.lib members likewise: game code calls ATL functions (COMDATs such as
    # CComCritSecLock's dtor) by name, which keeps them from /OPT:REF
    atl_syms, _ = place_member_symbols(img, IMPORT_LIBS['ATL'], ATL_MEMBERS, ATL_WINDOWS)
    for va, n in atl_syms.items():
        names.setdefault(va, n)

    ranges = []
    for name in ALL_PIECES:
        for sec, a, b, al in piece_sections(name):
            ranges.append((name, a, b))
    pmap = PieceMap(ranges)

    refs = []
    with open(os.path.join(EXPORT, 'refs.tsv')) as f:
        for line in f:
            p = line.split('\t')
            try:
                refs.append((int(p[0], 16), int(p[1], 16), p[2]))
            except ValueError:
                pass
    for s in P.CODE_SECTIONS:
        refs += [(a, b, 'UNCONDITIONAL_CALL' if k == 'rel' else 'DATA') for a, b, k in P.sweep_refs(img, *P.SECTIONS[s])]
    for s in ('.rdata', '.rdata$r', '.xdata$x', '.CRT$XCU', '.data'):
        refs += [(a, b, 'DATA') for a, b, k in P.pointer_refs(img, *P.SECTIONS[s])]
    code = [r for n, rs in P.PIECES for r in rs] + [P.SECTIONS[s] for s in P.CODE_SECTIONS]
    code += [tuple(r) for r in THUNK_RUNS]
    # Pieces linked as genuine compiled objects: other pieces bind to their functions
    # by the real (compiled) names
    # real names from every match report (MATCH functions and the symbols they were
    # proven to reference): blob pieces define them, full objects bind by them
    report_names = known_report_names()
    for va, sym in report_names.items():
        names.setdefault(va, sym)
    REPORT_ADDR.update({sym: va for va, sym in report_names.items()})
    full_objs = {}
    carves = {}
    if FULL_TUS:
        for va, (sym, size) in EXTRA_CARVES.items():
            owner = pmap.owner(va)
            if owner is not None and owner not in FULL_TUS:
                carves.setdefault(owner, []).append(hybrid.Carve(va, size, sym))
        # ICF_CARVES: original functions a full member's inline COMDATs were folded into
        for m, lst in ICF_CARVES.items():
            if m in FULL_TUS:
                for item in lst:
                    va, size = item[:2]
                    owner = pmap.owner(va)
                    if owner is not None and owner not in FULL_TUS and not any(
                            c.va == va for c in carves.get(owner, ())):
                        name = item[2] if len(item) > 2 else '$icf_%06x' % va
                        carves.setdefault(owner, []).append(hybrid.Carve(va, size, name))
    referenced = {b for a, b, k in refs}
    all_full_defined = set()
    own_defined = {}
    for piece, cpp in FULL_TUS.items():
        obj, syms, comdat_sizes = full_object(cpp, piece, referenced)
        if obj is None:
            continue
        obj = section_ordered(piece, obj)    # FULL_SECTION_ORDER (FITTED link device, MisNet): the linked copy
        full_objs[piece] = obj
        # a defined external symbol of the object: the previous member's chain reference
        # (link_chain) targets it, so the object is pulled when its library is searched
        # (its own function at the member's start: not a shared COMDAT such as operator new,
        # which an earlier member already defines and so would not pull this object)
        _o = CoffObject.load(obj)
        _defined = {cs.name for cs in _o.symbols if cs.secnum > 0 and cs.sclass == coff.SYM_CLASS_EXTERNAL}
        # full objects' COMDATs are in the ICF array at the object's own load position: they
        # block dead copies only in members loaded after it (dead_duplicates)
        FULL_DEFINED[piece] = _defined
        if os.environ.get('SH3_DEAD_FULL_ORDER') == '0':   # before 2026-11-04: blocks earlier members too
            DEAD_SEEN.update(FULL_DEFINED.pop(piece))
        _start = TEXT[piece][0][0] if TEXT[piece] else 0   # a data-only member has no .text
        _own = sorted((va, s) for s, va in syms.items() if s in _defined and va >= _start)
        FULL_FIRST_SYMBOL[piece] = _own[0][1] if _own else next(iter(sorted(_defined)))
        by_name = {sym: va for va, sym in report_names.items()}
        by_name.update({sym: va for va, sym in MANUAL_NAMES.items()})
        for sym in comdat_sizes:
            if sym not in syms and sym in by_name:
                syms[sym] = by_name[sym]
        FULL_SYMS[piece] = syms
        sel = {}
        for sec in _o.sections:
            if sec.is_comdat:
                for cs in _o.symbols:
                    if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL and cs.value == 0:
                        sel.setdefault(cs.name, sec.comdat_sel)
                        break
        for sym, va in syms.items():
            owner = pmap.owner(va)
            if owner is not None and owner != piece and sym in comdat_sizes:
                here = [c for c in carves.get(owner, ()) if c.va == va]
                if FOLDED_CARVES and sel.get(sym) == 1:
                    # a function of this TU itself (/Gy: selection NODUPLICATES) whose report binds the
                    # identical copy of another member, i.e. the original folded it there by /OPT:ICF
                    # (CPageAwards::Refresh -> CPageLogs::Refresh 0x456e50): the owner offers that copy
                    # under a unique name, and nothing defines the member's name outside the object
                    if not here:
                        carves.setdefault(owner, []).append(hybrid.Carve(va, comdat_sizes[sym], '$icf_%06x' % va))
                    if names.get(va) == sym:
                        # the reports' name chosen for that address is this member's: the owner
                        # exports another report name of the same address instead (CPageLogs::Refresh)
                        alt = sorted(n for n, v in _all_report_addr().items() if v == va and n not in _defined)
                        names[va] = alt[0] if alt else '$icf_%06x' % va
                    continue
                real = [c for c in here if not c.name.startswith('$')]
                if FOLDED_CARVES and real and all(c.name != sym for c in here):
                    names[va] = real[0].name
                    # a second name of this object bound to the same original copy (two identical
                    # instantiations folded into one, e.g. vector<CClassEntry>::_Xlen and
                    # vector<Row<CClassEntry*>>::_Xlen at ComLobby's 0x48bd20): the copy is offered once,
                    # under the first name; the object's own copy of this one stays (ICF folds it)
                    continue
                # a COMDAT this object shares with an earlier piece: that piece's copy is
                # the original's, so the piece offers it as a COMDAT of the same name
                carves.setdefault(owner, []).append(hybrid.Carve(va, comdat_sizes[sym], sym))
            names[va] = sym
        all_full_defined.update(_defined)
        own_defined[piece] = {n for n in _defined if sel.get(n) == 1}   # out-of-line (/Gy NODUPLICATES) code
    # FULL_OWN_NAMES (2026-11-13, pb35; SH3_FULL_OWN_NAMES=0 off): an address inside a full member whose object
    # defines the name its report puts there out of line (selection NODUPLICATES) keeps that name, even when another
    # full object's inline COMDAT was bound to the same address above (byte-identical bodies the original folded by
    # /OPT:ICF).  Inline (selection ANY) owners are left alone: ~CReplayList 0x4708c0 (an inline in PageReplay too)
    # keeps ~CMissionUnitList's name, as in the 37-member default link.  Case: with
    # PageMuseum + MisEvTrigObj full, 0x4672e0 was renamed ?IsSubmarineClass (MisEvTrigObj's inline), every blob
    # caller bound to MisEvTrigObj's copy and link's /OPT:REF discarded Museum's IsSubmarineType/IsSurfaceType/
    # IsAirType (no fold group at all).  The callers now bind Museum's out-of-line copies, and MisEvTrigObj's
    # inlines fold into them by ICF as in the original (the survivor is then link's qsort choice).
    if FULL_OWN_NAMES:
        for piece in full_objs:
            for sym in own_defined.get(piece, ()):
                va = _all_report_addr().get(sym)
                if va is None or pmap.owner(va) != piece or names.get(va) in (None, sym):
                    continue
                other = names[va]
                if other not in own_defined[piece] and other in all_full_defined:
                    print('FULL_OWN_NAMES: %#x %s -> %s (%s)' % (va, other, sym, piece))
                    names[va] = sym
    # FULL_DEFINED_NAMES (2026-11-18, fableL22; SH3_FULL_DEFINED_NAMES=0 off): a name a full object defines is never
    # exported by a blob as a plain symbol (only as a COMDAT carve of the same name, above).  The reports put such
    # a name at a blob's address when only its callers bind it (`MenuGroup::OnClose`: the 1-byte `ret` 0x4c4d80 in
    # MisNet's range, inferred from the pages' OnClose; menucontrols.obj's report has no row for it), so
    # full_object's symbol map does not know it, no carve is made and the FOLDED_CARVES rename is not reached: the
    # blob defined the name next to the object (LNK2005).  The blob keeps another report name of the address (or
    # `$icf_`), as FOLDED_CARVES does; the full object's copy is the definer and /OPT:ICF folds it as in the
    # original.  Inert on the default member set (such a pair cannot link).

    def _blob_clash(va, sym):
        q = pmap.owner(va)
        return (FULL_DEFINED_NAMES and sym in all_full_defined and q is not None and q not in full_objs
                and not any(c.va == va and c.name == sym for c in carves.get(q, ())))
    # ... and a carve that offers such a name as a selection-ANY COMDAT (EXTRA_CARVES' `MenuGroup::OnClose`, the
    # survivor Main's IgnoreMessage folds into) clashes with the NODUPLICATES definition of the object that really
    # defines it (menucontrols.obj as a whole member): the carve keeps its bytes under `$icf_<va>`.
    if FULL_DEFINED_NAMES:
        _nodup = set().union(*own_defined.values()) if own_defined else set()
        for _q in sorted(carves):
            for _c in carves[_q]:
                if _c.name in _nodup:
                    print('FULL_DEFINED_NAMES: carve %#x %s -> $icf_%06x (%s)' % (_c.va, _c.name, _c.va, _q))
                    _c.name = '$icf_%06x' % _c.va
    for va, sym in sorted(names.items()):
        if _blob_clash(va, sym):
            alt = sorted(n for n, v in _all_report_addr().items() if v == va and n not in all_full_defined)
            names[va] = alt[0] if alt else '$icf_%06x' % va
            print('FULL_DEFINED_NAMES: %#x %s -> %s (%s)' % (va, sym, names[va], pmap.owner(va)))
    # AUTO_ICF_CARVES after every report-bound carve: an address another name already carves is
    # left alone, and so is one whose blob name a full object also defines (it would clash)
    for piece, obj in full_objs.items():
        if AUTO_ICF_CARVES and '.' in piece and not piece.startswith('E.'):
            found = auto_icf_carves(piece, obj)
            if VFTABLE_ICF_CARVES:
                found += [x for x in vftable_icf_carves(piece, obj) if x not in found]
            for va, size in found:
                owner = pmap.owner(va)
                if owner is not None and owner not in FULL_TUS and pmap.owner(va + size - 1) == owner and not any(
                        c.va < va + size and va < c.end for c in carves.get(owner, ())) \
                        and names.get(va) not in all_full_defined:
                    carves.setdefault(owner, []).append(hybrid.Carve(va, size, '$icf_%06x' % va))
    dl = Delinker(img, pmap, code, sorted(set(refs)), iat_sites(img, *IAT), iat_symbol, names).run()
    # everything a full object references by name must be exported by its owner piece
    by_name_all = {sym: va for va, sym in report_names.items()}
    for piece, obj in full_objs.items():
        for sym in UNDEFINED_OF_FULL.get(obj, ()):
            va = by_name_all.get(sym)
            if va is None:   # bound by a report whose function does not MATCH yet (its address is still known)
                va = _all_report_addr().get(sym)
            if va is None:   # a global only the object's own matched code/data references (full_object)
                va = FULL_SYMS.get(piece, {}).get(sym)
            if va is not None and _blob_clash(va, sym):   # FULL_DEFINED_NAMES: another full object is the definer
                continue
            if va is not None and pmap.owner(va) not in (None, piece):
                names[va] = sym
                dl.names[va] = sym
                dl.symbol_for(va)
    # FULL_HOME_ALIASES (2026-11-18, fableL19; SH3_FULL_HOME_ALIASES=1 on): a name whose address lies inside a FULL
    # member whose object does not define it.  As a blob the member exported every name the reports put at an
    # address of its range; as an object it defines its own copy under its own name only, and the other names of
    # the original's fold group have no definer in a hybrid link (their COMDATs are folded away in the blobs that
    # owned them: MenuGroup::OnClose, which menubase.obj defined, and every blob's name for the 1-byte `ret`
    # 0x4c4d80, both inside MisNet's range).  The member's linked copy gets a weak ALIAS external for each such
    # name onto its own symbol at that address (relink.FullObj.aliases); no node is added to the ICF array.
    home_aliases = {}
    if FULL_HOME_ALIASES:
        _defs = {}

        def _home(va, sym):
            q = pmap.owner(va)
            if q not in full_objs or sym in all_full_defined:
                return
            if q not in _defs:
                _defs[q] = {cs.name for cs in CoffObject.load(full_objs[q]).symbols
                            if cs.secnum > 0 and cs.sclass == coff.SYM_CLASS_EXTERNAL}
            own = sorted(s for s, v in FULL_SYMS.get(q, {}).items() if v == va and s in _defs[q])
            if own and sym not in _defs[q]:
                home_aliases.setdefault(q, {})[sym] = own[0]
        for va, sym in sorted(names.items()):
            _home(va, sym)
        for piece, obj in full_objs.items():
            for sym in sorted(UNDEFINED_OF_FULL.get(obj, ())):
                va = by_name_all.get(sym)
                if va is None:
                    va = _all_report_addr().get(sym)
                if va is None:
                    va = FULL_SYMS.get(piece, {}).get(sym)
                if va is not None:
                    _home(va, sym)
        for q in sorted(home_aliases):
            print('FULL_HOME_ALIASES: %s %s' % (q, ', '.join('%s -> %s' % kv for kv in sorted(home_aliases[q].items()))))
    # references into a full object's data that point inside a symbol (e.g. &g_MainCfg+4)
    # bind to the containing symbol with an addend
    for piece in full_objs:
        known = sorted((va, sym) for va, sym in names.items() if pmap.owner(va) == piece)
        starts = [va for va, sym in known]
        for other, rel in dl.relocs.items():
            for site, (sym, t, tgt) in list(rel.items()):
                if pmap.owner(tgt) == piece and tgt not in names:
                    i = bisect.bisect_right(starts, tgt) - 1
                    if i >= 0:
                        rel[site] = (known[i][1], t, known[i][0])
    # Pieces export their MANUAL_NAMES even without a cross-piece reference: library
    # members bind to them by name (atls.lib's operator delete is the game's own
    # ??3@YAXPAX@Z in input.cpp, not MSVCR71's).
    for va in MANUAL_NAMES:
        if pmap.owner(va) is not None:
            dl.symbol_for(va)

    # Order of each piece's external references.  link.exe pulls library
    # members in symbol-table insertion order, and the IAT is an unstable qsort
    # of the .idata$5 contributions in pull order (docs/link710-search-order.md),
    # so the pieces must reference the imports in the original pull order.
    # iatfit.py derives that order (sh3exe_pullorder.json) by inverting the
    # original IAT through a trial link's DLL label sequence.
    rank = {}
    fit = os.path.join(HERE, 'sh3exe_pullorder.json')
    name_to_sym = {(dll, name): sym for dll, name, iat, sym, is_code in imports}
    if os.path.exists(fit):
        with open(fit) as f:
            rank = {name_to_sym[(dll, name)]: float(k) for k, (dll, name) in enumerate(json.load(f))}
    # msvcrt static members interleave with the MSVCR71 imports of the same
    # sweep; place their trigger symbols just before the import thunk that
    # follows the member in the original .text.
    by_name = {name: sym for dll, name, iat, sym, is_code in imports if dll == 'MSVCR71.dll'}
    for k, (static, anchor, side) in enumerate(STATIC_TRIGGERS):
        r = rank.get(by_name[anchor])
        if r is not None:
            rank[static] = r + 0.5 * side + k * 1e-3

    # phantom imports (sh3exe_phantoms.json): ranked right next to their anchor import
    phantoms = load_phantoms()
    # with SH3_SPLIT=0 there are no per-TU members, so no stubs are carried
    lost = sorted({ph['member'] for ph in phantoms if ph['member'] not in ALL_PIECES})
    if lost and LIB_MEMBERS:
        raise ValueError('sh3exe_phantoms.json names members that no longer exist: %s' % lost)
    for k, ph in enumerate(phantoms):
        if ph.get('decoy'):
            # SH3_PHANTOM_FIT: a replaced phantom keeps its stub node (the /OPT:ICF array is
            # unchanged) but the stub references its anchor, a survivor: no import is added
            ph['symbol'] = '__imp_' + name_to_sym[tuple(ph['anchor'])]
            continue
        a = rank.get(name_to_sym.get(tuple(ph['anchor'])))
        if a is not None:
            rank[ph['symbol'][6:]] = a + 0.25 * ph['side'] + k * 1e-6

    def import_key(sym):
        base = sym[6:] if sym.startswith('__imp_') else sym
        return rank.get(base)

    for new, users in OLDNAME_IMPORTS.items():
        rank['_' + new[2:]] = rank.get(new)

    def spelled(piece, sym):
        """The symbol as the piece's source spells it (old CRT name -> OLDNAMES alias)."""
        if sym.startswith('__imp___'):
            users = OLDNAME_IMPORTS.get(sym[6:], ())
            if users is None or piece in users:
                return '__imp__' + sym[8:]
        return sym

    # Phase 2: reconstructed TUs whose MATCH functions replace blob bytes (tools/hybrid.py)
    spliced = {}
    imp_names = {sym for dll, name, iat, sym, is_code in imports}
    for tu in HYBRID_TUS:
        for sp in compiled_matches(img, tu):
            piece = pmap.owner(sp.va)
            if piece is None or pmap.owner(sp.end - 1) != piece:
                continue   # not inside one piece's primary code (e.g. a CRT range)
            for r, ts, t in hybrid.reloc_targets(img, sp):
                if not ts.name.startswith('__imp_') and pmap.owner(t) not in (piece, None)                         and ts.name not in imp_names:
                    dl.symbol_for(t)   # make the owning piece export it
            spliced.setdefault(piece, []).append(sp)

    write_coverage(spliced, full_objs)
    # HYBRID_SPLICE_COMDAT: spliced functions that are identical (bytes and relocation targets) to
    # another spliced function stay plain sections: both copies exist in the original image, so the
    # original link did not fold them, and as COMDATs link's /OPT:ICF would
    if hybrid.splice_comdat_on():
        groups = {}
        for piece, sps in spliced.items():
            for sp in sps:
                data = bytearray(sp.sec.data)
                rel = []
                for r, ts, t in hybrid.reloc_targets(img, sp):
                    data[r.offset:r.offset + 4] = b'\0\0\0\0'
                    rel.append((r.offset, r.type, t))
                groups.setdefault((bytes(data), tuple(sorted(rel))), []).append(sp)
        for g in groups.values():
            if len(g) > 1:
                for sp in g:
                    sp.no_comdat = True
        # functions link still folds (ICF compares targets recursively, e.g. two _Tree instances whose
        # callees are themselves identical) but the original kept: listed by address in
        # sh3exe_splice_nocomdat.json (collected from the link's /VERBOSE "Replaced symbol(s)")
        for sps in spliced.values():
            for sp in sps:
                if sp.va in PLAIN_VAS:
                    sp.no_comdat = True

    def name_for_va(va, compiled_name):
        if va in dl.names:
            return dl.names[va]
        if compiled_name in imp_names:
            return compiled_name
        if pmap.owner(va) is None:
            # library code/data (msvcrt, atls.lib): the real member defines the compiled name
            return compiled_name
        return dl.symbol_for(va)

    relocs_of = {name: [(site, spelled(name, sym), t, tgt) for site, (sym, t, tgt) in
                        sorted(dl.relocs.get(name, {}).items())] for name in ALL_PIECES}
    used_of = {name: {sym for site, sym, t, tgt in relocs_of[name]} | set(PHANTOM_REFS.get(name, ()))
               for name in ALL_PIECES}
    global EARLY_REFS, EARLY_VIOLATIONS
    EARLY_REFS, EARLY_VIOLATIONS = early_references(used_of, import_key, imports, spelled)
    for name, extra in EARLY_REFS.items():
        used_of[name] |= set(extra)
    write_insertion_order()
    pieces = {}
    fitted_hosts = {}
    firstdef = firstdef_carves(full_objs) if FIRSTDEF_CARVES else {}
    for m, nodes in FITTED_ICF_NODES.items():
        if m in FULL_MEMBERS and os.environ.get('SH3_FITTED_ICF') != '0':
            for host, size, nrel in nodes:
                fitted_hosts.setdefault(host, []).append((size, nrel))
    for name in ALL_PIECES:
        relocs = relocs_of[name]
        used = used_of[name]
        stubs = [ph['symbol'] for ph in phantoms if ph['member'] == name]
        used = used | set(stubs)
        # ranked symbols first (in pull order), then the rest in site order
        ordered = sorted((s for s in used if import_key(s) is not None), key=import_key)
        ordered += [s for s in dict.fromkeys(sym for site, sym, t, tgt in relocs) if import_key(s) is None]
        # every object that uses floating point references __fltused (msvcrt
        # dllsupp.obj: no code, but a 16-byte aligned empty .text)
        if TEXT[name]:     # a data-only member's object has no __fltused reference
            ordered.insert(0, '__fltused')
        syms = dict(dl.defined.get(name, {}))
        if name == 'E.Main':
            syms['_WinMain@16'] = WINMAIN
        sx = [h for h in SAFESEH_HANDLERS if pmap.owner(h) == name]
        pieces[name] = Blob(name, piece_sections(name), symbols=syms, refs=ordered, relocs=relocs, sxdata=sx)
        pieces[name].phantom_stubs = stubs
        if name in full_objs:
            # a phantom the full object references itself needs no stub, in either spelling (PageNetSession
            # references all 55 of its phantoms, ??0bad_cast@@QAE@ABV0@@Z through the import library's
            # thunk symbol, and not the blob anchor _itoa); its own reference loads the import
            _und = {s.name for s in CoffObject.load(full_objs[name]).symbols
                    if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL}
            anchors = [(ph['symbol'], '__imp_' + name_to_sym[tuple(ph['anchor'])])
                       for ph in phantoms if ph['member'] == name
                       and (ph.get('decoy') or (ph['symbol'] not in _und and ph['symbol'][6:] not in _und))]
            # (a SH3_PHANTOM_FIT decoy names its anchor, which the object references: it keeps its stub node)
            pieces[name] = FullObj(full_objs[name], name, anchors)
            pieces[name].aliases = sorted(home_aliases.get(name, {}).items())   # FULL_HOME_ALIASES
            if FULL_EARLY_REFS and EARLY_REFS.get(name):
                pieces[name].early_refs = full_early_refs(full_objs[name], EARLY_REFS[name], import_key)
        elif spliced.get(name) or carves.get(name) or CHUNK_COMDAT or name in fitted_hosts or name in firstdef:
            pieces[name] = HybridBlob(pieces[name], spliced.get(name, []), name_for_va,
                                      lambda sym, n=name: spelled(n, sym), carves.get(name, []))
            pieces[name].intra_refs = dl.intra.get(name, [])
            if DEAD_DUPS:
                pieces[name].dead_after = dead_duplicates(name)
            if name in firstdef:
                pieces[name].extra_comdats = firstdef[name]
            if name in fitted_hosts:   # FITTED ICF steering nodes (FITTED_ICF_NODES)
                da = dict(getattr(pieces[name], 'dead_after', {}) or {})
                da.setdefault(TEXT[name][0][0], [])
                da[TEXT[name][0][0]] = list(da[TEXT[name][0][0]]) + fitted_hosts[name]
                pieces[name].dead_after = da
            if CHUNK_COMDAT:
                lo_hi = TEXT.get(name, [])
                pieces[name].func_starts = [v for v in known_function_starts()
                                            if any(a <= v < b for a, b in lo_hi)]
                pieces[name].plain_vas = PLAIN_VAS
    link_chain(pieces)
    return pieces, dl


# SH3_FIT_DROP_SHADOWED (FITTED, opt-in, 2026-11-13) is retired (pb35): after the pb34 source change only PageMuseum
# defines the type helpers, and no pair of fullcheck-OK objects defines one name both selection ANY and
# NODUPLICATES (docs/sh3exe-link.md, pb35 handover).


def known_report_names():
    """{va: symbol} bound by all sh3exe match reports (MATCH only), skipping TU-local
    names and names bound to two different addresses."""
    import glob
    import sh3match
    seen, bad = {}, set()
    for p in glob.glob(os.path.join(sh3match.PROGRESS, 'sh3exe', '**', '*.json'), recursive=True):
        try:
            with open(p) as f:
                rep = json.load(f)
        except (ValueError, OSError):
            continue
        for r in rep.get('functions', []):
            if r.get('status') != 'MATCH':
                continue
            pairs = list((r.get('inferred') or {}).items())
            if r.get('symbol'):
                pairs.append((r['symbol'], r['address']))
            for n, a in pairs:
                if n.startswith(('_$', '$', '__imp_')) or n.startswith('?') and '@?' in n[:3]:
                    continue
                v = int(a, 16)
                if seen.setdefault(n, v) != v:
                    bad.add(n)
    out = {}
    for n, v in seen.items():
        if n not in bad:
            out.setdefault(v, n)
    return out


UNDEFINED_OF_FULL = {}
REPORT_ADDR = {}   # {symbol: original address} from all match reports (set by build_pieces)
FULL_SYMS = {}     # full member -> {symbol: original address} (full_object, set by build_pieces)
# 2026-11-11: a full member's own function that its report binds to another member's identical copy
# (ICF-folded in the original) gets a unique-name carve, and a second name at an already carved
# copy is not offered again (build_pieces).  SH3_FOLDED_CARVES=0 restores the old real-name carve.
FOLDED_CARVES = os.environ.get('SH3_FOLDED_CARVES') != '0'
# 2026-11-13 (pb35): a full member's own reported name keeps its address (build_pieces, the type helpers)
FULL_OWN_NAMES = os.environ.get('SH3_FULL_OWN_NAMES') != '0'
# 2026-11-18 (fableL19): weak aliases for the fold-group names whose surviving copy lies inside a full member
# (build_pieces).  Opt-in: the default member set has no such name (the device adds nothing there).
FULL_HOME_ALIASES = os.environ.get('SH3_FULL_HOME_ALIASES') == '1'
# 2026-11-18 (fableL22): a name a full object defines out of line is never exported by a blob (build_pieces)
FULL_DEFINED_NAMES = os.environ.get('SH3_FULL_DEFINED_NAMES') != '0'


def load_phantoms():
    """Phantom imports the original link loaded and /OPT:REF dropped, carried as
    discardable stubs in their members (layouts/sh3exe_phantoms.json).  SH3_PHANTOMS=0
    disables them."""
    p = os.path.join(HERE, 'sh3exe_phantoms.json')
    if os.environ.get('SH3_PHANTOMS') == '0' or not os.path.exists(p):
        return []
    with open(p) as f:
        out = json.load(f)
    # SH3_PHANTOM_FIT=1 (FITTED, opt-in): the three phantoms without object evidence (input's
    # ??_U, MapTools' SetSaveLoadPath, scene's ~sSectorAlignedBox) are replaced by the three that
    # phantomfit's model needs for 0 mismatched IAT slots (sh3exe_phantoms_fit.json)
    if os.environ.get('SH3_PHANTOM_FIT') == '1':
        with open(os.path.join(HERE, 'sh3exe_phantoms_fit.json')) as f:
            fit = json.load(f)
        out = [dict(ph, decoy=True) if ph['symbol'] in fit['replace'] else ph for ph in out] + fit['add']
        import relink
        relink.DATA_STUBS.update(ph['symbol'] for ph in fit['add'] if ph.get('stub') == 'data')
    elif os.environ.get('SH3_PHANTOM_FIT') == 'plain':
        # experimentation hook (fableC2): the fit's three phantoms as ordinary code stubs (`jmp [__imp_X]`, what a
        # dead function in the member's own source would give), the three evidence-free entries dropped: no decoy,
        # no data stub.  Measures whether source evidence for the three references alone gives the original image.
        with open(os.path.join(HERE, 'sh3exe_phantoms_fit.json')) as f:
            fit = json.load(f)
        out = [ph for ph in out if ph['symbol'] not in fit['replace']] + fit['add']
    elif os.environ.get('SH3_PHANTOM_FIT') == 'data':
        # experimentation hook (fableC2): the fit's three phantoms as data references (`dd __imp_X`, what a discarded
        # vftable slot of an inherited imported virtual gives), the three evidence-free code stubs dropped (no decoy)
        with open(os.path.join(HERE, 'sh3exe_phantoms_fit.json')) as f:
            fit = json.load(f)
        out = [ph for ph in out if ph['symbol'] not in fit['replace']] + fit['add']
        import relink
        relink.DATA_STUBS.update(ph['symbol'] for ph in fit['add'])
    return out
# COMDATs that identical-COMDAT folding (/OPT:ICF) needs as fold targets for full
# objects: Main.cpp's empty IgnoreMessage was folded into MenuGroup::OnClose (`ret`)
# at 0x4c4d80 (WinMain stores 0x4c4d80 into WriteMessage).
EXTRA_CARVES = {0x4c4d80: ('?OnClose@MenuGroup@@UAEXXZ', 1)}
# Per full member: original functions its own inline COMDATs (not placed in the member) were
# ICF-folded into, found through its vtables (the original vtable slot's target): offered as COMDAT
# carves with a unique name, so link's /OPT:ICF folds the member's copy into the original's.
# The survivor is then the sort's choice (icf_promote.py check / FITTED_ICF_NODES).
ICF_CARVES = {
    'G.SH3_Pages_PageSpectator': [(0x47fab0, 17),    # ?Draw@CPageSpectator (vtable 0x525958 slot)
                                  (0x4af2b0, 3),     # ?GetFont@MenuText (xor eax,eax; ret)
                                  (0x516bd0, 3)],    # ?SetFont@MenuText (ret 4)
    # PageGuiReplay's Action/Draw overrides (vftable 0x524eb0 slots 9 and 12): folded into
    # CPageFore::Action (0x476980) and the PageTDC/Spectator Draw (0x47fab0)
    'G.SH3_Pages_PageGuiReplay': [(0x476980, 17), (0x47fab0, 17)],
    # PageNetLobby's TListModel<CNetSessionInfo *> / vector<Row> / sort instantiations and
    # CNetLobbyModel::GetSourceVersion: the original has no copy in NetLobby's range; each folded
    # into the identical instantiation of a later network page (unique masked-byte hit in .text,
    # build/tmp_rl/carvelist.py on the full member's live COMDATs)
    'G.SH3_Pages_PageNetLobby': [
        (0x484380, 31), (0x484810, 115), (0x484890, 147), (0x485070, 95),          # NetSession
        (0x48b6b0, 106), (0x48bd20, 74), (0x48bd70, 88), (0x48bdd0, 24), (0x48bdf0, 1290),
        (0x48c300, 133), (0x48c800, 13), (0x48c810, 97), (0x48c880, 82),           # ComLobby
        (0x48db10, 152), (0x48dbb0, 353), (0x48e7b0, 95),                          # NetResults
        (0x48f480, 175), (0x48f530, 210), (0x48f680, 106), (0x48f9e0, 37), (0x48fb60, 73),
        (0x48ffc0, 91)],                                                           # NetClassament
    # PageNetResults: its report binds the vector<Row<CResultEntry*>>::_Xlen name to ComLobby's copy
    # (0x48bd20); the blob would define it plain (LNK2005), so it is a real-name COMDAT carve there
    'G.SH3_Pages_PageNetResults': [
        (0x48bd20, 74, '?_Xlen@?$vector@URow@?$TListModel@PAUCResultEntry@@@@V?$allocator@URow@'
                       '?$TListModel@PAUCResultEntry@@@@@std@@@std@@IBEXXZ'),
        # live COMDATs whose original survivor is in another page (carvelist.py, fresh objects)
        (0x484380, 31), (0x48c800, 13), (0x48c810, 97), (0x48c880, 82),
        (0x48f060, 26), (0x48f530, 210), (0x48f680, 106), (0x48f9e0, 37), (0x48fb60, 73), (0x48ffc0, 91)],
    # PageComLobby's TListModel<CUbiSession *> instantiations the original holds in later pages
    'G.SH3_Pages_PageComLobby': [
        (0x484380, 31),                                                            # NetSession
        (0x48db10, 152), (0x48e7b0, 95),                                           # NetResults
        (0x48f480, 175), (0x48f530, 210), (0x48f680, 106), (0x48f9e0, 37), (0x48fb60, 73),
        (0x48ffc0, 91)],                                                           # NetClassament
}


# AUTO_ICF_CARVES (2026-11-11, default on; SH3_AUTO_ICF_CARVES=0 disables): ICF_CARVES found from
# the bytes.  A full member's code COMDAT that no report binds anywhere and whose masked bytes
# (relocation fields wild) occur exactly once in .text, at a function start outside the member
# with only int3 padding after it, is a copy the original folded into that function (its node was
# in the original's ICF array: CPageCareerNew::Refresh, the FindGameObject helpers, ...).  The
# owner offers that function as a `$icf_` carve, as for the hand-made ICF_CARVES entries.
AUTO_ICF_CARVES = os.environ.get('SH3_AUTO_ICF_CARVES') != '0'
_TEXT_BYTES = None


def auto_icf_carves(member, obj):
    """[(va, size)] of the original functions `member`'s unplaced code COMDATs were folded into."""
    global _TEXT_BYTES
    from libscan import pattern
    img = Image(IMAGE)
    lo, hi = 0x401000, P.SECTIONS['.text$x'][0]
    if _TEXT_BYTES is None:
        _TEXT_BYTES = img.read(lo, hi - lo)
    text = _TEXT_BYTES
    starts = set(known_function_starts()) | set(_all_report_addr().values())
    report = _all_report_addr()
    own = TEXT.get(member, [])
    o = CoffObject.load(obj)
    out = []
    for sec in o.sections:
        if not (sec.is_comdat and sec.chars & 0x20 and sec.data) or len(sec.data) < 4:
            continue
        name = next((cs.name for cs in o.symbols if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL
                     and cs.value == 0), None)
        if name is None or name in report:
            continue
        hits = [lo + m.start() for m in pattern(sec).finditer(text) if (lo + m.start()) % 16 == 0]
        if len(hits) != 1:
            continue
        va = hits[0]
        end = va + len(sec.data)
        if any(a <= va < b for a, b in own) or va not in starts:
            continue
        pad_end = (end + 15) & ~15
        if any(x != 0xCC for x in text[end - lo:pad_end - lo]) or (pad_end not in starts and pad_end < hi
                                                                   and text[pad_end - lo] == 0xCC):
            continue
        out.append((va, len(sec.data)))
    return out


# VFTABLE_ICF_CARVES (2026-11-11, default on; SH3_VFTABLE_ICF_CARVES=0 disables): the vftable form of
# AUTO_ICF_CARVES, for bodies too common to have a unique byte hit (a 5-byte `jmp` such as
# CPageBackground::Back).  A full member's vftable slot that names a code COMDAT of its own object
# which no report binds, and whose original slot points outside the member at a function start
# holding the same masked bytes, is a copy the original folded into that function
# (CPageBackground's Back -> 0x477500 CPageFore::Back, Action -> 0x476980).
VFTABLE_ICF_CARVES = os.environ.get('SH3_VFTABLE_ICF_CARVES') != '0'
# VFTABLE_FULL_SYMS (2026-11-12; SH3_VFTABLE_FULL_SYMS=0 off): vftables located through full_object's symbol map too
VFTABLE_FULL_SYMS = os.environ.get('SH3_VFTABLE_FULL_SYMS') != '0'


def vftable_icf_carves(member, obj):
    """[(va, size)] of the original functions the member's unbound vftable overrides were folded into."""
    from libscan import pattern
    img = Image(IMAGE)
    report = _all_report_addr()
    starts = set(known_function_starts()) | set(report.values())
    own = TEXT.get(member, [])
    o = CoffObject.load(obj)
    by = {s.index: s for s in o.symbols}
    first = {}
    for sec in o.sections:
        n = next((s.name for s in o.symbols if s.secnum == sec.index and s.sclass == coff.SYM_CLASS_EXTERNAL
                  and s.value == 0), None)
        if n:
            first[n] = sec
    where = {}
    for sec in o.sections:
        if not sec.chars & 0x20 or not sec.data:
            continue
        fn = next((s.name for s in o.symbols if s.secnum == sec.index and s.sclass == coff.SYM_CLASS_EXTERNAL
                   and s.value == 0), None)
        if fn not in report:
            continue
        for r in sec.relocs:
            t = by[r.symidx]
            if t.name.startswith('??_7') and r.type == coff.IMAGE_REL_I386_DIR32:
                addend = struct.unpack_from('<I', bytes(sec.data), r.offset)[0]
                where.setdefault(t.name, (img.u32(report[fn] + r.offset) - addend) & 0xFFFFFFFF)
    if VFTABLE_FULL_SYMS:
        # a vftable only an unreported inline ctor or a static function ($E1) references: its address from
        # full_object's symbol map (KeyCmd's ??_7KeyCmdClass 0x5329e8, referenced by g_KeyCmdClass's $E1
        # 0x51bca0 through the inlined ctor; its ??_G slot is 0x513a60, the copy the original folded into)
        for name, va in FULL_SYMS.get(member, {}).items():
            if name.startswith('??_7'):
                where.setdefault(name, va)
    out = []
    for vt, va in where.items():
        vsec = first.get(vt)
        if vsec is None:
            continue
        for r in vsec.relocs:
            ts = by[r.symidx]
            if ts.sclass == 105 and ts.secnum == 0 and len(ts.aux) >= 4:
                # weak external (??_E, the vector deleting dtor, aliased to ??_G): its tag symbol
                ts = by.get(struct.unpack_from('<I', ts.aux, 0)[0], ts)
            name = ts.name
            sec = first.get(name)
            if name in report or sec is None or not (sec.is_comdat and sec.chars & 0x20 and sec.data):
                continue
            t = img.u32(va + r.offset)
            if any(a <= t < b for a, b in own) or t not in starts:
                continue
            if pattern(sec).fullmatch(img.read(t, len(sec.data))) is None:
                continue
            if (t, len(sec.data)) not in out:
                out.append((t, len(sec.data)))
    return out


def full_object(cpp, member=None, referenced=frozenset()):
    """Compile a TU for linking as-is; returns (obj path, {symbol: original VA}, {COMDAT symbol: size})
    from its match report, or (None, {}, {}) if it does not compile or not all functions MATCH."""
    import sh3match
    tu = os.path.relpath(os.path.abspath(cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    report = os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(tu)[0] + '.json')
    if not os.path.exists(report):
        return None, {}, {}
    with open(report) as f:
        fs = json.load(f)['functions']
    # (a DATA_ONLY_MEMBERS object has no function at all: its ranges are checked by _check_data_only; fableL24)
    _data_only = any(n == member and rg for n, after, rg in DATA_ONLY_MEMBERS)
    if (not fs and not _data_only) or any(r.get('status') != 'MATCH' for r in fs):
        print('full object: %s has non-MATCH functions; linked as blob' % cpp)
        return None, {}, {}
    obj = buildtus.compiled_now(cpp) or buildtus.compile_one(cpp)   # _full_data_sizes compiled it
    if not obj or not os.path.exists(obj) or os.path.getsize(obj) == 0:
        # no object (compile failed, or a concurrent build left it empty): link the blob
        print('full object: %s did not compile; linked as blob' % cpp)
        return None, {}, {}
    funcs = {r['symbol']: int(r['address'], 16) for r in fs}
    # inline COMDAT functions this object also defines (e.g. MenuGroup::Action) whose surviving
    # copy another TU's report has bound: their relocations name what the copy references
    # (link resolves a discarded duplicate's references too)
    _o = CoffObject.load(obj)
    for sec in _o.sections:
        if sec.is_comdat and sec.chars & 0x20:
            for cs in _o.symbols:
                if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL and cs.value == 0:
                    if cs.name not in funcs and cs.name in REPORT_ADDR:
                        funcs[cs.name] = REPORT_ADDR[cs.name]
                    break
    out = dict(funcs)
    sizes = {}
    # every symbol the object defines or uses (functions, string/float COMDATs, vtables,
    # globals, other TUs' functions): addresses from the matched functions' relocations
    img = Image(IMAGE)
    sps, rejected = hybrid.matched_sections(img, obj, funcs, 'full')
    for sp in sps:
        for r, ts, t in hybrid.reloc_targets(img, sp):
            if ts.sclass == coff.SYM_CLASS_EXTERNAL and not ts.name.startswith('__imp_'):
                out.setdefault(ts.name, t)
                if ts.secnum > 0:
                    sec = sp.obj.sections[ts.secnum - 1]
                    if sec.is_comdat:
                        sizes[ts.name] = len(sec.data) if sec.data else sec.size
    # globals only the object's own data references (SH3Commands' g_CmdModules table of the handler
    # modules' g_<X>Link symbols): a plain .data/.rdata section exactly the size of the member's
    # partition lies at the partition start, so each DIR32 field's original value gives the target
    o = CoffObject.load(obj)
    if member and FOLDED_CARVES:
        byidx = dict(o.symbol_by_index)
        for sec in o.sections:
            if sec.is_comdat or sec.name not in ('.data', '.rdata') or not sec.data:
                continue
            r = PART.get(sec.name, {}).get(member)
            if not r or r[1] - r[0] != len(sec.data) or sum(1 for s in o.sections if s.name == sec.name
                                                             and not s.is_comdat) != 1:
                continue
            for rl in sec.relocs:
                ts = byidx[rl.symidx]
                if rl.type == coff.IMAGE_REL_I386_DIR32 and ts.sclass == coff.SYM_CLASS_EXTERNAL and ts.secnum == 0 \
                        and not ts.name.startswith('__imp_'):
                    field = struct.unpack_from('<I', sec.data, rl.offset)[0]
                    out.setdefault(ts.name, (img.u32(r[0] + rl.offset) - field) & 0xFFFFFFFF)
    # COMDAT data no matched function references (e.g. a string of an unannotated
    # function /OPT:REF drops): locate by its bytes, uniquely, in .rdata
    from libscan import pattern
    lo, hi = P.SECTIONS['.rdata']
    rdata = img.read(lo, hi - lo)
    for sec in o.sections:
        if not sec.is_comdat or not sec.data or not sec.name.startswith('.rdata'):
            continue
        names_here = [cs.name for cs in o.symbols if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL
                      and cs.value == 0]
        if not names_here or names_here[0] in out:
            continue
        hits = [lo + m.start() for m in pattern(sec).finditer(rdata)]
        own = PART['.rdata'].get(member) if member else None
        if len(hits) > 1 and own:
            # ambiguous bytes (e.g. the "" string, 0x51da7c in input.cpp): the
            # COMDAT lies in the member's own .rdata, at a 4-aligned position
            hits = [h for h in hits if own[0] <= h < own[1] and h % 4 == 0]
            if len(hits) > 1:   # not inside data another symbol already owns
                claimed = sorted((va, sizes.get(n, 1)) for n, va in out.items())
                hits = [h for h in hits if not any(va <= h < va + max(sz, 1) for va, sz in claimed)]
            if len(hits) > 1:   # the one other code references (string pooling)
                hits = [h for h in hits if h in referenced]
            if len(hits) > 1:
                print('full object %s: %s located at %s in its .rdata; unresolved'
                      % (member, names_here[0], ' '.join('%#x' % h for h in hits)))
        if len(hits) == 1:
            out[names_here[0]] = hits[0]
            sizes[names_here[0]] = len(sec.data)
    for sec in o.sections:   # every COMDAT the object defines (its first external symbol)
        if sec.is_comdat:
            for cs in o.symbols:
                if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL and cs.value == 0:
                    sizes.setdefault(cs.name, len(sec.data) if sec.data else sec.size)
                    break
    UNDEFINED_OF_FULL[obj] = {cs.name for cs in o.symbols if cs.secnum == 0 and cs.sclass == coff.SYM_CLASS_EXTERNAL
                              and not cs.name.startswith('__imp_')}
    for sp in sps:   # COMDAT functions defined here (inline methods)
        if sp.sec.is_comdat:
            for cs in sp.obj.symbols:
                if cs.secnum == sp.sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL and cs.value == 0:
                    sizes.setdefault(cs.name, len(sp.sec.data))
    return obj, out, sizes


EARLY_REFS, EARLY_VIOLATIONS = {}, []
# FULL_EARLY_REFS (2026-11-11; SH3_FULL_EARLY_REFS=0 off): a full member keeps its EARLY_REFS.  They
# were added to the blob's refs only, so promoting a member that inserted imports the original pulled
# through code /OPT:REF discarded lost them: PageCareerMain inserted CxxThrowException .. fseek before
# its own _itoa (sh3exe_pullorder.json), and full, _itoa came last in MSVCR71's IAT block (19 of the
# GunSight set's residue bytes in .text, 66 in the IAT/name table).
FULL_EARLY_REFS = os.environ.get('SH3_FULL_EARLY_REFS') != '0'


def full_early_refs(obj_path, early, import_key):
    """[(import, anchor)] for relink.FullObj.early_refs: each early import right after the object's own
    import that precedes it in the original pull order (else the previous early import of that run;
    None: before the object's first undefined external)."""
    o = CoffObject.load(obj_path)
    own = [(import_key(s.name), s.name) for s in o.symbols
           if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL and import_key(s.name) is not None]
    own.sort()
    out, prev_anchor, prev = [], object(), None
    for sym in sorted(early, key=lambda s: import_key(s) if import_key(s) is not None else -1):
        k = import_key(sym)
        before = [n for r, n in own if k is not None and r < k]
        anchor = before[-1] if before else None
        out.append((sym, prev if anchor == prev_anchor and prev else anchor))
        prev_anchor, prev = anchor, sym
    return out
EFFECTIVE_MEMBER = {}   # pull-order rank -> member that inserted the import
OLD_SPELLINGS = {'__imp__' + new[2:] for new in OLDNAME_IMPORTS}


def early_references(used_of, import_key, imports, spelled):
    """References our recovery misses: with per-TU members the insertion order is exact,
    so an import the original pulled before the first member we see referencing it
    must have been referenced by an earlier member (code /OPT:REF discarded, or a
    reference the recovery missed).  Walking each DLL's blocks in the original pull
    order (sh3exe_pullorder.json = hint/name order), such an import gets a reference in
    the member that inserted its predecessor.  Imports first referenced too early are
    returned as violations.  Returns ({member: [symbols]}, [(dll, name, member, prev member)])."""
    if not os.path.exists(os.path.join(HERE, 'sh3exe_pullorder.json')):
        return {}, []
    load_seq = list(CMDLINE) + [m for p in ('G', 'A', 'B', 'C') for m in LIB_MEMBERS.get(p, [p])]
    pos = {m: i for i, m in enumerate(load_seq)}
    first = {}
    trigger_syms = {t for t, anchor, side in STATIC_TRIGGERS}
    for name, used in used_of.items():
        if name not in pos:
            continue
        for sym in used:
            if sym in OLD_SPELLINGS:
                continue      # old CRT names pull their import only in the next round
            k = import_key(sym)
            if k is not None:
                first[k] = min(first.get(k, 10 ** 9), pos[name])
    with open(os.path.join(HERE, 'sh3exe_pullorder.json')) as f:
        order = [tuple(x) for x in json.load(f)]
    sym_of = {(dll, nm): sym for dll, nm, iat, sym, is_code in imports}
    # msvcrt static members pulled by the pieces sit between the MSVCR71 imports
    # (fractional ranks): they follow the same insertion order
    trig = {import_key(t): t for t in trigger_syms if import_key(t) is not None}
    seq = [(float(k), dll, nm) for k, (dll, nm) in enumerate(order)]
    seq += [(r, 'MSVCR71.dll', None) for r in trig]
    seq.sort()
    extra, bad = {}, []
    blocks, cur = [], None
    for r, dll, nm in seq:
        if cur is None or cur[0] != dll:
            cur = (dll, [])
            blocks.append(cur)
        cur[1].append(r)
    for dll, ks in blocks:
        # effective first member: the suffix minimum (monotone in the original order,
        # never later than any member we see referencing the import)
        eff, run = {}, None
        for k in reversed(ks):
            m = first.get(k)
            if m is not None:
                run = m if run is None else min(run, m)
            if run is not None:
                eff[k] = run
        for k in ks:
            if k in eff and k == int(k):
                EFFECTIVE_MEMBER[int(k)] = load_seq[eff[k]]
            m = first.get(k)
            if m is not None and eff[k] < m:
                member = load_seq[eff[k]]
                if k in trig:
                    extra.setdefault(member, []).append(trig[k])
                else:
                    nm = order[int(k)][1]
                    extra.setdefault(member, []).append(spelled(member, '__imp_' + sym_of[(dll, nm)]))
    return extra, bad


def write_insertion_order():
    """build/relink/sh3exe/insertion_order.json: for every surviving import (in the
    original pull order) the member that inserts it, and the early references the
    layout had to add.  tests/test_relink_sh3exe.py compares it with a pinned copy, so
    a source edit that changes which TU first references an import is caught."""
    with open(os.path.join(HERE, 'sh3exe_pullorder.json')) as f:
        order = json.load(f)
    data = {'imports': [[dll, name, EFFECTIVE_MEMBER.get(k)] for k, (dll, name) in enumerate(order)],
            'early_refs': {m: sorted(v) for m, v in sorted(EARLY_REFS.items())}}
    os.makedirs(BUILD, exist_ok=True)
    with open(os.path.join(BUILD, 'insertion_order.json'), 'w') as f:
        json.dump(data, f, indent=0)


def link_chain(pieces):
    """Member k of a split library piece references a symbol of member k+1, so that
    member is referenced when its own library is searched (one library per member)."""
    for piece, members in LIB_MEMBERS.items():
        # a member without any section of its own (a PCH-creating object: only COMDATs the linker discards,
        # DATA_ONLY_MEMBERS with empty ranges) is not chained in the hybrid build: nothing of it is in the image
        members = [m for m in members if TEXT[m] or m in FULL_MEMBERS or list(piece_sections(m))]
        for cur, nxt in zip(members, members[1:]):
            # a data-only member (no .text) is chained at its first section
            a = TEXT[nxt][0][0] if TEXT[nxt] else min(s for sec, s, e, al in piece_sections(nxt))
            target = pieces[nxt]
            if isinstance(target, Obj):
                sym = FULL_FIRST_SYMBOL[nxt]
            else:
                sym = '__sh3_chain_' + nxt.replace('.', '_')
                target.symbols[sym] = a
            src = pieces[cur]
            if isinstance(src, FullObj):
                src.extra_refs.append(sym)     # appended last: inserted after all its own externals
            elif isinstance(src, Obj):
                raise ValueError('chain from a plain object (%s) is not supported' % cur)
            else:
                src.refs.append(sym)


FULL_FIRST_SYMBOL = {}


class HybridBlob(Blob):
    """A blob with compiled (MATCH) functions spliced in at their original addresses."""

    def __init__(self, blob, spliced, name_for_va, spelled, carves=()):
        self.__dict__.update(blob.__dict__)
        self.spliced, self.name_for_va, self.spelled, self.carves = spliced, name_for_va, spelled, list(carves)

    def build(self, img, outdir):
        return hybrid.build_hybrid(self, img, outdir, self.spliced, self.name_for_va, self.spelled, self.carves)


# HYBRID_SPLICE_COMDAT / HYBRID_CHUNK_COMDAT (opt-in again: on fresh objects the model flips both ICF groups): spliced functions / original-byte functions as
# COMDATs; PLAIN_VAS (sh3exe_splice_nocomdat.json) are functions that stay plain sections because the
# original link did not fold them while ours would (collected from /VERBOSE, re/build/ra/icfspl.py)
CHUNK_COMDAT = os.environ.get('HYBRID_CHUNK_COMDAT') == '1' and os.environ.get('SH3_HYBRID') != '0'
# HYBRID_DEAD_DUPS=1 (opt-in): each member also carries its TU's own copies of shared inline functions as
# dead COMDATs (the original's discarded duplicates, which still sit in link's /OPT:ICF array)
DEAD_DUPS = os.environ.get('HYBRID_DEAD_DUPS') == '1' and os.environ.get('SH3_HYBRID') != '0'
_ALL_REPORT = None
DEAD_SEEN = set()   # COMDAT names already in the array (full objects, earlier members)
FULL_DEFINED = {}   # full member -> names its object defines (added to DEAD_SEEN once passed)


def _all_report_addr():
    """{symbol: address} of every function any sh3exe report binds (any status)."""
    global _ALL_REPORT
    if _ALL_REPORT is None:
        import glob
        import sh3match
        _ALL_REPORT = {}
        for p in glob.glob(os.path.join(sh3match.PROGRESS, 'sh3exe', '**', '*.json'), recursive=True):
            try:
                with open(p) as f:
                    rep = json.load(f)
            except (ValueError, OSError):
                continue
            for r in rep.get('functions', []):
                if r.get('symbol'):
                    _ALL_REPORT.setdefault(r['symbol'], int(r['address'], 16))
    return _ALL_REPORT


FIRSTDEF_CARVES = os.environ.get('SH3_FIRSTDEF_CARVES') != '0' and os.environ.get('SH3_HYBRID') != '0'   # default on since PageSpectator
# FIRSTDEF_FULL_STOPS (2026-11-13; SH3_FIRSTDEF_FULL_STOPS=0 off): the search for the first definer stops at
# an earlier FULL object that defines the name (it is the first definer; a blob after it gets no copy).
# Before, full objects were skipped, so with PageMuseum and MisEvTrigObj full the RadioReports blob
# (0x48f..) got first-definer copies of IsSubmarineType/IsSurfaceType/IsAirType although Museum's object
# (0x4672e0.., earlier) defines them: LNK2005 against Museum's NODUPLICATES definitions.
FIRSTDEF_FULL_STOPS = os.environ.get('SH3_FIRSTDEF_FULL_STOPS') != '0'
# FIRSTDEF_AT_REPORT (2026-11-13; SH3_FIRSTDEF_AT_REPORT=0 off): when the name's report address lies in an
# earlier member whose object (full, or freshly compiled) defines the name, that member is the first
# definer (link selects the first definer's copy, and that copy is the one in the image).  Before, the
# earliest compiled definer took it: with PageLoadInMission full the PageLoadCareer blob (0x468670..) got a
# `??1CReplayList` copy because our PageLoadCareer.obj (9/12 MATCH) emits one, and it was selected over
# PageReplay's 0x4708c0 (Replay's first function; its object spans its range exactly, so the original
# LoadCareer object cannot have defined it): the MUList flip of the 97,817-byte set.
FIRSTDEF_AT_REPORT = os.environ.get('SH3_FIRSTDEF_AT_REPORT') != '0'


def firstdef_carves(full_objs):
    """SH3_FIRSTDEF_CARVES=1 (opt-in): {blob member: [(name, data, relocs, chars)]}.  For every code
    COMDAT of a full member's object that no report places inside that member (a shared inline:
    MenuText::GetFont, a page's in-class Draw), the earliest member before it in load order whose
    freshly compiled object also defines it gets a copy: in the original that object held the
    array node, and the full member's copy was a discarded duplicate (docs/sh3exe-link.md)."""
    out, taken = {}, set()
    report = _all_report_addr()
    strong = set()   # names a full object defines out of line (selection NODUPLICATES)
    for m in full_objs:
        o = CoffObject.load(full_objs[m])
        for sec in o.sections:
            if sec.is_comdat and sec.comdat_sel == 1 and sec.chars & 0x20:
                strong.update(cs.name for cs in o.symbols if cs.secnum == sec.index
                              and cs.sclass == coff.SYM_CLASS_EXTERNAL and cs.value == 0)
    for m in [x for x in ALL_PIECES if x in full_objs]:
        o = CoffObject.load(full_objs[m])
        byidx = {cs.index: cs for cs in o.symbols}
        lo_hi = TEXT.get(m, [])
        for sec in o.sections:
            if not (sec.is_comdat and sec.chars & 0x20 and sec.data):
                continue
            name = next((cs.name for cs in o.symbols if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL
                         and cs.value == 0), None)
            if name is None or name in taken:
                continue
            va = report.get(name)
            if va is not None and any(a <= va < b for a, b in lo_hi):
                continue   # the member's own function
            relocs = []
            for r in sec.relocs:
                t = byidx[r.symidx]
                if t.sclass != coff.SYM_CLASS_EXTERNAL:
                    relocs = None
                    break
                relocs.append((r.offset, r.type, t.name))
            if relocs is None:
                continue
            if FIRSTDEF_FULL_STOPS and name in strong:
                continue   # an out-of-line (NODUPLICATES) definition exists: no other object defined it
            pos = ALL_PIECES.index(m)
            if FIRSTDEF_AT_REPORT and va is not None:
                at = next((x for x in ALL_PIECES[:pos] if any(a <= va < b for a, b in TEXT.get(x, []))), None)
                xobj = None
                if at in full_objs:
                    xobj = full_objs[at]
                elif at and '.' in at and not at.startswith('E.'):
                    try:
                        xobj = buildtus.compiled_now(member_cpp(at))
                    except ValueError:
                        xobj = None
                if xobj and name in _defined_comdats(xobj):
                    # the report's copy is that earlier member's own: it was the first definer
                    if at not in full_objs:
                        out.setdefault(at, []).append((name, bytes(sec.data), relocs, sec.chars))
                    taken.add(name)
                    continue
            for e in ALL_PIECES[:pos]:
                if FIRSTDEF_FULL_STOPS and e in full_objs and name in _defined_comdats(full_objs[e]):
                    break   # an earlier full object is the first definer: it holds the array node
                if e in full_objs or '.' not in e or e.startswith('E.'):
                    continue
                try:
                    obj = buildtus.compiled_now(member_cpp(e))
                except ValueError:
                    continue
                if not obj:
                    continue
                if name in _defined_comdats(obj):
                    out.setdefault(e, []).append((name, bytes(sec.data), relocs, sec.chars))
                    taken.add(name)
                    break
    return out


_DEFCACHE = {}


def _defined_comdats(obj):
    if obj not in _DEFCACHE:
        o = CoffObject.load(obj)
        _DEFCACHE[obj] = {cs.name for cs in o.symbols if cs.secnum > 0 and cs.sclass == coff.SYM_CLASS_EXTERNAL
                          and o.sections[cs.secnum - 1].is_comdat}
    return _DEFCACHE[obj]


def dead_duplicates(member):
    """{address of the own function emitted before it (or the member start): [(size, relocation
    count)]} for the code COMDATs the member's compiled TU object defines that are not the TU's own
    functions and whose surviving copy (if any report binds it) lies outside the member."""
    try:
        cpp = member_cpp(member)
    except ValueError:
        return {}
    pos = ALL_PIECES.index(member) if member in ALL_PIECES else len(ALL_PIECES)
    for fm in [f for f in FULL_DEFINED if f in ALL_PIECES and ALL_PIECES.index(f) < pos]:
        DEAD_SEEN.update(FULL_DEFINED.pop(fm))
    # an object compiled in this process (compiled_matches/full_object did most of them):
    # never a leftover in build	us from another source state
    obj = buildtus.compiled_now(cpp) or buildtus.compile_one(cpp)
    if not obj or not os.path.exists(obj):
        return {}
    import sh3match
    tu = os.path.relpath(os.path.abspath(cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    report = os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(tu)[0] + '.json')
    own = {}
    if os.path.exists(report):
        with open(report) as f:
            own = {r['symbol']: int(r['address'], 16) for r in json.load(f).get('functions', []) if r.get('symbol')}
    ranges = TEXT.get(member, [])
    inside = lambda va: any(a <= va < b for a, b in ranges)
    addr = _all_report_addr()
    o = CoffObject.load(obj)
    last = ranges[0][0] if ranges else None
    out = {}
    for sec in o.sections:
        if not (sec.is_comdat and sec.chars & 0x20):
            continue
        name = next((cs.name for cs in o.symbols if cs.secnum == sec.index and cs.sclass == coff.SYM_CLASS_EXTERNAL
                     and cs.value == 0), None)
        if name is None:
            continue
        if name in own:
            if inside(own[name]):
                last = own[name]
            continue
        # link's ICF array holds each COMDAT once, at its selected (first loaded) definition: a copy
        # some report places in the image is there already (chunk/splice); one no report places
        # is taken here once, at the first member (load order) that defines it
        if name in addr or name in DEAD_SEEN:
            continue
        DEAD_SEEN.add(name)
        out.setdefault(last, []).append((len(sec.data), len(sec.relocs)))
    return out
PLAIN_VAS = set()
if os.path.exists(os.path.join(HERE, 'sh3exe_splice_nocomdat.json')):
    with open(os.path.join(HERE, 'sh3exe_splice_nocomdat.json')) as _f:
        PLAIN_VAS = {int(x, 16) for x in json.load(_f)}


def write_coverage(spliced, full_objs=()):
    """build/relink/sh3exe/hybrid_coverage.json: compiled bytes in the image (the
    'built from source' metric; tools/progress.py prints it)."""
    if not any(spliced.values()):
        return   # blob-only relink (SH3_HYBRID=0, e.g. the tests' baseline): keep the last hybrid figure
    per = {}
    for piece, sps in spliced.items():
        last = None
        for sp in sorted(sps, key=lambda s: s.va):
            if last is not None and sp.va < last:
                continue
            per[piece] = per.get(piece, 0) + (sp.end - sp.va)
            last = sp.end
    # 2026-11-11: a full member (or full command-line TU) is its compiled object: its whole .text range is
    # built from source (the spliced count above has only its MATCH-annotated functions, so a promotion did
    # not move the figure).  'spliced_bytes' keeps the old metric.
    spliced_total = sum(per.values())
    full = {}
    for piece in full_objs:
        if piece in TEXT and TEXT[piece]:
            full[piece] = sum(b - a for a, b in TEXT[piece])
            per[piece] = full[piece]
    os.makedirs(BUILD, exist_ok=True)
    with open(os.path.join(BUILD, 'hybrid_coverage.json'), 'w') as f:
        json.dump({'compiled_bytes': sum(per.values()), 'spliced_bytes': spliced_total,
                   'full_member_bytes': sum(full.values()), 'text_bytes': 0x11bf8a, 'per_piece': per}, f, indent=1)


def compiled_matches(img, cpp):
    """Compile a reconstructed TU (sh3match's way) and return its spliceable MATCH functions."""
    import sh3match
    try:
        proj_dir, cfg = sh3match.find_build_json(cpp)
    except SystemExit:
        return []
    tu = os.path.relpath(os.path.abspath(cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    report = os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(tu)[0] + '.json')
    if not os.path.exists(report):
        return []
    with open(report) as f:
        funcs = {r['symbol']: int(r['address'], 16) for r in json.load(f)['functions']
                 if r.get('status') == 'MATCH' and r.get('kind') == 'FUNCTION'}
    obj = buildtus.compile_one(cpp)
    if obj is None:
        print('hybrid: %s does not compile; its code stays original bytes' % cpp)
        return []
    tag = os.path.splitext(os.path.basename(cpp))[0]
    ok, rejected = hybrid.matched_sections(img, obj, funcs, tag)
    for name in rejected:
        print('hybrid: %s: %s stays original bytes (not identical in this build)' % (tag, name))
    return ok


class StaticLib(Lib):
    """A static library of blob / compiled-object members (in link order), built with
    link /lib.  Members may be Blob pieces or Obj (genuine compiled objects)."""

    def __init__(self, members, name):
        self.members, self.name = members, name

    def build(self, img, outdir):
        import subprocess
        objs = [m.build(img, outdir) for m in self.members]
        libp = os.path.join(outdir, self.name + '.lib')
        rsp = os.path.join(outdir, self.name + '.lib.rsp')
        with open(rsp, 'w') as f:
            for o in objs:
                f.write('"%s"\n' % o)
        vc = os.path.join(toolpaths.VC71, 'bin')
        p = subprocess.run([os.path.join(vc, 'link.exe'), '/lib', '/nologo', '/out:' + libp, '@' + rsp],
                           capture_output=True, text=True, env=dict(os.environ, PATH=vc + os.pathsep + os.environ['PATH']))
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
        return libp


BLOBS, DELINK = build_pieces()
PIECES = [BLOBS[n] for n in CMDLINE]
for k in LIB_ORDER:
    if k in LIB_MEMBERS:
        # one library per member, in address order: the original's .text order is its
        # load order, and the projects (Mission, menubase, Pages, ...) are separate
        # libraries; a chain reference from each member to the next (link_chain) makes
        # every member referenced by the time its library is searched
        for m in LIB_MEMBERS[k]:
            PIECES.append(StaticLib([BLOBS[m]], m))
    elif k in BLOBS:
        PIECES.append(StaticLib([BLOBS[k]], k))
    else:
        PIECES.append(Lib(IMPORT_LIBS[k]))
PIECES.append(Blob('rsrc', [('.rsrc$01', 0x632000, 0x632c98)], comp_id=(94, 3052), feat=None))

# /OPT:REF without an explicit /OPT:ICF (code COMDATs still fold; read-only data COMDATs do not,
# docs/link710-icf.md): the original keeps identical vftables apart, e.g. MenuMaterials' sub-vftable
# of CPageNetLobby (0x525150) and of CPageSpectator (0x52594c), both [0x4cc320, 0x4cb090].  With two
# full page objects an explicit /OPT:ICF merged them.  SH3_OPT_ICF=1 restores the explicit flag.
LINK_FLAGS = ['/nologo', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/FIXED', '/NODEFAULTLIB',
              '/OPT:REF'] + (['/OPT:ICF'] if os.environ.get('SH3_OPT_ICF') == '1' else [])


# ---------------------------------------------------------------- post-link
# Header fields link.exe 7.10 cannot reproduce by itself (see docs/sh3exe-link.md):
#  * TimeDateStamp: link always writes the current time.
#  * Rich header: the original lists 712 "Import0" objects (the relink loads
#    exactly the 651 imports, nothing else counts as Import0) and link reserved
#    room for 14 entries but wrote 11 (0x18 zero bytes before the PE header).
#    Neither can be produced from the inputs, so the original entry list is
#    written here, with the checksum recomputed by link's own algorithm.
TIMESTAMP = 0x42AE9B3E
RICH_ENTRIES = [(105, 2067, 7), (15, 3077, 6), (95, 3077, 15), (25, 9210, 2), (93, 2067, 2), (93, 2179, 8),
                (93, 3077, 25), (1, 0, 712), (96, 3077, 172), (94, 3052, 1), (90, 3077, 1)]
RICH_RESERVED = 14


def _rol(v, n):
    n &= 31
    return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF


def rich_header(dos, entries, reserved):
    """DanS..Rich block for `entries` [(prod, build, count)], padded to `reserved` slots."""
    key = 0x80
    for i in range(0x80):
        if not 0x3c <= i < 0x40:
            key = (key + _rol(dos[i], i)) & 0xFFFFFFFF
    for prod, build, count in entries:
        key = (key + _rol((prod << 16) | build, count)) & 0xFFFFFFFF
    out = struct.pack('<4I', 0x536E6144 ^ key, key, key, key)
    for prod, build, count in entries:
        out += struct.pack('<II', ((prod << 16) | build) ^ key, count ^ key)
    out += b'Rich' + struct.pack('<I', key)
    return out + b'\0' * (8 * (reserved - len(entries)))


def POST(data):
    """Write the original timestamp and replace link's Rich header by the original's
    (RICH_ENTRIES), moving the PE header after it; SH3_POST_RICH=0 sets the timestamp only."""
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', data, lfanew + 6)
    pe_hdr = bytes(data[lfanew:lfanew + 24 + opt + 40 * nsec])
    size_of_headers = struct.unpack_from('<I', data, lfanew + 24 + 60)[0]
    if os.environ.get('SH3_POST_RICH') == '0':      # keep link.exe's own Rich header
        struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
        return bytes(data)
    stub = bytes(data[:0x80]) + rich_header(data[:0x80], RICH_ENTRIES, RICH_RESERVED)
    new_lfanew = len(stub)
    hdr = bytearray(stub + pe_hdr)
    struct.pack_into('<I', hdr, 0x3c, new_lfanew)
    struct.pack_into('<I', hdr, new_lfanew + 8, TIMESTAMP)
    data[:size_of_headers] = bytes(hdr) + b'\0' * (size_of_headers - len(hdr))
    return bytes(data)
