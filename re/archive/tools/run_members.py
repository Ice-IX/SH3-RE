"""run_members.py OUT EXTRA_MEMBERS(comma or '-') [ENV=VAL ...]: private fresh relink with the layout's default
full members + EXTRA; writes OUT/summary.json (diff bytes, size, fold groups vs the six originals).

Relinking experiment helper (sh3.exe full-member promotion, docs/sh3exe-link.md).  ENV=VAL arguments are set
in the environment before the layout loads.  Sets RELINK_BUILD=OUT/build, BUILDTUS_OUT=OUT/tus (unless set) and
SH3_FULL_MEMBERS=DEFAULT+EXTRA (unless set; DEFAULT must be kept in step with layouts/sh3exe.py FULL_MEMBERS).
Also writes OUT/relink_report.txt (relink.py's output) and the relink itself into OUT.
"""
import os, sys, io, json, re
out = os.path.abspath(sys.argv[1])
os.makedirs(out, exist_ok=True)
for kv in sys.argv[3:]:
    k, v = kv.split('=', 1)
    os.environ[k] = v
os.environ['RELINK_BUILD'] = os.path.join(out, 'build')
os.environ.setdefault('BUILDTUS_OUT', os.path.join(out, 'tus'))
# the layout's FULL_MEMBERS (keep in step with layouts/sh3exe.py)
DEFAULT = ['G.Mission_MisUnitsDestroyed', 'C.Sensors_SensorParams', 'G.SH3_Pages_PageSpectator',
           'G.SH3_Pages_PageGuiReplay', 'G.SH3_Pages_PageSettingsMenu', 'G.SH3_Pages_PageNetLogin',
           'G.SH3_Pages_PageNetMissionSettings', 'G.SH3_Pages_PageMain', 'G.SH3_Pages_PageNetGameSettings',
           'G.Menu_PeriscopePage', 'G.SH3_Pages_PageCareerMain', 'G.SH3_Pages_PageHelp',
           'G.SH3_Pages_Page20mmGun', 'G.SH3_Pages_PageCampaign', 'G.SH3_Pages_PageLogs', 'G.SH3_Pages_PageNetFinal',
           'G.Menu_Gui_Dials', 'G.Menu_TerrainPal', 'G.Mission_UnitUtils', 'G.SH3_Pages_PageCredits',
           'G.SH3_Pages_PageExterior', 'G.SH3_Pages_PageSetPlayerName', 'G.SH3_Pages_PageSettings',
           'G.Menu_GunSight', 'G.SH3_Pages_MenuUtils', 'G.SH3_Pages_PageBinocular', 'G.SH3_Pages_PageDeckgun',
           'G.SH3_Pages_PageInterior', 'G.SH3_Pages_PagePatrolHist',
           'G.Mission_MisSelection', 'G.SH3_Pages_PageGameplaySettings', 'G.SH3_Pages_PageNetMain',
           'G.SH3_Pages_PageVideosettings',
           'G.SH3_Pages_PageReplay', 'G.SH3_Pages_PageSaveInGame', 'G.SH3_Pages_PageSingleMission',
           'G.SH3_Pages_PeriscopeState',
           # 2026-11-18 (fableL23): with the layout's FITTED_ICF_NODES.  A trial of another member set must be
           # linked with SH3_FITTED_ICF=0 (the nodes fit the default set only) and steered anew (icf_steer.py)
           'C.Sensors_Sensors', 'A.game_WaterObject',
           'G.SH3_Pages_PageCareer', 'G.SH3_Pages_PageCareerMenu', 'G.SH3_Pages_PageFinal',
           'G.SH3_Pages_PageRecognitionManual', 'G.Menu_MenuCtlFactory', 'G.Menu_Menu', 'G.Menu_GunSightNames',
           'G.Menu_PeriscopeView', 'G.Mission_PlatformsInfo', 'G.Mission_MisEvTrigObj', 'G.Mission_MisTDC',
           'A.game_ConfigureMan', 'A.game_TerrainMaps',
           # 2026-11-18 (fableL24)
           'G.Menu_MapQuad', 'G.Mission_MisUnitsConfig', 'G.Mission_ContactSettings', 'B.sh3commands_SH3Commands']
extra =[m for m in sys.argv[2].split(',') if m and m != '-']
if 'SH3_FULL_MEMBERS' not in os.environ:
    os.environ['SH3_FULL_MEMBERS'] = ','.join(DEFAULT + extra)
