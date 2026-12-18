r"""run_cp_data.py [--vs2022]: the GWX and OneAlex data the community patches read, parsed by our code (TEST_PLAN.md T7).

The features of the six plugins and the exe take data from the installed mod (INVENTORY.md "dependencies", PLAN.md
R5): menu strings, menu items, commands, the wolfpack's parked units, the speech substitutes, H.sie's hsie.ini values.
Each such file is read from the installed copies, READ ONLY, never copied into the repository:
    GWX          E:\SH3\GWX                                   (env SH3_GWX)
    OneAlex      E:\SH3\OneAlex Extended 1.5.2                (env SH3_ONEALEX)
    Steam        E:\SteamLibrary\steamapps\common\Silent Hunter 3   (env SH3_GAME)
An absent folder is skipped (said so in the output).  The parsers are ours: FileManager's CIniFile (cp_data_ini.cpp,
built as in FileManager.dll with [Stability] IniParserFix from a communitypatches.ini next to the test exe) and the
community-patch loader's number parser (cp_data_hsie.cpp).  A required key that our parser does not find, finds with
another value than the file states, or cannot parse is a failure (a fallback to the caller's default) -- unless it
is a recorded finding (FINDINGS: reported, not failed).  Each file is parsed twice, with IniParserFix=1 (the default)
and =0 (our 1.4b-equivalent parser path); a difference is reported, as a hint whether 1.4b's FileManager would read
the file the same way.
The Steam install has none of the mods' data: its rows are reported as "absent in vanilla data" (the features then
degrade as INVENTORY.md / PLAN.md R5 describe), never failed; its files must still parse.
Teeth: the same checks run on a deliberately damaged copy of one GWX file in the build folder (a required string
removed, a menu item's ItemID garbled, a hsie.ini value made malformed) and must fail there.
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import thistree  # noqa: E402,F401
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
SRC = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
FM = os.path.join(SRC, 'FileManager')
CP = os.path.join(SRC, 'CommunityPatches')
INSTALLS = [
    ('GWX', os.environ.get('SH3_GWX', r'E:\SH3\GWX'), r'dist\communitypatches.ini'),
    ('OneAlex', os.environ.get('SH3_ONEALEX', r'E:\SH3\OneAlex Extended 1.5.2'), r'dist\communitypatches_onealex.ini'),
    ('Steam', os.environ.get('SH3_GAME', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3'), None),
]
MODS = ('GWX', 'OneAlex')

# ---------------------------------------------------------------- what the features read
# menu strings (data\Menu\en_menu.txt [STRINGS]): the ids the community-patch code shows (literal ids in
# CommunityPatches\*.cpp and the id ranges INVENTORY.md gives for computed ones)
STRINGS = {
    'hsie.fog_warning': [4814, 4818],
    'hsie.helper.report (hydrophone, radar, periscopes, crash dive, snorkel, oxygen, reload)':
        [4815, 4816, 4817, 4819, 4820, 4821, 4822, 4823, 4824, 4826, 4827, 4830, 4831, 4832, 4833],
    'hsie.bdu_messages': list(range(4835, 4863)),
    'hsie.bdu_messages (FixBdUHullMessage fallback, BdUHullMessageId)': [4837, 4834],
    'hsie.wolfpack': list(range(4863, 4893)),
    'hsie.diesel_damage': [4893, 4894],
    'hsie.u_tanker / realistic_repair (crew page)': [584],
    'stiebler.change_patrol_grid': list(range(2919, 2926)) + [4193],
    'stiebler.surrender': [566],
    'stiebler.air_torpedo_fido / minimum_tc': [4995, 4996, 4997, 4998],
    'tycho.upgrade_none_string_id (UpgradeNoneStringId default)': [4100],
}
# documented absences (not findings): INVENTORY.md hsie.bdu_messages: "4834 does not exist in GWX en_menu.txt"
# (FixBdUHullMessage, on by default, falls back to 4837)
DOCUMENTED_MISSING = {4834: 'INVENTORY.md: 4834 does not exist in GWX en_menu.txt; FixBdUHullMessage=1 (default) '
                            'falls back to 4837'}

# menu items (data\Menu\menu_1024_768.ini): feature -> [(ItemID, required in GWX, required in OneAlex)]
ITEMS = {
    'stiebler.change_patrol_grid (button; Shift+M works without it)': [(0x3F290006, True, False)],
    'stiebler.surrender (radio operator report button)': [(0x3F290002, True, True)],
    'stiebler.weather_meter (the five zoom marks)': [(0x3F380000 + i, True, True) for i in range(6)],
    'gwx.stopwatch_activation (StopwatchActivationId default)': [(0x3F310005, True, True), (0x3FF00000, True, True)],
}
# commands (data\Cfg\Commands_en.cfg): name -> (MnID, required in GWX, required in OneAlex)
COMMANDS = {
    'Request_New_grid': (0x3F290006, True, False),
    'Report_nearest_radio_contact': (0x3F290002, True, True),
}
# speech substitutes (SH3Sound.act, our CPSound.cpp: BaseFolder + name + ".ogg", no voice sub-folder)
SPEECH = {
    'stiebler.smoke_on_horizon_speech (SmokeOnHorizon)': 'WaO_K_SmokeHorizon',
    'stiebler.fido_incoming_torpedo_speech (AirTorpedoFido)': 'SoM_K_IncomingTorpedo',
}
# hsie.ini ValN -> communitypatches.ini key (INVENTORY.md hsie.act_ini_loader)
HSIE_VALS = {
    1: 'HSie.RepairFactor', 2: 'HSie.NightVisionFactor', 3: 'HSie.DudImpactPre1940', 4: 'HSie.DudImpactPre1942',
    5: 'HSie.DudImpactLate', 6: 'HSie.DudMagneticPre1940', 7: 'HSie.DudMagneticPre1942', 8: 'HSie.DudMagneticLate',
    9: 'HSie.DieselPdso', 10: 'HSie.DieselPThreshold', 11: 'HSie.DieselFactor0', 12: 'HSie.DieselFactor1',
    13: 'HSie.DieselFactor2', 14: 'HSie.DieselExponent0', 15: 'HSie.DieselExponent1', 16: 'HSie.DieselExponent2',
    17: 'HSie.CollisionDamageFactor', 18: 'HSie.PeriscopeBlurKnots', 19: 'HSie.PeriscopeLowerKnots',
    20: 'HSie.SnorkelSlowWind', 21: 'HSie.SnorkelStopWind', 22: 'HSie.BadWeatherMaxFogPeriods',
    23: 'HSie.BadWeatherMaxStormPeriods', 24: 'HSie.InternalReloadMinDepth',
}
WOLF_PARK = (-10000000.0, 7000000.0)     # CPWolfpack.cpp kParkX / kParkZ: the marker units' position

# Recorded findings: (install, check id) -> text.  Reported, not failed (the user decides).
FINDINGS = {
    ('OneAlex', 'speech:WaO_K_SmokeHorizon'):
        'OneAlex ships data\\Sound\\Speech\\WaO_K_Smoke_Horizon.ogg (with "_"), but SH3Sound asks for '
        'WaO_K_SmokeHorizon: with SmokeOnHorizon=1 (dist/communitypatches_onealex.ini) the "Ship spotted" line is '
        'replaced by a file that does not exist. OneAlex\'s own SH3Sound.act (identical to GWX\'s, md5 62bd0103...) '
        'has the same name, so 1.4b + OneAlex\'s DLLs miss it as well: a OneAlex data issue (USER decided '
        '2026-12-16, TEST_DECISIONS.md item 6: out of scope, documented in STATUS.md only)',
}


# ---------------------------------------------------------------- build
def flags_of(proj, extra_defines=()):
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    return cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + \
        ['/D' + d for d in cfg.get('defines', []) + list(extra_defines)]


def toolchain(use_vs):
    if use_vs:
        import vs2022
        t = vs2022.tools()
        return {'cl': vs2022.cl(), 'link': vs2022.link(), 'env': t['env'], 'fix': vs2022.fix_flags,
                'cflags': vs2022.compile_flags(), 'vs': vs2022}
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    return {'cl': os.path.join(VC, 'bin', 'cl.exe'), 'link': os.path.join(VC, 'bin', 'link.exe'), 'env': env,
            'fix': lambda f: f, 'cflags': [], 'vs': None}


def run(tc, cmd, cwd):
    return subprocess.run(cmd, cwd=cwd, env=tc['env'], capture_output=True, text=True)


def build(use_vs, out):
    tc = toolchain(use_vs)
    os.makedirs(out, exist_ok=True)
    extra = []
    if use_vs:      # VC7.1's float-to-integer casts, /MT as the tests (as run_tests.py --vs2022)
        ftol = os.path.join(out, 'ftol_compat.obj')
        r = run(tc, [tc['cl'], '/nologo', '/c', '/O2', '/MT'] + tc['cflags'] +
                ['/Fo' + ftol, tc['vs'].vs_toolset.FTOL_COMPAT], out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        extra = [ftol]
    # cp_data_ini.exe: IniFile.cpp + CfgCrypt.cpp as in FileManager.dll (STAB_ENABLED), Stability.cpp as the exe's
    fmf = tc['fix'](flags_of(FM, ['STAB_ENABLED']))
    objs = []
    for src, more in (('IniFile.cpp', []), ('CfgCrypt.cpp', []), (r'..\Stability\Stability.cpp', ['/DSTAB_EXE'])):
        obj = os.path.join(out, 'fm_' + os.path.splitext(os.path.basename(src))[0] + '.obj')
        r = run(tc, [tc['cl']] + fmf + more + ['/c', '/Fo' + obj, '.\\' + src], FM)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        objs.append(obj)
    obj = os.path.join(out, 'cp_data_ini.obj')
    r = run(tc, [tc['cl'], '/nologo', '/c', '/O2', '/MT', '/W3'] + tc['cflags'] +
            ['/Fo' + obj, os.path.join(HERE, 'cp_data_ini.cpp')], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    objs.append(obj)
    exe_ini = os.path.join(out, 'cp_data_ini.exe')
    link = [tc['link'], '/nologo', '/OUT:' + exe_ini] + objs + extra + ['user32.lib', 'kernel32.lib',
                                                                          '/ALTERNATENAME:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fake_EngAlloc',
                                                                          '/ALTERNATENAME:__imp_?EngFree@@YAXPAX@Z=_fake_EngFree']
    r = run(tc, link, out)
    if r.returncode:
        syms = sorted(set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', r.stdout)) |
                      set(re.findall(r'unresolved external symbol (\S+) ', r.stdout)))
        alt = ['/ALTERNATENAME:%s=%s' % (s, '_fake_unused' if s.startswith('__imp_') else '_fake_unused_fn')
               for s in syms]
        r = run(tc, link + alt, out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
    # cp_data_hsie.exe: the community-patch loader (CommunityPatches.cpp)
    exe_hsie = os.path.join(out, 'cp_data_hsie.exe')
    cpf = tc['fix'](flags_of(CP, ['CP_ENABLED']))
    r = run(tc, [tc['cl']] + cpf + ['/Fo' + out + '\\', '/Fe' + exe_hsie, os.path.join(HERE, 'cp_data_hsie.cpp'),
                                    os.path.join(CP, 'CommunityPatches.cpp')] + extra + ['kernel32.lib'], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    return exe_ini, exe_hsie


# ---------------------------------------------------------------- raw scans (locating sections; the values come
# from our parser)
def sections_where(path, key, pred):
    """[(section, raw value)] of the sections in which `key=` has a value satisfying pred (raw text scan)."""
    out, sec = [], None
    with open(path, encoding='latin-1') as f:
        for line in f:
            line = line.strip()
            m = re.match(r'^\[([^\]]*)\]', line)
            if m:
                sec = m.group(1)
                continue
            if sec is not None and line.lower().startswith(key.lower() + '='):
                v = line.split('=', 1)[1]
                if pred(v):
                    out.append((sec, v))
    return out


def lead_hex(v):
    m = re.match(r'^\s*(0x[0-9a-fA-F]+|\d+)', v)
    return int(m.group(1), 0) if m else None


class Query:
    def __init__(self, exe, workdir, fix):
        self.exe, self.dir, self.fix = exe, workdir, fix
        self.lines = []

    def run(self):
        with open(os.path.join(self.dir, 'communitypatches.ini'), 'w', newline='\r\n') as f:
            f.write('[Stability]\nEnabled=1\nIniParserFix=%d\n' % self.fix)
        qf = os.path.join(self.dir, 'queries_%d.txt' % self.fix)
        with open(qf, 'w', encoding='latin-1', newline='\n') as f:
            f.write('\n'.join(self.lines) + '\n')
        r = subprocess.run([self.exe, qf], capture_output=True, text=True, cwd=self.dir, errors='replace')
        if r.returncode:
            raise SystemExit('cp_data_ini failed: %s' % r.stderr)
        res = {}
        for line in r.stdout.splitlines():
            p = line.split('\t')
            if p[0] == 'F':
                res[('F', p[1])] = p[2] == '1'
            elif len(p) >= 5:
                res[(p[0], p[1], p[2])] = (p[3] == '1', p[4])
        return res


def check_install(name, root, exe_ini, exe_hsie, work, report, profile=None):
    """Runs every check on one install; report(kind, check id, text) with kind fail / finding / absent / ok / note."""
    mod = name in MODS or name.startswith('teeth')
    data = os.path.join(root, 'data')
    menu_txt = os.path.join(data, 'Menu', 'en_menu.txt')
    menu_ini = os.path.join(data, 'Menu', 'menu_1024_768.ini')
    cmds = os.path.join(data, 'Cfg', 'Commands_en.cfg')
    scr = os.path.join(data, 'Campaigns', 'Campaign', 'Campaign_SCR.mis')
    results = {}
    for fix in (1, 0):
        q = Query(exe_ini, work, fix)
        plan = []
        if os.path.exists(menu_txt):
            q.lines.append('F\t' + menu_txt)
            q.lines.append('I\tSTRINGS\tMaxStrings')
            for ids in STRINGS.values():
                for i in ids:
                    q.lines.append('S\tSTRINGS\t%d' % i)
        items = {}
        if os.path.exists(menu_ini):
            q.lines.append('F\t' + menu_ini)
            for feat, lst in ITEMS.items():
                for iid, _, _ in lst:
                    secs = sections_where(menu_ini, 'ItemID', lambda v, iid=iid: lead_hex(v) == iid)
                    items[iid] = secs
                    for sec, _ in secs:
                        for k in ('ItemID', 'ParentID', 'Type', 'Text'):
                            q.lines.append('S\t%s\t%s' % (sec, k))
        cmd_secs = {}
        if os.path.exists(cmds):
            q.lines.append('F\t' + cmds)
            for cname in COMMANDS:
                secs = sections_where(cmds, 'Name', lambda v, c=cname: v.split(';')[0].strip() == c)
                cmd_secs[cname] = secs
                for sec, _ in secs:
                    q.lines.append('S\t%s\tName' % sec)
                    q.lines.append('S\t%s\tMnID' % sec)
        wolves = []
        if os.path.exists(scr):
            q.lines.append('F\t' + scr)
            wolves = sections_where(scr, 'Long', lambda v: v.strip().startswith('-10000000'))
            for sec, _ in wolves:
                q.lines += ['S\t%s\tName' % sec, 'G\t%s\tLong' % sec, 'G\t%s\tLat' % sec]
        res = q.run()
        results[fix] = (res, items, cmd_secs, wolves)

    res, items, cmd_secs, wolves = results[1]
    # files open
    for path in (menu_txt, menu_ini, cmds, scr):
        cid = 'file:' + os.path.relpath(path, root)
        if not os.path.exists(path):
            report('fail' if mod else 'absent', cid, 'missing')
        elif not res.get(('F', path)):
            report('fail', cid, 'our CIniFile cannot open / parse it')
        else:
            report('ok', cid, 'parsed')
    # 1. menu strings
    if os.path.exists(menu_txt):
        ok, mx = res.get(('I', 'STRINGS', 'MaxStrings'), (False, '0'))
        mx = int(mx) if ok else 0
        if not ok:
            report('fail', 'strings:MaxStrings', 'no MaxStrings (every string falls back to 0)')
        raw = {}
        for line in open(menu_txt, encoding='latin-1'):
            m = re.match(r'^\s*(\d+)\s*=(.*)$', line.rstrip('\r\n'))
            if m:
                raw[int(m.group(1))] = m.group(2)
        for feat, ids in STRINGS.items():
            missing = []
            for i in ids:
                found, val = res.get(('S', 'STRINGS', str(i)), (False, ''))
                if i in raw and not found:
                    report('fail', 'strings:%d' % i, 'in the file (%r) but not found by our parser' % raw[i][:40])
                elif found and i >= mx:
                    report('fail', 'strings:%d' % i, 'beyond MaxStrings %d: GetString returns 0' % mx)
                elif not found or not val.strip():
                    missing.append(i)
            for i in missing:
                if i in DOCUMENTED_MISSING and mod:
                    report('note', 'strings:%d' % i, 'missing (documented: %s)' % DOCUMENTED_MISSING[i])
                elif not mod or i in DOCUMENTED_MISSING:
                    pass
                else:
                    report(FIND if (name, 'strings:%d' % i) in FINDINGS else 'fail', 'strings:%d' % i,
                           'missing or empty, needed by %s' % feat)
            if not mod and missing:
                report('absent', 'strings:' + feat, '%d of %d ids absent in vanilla data (the feature degrades: '
                       'PLAN.md R5)' % (len(missing), len(ids)))
            elif not [i for i in missing if i not in DOCUMENTED_MISSING]:
                report('ok', 'strings:' + feat, '%d ids present' % len(ids))
    # 2. menu items
    if os.path.exists(menu_ini):
        for feat, lst in ITEMS.items():
            for iid, req_gwx, req_oa in lst:
                cid = 'item:0x%08X' % iid
                req = (name == 'GWX' or name.startswith('teeth')) and req_gwx or name == 'OneAlex' and req_oa
                secs = items.get(iid, [])
                if not secs:
                    report('fail' if req else 'absent' if not mod else 'note', cid,
                           'no menu item with this ItemID (%s)' % feat)
                    continue
                for sec, rawv in secs:
                    found, v = res.get(('S', sec, 'ItemID'), (False, ''))
                    if not found or lead_hex(v) != iid:
                        report('fail', cid, '[%s] ItemID: our parser gives %r (file: %r)' % (sec, v, rawv))
                    else:
                        report('ok', cid, '[%s] %s' % (sec, feat))
    # 3. commands
    if os.path.exists(cmds):
        for cname, (mnid, req_gwx, req_oa) in COMMANDS.items():
            cid = 'command:' + cname
            req = (name == 'GWX' or name.startswith('teeth')) and req_gwx or name == 'OneAlex' and req_oa
            secs = cmd_secs.get(cname, [])
            if not secs:
                report('fail' if req else 'absent' if not mod else 'note', cid, 'not in Commands_en.cfg')
                continue
            for sec, _ in secs:
                fn, nm = res.get(('S', sec, 'Name'), (False, ''))
                fm, mn = res.get(('S', sec, 'MnID'), (False, ''))
                if not fn or nm.split(';')[0].strip() != cname:
                    report('fail', cid, '[%s] Name: our parser gives %r' % (sec, nm))
                elif not fm or lead_hex(mn) != mnid:
                    report('fail' if req else 'note', cid, '[%s] MnID: our parser gives %r, the feature needs 0x%08X' %
                           (sec, mn, mnid))
                else:
                    report('ok', cid, '[%s] MnID 0x%08X' % (sec, mnid))
    # 4. the wolfpack's parked units (hsie.wolfpack: at most 12 marker units at the parking position)
    if os.path.exists(scr):
        parked = []
        for sec, _ in wolves:
            fl, x = res.get(('G', sec, 'Long'), (False, '0'))
            fz, z = res.get(('G', sec, 'Lat'), (False, '0'))
            if fl and fz and float(x) == WOLF_PARK[0] and float(z) == WOLF_PARK[1]:
                parked.append(res.get(('S', sec, 'Name'), (False, ''))[1])
            elif fl:
                report('fail', 'mis:wolf', '[%s] Long/Lat read as %s / %s, not the parking position' % (sec, x, z))
        if mod and not parked:
            report('fail', 'mis:wolf', 'no unit at the parking position (-1e7, 7e6): WolfpackMod finds no pack')
        elif parked:
            report('ok' if len(parked) <= 12 else 'note', 'mis:wolf', '%d parked units (%s..%s)%s' % (
                len(parked), parked[0], parked[-1], '' if len(parked) <= 12 else ': only the first 12 are used'))
        else:
            report('absent', 'mis:wolf', 'no parked units in vanilla data')
    # 5. speech substitutes
    for feat, nm in SPEECH.items():
        cid = 'speech:' + nm
        p = os.path.join(data, 'Sound', 'Speech', nm + '.ogg')
        if os.path.exists(p):
            report('ok', cid, 'present')
        elif mod:
            report(FIND if (name, cid) in FINDINGS else 'fail', cid, 'data\\Sound\\Speech\\%s.ogg missing (%s)' %
                   (nm, feat))
        else:
            report('absent', cid, 'not in vanilla data')
    # 6. hsie.ini
    hs = os.path.join(root, 'hsie.ini')
    if os.path.exists(hs):
        prof = os.path.join(ROOT, profile) if profile else '-'
        r = subprocess.run([exe_hsie, hs, prof], capture_output=True, text=True, cwd=work)
        vals, opts = {}, {}
        for line in r.stdout.splitlines():
            p = line.split('\t')
            if p[0].startswith('Val') and len(p) == 4:
                vals[int(p[0][3:])] = (p[1] == '1', p[2] == '1', float(p[3]))
            m = re.match(r'^(\w+\.\w+)=(.*)$', line)
            if m:
                opts[m.group(1)] = float(m.group(2))
        for n, key in HSIE_VALS.items():
            cid = 'hsie.ini:Val%d' % n
            present, parsed, v = vals.get(n, (False, False, 0.0))
            if not present:
                report('fail', cid, 'missing (hsie.act would keep the exe default)')
            elif not parsed:
                report('fail', cid, 'not a number for the community-patch parser')
            elif key not in opts:
                report('fail', cid, '%s not an option' % key)
            elif abs(opts[key] - v) > 1e-6 * max(1.0, abs(v)):
                report(FIND if (name, cid) in FINDINGS else 'fail', cid, '%s = %g in %s, hsie.ini has %g' % (
                    key, opts[key], profile or 'the GWX defaults', v))
            else:
                report('ok', cid, '%s = %g' % (key, v))
    elif mod:
        report('fail', 'hsie.ini', 'missing')
    # the 1.4b-equivalent parser path (IniParserFix=0)
    res0 = results[0][0]
    diffs = [k for k in res if k[0] != 'F' and res0.get(k) != res[k]]
    if diffs:
        report('note', 'parser', '%d values differ with IniParserFix=0 (our 1.4b path), e.g. %s: %r vs %r' % (
            len(diffs), diffs[0], res[diffs[0]], res0.get(diffs[0])))
    else:
        report('ok', 'parser', 'IniParserFix=0 (our 1.4b path) reads every value the same')


FIND = 'finding'


def teeth(exe_ini, exe_hsie, work, gwx_root):
    """A damaged copy of GWX's en_menu.txt, menu ini item and hsie.ini (in the build folder, deleted afterwards):
    each damage must be reported as a failure."""
    t = os.path.join(work, 'teeth_install')
    shutil.rmtree(t, ignore_errors=True)
    for sub in (('data', 'Menu'), ('data', 'Cfg'), ('data', 'Campaigns', 'Campaign'), ('data', 'Sound', 'Speech')):
        os.makedirs(os.path.join(t, *sub), exist_ok=True)
    src_menu = open(os.path.join(gwx_root, 'data', 'Menu', 'en_menu.txt'), encoding='latin-1').read()
    src_menu = re.sub(r'(?m)^4997=.*$', '4997X', src_menu)                         # a required string removed
    open(os.path.join(t, 'data', 'Menu', 'en_menu.txt'), 'w', encoding='latin-1', newline='').write(src_menu)
    with open(os.path.join(t, 'data', 'Menu', 'menu_1024_768.ini'), 'w', newline='\r\n') as f:
        f.write('[G1 I1]\nItemID=0x3F29000G\n')                                     # 0x3F290006 garbled
    with open(os.path.join(t, 'hsie.ini'), 'w', newline='\r\n') as f:
        f.write('[sh3_exe_patches]\n' + ''.join('Val%d=%s\n' % (n, '6O.0' if n == 1 else '1.0') for n in range(1, 25)))
    for n in ('Commands_en.cfg',):
        open(os.path.join(t, 'data', 'Cfg', n), 'w').write('[Cmd1]\nName=Request_New_grid\nMnID=0x3F290007\n')
    open(os.path.join(t, 'data', 'Campaigns', 'Campaign', 'Campaign_SCR.mis'), 'w').write(
        '[Unit 1]\nName=Wolf1\nLong=-10000000.5\nLat=7000000.0\n')
    got = []
    check_install('teeth', t, exe_ini, exe_hsie, work, lambda k, c, x: got.append((k, c)))
    shutil.rmtree(t, ignore_errors=True)
    want = ['strings:4997', 'item:0x3F290006', 'hsie.ini:Val1', 'command:Request_New_grid', 'mis:wolf',
            'speech:WaO_K_SmokeHorizon']
    caught = [w for w in want if ('fail', w) in got]
    return caught, want


def main(argv=()):
    use_vs = '--vs2022' in argv
    out = os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022') if use_vs else '', 'cp_data')
    exe_ini, exe_hsie = build(use_vs, out)
    counts, rows = {}, []
    fails = 0
    any_install = False
    for name, root, profile in INSTALLS:
        if not os.path.isdir(os.path.join(root, 'data')):
            print('SKIP %s: %s not found' % (name, root))
            continue
        any_install = True
        print('== %s (%s)' % (name, root))

        def report(kind, cid, text, name=name):
            nonlocal fails
            counts[kind] = counts.get(kind, 0) + 1
            if kind == 'finding':
                text += ' -- ' + FINDINGS[(name, cid)]
            if kind != 'ok' or '-v' in argv:
                print('  %s %s: %s' % (kind.upper() if kind in ('fail', 'finding') else kind, cid, text))
            fails += kind == 'fail'
            rows.append((name, kind, cid))
        check_install(name, root, exe_ini, exe_hsie, out, report, profile)
    teeth_ok = True
    gwx = INSTALLS[0][1]
    if os.path.isdir(os.path.join(gwx, 'data')):
        caught, want = teeth(exe_ini, exe_hsie, out, gwx)
        teeth_ok = len(caught) == len(want)
        print('teeth: %d of %d damages detected%s' % (len(caught), len(want),
                                                       '' if teeth_ok else ' (missed: %s)' % sorted(set(want) - set(caught))))
    else:
        print('teeth: skipped (no GWX install)')
    print('cp_data: %s' % ', '.join('%s %d' % kv for kv in sorted(counts.items())) if any_install else
          'cp_data: no install found, nothing checked')
    return 1 if fails or not teeth_ok else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
