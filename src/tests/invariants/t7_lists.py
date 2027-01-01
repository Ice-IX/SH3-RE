r"""t7_lists.py [--write]: the T7 status lists of our additions (TEST_PLAN.md section 8): status/cp.tsv (the community
patches) and status/mod.tsv (the modernization).

Each list is UTF-8, LF, tab-separated, header id / status / where / note; status is one of differential, invariant,
test, reason, open.  Without arguments the lists are checked (run_all):
  cp.tsv  every key of dist/communitypatches.ini (id Section.Key, from inispec.py), every feature id of
          docs/community-patches/INVENTORY.md (hsie.*, stiebler.*, tycho.*, gwx.*) and every data file in DATA_FILES
          has a row; no row is stale;
  mod.tsv every feature in MOD_FEATURES has a row;
  both    the format, a known status, a non-empty note for reason and open, and every file named in `where` exists.
So a new ini key, a new INVENTORY feature or a new modernization feature without a row fails.
--write adds the missing rows (with the initial status below, else open) and keeps the rows already there.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TESTS = os.path.join(ROOT, 'src', 'tests')
sys.path.insert(0, os.path.join(TESTS, 'CommunityPatches'))
import inispec  # noqa: E402

STATUS = os.path.join(HERE, 'status')
HEADER = 'id\tstatus\twhere\tnote'
STATUSES = ('differential', 'invariant', 'test', 'reason', 'open')
INVENTORY = os.path.join(ROOT, 'docs', 'community-patches', 'INVENTORY.md')

CP = 'src/tests/CommunityPatches/'
FB = CP + 'run_ini_fallback.py'
DATA = CP + 'run_cp_data.py'
LAYOUT = 'src/tests/Modernization/run_layout.py'
MODCALC = 'src/tests/Modernization/test_mod_calc.cpp'

# the ini findings F1-F5 of run_ini_fallback.py, decided by the user on 2026-12-16 (docs/modernization/
# TEST_DECISIONS.md items 1-5) and now checked there: the note of those keys' rows (status test)
F1 = ('F1 (USER decided 2026-12-16, item 1): an invalid value ("zzz", "2", "00") keeps the default '
      '(StabSwitchValue, Stability/IniValue.h); checked')
INI_FINDINGS = [
    (r'Stability\..*', F1),
    (r'Debug\.(StateDump|StateDumpPause|FtolLog|LoadTimeLog|LateBindingCheck)', F1),
    (r'Debug\.MessageLog', F1 + '; F2 (item 2): SimData reads it with StabSwitchValue too ("on" turns SimDataIDs.log '
                          'on); checked'),
    (r'Debug\.(StateDumpSeconds|CommandLog)', 'F3 (USER decided 2026-12-16, item 3): a value that is not an unsigned '
                                             'integer ("1.5", "60abc") keeps the default (StabUIntValue); checked'),
    (r'Debug\.RandomLog', 'F3, F4 (USER decided 2026-12-16, items 3, 4): a non-integer value keeps the default, read as '
                          'unsigned 0..4294967295 on both toolchains (StabUIntValue); checked'),
    (r'Display\.(AntiAliasing|SunHaloBrightness)', 'F5 (USER decided 2026-12-16, item 5): out of range keeps the '
                                                  'default, as RESOLUTION.md now says; checked'),
]

# the module tests that use an ini key beyond the loader (the key name appears in them)
MODULE_TESTS = ['test_cp_core.cpp', 'test_cp_crew.cpp', 'test_cp_hsie_sensors.cpp', 'test_cp_interface.cpp',
                'test_cp_patrolgrid.cpp', 'test_cp_radio.cpp', 'test_cp_stiebler_sim.cpp', 'test_cp_stieblercmd.cpp',
                'test_cp_tycho.cpp']

# INVENTORY features: id -> (status, where, note)
T = 'test'
O = 'open'
R = 'reason'
FEATURES = {
    'hsie.realistic_repair': (T, CP + 'test_cp_crew.cpp', 'TestRepair'),
    'hsie.wo_range_inaccuracy': (O, CP + 'test_cp_loader.cpp', 'option parsed (loader); the range error itself has no test'),
    'hsie.wp_range_inaccuracy': (O, CP + 'test_cp_loader.cpp', 'option parsed (loader); the range error itself has no test'),
    'hsie.snorkelling': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestTables / TestRanges'),
    'hsie.periscopes': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestTables / TestRanges'),
    'hsie.periscope_vibration': (T, CP + 'test_cp_interface.cpp', 'TestNumbers'),
    'hsie.hydrophone': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestHydrophone'),
    'hsie.hydrophone_fix': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestHydrophone'),
    'hsie.fog_warning': (T, CP + 'test_cp_hsie_sensors.cpp', 'fog warning ranges'),
    'hsie.crashdive_blues': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestDive'),
    'hsie.external_torpedo_reload': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestReload'),
    'hsie.internal_torpedo_reload': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestReload'),
    'hsie.external_reload': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestReload'),
    'hsie.internal_reload': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestReload'),
    'hsie.move_1wo_to_bridge': (T, CP + 'test_cp_crew.cpp', 'TestMove1WO'),
    'hsie.oxygen_supply': (T, CP + 'test_cp_crew.cpp', 'TestOxygen'),
    'hsie.u_tanker': (T, CP + 'test_cp_crew.cpp', 'TestUTanker'),
    'hsie.bdu_messages': (T, CP + 'test_cp_radio.cpp', 'TestBdU; the en_menu.txt strings: run_cp_data.py'),
    'hsie.war_news': (T, CP + 'test_cp_interface.cpp', 'war news switch; strings 2919-2925: run_cp_data.py'),
    'hsie.radar_fix': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestRadar'),
    'hsie.wolfpack': (T, CP + 'test_cp_radio.cpp', 'TestWolfpackTables / TestWolfpackStep; Campaign_SCR.mis units: '
                      'run_cp_data.py'),
    'hsie.wolfpack_sensor': (O, CP + 'test_cp_radio.cpp', 'the WP_Visual sensor (AI_Sensors_WP.dat) is read by the '
                             'game, not tested'),
    'hsie.wolfpack_less_reports': (T, CP + 'test_cp_radio.cpp', 'TestWolfpackStep'),
    'hsie.torpedo_failure': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestDud'),
    'hsie.diesel_damage': (T, CP + 'test_cp_hsie_sensors.cpp', 'TestDiesel'),
    'hsie.night_vision': (T, CP + 'test_cp_interface.cpp', 'TestNightVisionInExe; core TestNightFactor'),
    'hsie.bad_weather': (T, CP + 'test_cp_interface.cpp', 'TestWeatherParams'),
    'hsie.weather_timer_random': (O, CP + 'test_cp_loader.cpp', 'option parsed (loader); the random timer has no test'),
    'hsie.battery_min_drain': (T, CP + 'test_cp_interface.cpp', 'TestNumbers'),
    'hsie.collision_damage': (T, CP + 'test_cp_interface.cpp', 'TestNumbers'),
    'hsie.pistol_switch_all_tubes': (O, CP + 'test_cp_loader.cpp', 'option parsed (loader); the switch has no test'),
    'hsie.version_string': (T, CP + 'test_cp_crew.cpp', 'TestVersion'),
    'hsie.large_address_aware': (R, '-', 'a PE header flag of the linked sh3.exe; no runtime code to test'),
    'hsie.act_ini_loader': (T, DATA, 'hsie.ini of GWX and OneAlex parsed (cp_data_hsie.cpp), values = the profiles'),
    'hsie.act': (T, DATA, 'replaced by the native plugin; hsie.ini read by run_cp_data.py'),
    'hsie.ini': (T, DATA, 'Val1..24 of GWX and OneAlex parsed without fallback'),
    'hsie.helper.day_number': (T, CP + 'test_cp_core.cpp', 'TestDayNumber'),
    'hsie.helper.dispatcher': (T, CP + 'test_cp_core.cpp', 'TestPerSecondGate / TestHourKey'),
    'hsie.helper.marker_units': (T, CP + 'test_cp_core.cpp', 'TestMarkers'),
    'hsie.helper.per_second_gate': (T, CP + 'test_cp_core.cpp', 'TestPerSecondGate'),
    'hsie.helper.pow': (T, CP + 'test_cp_core.cpp', 'TestProbability'),
    'hsie.helper.random': (T, CP + 'test_cp_core.cpp', 'TestRandom'),
    'hsie.helper.range_round': (T, CP + 'test_cp_core.cpp', 'TestRounding'),
    'hsie.helper.report': (T, CP + 'test_cp_radio.cpp', 'TestCategory'),
    'hsie.helper.savegame_store': (T, CP + 'test_cp_crew.cpp', 'crew record store (TestVersion, TestUTanker)'),
    'hsie.helper.sh3sim_base': (T, CP + 'test_cp_interface.cpp', 'TestInterface'),
    'hsie.helper.state_init': (T, CP + 'test_cp_core.cpp', 'TestReset'),
    'hsie.helper.telegraph_cap': (T, CP + 'test_cp_core.cpp', 'TestTelegraphCap'),
    'hsie.helper.weather_snapshot': (T, CP + 'test_cp_core.cpp', 'TestNightFactor / weather'),
    'stiebler.cam_ship': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestCam'),
    'stiebler.surrender': (T, CP + 'test_cp_stieblercmd.cpp', 'TestSurrenderRolls / TestSurrenderCrewTest'),
    'stiebler.surrender_option': (T, CP + 'test_cp_stieblercmd.cpp', 'TestSurrenderRolls; strings: run_cp_data.py'),
    'stiebler.smoke_on_horizon': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestSmoke'),
    'stiebler.smoke_on_horizon_speech': (R, DATA, 'USER decided 2026-12-16 (TEST_DECISIONS item 6, FA-3): OneAlex ships '
                                         'WaO_K_Smoke_Horizon.ogg, the game asks for WaO_K_SmokeHorizon, so the line is '
                                         'never spoken; a OneAlex bug that 1.4b with OneAlex has too: out of scope, '
                                         'documented only (STATUS.md)'),
    'stiebler.fido_incoming_torpedo_speech': (T, DATA, 'SoM_K_IncomingTorpedo.ogg present in GWX and OneAlex'),
    'stiebler.silent_running': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestSilentRunning'),
    'stiebler.shallow_water_asdic': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestAsdic'),
    'stiebler.reduce_ship_sighted': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestReduceShipSighted'),
    'stiebler.change_patrol_grid': (T, CP + 'test_cp_patrolgrid.cpp', 'TestArea / TestPick / TestRequest / TestReply; '
                                    'menu item and command: run_cp_data.py (OneAlex: Shift+M only)'),
    'stiebler.minimum_tc': (T, CP + 'test_cp_stieblercmd.cpp', 'TestMinimumTC'),
    'stiebler.bdu_message_improvement': (T, CP + 'test_cp_radio.cpp', 'TestBdU'),
    'stiebler.null_grid_fix': (T, CP + 'test_cp_patrolgrid.cpp', 'TestNullGrid'),
    'stiebler.weather_meter': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestWeatherMeter'),
    'stiebler.air_torpedo_fido': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestFido'),
    'stiebler.radar_on_turms': (T, CP + 'test_cp_stiebler_sim.cpp', 'TestRadarTurms'),
    'stiebler.ship_speed': (T, CP + 'test_cp_interface.cpp', 'ship speed switches'),
    'stiebler.ship_speed_wind': (T, CP + 'test_cp_interface.cpp', 'ShipSpeedWind'),
    'stiebler.envsim_weather': (T, CP + 'test_cp_interface.cpp', 'EnvSim weather'),
    'stiebler.helper.bdu_radio_message': (T, CP + 'test_cp_radio.cpp', 'TestBdU'),
    'stiebler.helper.game_hour_key': (T, CP + 'test_cp_core.cpp', 'TestHourKey'),
    'stiebler.helper.mission_reset': (T, CP + 'test_cp_loader.cpp', 'TestLiveStateCleared; core TestReset'),
    'stiebler.helper.per_second_dispatch': (T, CP + 'test_cp_core.cpp', 'TestPerSecondGate'),
    'stiebler.helper.show_ok_dialog': (O, '-', 'draws a game dialog: needs the live interface, no test'),
    'gwx.filemanager_userfolder': (T, CP + 'test_cp_loader.cpp', 'TestUserFolderName (also interface)'),
    'gwx.filemanager_newsection_fix': (T, CP + 'test_cp_interface.cpp', 'new-section switch; run_cp_data.py parses '
                                       'every file with IniParserFix 1 and 0'),
    'gwx.loading_map_path_y': (T, LAYOUT, 'routes of every media.cfg and LoadingPathDefault on screen at 26 sizes'),
    'gwx.screenshot_folder': (T, CP + 'test_cp_tycho.cpp', 'TestFolderCreation'),
    'gwx.sea_foam': (T, CP + 'test_cp_tycho.cpp', 'TestVanillaEqualsLiterals / TestShippedFile'),
    'gwx.stopwatch_activation': (T, CP + 'test_cp_loader.cpp', 'option parsed (loader)'),
    'tycho.mouse_sensitivity': (O, CP + 'test_cp_loader.cpp', 'option parsed (loader); the mouse scaling has no test'),
}
TYCHO_DEFAULT = (T, CP + 'test_cp_tycho.cpp', 'TestVanillaEqualsLiterals / TestShippedFile / TestPure')

# the data files the plugins read (or that the features need), id = the file
DATA_FILES = {
    'communitypatches.ini': (T, FB, 'every key missing / empty / invalid / out of range; F1-F5 decided 2026-12-16 '
                                    'and checked'),
    'communitypatches_onealex.ini': (T, CP + 'test_cp_loader.cpp', 'TestOneAlexProfile'),
    'communitypatches_nygm.ini': (T, CP + 'test_cp_loader.cpp', 'TestNygmProfile'),
    'hsie.ini': (T, DATA, 'GWX, OneAlex: Val1..24 without fallback, equal to the profiles'),
    r'data\Menu\en_menu.txt': (T, DATA, 'every string id the patches use, IniParserFix 1 and 0; 4834 missing as '
                               'documented; IniParserFix=0 keeps trailing blanks in 5 strings'),
    r'data\Menu\menu_1024_768.ini': (T, DATA, 'the patch items (0x3F29..., 0x3F38..., 0x3F31..., 0x3FF0...); layout: '
                                     'run_layout.py; OneAlex has no 0x3F290006 (note)'),
    r'data\Cfg\Commands_en.cfg': (T, DATA, 'Request_New_grid, Report_nearest_radio_contact (OneAlex: no '
                                  'Request_New_grid, note)'),
    r'data\Campaigns\Campaign\Campaign_SCR.mis': (T, DATA, 'the Wolfpack marker units parked at (-1e7, 7e6); OneAlex '
                                                  'has 36, 12 used (note)'),
    r'data\Sound\Speech\WaO_K_SmokeHorizon.ogg': (R, DATA, 'USER decided 2026-12-16 (TEST_DECISIONS item 6, FA-3): '
                                                  'missing in OneAlex (it ships WaO_K_Smoke_Horizon.ogg), 1.4b with '
                                                  'OneAlex\'s own DLLs misses it too: a OneAlex bug, out of scope, '
                                                  'documented only (STATUS.md)'),
    r'data\Sound\Speech\SoM_K_IncomingTorpedo.ogg': (T, DATA, 'present in GWX and OneAlex'),
    r'data\Library\AI_Sensors_WP.dat': (R, '-', 'read by the game\'s sim loader, not a plugin (hsie.wolfpack_sensor '
                                        'depends on it)'),
    r'data\Cfg\Contacts.cfg': (R, '-', 'read by the game; its size classes decide smoke on horizon (0x63f002)'),
    r'data\Cfg\Message_WA.cfg': (R, '-', 'read by the game; the speech lines of smoke on horizon'),
    r'data\...\Flotilla.cfg': (R, '-', 'read by the game; the patrol grid works on the loaded flotilla '
                               '(test_cp_patrolgrid fixtures)'),
    r'data\...\media.cfg': (T, LAYOUT, 'every [Loading] Path of Steam, GWX, OneAlex on screen at 26 sizes'),
}

# the modernization: feature -> (status, where, note)
MS = 'src/tests/Kernel/run_ms_tests.py'
MOD_FEATURES = {
    'Display.parse': (T, MODCALC, 'TestParse / TestShippedIni; fallbacks: ' + FB + ' (F5 decided, checked)'),
    'Display.Width/Height': (T, MODCALC, 'ResolveSize, limits 640x480..7680x4320'),
    'Display.WindowMode.Borderless': (O, '-', 'window creation and the display-mode switch need a desktop; no test'),
    'Display.WindowMode.Fullscreen': (O, '-', 'exclusive mode change needs a device; no test'),
    'Display.WindowMode.Windowed': (O, '-', 'window creation; no test'),
    'Display.RefreshRate': (O, '-', 'applied to the display mode; no test'),
    'UI scaling: Stretch': (T, LAYOUT, 'every shipped menu element on screen, Stretch factor Sw/Lw : Sh/Lh; '
                            'TestTransform'),
    'UI scaling: Fit': (T, LAYOUT, 'every shipped menu element on screen and in its aspect, centred; TestTransform'),
    'UI scaling: Native': (T, LAYOUT, 'identity at the layout size'),
    'UI scaling off = 1.4b': (T, LAYOUT, 'vanilla config and screen = layout: identity bit for bit, camera fields '
                              '1/w, 1/h, 0'),
    'UI mouse (ScreenToLayout)': (T, LAYOUT, 'round trip of every element corner; TestTransform'),
    'UI camera fields (UiCameraFields)': (T, MODCALC, 'TestTransform / TestCalibration'),
    'UILayoutSize': (T, LAYOUT, 'agrees with the menu file\'s page rectangles (Steam 1024x768, GWX and OneAlex '
                     '1920x1080)'),
    'LoadingLayoutSize / loading route': (T, LAYOUT, 'every media.cfg route on screen; TestLoadingRoute'),
    'EventCameraLayoutSize': (T, MODCALC, 'TestParse (Auto, sizes, clamps)'),
    'UIFilter': (O, '-', 'the sampler state of the scaled interface; needs a device'),
    'FOVMode HorPlus / calibrated views': (T, MODCALC, 'TestFullScreenViews (ComputeView, LayoutViewportRect, '
                                           'ViewAspect)'),
    'menu_<W>_<H>.ini selection': (O, '-', 'CGame::LoadMenus path choice (MOD_MENU_INI_PATH); no test'),
    'MSAA (AntiAliasing)': (T, MS, 'test_ms_query / test_ms_select (our Kernel.dll); F5: 1 and 17 keep the default '
                                   '(documented, checked by run_ini_fallback.py)'),
    'Sun halo (SunHaloBrightness)': (T, MODCALC, 'parse and clamp; the multiplier MOD_SUN_HALO is one line in '
                                     'SunHalo.cpp; F5: -1 keeps the default (documented, checked)'),
    'Float state (MXCSR, x87 PC)': (T, 're/tests/test_float_state.py', 'DoFrame resets MXCSR; test_float_restore.py'),
    'Ftol compatibility (VS2022)': (T, 're/tests/test_ftol_log.py', 'FtolLog; fallback: ' + FB),
    'VS2022 build (stage 3a)': (T, 're/tests/test_vs_projects.py', 'the projects; run_all --toolchain both'),
}


def ini_rows():
    found = set()
    for name in MODULE_TESTS:
        txt = open(os.path.join(TESTS, 'CommunityPatches', name), encoding='latin-1').read()
        for k in inispec.keys():
            if re.search(r'\b%s\b' % re.escape(k.name), txt):
                found.add((k.id, name))
    rows = {}
    for k in inispec.keys():
        where = [FB] + [CP + n for (i, n) in sorted(found) if i == k.id]
        note = next((t for p, t in INI_FINDINGS if re.match('^(%s)$' % p, k.id)), None)
        if note:
            rows[k.id] = (T, ', '.join(where), note)
        else:
            rows[k.id] = (T, ', '.join(where), 'missing / empty / invalid / out of range fall back as documented')
    return rows


def inventory_ids():
    ids = []
    for line in open(INVENTORY, encoding='utf-8'):
        if line.startswith('| ') or re.match(r'^#{2,5} ', line):
            head = line.split('|')[1] if line.startswith('| ') else line
            for m in re.finditer(r'\b((?:hsie|stiebler|tycho|gwx)\.[a-z0-9_]+(?:\.[a-z0-9_]+)?)', head):
                if m.group(1) not in ids:
                    ids.append(m.group(1))
    return ids


def required():
    cp = dict(ini_rows())
    for i in inventory_ids():
        cp[i] = FEATURES.get(i, TYCHO_DEFAULT if i.startswith('tycho.') else (O, '-', 'no test yet'))
    cp.update(DATA_FILES)
    return {'cp': cp, 'mod': dict(MOD_FEATURES)}


def read(path):
    rows, errors = {}, []
    if not os.path.exists(path):
        return rows, errors
    data = open(path, 'rb').read()
    if b'\r' in data:
        errors.append('CR line endings')
    lines = data.decode('utf-8').split('\n')
    if lines[0] != HEADER:
        errors.append('header is not "%s"' % HEADER.replace('\t', '<TAB>'))
    for n, line in enumerate(lines[1:], 2):
        if not line:
            continue
        f = line.split('\t')
        if len(f) != 4:
            errors.append('line %d: %d fields' % (n, len(f)))
            continue
        if f[0] in rows:
            errors.append('line %d: %s twice' % (n, f[0]))
        rows[f[0]] = tuple(f[1:])
    return rows, errors


def write(path, rows):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(HEADER + '\n')
        for i, (s, w, n) in rows.items():
            f.write('%s\t%s\t%s\t%s\n' % (i, s, w, n))


def check(name, rows, req, errors):
    bad = list(errors)
    for i in req:
        if i not in rows:
            bad.append('%s: no row (a new entry: add it, t7_lists.py --write)' % i)
    if name == 'cp':
        for i in rows:
            if i not in req:
                bad.append('%s: stale row (not an ini key, INVENTORY feature or data file)' % i)
    for i, (s, w, n) in rows.items():
        if s not in STATUSES:
            bad.append('%s: unknown status %r' % (i, s))
        if s in ('reason', 'open') and not n.strip():
            bad.append('%s: %s without a note' % (i, s))
        for p in w.split(', '):
            if p != '-' and not os.path.exists(os.path.join(ROOT, p)):
                bad.append('%s: where %s does not exist' % (i, p))
    return bad


def main(argv):
    req = required()
    failed = 0
    os.makedirs(STATUS, exist_ok=True)
    for name in ('cp', 'mod'):
        path = os.path.join(STATUS, name + '.tsv')
        rows, errors = read(path)
        if '--write' in argv:
            merged = dict(rows)
            for i, v in req[name].items():
                merged.setdefault(i, v)
            write(path, merged)
            rows, errors = read(path)
        bad = check(name, rows, req[name], errors)
        counts = {s: sum(1 for r in rows.values() if r[0] == s) for s in STATUSES}
        print('%s.tsv: %d entries; %s' % (name, len(rows), ', '.join('%s %d' % kv for kv in counts.items())))
        for b in bad:
            print('FAIL %s.tsv: %s' % (name, b))
        failed += bool(bad)
    # teeth: a list without one of the required ids, and a bad status, must fail
    cp = dict(req['cp'])
    gone = next(iter(cp))
    del cp[gone]
    t1 = check('cp', cp, req['cp'], [])
    t2 = check('mod', {'x': ('maybe', '-', 'n'), 'y': ('open', '-', ' ')}, {}, [])
    ok = any(gone in b for b in t1) and len(t2) == 2
    print('teeth: a missing row, a bad status and an open row without a note %s' % ('detected' if ok else 'NOT detected'))
    print('passed' if not failed and ok else 'FAILED')
    return 0 if not failed and ok else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