sys.path.insert(0, r'E:\SH3\re\tools'); sys.path.insert(0, r'E:\SH3\re\layouts')
import relink
_LAYOUT = []
_load = relink.load_layout
relink.load_layout = lambda path: _LAYOUT.append(_load(path)) or _LAYOUT[-1]   # keep the layout for the group check
buf = io.StringIO(); old = sys.stdout; sys.stdout = buf
try:
    rc = relink.main([r'E:\SH3\re\layouts\sh3exe.py', '--out', out])
except BaseException as e:
    rc = repr(e)
finally:
    sys.stdout = old
rep = buf.getvalue()
open(os.path.join(out, 'relink_report.txt'), 'w').write(rep)
res = {'extra': extra, 'rc': str(rc)}
a = open(r'E:\SH3\vanilla\sh3.exe.vanilla', 'rb').read()
p = os.path.join(out, 'sh3.exe.vanilla')
if os.path.exists(p):
    b = open(p, 'rb').read()
    res['size_delta'] = len(b) - len(a)
    res['diff'] = sum(1 for i in range(min(len(a), len(b))) if a[i] != b[i]) if len(a) == len(b) else None
else:
    res['diff'] = None
    res['tail'] = rep[-3000:]
WANT = [('?OnClose@MenuGroup@@UAEXXZ) from G.Mission_MisNet.lib', 'OnClose'),
        ('__setargv from msvcrt.lib(dllargv.obj)', 'merr'),
        ('$icf_516bd0 from', 'SetFont'), ('$icf_4af2b0 from', 'GetFont'),
        ('$icf_47fab0 from', 'Draw'), ('$icf_476980 from', 'Action'),
        # the three later groups of the 16-member base (test_icf_survivors_without_fitted_nodes)
        ('$icf_48f060 from G.SH3_Pages_PageNetClassament', 'Refresh48f'),
        ('$icf_478a60 from G.SH3_Pages_Page37mmGun', 'Refresh478'),
        ('(?Action@CPageNetLogin@@UAEXM@Z) from G.SH3_Pages_PageNetLogin', 'ActionNL'),
        # the 23-member base (2026-11-11, evening): SetPlayerName's Refresh joins SettingsMenu's original copy
        ('(?Refresh@CPageSettingsMenu@@UAEXXZ) from G.SH3_Pages_PageSettingsMenu', 'RefreshSM'),
        # the 37-member base (2026-11-12): the {-1, IsKindOf(-1)} slot pair and ~CMissionUnitList
        ('$icf_4b7940 from G.Mission_Logging', 'GetClassID'), ('$icf_456ee0 from G.SH3_Pages_PageUboat', 'IsKindOf'),
        ('(??1CReplayList@@QAE@XZ) from G.SH3_Pages_PageReplay', 'MUList')]
lp = os.path.join(out, 'link.log')
groups = {}
if os.path.exists(lp):
    log = open(lp, encoding='latin1').read().splitlines()
    for i, line in enumerate(log):
        if 'Selected symbol' in line:
            sel, rep_, j = log[i + 1].strip(), [], i + 3
            while j < len(log) and log[j].strip() and 'Selected symbol' not in log[j]:
                rep_.append(log[j].strip())
                j += 1
            groups[sel] = rep_
    errs = [l for l in log if 'error LNK' in l or 'LNK2005' in l]
    res['errors'] = errs[:20]
res['groups'] = groups
res['base_ok'] = {tag: any(s in k for k in groups) for s, tag in WANT}
# the merr pair: link.log may name either __setargv or __matherr as the selected symbol; on the 37-member
# layout it names __matherr and the image is byte-identical to the 33-member link that names __setargv
# (both at 0x517af6 in the maps), so the group holds whichever name it reports (2026-11-12)
res['base_ok']['merr'] = any(('__setargv from msvcrt.lib(dllargv.obj)' in k and any('__matherr' in r for r in v)) or
                             ('__matherr from msvcrt.lib(merr.obj)' in k and any('__setargv' in r for r in v))
                             for k, v in groups.items())
