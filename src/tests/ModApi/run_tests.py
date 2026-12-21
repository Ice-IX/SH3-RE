r"""run_tests.py [--vs2022] [--x64]: the mod API host test (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP1-WP3).

The mod API exists only in the VS2022 sh3.exe (x86 and x64), so the VC7.1 run (no --vs2022) only says so and passes.
With --vs2022 (and --x64 for the x64 toolset, through vs2022.py) it:
  1. compiles the host (ModApi/ModHost.cpp, ModLoader.cpp, ModEvents.cpp) with test_host.cpp into test_host.exe;
     test_host raises every WP2 event through the game's own hook macros (ModHooks.h, SH3MOD_ENABLED) and checks
     that the macros evaluate no argument while no mod listens; it answers the WP3 queries from a fake game
     (sh3mod::Game(); in sh3.exe ModApi/ModGame.cpp reads the real one), which the sample mod runs at mission start;
  2. builds the sample mods from testmod.c: good and zeta (load), bad_api (declares API 9.0), fail_init (SH3Mod_Init
     fails), noinit (no export), disabled (named in [Mods] Disable), wrongarch (good's DLL with the other machine
     type), and notmod.dll (not named *.sh3mod.dll; its DllMain would leave a marker file);
  3. prepares a game folder with communitypatches.ini ([Mods] Order=zeta, Disable=disabled) and Scripts\luamod\mod.lua;
  4. runs test_host.exe on it and checks its result and SH3Mods.log (what was loaded, refused and why, the call
     order, shutdown in reverse order).
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import thistree  # noqa: E402,F401
import vs2022  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
MODAPI = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'ModApi')


def fail(msg):
    print('FAIL: ' + msg)
    sys.exit(1)


def run(cmd, cwd):
    r = vs2022.run(cmd, cwd)
    if r.returncode:
        print(r.stdout[-4000:] + r.stderr[-2000:])
        fail('command failed: ' + ' '.join(cmd[:3]))
    return r


def main():
    if '--vs2022' not in sys.argv:
        print('ModApi: the mod API is built only by VS2022 (MOD_API_DECISIONS.md question 2): nothing to test on VC7.1')
        return 0
    out = os.path.join(HERE, 'build', vs2022.build_name())
    if os.path.isdir(out):
        shutil.rmtree(out)
    obj = os.path.join(out, 'obj')
    game = os.path.join(out, 'game')
    os.makedirs(obj)
    os.makedirs(os.path.join(game, 'Scripts', 'luamod'))
    flags = ['/nologo', '/c', '/O2', '/MD', '/W3', '/EHsc', '/DSH3MOD_ENABLED', '/I' + MODAPI] + vs2022.compile_flags()

    # 1. the host test program
    objs = []
    for src in (os.path.join(HERE, 'test_host.cpp'), os.path.join(MODAPI, 'ModHost.cpp'),
                os.path.join(MODAPI, 'ModLoader.cpp'), os.path.join(MODAPI, 'ModEvents.cpp')):
        o = os.path.join(obj, os.path.splitext(os.path.basename(src))[0] + '.obj')
        run([vs2022.cl()] + flags + ['/Fo' + o, src], out)
        objs.append(o)
    objs.append(vs2022.ftol_obj(obj))
    exe = os.path.join(out, 'test_host.exe')
    run([vs2022.link(), '/nologo', '/OUT:' + exe] + objs, out)

    # 2. the sample mods
    mods = {
        'good': [], 'zeta': [], 'disabled': [],
        'bad_api': ['/DTM_API=0x00090000'],
        'fail_init': ['/DTM_FAIL_INIT'],
        'noinit': ['/DTM_NO_INIT'],
    }
    for name, extra in sorted(mods.items()):
        mobj = os.path.join(obj, name)
        os.makedirs(mobj)
        dll = os.path.join(game, name + '.sh3mod.dll')
        run([vs2022.cl(), '/nologo', '/LD', '/O2', '/MD', '/W3', '/I' + MODAPI, '/DTM_ID="%s"' % name] + extra
            + ['/Fo' + mobj + '\\', '/Fe' + dll, os.path.join(HERE, 'testmod.c'), '/link', '/NOIMPLIB',
               '/NOEXP'], out)
    nobj = os.path.join(obj, 'notmod')
    os.makedirs(nobj)
    run([vs2022.cl(), '/nologo', '/LD', '/O2', '/MD', '/Fo' + nobj + '\\', '/Fe' + os.path.join(game, 'notmod.dll'),
         os.path.join(HERE, 'notmod.c'), '/link', '/NOIMPLIB', '/NOEXP'], out)
    # wrongarch: good's DLL with the other machine type in its PE header
    data = bytearray(open(os.path.join(game, 'good.sh3mod.dll'), 'rb').read())
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    machine = struct.unpack_from('<H', data, pe + 4)[0]
    struct.pack_into('<H', data, pe + 4, 0x8664 if machine == 0x14c else 0x14c)
    open(os.path.join(game, 'wrongarch.sh3mod.dll'), 'wb').write(bytes(data))

    # 3. the game folder's settings
    with open(os.path.join(game, 'communitypatches.ini'), 'w') as f:
        f.write('[Mods]\nOrder=zeta\nDisable=disabled\n')
    open(os.path.join(game, 'Scripts', 'luamod', 'mod.lua'), 'w').write('-- a script mod\n')
    os.makedirs(os.path.join(game, 'good'))
    with open(os.path.join(game, 'good', 'settings.ini'), 'w') as f:
        f.write('[Main]\nColour=blue\n')

    # 4. run and check
    r = vs2022.run([exe, game + '\\'], out)
    print(r.stdout.strip())
    if r.returncode:
        fail('test_host.exe failed (exit %d)' % r.returncode)
    log_path = os.path.join(game, 'SH3Mods.log')
    if not os.path.exists(log_path):
        fail('no SH3Mods.log')
    log = open(log_path, encoding='utf-8', errors='replace').read().replace('\r\n', '\n')
    lines = log.split('\n')

    def index_of(text):
        for i, line in enumerate(lines):
            if text in line:
                return i
        fail('not in SH3Mods.log: %r\n--- log ---\n%s' % (text, log))

    expected = [
        "[host] 'bad_api' refused: needs API 9.0",
        "[host] 'fail_init' refused: SH3Mod_Init returned 5",
        "[host] 'noinit' not loaded: no SH3Mod_Init export",
        "[host] 'wrongarch' not loaded: built for",
        "[host] 'disabled' not loaded: [Mods] Disable",
        "[host] script mod 'luamod' found: not loaded",
        "[host] 2 mod(s) active",
        "[good] listens to SH3EV_FRAME",
        "[good] SH3Mod_Shutdown",
        "[zeta] shutdown event",
        # WP2: every event with its payload, in both mods
        "[good] sim step 0.50 size 8",
        "[good] logic step 91 19390903 1230",
        "[good] render layer 3 1920x1080",
        "[good] render layer 4 1920x1080",
        "[good] device reset size 4",
        "[good] mission start mode 7 mp 0",
        "[good] command 12 'Interior fore camera' 1 -2 3",
        "[good] command 99 '(null)' 0 0 0",
        "[good] mission end mode 0 mp 1",
        "[zeta] mission end mode 0 mp 1",
        "[good] frame 3 dt 1.000",
        # WP3: the queries (against test_host's fake game)
        "[good] q time 0 1939-09-03 12:30:05 ms 4500 tc 8",
        "[good] q unit 0 00010001 SSTypeVIIB unit0 type 100 side 2 flags 15 lon -5.00 leader 00000000",
        "[good] q unit 0 00010002 NKSClemson unit1 type 2 side 1 flags 21 lon -4.99 leader 00010002",
        "[good] q unit 0 00010003 NKSClemson unit2 type 2 side 1 flags 01 lon -4.98 leader 00010002",
        "[good] q units 3 player 00010001",
        "[good] q small struct -1",
        "[good] API error -1 in GetUnit",
        "[good] q no such unit -5",
        "[good] q contact 0 unit 00010003 kind 1 speed 12 age 30; next -5",
        "[good] q camera 0 1920x1080 y 15",
        "[good] q grid 0 AN45; outside -5",
        "[good] q profile C:\\SH3User\\data\\cfg\\Profile\\",
        "[good] q config 0 blue",
        "[good] q config missing -5 none",
        "[good] q config outside -1 -1",
    ]
    for text in expected:
        index_of(text)
    # load order: zeta (named in Order=) before good; calls follow the load order; shutdown in reverse
    if not index_of("[host] loaded 'zeta'") < index_of("[host] loaded 'good'"):
        fail('zeta did not load first')
    if not index_of('[zeta] frame 1') < index_of('[good] frame 1') < index_of('[zeta] frame 2'):
        fail('frame calls not in load order')
    if not index_of('[zeta] sim step') < index_of('[good] sim step') < index_of('[zeta] logic step'):
        fail('WP2 events not delivered in load order')
    if not index_of("[host] unloaded 'good'") < index_of("[host] unloaded 'zeta'"):
        fail('mods not unloaded in reverse order')
    if not index_of('[zeta] shutdown event') < index_of('[good] SH3Mod_Shutdown'):
        fail('SH3EV_SHUTDOWN not raised before SH3Mod_Shutdown')
    if '[fail_init] frame' in log or '[bad_api] frame' in log:
        fail('a refused mod still received events')
    if os.path.exists(os.path.join(game, 'notmod_loaded.txt')):
        fail('notmod.dll was loaded')
    print('ModApi: all checks passed (%s)' % vs2022.ARCH)
    return 0


if __name__ == '__main__':
    sys.exit(main())
