r"""Native tests of three category B switches whose code reads a file (round 2 slice fix_b, TEST_PLAN T7):
the real game TU linked into a test program with a made-up file, as src\tests\formats does (its build_and_run:
the TUs compiled with their project flags, every other engine / game symbol a stand-in), but with STAB_ENABLED
(and STAB_EXE for sh3.exe's TUs) so that the fixes are compiled in.  The test supplies StabEnabledRead /
StabSwitchRead (sh3.exe's Stability.cpp) from the environment and runs itself once per setting.

  fixb_termaps  FixMapZoomSort (SIM-226): CTerrainMaps::LoadConfig (game\TerrainMaps.cpp) on a made-up TerMaps.cfg
  fixb_radio    FixRadioFileLastLine (MIS-21): CRadioMessageList::Load (Mission\CampaignRadioMessages.cpp) on a
                made-up radio message file whose last line ends with a newline
  fixb_mpgen    FixMpGeneratorScriptedLayer (MIS-17): CMissionGenerator::Generate (Mission\MissionGenerator.cpp)
                loading made-up campaign layers through SimData's real CMission::Deserialize; stopped by the first
                random number after the layer loop
  fixb_zones    FixZonesForceMultiplier (A3-COL-02): CZonesPropsData::CZonesPropsData (SH3Collisions\SH3ZonesProps.cpp)
                on a made-up Data\Zones.cfg with the <cargo>ForceMultiplyer keys

The switch off is checked against 1.4b's code as the original binary has it (each test names the instructions); the
switch on against docs/stability/GAMEPLAY_FIXES.md.

Usage: python run_native_fixb.py [--vs2022] [name ...]
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'formats'))
import run_tests as R  # noqa: E402  (formats: build_and_run, ENG, the stand-ins)

SIMDATA = ['SimData\\' + t for t in ('SimData.cpp', 'Mission.cpp', 'MissionObjects.cpp', 'Units.cpp', 'UnitNames.cpp',
                                     'Sides.cpp', 'Platforms.cpp', 'RandomUnits.cpp', 'Equipment.cpp',
                                     'OrdnanceUnit.cpp', 'UnitsRoster.cpp')]
INI = ['FileManager\\IniFile.cpp', 'FileManager\\CfgCrypt.cpp']
STANDINS = dict(R.ENG, **{
    '__imp_?Random32@@YAIXZ': '_fixb_pRandom32',
    '?Flush@CTerrainTiles@@QAEXXZ': '@fixb_ThisNop@8',      # (a __thiscall no-op: fastcall with edx unused)
    '__imp_??2@YAPAXIPBDH@Z': '_fixb_pNewFileLine',
})

PROGRAMS = {
    'fixb_termaps': (['game\\TerrainMaps.cpp'] + INI, 'test_fixb_termaps.cpp', dict(STANDINS),
                     ['game', '..\\..\\lib\\include']),
    'fixb_radio': (['Mission\\CampaignRadioMessages.cpp'], 'test_fixb_radio.cpp', dict(STANDINS),
                   ['Mission', 'MessageNet', 'Utils', 'game', 'menubase', 'Menu', '..\\..\\lib\\include']),
    'fixb_mpgen': (['Mission\\MissionGenerator.cpp'] + SIMDATA + INI +
                   ['MessageNet\\IDManager.cpp', 'MessageNet\\DefaultIDManager.cpp'],
                   'test_fixb_mpgen.cpp', dict(STANDINS, **{'__imp_?EngAlloc@@YAPAXIPBDH@Z': '_fixb_pMpgenAlloc'}),
                   ['Mission', 'SimData', 'MessageNet', 'Utils', 'game', 'menubase', 'Menu', '..\\..\\lib\\include']),
    'fixb_zones': (['SH3Collisions\\SH3ZonesProps.cpp'] + INI, 'test_fixb_zones.cpp', dict(STANDINS, **{
                       '__imp_??0sRuntimeInstance@@QAE@PAPAU0@@Z': '_fixb_pCtor1',
                       '__imp_??0sRefTarget@@QAE@PAPAUsRuntimeInstance@@@Z': '_fixb_pCtor1',
                       '?WriteLog@@YAXPBDZZ': '_fixb_Log'}),
                   ['SH3Collisions', 'Kernel', '..\\..\\lib\\include']),
}


def stab_build_json(orig):
    """find_build_json with the fixes compiled in: STAB_ENABLED everywhere, STAB_EXE for sh3.exe's TUs."""
    def find(cpp):
        proj_dir, cfg = orig(cpp)
        if os.path.basename(cpp).lower() in [os.path.basename(t).lower() for p in PROGRAMS.values() for t in p[0][:1]]:
            extra = ['STAB_ENABLED'] + (['STAB_EXE'] if cfg.get('image') == 'sh3exe' else [])
            cfg = dict(cfg, defines=list(cfg.get('defines', [])) + extra)
        return proj_dir, cfg
    return find


def force_multiple(run):
    """the link with /FORCE:MULTIPLE: sh3.exe's MissionGenerator.obj and SimData's TUs both define a few SimData
    inlines (CEarthCoords::IsType, NormalizeCoords: the same code); the first one is kept."""
    def r(cmd, cwd):
        if cmd and os.path.basename(cmd[0]).lower() == 'link.exe' and '/FORCE:MULTIPLE' not in cmd:
            cmd = cmd[:1] + ['/FORCE:MULTIPLE'] + cmd[1:]
        return run(cmd, cwd)
    return r


def main(argv):
    R.VS = '--vs2022' in argv
    R.S.find_build_json = stab_build_json(R.S.find_build_json)
    R.run = force_multiple(R.run)
    names = [a for a in argv if not a.startswith('--')] or list(PROGRAMS)
    out_root = os.path.join(HERE, '..', 'build', 'native_fixb', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022') if R.VS else 'vc71')
    bad = 0
    for n in names:
        bad += R.build_and_run(n, out_root, PROGRAMS[n], test_dir=HERE)
    print('%d of %d fixb native test program(s) failed' % (bad, len(names)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