# a carve's group whose survivor is now the promoted member's own copy at the carve's address is kept: with Logging
# full, `CLogEntry::GetClassID` (0x4b7940 in its report) is selected instead of the blob carve `$icf_4b7940`;
# the survivor is at the same address (the same image bytes), only the name differs (2026-11-12, later)
_rep = None
for s, tag in WANT:
    if res['base_ok'].get(tag) or not s.startswith('$icf_'):
        continue
    if _rep is None:
        import glob as _glob
        _rep, _rep_tu, _tu_span = {}, {}, {}
        for _p in _glob.glob(r'E:\SH3\re\progress\sh3exe\**\*.json', recursive=True):
            try:
                for _r in json.load(open(_p)).get('functions', []):
                    if _r.get('symbol') and _r.get('address'):
                        _rep.setdefault(_r['symbol'], int(_r['address'], 16))
                        _tu = os.path.splitext(os.path.basename(_p))[0]
                        _rep_tu.setdefault(_r['symbol'], _tu)
                        _a = int(_r['address'], 16)
                        _lo, _hi = _tu_span.get(_tu, (_a, _a))
                        _tu_span[_tu] = (min(_lo, _a), max(_hi, _a))
            except (ValueError, OSError):
                pass
    va, lib = int(s.split()[0][5:], 16), s.split(' from')[1].strip()
    for k in groups:
        m_ = re.search(r'\((\S+)\) from (\S+?)\.lib', k)
        if not m_ or _rep.get(m_.group(1)) != va:
            continue
        # a carve of a blob that is now full (no lib named in WANT: $icf_476980 lies in PageMissionOrder's range):
        # the selected copy is the full member's own function, its report placing it at the carve's address,
        # inside the span of that TU's reported functions (not GuiReplay's Action, also reported at 0x476980)
        # (2026-11-13: with PageMissionOrder full, CPageMissionOrder::Action 0x476980 is selected)
        if (lib and lib.startswith(m_.group(2))) or (not lib and m_.group(2).endswith('_' + _rep_tu.get(m_.group(1), '?'))
                                                       and _tu_span[_rep_tu[m_.group(1)]][0] <= va <= _tu_span[_rep_tu[m_.group(1)]][1]):
            res['base_ok'][tag] = True
res['flipped'] = [tag for tag, ok in res['base_ok'].items() if not ok]
# groups the base does not have (2026-11-13, pb35): icf_compose.evaluate's 'new' rule on the real link.log.  A new
# group is kept when its survivor is a `$icf_` carve or a name whose report places it inside the span of its own
# library member's reported functions; otherwise it is a flip of its own (`new:<name>`).  Case: PageMuseum +
# MisEvTrigObj full, the three type-helper groups (keys (0 relocs, 20/19/24 bytes): Museum's IsSubmarineType
# 0x4672e0 / IsSurfaceType 0x467300 / IsAirType 0x467320 with MisEvTrigObj's IsSubmarineClass / IsWarshipClass /
# IsMerchantClass, + MisContacts' IsWarshipType / IsMerchantType): the original survivors are Museum's copies.
if groups and _rep is None:
    import glob as _glob
    _rep, _rep_tu, _tu_span = {}, {}, {}
    for _p in _glob.glob(r'E:\SH3\re\progress\sh3exe\**\*.json', recursive=True):
        try:
            for _r in json.load(open(_p)).get('functions', []):
                if _r.get('symbol') and _r.get('address'):
                    _a = int(_r['address'], 16)
                    _rep.setdefault(_r['symbol'], _a)
                    _tu = os.path.splitext(os.path.basename(_p))[0]
                    _rep_tu.setdefault(_r['symbol'], _tu)
                    _lo, _hi = _tu_span.get(_tu, (_a, _a))
                    _tu_span[_tu] = (min(_lo, _a), max(_hi, _a))
        except (ValueError, OSError):
            pass
res['new_bad'] = []
for k, v in groups.items():
    if any(s in k or any(s in x for x in v) for s, tag in WANT) or k.startswith('$icf_'):
        continue
    m_ = re.search(r'\((\S+)\) from (\S+?)\.lib', k)
    if m_:
        nm, lib = m_.group(1), m_.group(2)
        if _LAYOUT and hasattr(_LAYOUT[-1], 'TEXT'):
            # icf_compose.placed_in: the name's report address inside its own member's .text range (the span of a
            # TU's reported functions is not enough: CPageAwards::Refresh's report binds PageLogs' copy 0x456e50)
            # (link.log names a vector deleting dtor by its ??_E alias; the reports bind the ??_G body)
            _va = _LAYOUT[-1]._all_report_addr().get(nm)
            if _va is None and nm.startswith('??_E'):
                _va = _LAYOUT[-1]._all_report_addr().get('??_G' + nm[4:])
            if _va is not None and any(a <= _va < b for a, b in _LAYOUT[-1].TEXT.get(lib, [])):
                continue
        else:
            tu = _rep_tu.get(nm)
            if tu and lib.endswith('_' + tu) and _tu_span[tu][0] <= _rep[nm] <= _tu_span[tu][1]:
                continue
    res['new_bad'].append(k)
    res['flipped'].append('new:' + (m_.group(1) if m_ else k.split(' from')[0]))
res['n_groups'] = len(groups)
json.dump(res, open(os.path.join(out, 'summary.json'), 'w'), indent=1)
print(json.dumps({k: res[k] for k in ('extra', 'diff', 'size_delta', 'flipped', 'n_groups') if k in res}))
