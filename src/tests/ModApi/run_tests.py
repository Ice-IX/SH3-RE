r"""run_tests.py [--vs2022] [--x64]: the mod API host test (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP1-WP7).

The mod API exists only in the VS2022 sh3.exe (x86 and x64), so the VC7.1 run (no --vs2022) only says so and passes.
With --vs2022 (and --x64 for the x64 toolset, through vs2022.py) it:
  1. compiles the host (ModApi/ModHost.cpp, ModLoader.cpp, ModEvents.cpp) with test_host.cpp into test_host.exe;
     test_host raises every WP2 event through the game's own hook macros (ModHooks.h, SH3MOD_ENABLED) and checks
     that the macros evaluate no argument while no mod listens; it answers the WP3 queries from a fake game
     (sh3mod::Game(); in sh3.exe ModApi/ModGame.cpp reads the real one), which the sample mod runs at mission start;
     the WP4 actions reach the same fake game, which writes a "fake ..." line per call (what reached the game, in its
     own coordinates); test_host presses keys through the fake keyboard; WP5: test_host saves and loads through
     the save hooks in game\saves, against mods files this script writes with its own writer of the format;
  2. builds the sample mods from testmod.c: good and zeta (load), bad_api (declares API 9.0), fail_init (SH3Mod_Init
     fails), noinit (no export), disabled (named in [Mods] Disable), wrongarch (good's DLL with the other machine
     type), and notmod.dll (not named *.sh3mod.dll; its DllMain would leave a marker file);
  3. prepares a game folder with communitypatches.ini ([Mods] Order=zeta, Disable=disabled; [ModKeys] good.map=Shift+M),
     Scripts\luamod\mod.lua and the good mod's files;
  4. runs test_host.exe on it and checks its result and SH3Mods.log (what was loaded, refused and why, the call
     order, shutdown in reverse order).
"""
import os
import re
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import thistree  # noqa: E402,F401
import vs2022  # noqa: E402
sys.path.insert(0, HERE)
import hook_table  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
MODAPI = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'ModApi')
sys.path.insert(0, os.path.join(REPO, 'src', 'mods', 'samples'))
import build_samples  # noqa: E402


def fail(msg):
    print('FAIL: ' + msg)
    sys.exit(1)


def run(cmd, cwd):
    r = vs2022.run(cmd, cwd)
    if r.returncode:
        print(r.stdout[-4000:] + r.stderr[-2000:])
        fail('command failed: ' + ' '.join(cmd[:3]))
    return r


def mods_file(records, version=1, tunables=()):
    """A save's mods file (ModSave.cpp's format, written independently): records = [(id, version, flags, blocks)],
    tunables = [(name, value)]."""
    def text(t):
        return struct.pack('<H', len(t)) + t.encode('ascii')
    body = b'SH3MODS\0' + struct.pack('<II', version, len(records))
    for mod_id, mod_version, flags, blocks in records:
        body += text(mod_id) + struct.pack('<III', mod_version, flags, len(blocks))
        for key, data in blocks:
            body += text(key) + struct.pack('<I', len(data)) + data
    body += struct.pack('<I', len(tunables))
    for name, value in tunables:
        body += text(name) + struct.pack('<d', value)
    h = 2166136261
    for b in body:
        h = ((h ^ b) * 16777619) & 0xffffffff
    return body + struct.pack('<I', h)


def parse_mods_file(data):
    """([(id, version, flags, [(key, bytes)])], [(tunable, value)]) of a mods file, or a string saying what is wrong."""
    if data[:8] != b'SH3MODS\0' or len(data) < 20:
        return 'no magic'
    body, (h_file,) = data[:-4], struct.unpack('<I', data[-4:])
    h = 2166136261
    for b in body:
        h = ((h ^ b) * 16777619) & 0xffffffff
    if h != h_file:
        return 'checksum'
    version, count = struct.unpack_from('<II', body, 8)
    pos, out = 16, []
    for _ in range(count):
        n, = struct.unpack_from('<H', body, pos)
        mod_id = body[pos + 2:pos + 2 + n].decode('ascii')
        pos += 2 + n
        mod_version, flags, nblocks = struct.unpack_from('<III', body, pos)
        pos += 12
        blocks = []
        for _ in range(nblocks):
            n, = struct.unpack_from('<H', body, pos)
            key = body[pos + 2:pos + 2 + n].decode('ascii')
            pos += 2 + n
            size, = struct.unpack_from('<I', body, pos)
            blocks.append((key, body[pos + 4:pos + 4 + size]))
            pos += 4 + size
        out.append((mod_id, mod_version, flags, blocks))
    count, = struct.unpack_from('<I', body, pos)
    pos += 4
    tunables = []
    for _ in range(count):
        n, = struct.unpack_from('<H', body, pos)
        name = body[pos + 2:pos + 2 + n].decode('ascii')
        value, = struct.unpack_from('<d', body, pos + 2 + n)
        tunables.append((name, value))
        pos += 2 + n + 8
    if version != 1 or pos != len(body):
        return 'version %d, %d of %d bytes read' % (version, pos, len(body))
    return out, tunables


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
                os.path.join(MODAPI, 'ModLoader.cpp'), os.path.join(MODAPI, 'ModEvents.cpp'),
                os.path.join(MODAPI, 'ModActions.cpp'), os.path.join(MODAPI, 'ModSave.cpp'),
                os.path.join(MODAPI, 'ModConflicts.cpp'), os.path.join(MODAPI, 'ModTunables.cpp'),
                os.path.join(MODAPI, 'ModWeather.cpp'), os.path.join(MODAPI, 'ModUnits.cpp'),
                os.path.join(MODAPI, 'ModPresent.cpp'), os.path.join(MODAPI, 'ModRandom.cpp'),
                os.path.join(MODAPI, 'ModRounds.cpp'), os.path.join(MODAPI, 'ModCareer.cpp'),
                os.path.join(MODAPI, 'ModRadio.cpp'), os.path.join(MODAPI, 'ModTime.cpp'),
                os.path.join(MODAPI, 'ModMusic.cpp'), os.path.join(MODAPI, 'ModCamera.cpp'),
                os.path.join(MODAPI, 'ModSensor.cpp'), os.path.join(MODAPI, 'ModGuidance.cpp'),
                os.path.join(MODAPI, 'ModAirStrike.cpp'), os.path.join(MODAPI, 'ModUnitAI.cpp'),
                os.path.join(MODAPI, 'ModDamage.cpp'), os.path.join(MODAPI, 'ModCampaign.cpp'),
                os.path.join(MODAPI, 'ModCrew.cpp')):
        o = os.path.join(obj, os.path.splitext(os.path.basename(src))[0] + '.obj')
        run([vs2022.cl()] + flags + ['/Fo' + o, src], out)
        objs.append(o)
    objs.append(vs2022.ftol_obj(obj))
    exe = os.path.join(out, 'test_host.exe')
    run([vs2022.link(), '/nologo', '/OUT:' + exe] + objs, out)

    # 2. the sample mods
    mods = {
        'good': [], 'zeta': ['/DTM_SIM', '/DTM_API=0x00000063'], 'clash': ['/DTM_SIM'], 'disabled': [],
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
    # step 2 WP1: a stand-in game DLL with hooks, with the DLL route to the host and without any (the plain value)
    for name, extra in (('filterhook', ['/DSH3MOD_DLL']), ('filterhook_off', [])):
        fobj = os.path.join(obj, name)
        os.makedirs(fobj)
        run([vs2022.cl(), '/nologo', '/LD', '/O2', '/MD', '/W3', '/EHsc', '/I' + MODAPI] + extra
            + ['/Fo' + fobj + '\\', '/Fe' + os.path.join(game, name + '.dll'), os.path.join(HERE, 'filterhook.cpp'),
               '/link', '/NOIMPLIB', '/NOEXP'], out)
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
        f.write('[Mods]\nOrder=zeta\nDisable=disabled\n\n[ModKeys]\ngood.map=Shift+M\n\n'
                '[ModTunables]\nTest.Player=20 ; the player\nUnknown.Thing=1\nTest.Count=abc\n\n'
                '[Stiebler]\nFoggyStorms=1\n\n[Stability]\nSetOn=1\n')
    open(os.path.join(game, 'Scripts', 'luamod', 'mod.lua'), 'w').write('-- a script mod\n')
    os.makedirs(os.path.join(game, 'good'))
    with open(os.path.join(game, 'good', 'settings.ini'), 'w') as f:
        f.write('[Main]\nColour=blue\n')
    # a 0.01 s silent PCM file (the fake game only records the call)
    pcm = b'\0\0' * 441
    wav = (b'RIFF' + struct.pack('<I', 36 + len(pcm)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, 44100, 88200, 2, 16)
           + b'data' + struct.pack('<I', len(pcm)) + pcm)
    open(os.path.join(game, 'good', 'ping.wav'), 'wb').write(wav)

    # the saves folder (WP5): a stale s1 file the save replaces, the old s2 file a failed save must keep, a save of
    # another simulation mod set, a damaged file and one of a later format
    saves = os.path.join(game, 'saves')
    os.makedirs(saves)
    open(os.path.join(saves, 's1.sh3mods'), 'wb').write(b'stale')
    open(os.path.join(saves, 's2.sh3mods'), 'wb').write(b'old s2')
    open(os.path.join(saves, 'other.sh3mods'), 'wb').write(mods_file([
        ('ghost', 3, 1, []), ('zeta', 6, 1, []), ('good', 7, 0, [('state', b'old'), ('count', b'5')])], tunables=[('Test.Radius', 34000.0)]))
    open(os.path.join(saves, 'bad.sh3mods'), 'wb').write(mods_file([('zeta', 7, 1, [])])[:-6] + b'\0\0')
    open(os.path.join(saves, 'newer.sh3mods'), 'wb').write(mods_file([('zeta', 7, 1, [])], version=2))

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
        "[good] logic step 91 19400101 0001 replaying",     # a save's history, replayed while it loads
        "[good] logic step 91 19400101 0002",               # live again after the mission start (exact: below)
        "[good] asks for the scene's picture",            # 5C C2: asked in the HUD layer, read in each layer
        "[good] render layer 3 1920x1080; scene -3 0x0 uv 0.000 0.000 0.000 0.000 draw 0; 3d in 2d -3",
        "[good] render layer 4 1920x1080; scene -5 0x0 uv 0.000 0.000 0.000 0.000 draw 0",
        "[good] render layer 4 1920x1080",
        "[good] device reset size 4",
        # step 3: the 3D layers and the 3D drawing (the fake game logs what reached it)
        "[good] render layer 1 1600x900 size 28 underwater 1",
        "[good] render layer 2 1600x900 size 28 underwater 0",
        "[host] fake draw3d kind 1 layer 1 count 2 origin 1000 2 -500 last 10 5 0 image 0 flags 1 camera 1 fog 00808080 2 300",
        "[host] fake draw3d kind 2 layer 1 count 4 origin 1000 2 -500 last 0 0 10 image 1 flags 4 camera 1 fog 00808080 2 300",
        "[host] fake draw3d kind 3 layer 1 count 2 origin 1000 2 -500 last -1 -2 -3 image 0 flags 10 camera 1 fog 00808080 2 300",
        "[good] d3 lines 0 quads 0 sprites 0; odd -1 quad3 -1 flags -1 image -1 inf -1 size -1 none 0; 2d -3",
        "[host] fake draw3d kind 1 layer 2 count 2 origin 0 0 0 last 10 5 0 image 0 flags 0 camera 1 fog 00000000 0 0",
        "[good] d3 overlay lines 0",
        # 5C C1: the sky layer (mods built for 0.7 or later), the scene's camera and the reflection's; a star from good
        "[zeta] render layer 5 1280x720 size 28 reflection 0 radius 9000",
        "[host] fake draw3d kind 3 layer 5 count 1 origin 0 0 0 last 0 8550 0 image 0 flags 8 camera 1 fog 00000000 0 0",
        "[good] render layer 5 1280x720 size 28 reflection 0 radius 9000; star 0",
        "[host] fake sky end",
        "[zeta] render layer 5 1280x720 size 28 reflection 1 radius 9000",
        "[good] render layer 5 1280x720 size 28 reflection 1 radius 9000; star 0",
        "[host] sky layer to an 0.6 mod",
        "[zeta] f sensor available report 0 0",             # 5D D1: zeta's filters (test_host checks their answers)
        "[zeta] contact report site 3 fields 15 target 00010002 flags 3",
        "[zeta] contact report site 1 fields 3 target 00010002 flags 3",
        "[zeta] contact report site 3 fields 1 target 00000000 flags 0",
        "[zeta] f torpedo reload 0 0",                      # 5D D2 part 1
        "[zeta] torpedo hit kind 1 cause 2 round 0000002a owner 00010001 target 00010002 damage 0.25 0.75 cos 0.00 size 56",
        "[zeta] torpedo hit kind 2 cause 1 round 0000002a owner 00010001 target 00010002 damage 0.25 0.25 cos 0.50 size 56",
        "[zeta] listens to SH3EV_TORPEDO_HIT",
        "[zeta] f air strike 0 0",                          # 5D D3
        "[zeta] air strike source 3 base 00010002 target 00010001 squadron 1 planes 6 seeded 1 distance 5000 size 32",
        "[zeta] listens to SH3EV_AIRSTRIKE",
        "[zeta] f ai order speed 0 0",                      # 5E E2 part 3: one event per change, previous the host's
        "[zeta] ai state 1 unit 00010002 state 1 previous 0 target 00000000 group 0 order 0 size 28",
        "[zeta] ai state 2 unit 00010002 state 4 previous 1 target 00010001 group 1 order 3 size 28",
        "[zeta] listens to SH3EV_AI_STATE",
        "[zeta] f damage 0 0",                              # 5E E3 part 1
        "[zeta] damage unit 00010002 kind 1 hull 0.25 0.50 hit points 20 size 24",
        "[zeta] listens to SH3EV_DAMAGE",
        # 5C C4: the sky's visibility (zeta, three frames above the water): the arguments checked, E_STATE outside
        # SH3EV_RENDER; no answer, then the card busy (not measured again), then 100 of 400 pixels and a disc off the
        # screen; measured after the mods, again once answered
        "[zeta] render layer 1 1600x900 size 28 underwater 0; sky slot -1 radius -1 -1 bearing -1 elevation -1 (-1) "
        "state -3; sky 1 -5 -1.00 -5 -1.00",
        "[host] fake sky query camera 1 bearing 90 elevation 30 radius 1.0",
        "[host] fake sky query camera 1 bearing 180 elevation -10 radius 2.5",
        "[zeta] render layer 1 1600x900 size 28 underwater 0; sky 2 -5 -1.00 -5 -1.00",
        "[zeta] render layer 1 1600x900 size 28 underwater 0; sky 3 0 0.25 0 -1.00",
        # 5C C2: copied before the overlay; drawn in the frame's last layer (its part of the texture), then gone
        "[host] fake scene copy 1600x900",
        # 5C C3: shaders (zeta): the texts checked, the fake assembler's error, the card's refusal, a late one; the
        # constants kept (vs from c16: 2 registers, first 1.5; ps 1), the images at stages 0 and 3
        "[zeta] CreateShader: not a vs / ps text",
        "[zeta] CreateShader: vs_3_0 and ps_3_0 go together",
        "[zeta] CreateShader: the assembler: (3): error X5: bad",
        "[zeta] CreateShader: the card refused it",
        "[host] fake shaded layer 1 count 3 origin 1000 2 -500 last 0 10 0 images 1 0 0 1 flags 8 vs 2 ps 1 first 1.5",
        "[host] fake shaded layer 1 count 3 origin 1000 2 -500 last 0 10 0 images 1 0 0 1 flags 8 vs 0 ps 0 first -1.0",
        "[zeta] shaders none -1 kind -1 pair -1 ok 0 bad -1 card -6 late 0; constants c15 -1 c16 0 ps 0 stage -1 "
        "nan -1; draw small -1 odd -1 fog -1 image -1 ok 0 late 0; destroy 0 gone -5 again -5",
        "[zeta] CreateShader: refused, the mod has 64 shaders",
        "[zeta] shaders made 63 refused 1",
        "[good] render layer 2 1600x900 size 28 underwater 0; scene 0 1600x900 uv 0.000 0.121 0.781 1.000 draw 0",
        "[host] fake image 2 10 1060 1600 900 ffffffff uv 0.000 0.121 0.781 1.000",
        "[good] render layer 4 1920x1080; scene 0 1600x900 uv 0.000 0.121 0.781 1.000 draw 0",
        "[good] device lost size 4",
        "[zeta] device lost size 4",
        "[good] mission start mode 7 mp 0",
        "[good] command 12 'Interior fore camera' 1 -2 3",
        "[good] command 99 '(null)' 0 0 0",
        "[good] mission end mode 0 mp 1; player 0 data 0",     # R1: the mission is still there in the event
        "[zeta] mission end mode 0 mp 1",
        "[good] frame 14 dt 1.000",          # (after the five frames of the WP4 key test, filterhook.dll's one and 5B B3's five)
        # WP3: the queries (against test_host's fake game)
        "[good] q time 0 1939-09-03 12:30:05 ms 4500 tc 8",
        "[good] q unit 0 00010001 SSTypeVIIB unit0 type 200 side 2 flags 15 lon -5.00 leader 00000000",
        "[good] q unit 0 00010002 NKSClemson unit1 type 2 side 1 flags 21 lon -4.99 leader 00010002",
        "[good] q unit 0 00010003 NKSClemson unit2 type 2 side 1 flags 01 lon -4.98 leader 00010002",
        "[good] q units 3 player 00010001",
        "[good] q small struct -1",
        "[good] API error -1 in GetUnit",
        "[good] q no such unit -5",
        "[good] q contact 0 unit 00010003 kind 1 speed 12 age 30; next -5",
        "[good] q camera 0 1920x1080 y 15",
        "[good] q environment 0 light 0.125 sun -12 moon 30 phase 0.50 lit 1.00",
        "[good] q environment 0.2 land 0 provider 1 report 0 air 0.0 water 0.0 pressure 0",
        "[good] q environment 0.1 0 smaller -1",
        "[good] q grid 0 AN45; outside -5",
        "[good] q profile C:\\SH3User\\data\\cfg\\Profile\\",     # fixed-path-ok (test data)
        "[good] q config 0 blue",
        "[good] q config missing -5 none",
        "[good] q config outside -1 -1",
        # WP4: key bindings (zeta, loaded first, keeps Ctrl+F9; the user's [ModKeys] rebinds good's map)
        "[zeta] key pause = Ctrl+F9 (default)",
        "[zeta] bind pause 1",
        "[good] key toggle = Ctrl+F9 (default): stays with 'zeta'; rebind it in [ModKeys] good.toggle=",
        "[good] key map = Shift+M ([ModKeys])",
        "[good] API error -1 in BindKey",
        "[good] bind toggle 2 map 3 bad -1 twice -1",
        "[zeta] key pause binding 1 vk 78 mods 1",
        "[good] key map binding 3 vk 4d mods 2",
        # WP4: drawing in the 2D_HUD layer (1920x1080): the game's y is up from the bottom
        "[host] fake rect 10 1060 30 40 ff000080",
        "[host] fake line 0 1080 100 1030 00ff00ff",
        "[host] fake text 500 980 hello ffffffff font 7 align 1",
        "[good] image good/pic.tga: 64x32",
        "[good] image good/none.tga could not be loaded",
        "[host] fake image 1 5 1074 64 32 ffffffff",
        "[good] d image 1 same 1 none 0; bad font -1; bad image -1",
        "[good] d transparent 0",
        # WP4: the actions at mission start
        "[good] a command id 42; unknown 0",
        "[host] fake post 42 1 2 3",
        "[host] fake post 7 0 0 0",
        "[good] a post 0; refused -4; invalid -1",
        "[good] time compression cap 128",
        "[good] a cap 0; below 1 -1",
        "[host] fake cap 128",
        "[host] fake radio from - title Test text Hello BdU sound 1",
        "[good] a radio 0; empty -1",
        "[host] fake crew 5 Ship sighted",
        "[good] a crew 0; unmanned -5; bad station -1",
        "[good] a draw outside render -3; 3d -3",
        "[zeta] game option 2 = 60",
        "[host] fake volume 2 60",
        "[host] game option 2: 'good' sets 40 over 'zeta''s 60",
        "[host] fake volume 2 40",
        "[good] a option 0 now 40; out of range -1",
        "[host] fake volume 5 95",
        "[good] a hydrophone 0 now 95; out of range -1",
        "[good] a own log 0",
        "[host] fake sound ping.wav 0.50",
        "[good] a sound 0; missing -5; outside -1",
        "[good] a locked 0 unit 00010002 speed 9",
        "[good] a set weather -4; small -1",
        # step 3: zeta's weather provider through filterhook.dll (test_host CheckWeatherHooks); ENV_INIT from the DLL
        "[zeta] w init user 7 load 0 game 0 0 1 wind 5 date 19390903",
        "[zeta] w update 1 dt 0.50 step 1 game clouds 0",
        "[zeta] w set weather 0; bad waves -1",             # wave sets the sea can't take: E_INVALID
        "[zeta] w update 2 dt 0.50 step 1 game clouds 0",
        "[good] env init size 56 load 0 provider 1 clouds 2 date 19390903 lat 50.5",
        "[zeta] env init size 56 load 0 provider 1 clouds 2 date 19390903 lat 50.5",
        "[good] mission start mode 0 mp 1",
        "[zeta] w release user 7",
        # step 7: zeta's unit controls, good's refusals and queries, a prop, the UI controls, the impact event; the
        # controls and the unit data across the save s1; an order's arrival and a sunk unit in the loaded mission
        "[zeta] ui register 0 -1",
        "[host] UI control 5f000001: 'zeta' has it; 'good' refused",
        "[good] ui register -4 0",
        "[host] unit 00010003: controlled by 'zeta'",
        "[zeta] u hold 0 -1",
        "[zeta] u weapons 0 -6",
        "[host] unit 00010002: controlled by 'zeta'",
        "[zeta] u order 0 -1",
        "[host] fake leader 00010003 (was 00010002) by the simulation",
        "[host] unit 00010003: its group's leader is 00010002 again",   # the release (test_host: the request went)
        "[zeta] u leader 0 -5",
        "[zeta] u data 0 -1",
        "[zeta] u control 0 flags b throttle 0.00 rudder 0.25 prev 00010002 owner zeta",
        "[good] u refused -7 -4",
        "[good] u sees 0 flags b owner zeta; leader unit 4",
        "[good] u details 0 cat 1 guns 1 group 2 hp 1200 damage 0.25 grt 5000 speed 11",
        "[good] u group 00010002 00010003 00000000",           # (the simulation hands the group over later)
        "[good] u other's data -5 0",
        "[host] fake prop lifeboat on 00010003 at 6 1 -20 heading 90",
        "[good] u prop 1 -5",
        "[host] fake prop move 1 6 1 -20 heading 45",
        "[good] u prop move 0 -5",
        "[host] fake ui 5f000002 flags 4 text 'Stop'",
        "[good] ui set 0 -4",
        "[host] fake ui 5f000002 flags 8 text 'Halt'",
        "[good] ui text 0 -1",
        "[host] unit 00010003: leads its group now",
        "[zeta] ui 5f000001 action 1 value 0 size 16",
        "[good] ui 5f000002 action 2 value 1 size 16",
        "[zeta] impact kind 2 weapon 3 owner 00010001 hit 00010003 damage 0.25 0.50 size 56",
        "[good] impact kind 1 weapon 3 owner 00010001 hit 00000000 damage -1.00 -1.00 size 56",
        # step 5A: a round's launch; good keeps data on it (zeta cannot see it: test_host)
        "[zeta] round launched kind 5 round 1 owner 00010003 y -3 size 40; info 0 kind 5 owner 00010003; data 0 0 0",
        "[good] round launched kind 5 round 1 owner 00010003 y -3 size 40; info 0 kind 5 owner 00010003; data 0 0 4",
        "[zeta] API error -1 in SetRoundData",
        "[zeta] API error -1 in PutCareerData",            # step 5A A4: a key of the host's
        "[zeta] API error -1 in GetAIState",               # step 5A A5: a short size
        "[zeta] API error -1 in SeaHeight",                # step 5B B4: a NaN position, no output
        "[zeta] API error -1 in GetSeaPatch",              # a short size
        "[zeta] API error -1 in GetOptics",                # step 5B B3: a short size
        "[zeta] listens to SH3EV_VIEW_CHANGED",
        "[zeta] listens to SH3EV_MAST_MOVED",
        # step 5A A6: scoped claims between missions
        "[host] override UNIT_AI: 'zeta' has it (side 1); 'zeta' refused (1 unit(s))",
        "[host] override UNIT_AI: 'zeta' has it (side 1); 'zeta' refused (class Destroyer)",
        "[host] override UNIT_AI: 'zeta' (side 2, 1 unit(s))",
        "[host] override UNIT_AI: 'zeta' has it (side 2, 1 unit(s)); 'zeta' refused (side 2, class Destroyer)",
        "[host] override UNIT_AI: 'zeta' released it",
        "Careers.sh3mods.bad, the career data starts empty",
        "[host] career data: none left, Careers.sh3mods removed",
        "[host] fake prop removed 1",
        "[host] save: 2 unit control(s) of 'zeta' restored",
        "[zeta] save loaded s1 flags 0 z 0 'zz'; unit data 0 'held' control b",
        "[host] unit 00010002: the order of 'zeta' arrived",
        "[zeta] unit control ended 00010002 flags 4 reason 1",
        "[host] unit 00010003: sunk; the controls of 'zeta' end",
        "[zeta] unit control ended 00010003 flags b reason 2",
        "[zeta] save loaded other flags 1 z -5 ''; unit data -5 '' control 0",
        # WP5: saves (zeta is the simulation mod)
        "[host] 'zeta' was built for API 0.99, this game has 0.13: functions it needs may be missing",
        "[host] loaded 'zeta' (zeta by test), version 7, API 0.99, affects the simulation",   # a newer minor runs
        "[good] mission start mode 7 mp 0; state -5 size 0",      # (a new mission: no save data)
        "[zeta] save begin s1 put 0",
        "[good] save begin s1 put 0 0 0 -1",
        "[good] API error -1 in PutSaveData",
        "[host] save 's1': mods file written",
        "[zeta] save written s1",
        "[good] save written s1",
        "[good] save begin s2 put 0 0 0 -1",
        # the loads
        "[good] mission start mode 6 mp 0; state 0 size 3",
        "[zeta] save loaded s1 flags 0 z 0 'zz'",
        "[good] save loaded s1 flags 0 state 0 'abc'",
        "[host] save: simulation mod 'ghost' version 3 is not loaded (or no longer affects the simulation)",
        "[host] save: simulation mod 'zeta' was version 6, version 7 is loaded",
        "[host] save 'other': loaded with a different set of simulation mods or tunables (warned)",
        "[host] fake message This save was made with a different set of simulation mods or tunables; the mission may "
        "not play on as it was saved. Not loaded: ghost 3. Changed: zeta 6 -> 7. Tunables: Test.Radius 34000 -> 30000, "
        "Test.Player default -> 20.",
        "[zeta] save loaded other flags 1 z -5 ''",
        "[good] save loaded other flags 1 state 0 'old'",
        "[host] save: simulation mod 'zeta' version 7 was not loaded when the save was made",
        "[host] fake message This save was made with a different set of simulation mods or tunables; the mission may "
        "not play on as it was saved. New: zeta. Tunables: Test.Radius default -> 30000, Test.Player default -> 20.",
        "[good] save loaded none flags 3 state -5 ''",
        "\\saves\\bad.sh3mods is damaged; its data is not used",
        "[good] save loaded bad flags 3 state -5 ''",
        "\\saves\\newer.sh3mods is a newer format; its data is not used",
        "[good] save loaded newer flags 3 state -5 ''",
        "[good] mission start mode 1 mp 0; state -5 size 0",
        # WP6: tunables from the ini (before any mod), filters, overrides, tunables from the mods
        "[host] tunable Test.Player = 20 ([ModTunables]; default 10)",
        "[host] [ModTunables] Unknown.Thing: no such tunable in this game",
        "[host] [ModTunables] Test.Count=abc ignored: allowed 0 to 10, whole numbers",
        "[zeta] f light 0 0",
        "[zeta] f dive 0 0",
        "[zeta] f moon report 0 0",
        "[host] override WEATHER: 'zeta' (everything)",
        "[zeta] o weather 1 -1",
        "[host] override UNIT_AI: 'zeta' (side 1)",
        "[zeta] API error -1 in ClaimOverride",
        "[zeta] o ai side 1 2 -1",
        "[host] tunable Test.Player: 'zeta' wants 50; the player's 20 ([ModTunables]) stays",
        "[zeta] tunable Test.Radius = 30000",
        "[zeta] t radius player 0 -4",
        "[zeta] t volume 0 0",
        # clash: refused where zeta was first, accepted elsewhere, then refused itself; all of it released
        "[host] filter MOON_PHASE (replace): 'zeta' has it; 'clash' refused",
        "[clash] f moon dive -4 0",
        "[host] override WEATHER: 'zeta' has it (everything); 'clash' refused (everything)",
        "[host] override UNIT_AI: 'clash' (side 2)",
        "[clash] o weather ai side 2 -4 1",
        "[host] override UNIT_AI: 'zeta' has it (side 1); 'clash' refused (side 1)",
        "[clash] o ai side 1 -4 0",
        "[clash] t count 0",
        "[clash] SH3Mod_Shutdown",
        "[host] 'clash' refused: it declares a conflict with 'zeta'",
        # good, a presentation mod
        "[good] API error -7 in OnFilter",
        "[good] f light report -7 0",
        "[good] f rain 0 0",
        "[good] f unhooked bad -6 -1",
        "[zeta] f fog pass 0 0",
        "[good] o music weather -1 -7",         # (5I: the music role exists; 4 bytes of callbacks are too few)
        "[host] tunable Test.Volume: 'good' sets 1.5 over 'zeta''s 0.8",
        "[good] t radius volume -7 0",
        "[good] API error -1 in SetTunable",
        "[good] t range none -1 -5",            # (Test.Volume 2.5: out of its range)
        "[good] t get radius 30000 -5",
        # declarations, then the report and the startup message
        "[host] 'good': requiresOff entry 'garbage' is not \"[Section] Key\"",
        "[host] ---- [Mods] conflict report",
        "[host]   1. 'zeta' version 7, simulation",
        "[host]   2. 'good' version 7, presentation",
        "[host]   filter REPORT_TEXT (chain): 'zeta', 'good'",
        "[host]   override WEATHER: 'zeta' (everything)",
        "[host]   override UNIT_AI: 'zeta' (side 1)",
        "[host]   tunable Test.Radius = 30000 (zeta; default 34000, simulation)",
        "[host]   tunable Test.Volume = 1.5 (good; default 1, presentation)",
        "[host]   tunable Test.Player = 20 ([ModTunables]; default 10, simulation)",
        "[host]   filter MOON_PHASE (replace): 'clash' refused, 'zeta' has it",
        "[host]   override WEATHER: 'clash' refused (everything), 'zeta' has it (everything); the first in [Mods] Order owns a role",
        "[host]   'clash' was not loaded: it declares a conflict with 'zeta'",
        "[host]   key toggle of 'good' (Ctrl+F9) stays with 'zeta': rebind it in [ModKeys] good.toggle=",
        "[host]   'zeta' must run after 'good': put 'good' before 'zeta' in [Mods] Order",
        "[host]   'good' turned [Stiebler] FoggyStorms off for this session (communitypatches.ini is not changed)",
        "[host]   'good' turned [Stiebler] DefaultOn off for this session (communitypatches.ini is not changed)",
        "[host]   'good' needs [Stiebler] MinWind off, but it is not an on/off switch: not changed",
        "[host]   'good' needs [General] Enabled off, but a mod may not change it: not changed",
        "[host]   'good' needs [HSie] NightVisionInExe off, but that switch only chooses where another one runs: not changed",
        "[host]   'good' needs [HSie] NoSuchKey off, but there is no such switch (the mod's mistake): ignored",
        "[host]   'good' needs [Stability] SetOn off, but it is on in communitypatches.ini (a mod cannot turn this one off: set it to 0)",
        "[host]   'good' needs [Stability] NotSet off: not set in communitypatches.ini (its default applies; a mod cannot turn this one off)",
        "[host] ---- end of the conflict report",
        "[host] fake startup message Silent Hunter III mods:",
        "[host] fake startup line - 'clash' was not loaded: it declares a conflict with 'zeta'",
        "[host] fake startup line - key toggle of 'good' (Ctrl+F9) stays with 'zeta': rebind it in [ModKeys] good.toggle=",
        "[host] fake startup line - 'zeta' must run after 'good': put 'good' before 'zeta' in [Mods] Order",
        "[host] fake startup line - 'good' turned [Stiebler] FoggyStorms off for this session (communitypatches.ini is not changed)",
        "[host] fake startup line - 'good' turned [Stiebler] DefaultOn off for this session (communitypatches.ini is not changed)",
        "[host] fake startup line - 'good' needs [Stiebler] MinWind off, but it is not an on/off switch: not changed",
        "[host] fake startup line - 'good' needs [General] Enabled off, but a mod may not change it: not changed",
        "[host] fake startup line - 'good' needs [HSie] NightVisionInExe off, but that switch only chooses where another one runs: not changed",
        "[host] fake startup line - 'good' needs [HSie] NoSuchKey off, but there is no such switch (the mod's mistake): ignored",
        "[host] fake startup line - 'good' needs [Stability] SetOn off, but it is on in communitypatches.ini (a mod cannot turn this one off: set it to 0)",
        "[host] fake startup line SH3Mods.log in the game folder has the details.",
        # in a mission: simulation changes refused outside SH3EV_MISSION_START
        "[zeta] mission start tunable 0 0",
        "[zeta] in mission: tunable -3 filter -3 release -3",
        "[zeta] API error -1 in AMBIENT_LIGHT",
    ]
    for text in expected:
        index_of(text)
    if '[good] logic step 91 19400101 0002' not in lines:
        fail('the live logic step after a load was flagged as replaying')
    # load order: zeta (named in Order=) before good; calls follow the load order; shutdown in reverse
    if not index_of("[host] loaded 'zeta'") < index_of("[host] loaded 'good'"):
        fail('zeta did not load first')
    if not index_of('[zeta] frame 1') < index_of('[good] frame 1') < index_of('[zeta] frame 2'):
        fail('frame calls not in load order')
    if not index_of('[zeta] sim step') < index_of('[good] sim step') < index_of('[zeta] logic step'):
        fail('WP2 events not delivered in load order')
    if not index_of("[host] unloaded 'good'") < index_of("[host] unloaded 'zeta'"):
        fail('mods not unloaded in reverse order')
    if not index_of('[zeta] shutdown event') < index_of('[zeta] w release user 7') < index_of('[zeta] SH3Mod_Shutdown'):
        fail('the weather provider was not released between SH3EV_SHUTDOWN and SH3Mod_Shutdown')
    if not index_of('[zeta] shutdown event') < index_of('[good] SH3Mod_Shutdown'):
        fail('SH3EV_SHUTDOWN not raised before SH3Mod_Shutdown')
    if '[fail_init] frame' in log or '[bad_api] frame' in log:
        fail('a refused mod still received events')
    if os.path.exists(os.path.join(game, 'notmod_loaded.txt')):
        fail('notmod.dll was loaded')
    # WP4: each key event once (held, keyboard taken and wrong modifiers give none); the losing binding never fires
    if log.count('key pause binding') != 1 or log.count('key map binding') != 1 or 'key toggle binding' in log:
        fail('key events: pause %d, map %d (expected 1 each), toggle %d (expected 0)'
             % (log.count('key pause binding'), log.count('key map binding'), log.count('key toggle binding')))
    if not index_of('[good] a cap 0') < index_of('[host] fake cap 128'):
        fail('the time compression cap reached the game before a mod set it')
    if not index_of('[zeta] game option 2 = 60') < index_of("'good' sets 40 over"):
        fail('game options not applied in load order')
    # WP5: the file of save s1, read with this script's own reader; the failed save s2 left its old file alone; one
    # warning per load with other simulation mods; SAVE_LOADED only for the five loads that started a saved mission.
    # Step 7: zeta's record has the host's blocks of its unit controls (two units, 44 bytes each) and unit data.
    # Step 5A: the GetRandom streams test_host drew (zeta: streams 0 and 5, good: 0), with the fake game's seed; 5D D3:
    # zeta's SpawnAirStrike seeds (the host's stream 0xFFFFFF01)
    s1 = parse_mods_file(open(os.path.join(saves, 's1.sh3mods'), 'rb').read())
    if isinstance(s1, str) or [(r[0], r[1], r[2], [b[0] for b in r[3]]) for r in s1[0]] != [
            ('zeta', 7, 1, ['z', '@controls', '@unitdata', '@random']), ('good', 7, 0, ['state', 'count', '@random'])] \
            or s1[0][1][3][0][1] != b'abc' or not s1[0][1][3][1][1].isdigit() \
            or s1[1] != [('Test.Radius', 30000.0), ('Test.Player', 20.0)] \
            or s1[0][0][3][1][1][:4] != b'\x02\0\0\0' or len(s1[0][0][3][1][1]) != 4 + 2 * 44 \
            or s1[0][0][3][2][1] != b'\x01\0\0\0\x03\0\x01\0\x05\0prize\x04\0\0\0held' \
            or s1[0][0][3][3][1][:8] != b'\xe0\xac\x68\x24\x03\0\0\0' or len(s1[0][0][3][3][1]) != 8 + 3 * 12 \
            or s1[0][0][3][3][1][8:12] != b'\0\0\0\0' or s1[0][0][3][3][1][20:24] != b'\x05\0\0\0' \
            or s1[0][0][3][3][1][32:36] != b'\x01\xff\xff\xff' \
            or s1[0][1][3][2][1][:8] != b'\xe0\xac\x68\x24\x01\0\0\0' or len(s1[0][1][3][2][1]) != 8 + 12:
        fail('s1.sh3mods: %r' % (s1,))
    # 5C C1: the sky layer twice to good (scene, reflection), never when it is an 0.6 mod; the fog back after each
    sky = log[log.index('[host] sky layer to an 0.6 mod'):].split('\n')[:4]
    if log.count('[good] render layer 5') != 2 or log.count('fake sky end') != 3 \
            or sky[1:3] != ['[zeta] render layer 5 1280x720 size 28 reflection 0 radius 9000', '[host] fake sky end']:
        fail('the sky layer: %r' % (sky,))
    # 5C C3: the shader zeta left is destroyed at the shutdown, after its mod's; every one made is destroyed
    if index_of('[host] fake shader destroy (0)') < index_of('[zeta] SH3Mod_Shutdown'):
        fail('a shader left alive or destroyed too early')
    # 5C C4: measured in frames 1 and 3 only (each after zeta's line); the queries freed at the shutdown
    i1 = index_of('sky 1 -5 -1.00 -5 -1.00')
    i2 = index_of('sky 2 -5 -1.00 -5 -1.00')
    i3 = index_of('sky 3 0 0.25 0 -1.00')
    q = [i for i, line in enumerate(lines) if '[host] fake sky query' in line]
    if len(q) != 4 or not (i1 < q[0] < q[1] < i2 < i3 < q[2] < q[3]):
        fail('the sky queries: %r (zeta at %d %d %d)' % (q, i1, i2, i3))
    if index_of('[host] fake query destroy (0)') < index_of('[zeta] SH3Mod_Shutdown'):
        fail('a sky query left alive or destroyed too early')
    # 5C C2: the copy only in the frame it was made in (the second TOP after it: E_NOTFOUND)
    i = log.index('[good] render layer 4 1920x1080; scene 0 1600x900')
    if '[good] render layer 4 1920x1080; scene -5' not in log[i:]:
        fail('the scene copy outlived its frame')
    # WP6: clash never ran past its refusal; the startup message once
    if 'filter AMBIENT_LIGHT (multiply)' in log or 'filter CRASH_DIVE_DEPTH (min)' in log:
        fail('the report lists a filter only zeta uses')
    if '[clash] frame' in log or log.count('fake startup message') != 1:
        fail('clash ran after its refusal, or the startup message count is %d' % log.count('fake startup message'))
    if open(os.path.join(saves, 's2.sh3mods'), 'rb').read() != b'old s2' or os.path.exists(os.path.join(saves, 's2.sh3mods.tmp')):
        fail('the failed save s2 changed its old mods file or left its temporary')
    if log.count('[host] fake message') != 4 or log.count('[good] save loaded') != 5 or log.count('save written') != 2:
        fail('messages %d (expected 4), SAVE_LOADED %d (expected 5), SAVE_WRITTEN %d (expected 2)'
             % (log.count('[host] fake message'), log.count('[good] save loaded'), log.count('save written')))
    own = os.path.join(game, 'good', 'good.log')
    if not os.path.exists(own) or open(own, 'rb').read() != b'own log line with a break\r\n':
        fail('good/good.log: %r' % (open(own, 'rb').read() if os.path.exists(own) else None))

    # 5. WP7: the crash note.  The "crash" mod's frame handler writes to address 0; the process ends with the exception
    # (no error box: test_host sets the error mode) after the host's filter named the mod in SH3Mods.log.
    crash = os.path.join(out, 'crashgame')
    os.makedirs(os.path.join(obj, 'crash'))
    os.makedirs(crash)
    run([vs2022.cl(), '/nologo', '/LD', '/O2', '/MD', '/W3', '/I' + MODAPI, '/DTM_ID="crash"', '/DTM_CRASH',
         '/Fo' + os.path.join(obj, 'crash') + '\\', '/Fe' + os.path.join(crash, 'crash.sh3mod.dll'),
         os.path.join(HERE, 'testmod.c'), '/link', '/NOIMPLIB', '/NOEXP'], out)
    try:
        r = subprocess.run([exe, crash + '\\', '--crash'], cwd=out, capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired:
        fail('test_host --crash did not end (an error box?)')
    note = open(os.path.join(crash, 'SH3Mods.log'), encoding='utf-8', errors='replace').read()
    if r.returncode in (0, 3) or "CRASH (exception C0000005) while mod 'crash' was running" not in note:
        fail('the crash note: exit %d, SH3Mods.log:\n%s' % (r.returncode, note))

    # 6. WP7: the sample mods (src/mods/samples), built at /W4 with warnings as errors, through a scripted session
    samples = os.path.join(out, 'samplegame')
    if build_samples.build(samples, True, vs2022.ARCH, (vs2022.cl(), vs2022.tools()['env'])):
        fail('the sample mods do not build')
    r = vs2022.run([exe, samples + '\\', '--samples'], out)
    print(r.stdout.strip())
    if r.returncode:
        fail('test_host --samples failed (exit %d)' % r.returncode)
    slog = open(os.path.join(samples, 'SH3Mods.log'), encoding='utf-8', errors='replace').read().replace('\r\n', '\n')
    for text in (
            "[host] loaded 'hud_sample' (Sample HUD by SH3 mod API samples), version 1, API 0.13, presentation only",
            "[host] loaded 'sim_sample' (Sample simulation mod by SH3 mod API samples), version 1, API 0.13, affects the simulation",
            "[host] loaded 'filter_demo' (Filter demo by SH3 mod API samples), version 1, API 0.13, affects the simulation",
            "[filter_demo] 0 filter(s) chosen",
            # step 3: the weather provider passes the game's weather through; the world sample draws and filters
            "[weather_sample] mode game, weather claim granted",
            "[host] loaded 'weather_sample' (Weather sample by SH3 mod API samples), version 1, API 0.13, affects the simulation",
            "[world_sample] markers on 0, rain snow 0, reports on 0",
            "[host] loaded 'world_sample' (World sample by SH3 mod API samples), version 1, API 0.13, presentation only",
            "[weather_sample] init (game): the save's weather is clouds 2, precipitation 1, fog 3, wind 9.5 m/s from 360",
            "[host] fake draw3d kind 1 layer 1 count 4 origin 0 15 0 last -598000 45 6000000 image 0 flags 1 camera 1 fog 00808080 2 300",
            "[host] fake draw3d kind 3 layer 1 count 2 origin 0 15 0 last -598000 47 6000000 image 0 flags 10 camera 1 fog 00808080 2 300",
            "[weather_sample] mission end: 1 update(s), the game's step in 1; last targets clouds 2, precipitation 1, fog 3, wind 9.5 m/s from 360",
            "[world_sample] mission end: markers drawn in 1 frame(s), the rain filtered in 1, 1 report(s) tagged",
            "[weather_sample] the weather claim ended",
            "[hud_sample] report filter 0",
            "[hud_sample] tunable lookup -5, release -5",
            "[hud_sample] set an unknown tunable: -5",
            "[sim_sample] pass-through filters: 0 0 0 0 0 0 0 0 0 0 0 0 0",
            "[hud_sample] cloud texture filter 0, ambient volume filter 0",
            "[hud_sample] mission start, mode 1, multiplayer 0",
            "[host] fake rect 20 748 300 190 0000008c",
            "[host] fake text 28 742 1939-09-03 12:30:05   8x e6e6c8ff font 7 align 0",
            "[hud_sample] ping: sound 0, crew line 0",
            "[host] fake sound ping.wav 0.80",
            "[host] fake radio from Sample HUD title Position report text Our position: grid ",
            "[hud_sample] report: radio 0",
            "[host] fake post 42 0 0 0",
            "[hud_sample] periscope command 42: 0",
            "[host] save 'samp': mods file written",
            "[sim_sample] save 'samp' loaded (flags 0): 5 steps, 5 game seconds",
            "[hud_sample] save loaded (flags 0), panel 0",
            "[sim_sample] mission end: 5 steps, 5 game seconds",
            "[sim_sample] filters asked: light 0, light colour 0, moon phase 0, colour table 0, fog objects 0, fog sea 0, "
            "sensor range 0, crash dive 0, group spacing 0, group slot 0, weather 0, lightning 0, sea type 0",
            "[sim_sample] events: weapons fired 0, explosions 0, groups arranged 0, weather changes 0",
            "[sim_sample] events: weapons fired 2, explosions 1, groups arranged 1, weather changes 1",
            # step 7: prize_sample
            "[host] loaded 'prize_sample' (Prize sample by SH3 mod API samples), version 1, API 0.13, affects the simulation",
            "[prize_sample] prop '', UI control 00000000: 0",
            "[prize_sample] stop 00010002: hold 0, weapons hold 0",
            "[prize_sample]   category 2, 4 gun(s), group of 2 (leader 00010002), 0 GRT, 0 m, damage 0.25",
            "[prize_sample] escort 00010002: order 0, hold released 0",
            "[prize_sample] shell from 00010001 hit 00010003: damage 0.25 -> 0.50",
            "[prize_sample] mission end: 1 shell(s) and bomb(s) into the water",
            "[host] save: 1 unit control(s) of 'prize_sample' restored",
            "[prize_sample] loaded: 00010002 is our prize, controls 6",
            # step 5A: probe_sample
            "[host] loaded 'probe_sample' (Probe sample by SH3 mod API samples), version 1, API 0.13, presentation only",
            "[probe_sample] mission start (mode 1): random stream 1: ",
            "[probe_sample] career: captain 'Test Kapitan', U-48 (Type VIIB, number 48, type 1), flotilla 903 "
            "'7. Flottille', base 751 'Kiel', rank 11, renown 1234, patrol 3",
            "[probe_sample] career data: 0 earlier mission start(s) in this career",
            "[probe_sample] probe 00010002 at 1000 m: escort, skill 0.6, 1 contact(s), hostile 0 s, 0 attacker(s), "
            "target 00010001",
            "[probe_sample]   order 2 (2 queued), group kind 3 (leader), 1200 s left, damage 0.00, flooding 0.00, "
            "evading 0, 0 gun(s), 30 depth charge(s), 0 hedgehog salvo(s)",
            "[probe_sample]   contact 0: 00010001 (us), flags 24, level 2, unseen 0 s, rates 0.00 0.00 0.75 0.00, "
            "at 1800 m, 0.0 m/s",
            "[probe_sample] round 1 (#1): kind 5 from 00010001 at -600000 6000010, depth -10.0; GetRound 0: kind 5, "
            "owner 00010001",
            "[probe_sample] mission end: 1 round(s) launched",
            "[probe_sample] save loaded: random stream 1 goes on: ",
            "[probe_sample] career data: 1 earlier mission start(s) in this career",
            # step 5B: sky_sample (its filters: test_host's checks)
            "[host] loaded 'sky_sample' (Sky sample by SH3 mod API samples), version 1, API 0.13, presentation only",
            "[sky_sample] optics: attack periscope (2), scene 0, zoom 6.0, eye -2.5 m above the water; attack periscope "
            "0.00 raised, head -3.0 m; observation 0.00, head -5.0 m; snorkel -1.00, head 0.0 m; lens effect 0 at 0.00",
            "[sky_sample] sea under the camera: 1.50 m (nearest vertex), 2.00 m (bilinear)",
            "[sky_sample] sea patch: 300 x 300 m, heights 0.00 to 1.50 m",
            "[sky_sample] sky: sun -12.0 deg up at bearing 270, moon 30.0 deg up at bearing 90 (100% lit)",
            "[sky_sample] sky demo on",
            "[sky_sample] view: bridge -> UZO",
            "[sky_sample] mast: the attack periscope breaks the surface (0.60 raised, head 0.2 m)",
            "[sky_sample] lightning: 1715 m away at bearing 45 (in view); thunder in 5.0 s",
            # step 5C: graphics_sample: its shader made in its init; the demo: the stars in the sky layer, the drops
            # (the scene's picture at stage 0, the drop map at 1; the vertex constants c16, c17), the moon measured
            # and its glow once answered; the device's loss and reset logged
            "[host] fake shader create vs 1 ps 1 (1)",
            "[host] loaded 'graphics_sample' (Graphics sample by SH3 mod API samples), version 1, API 0.13, presentation only",
            "[graphics_sample] asks for the scene's picture",
            "[graphics_sample] graphics demo on",
            "[graphics_sample] image graphics_sample/drops.tga: 256x256",
            "[host] fake draw3d kind 3 layer 5 count 600 origin 0 15 0 last ",
            "[host] fake shaded layer 2 count 6 origin 0 15 0 last 0 0 0 images 2 1 0 0 flags 2 vs 2 ps 1 first 2.0 underwater 0",
            "[host] fake sky query camera 1 bearing 90 elevation 30 radius 0.4",
            "[host] fake draw3d kind 3 layer 2 count 1 origin 0 15 0 last 866 500 0 image 0 flags 8",
            "[graphics_sample] demo on; shader 1 (create 0), drop map 2; picture 0, drops 0; moon seen 0.25 (0); stars 600 at 9000 m",
            "[graphics_sample] device lost",
            "[graphics_sample] device reset: the engine made the shader, the images and the queries again",
            "[graphics_sample] no longer asks for the scene's picture",
            "[graphics_sample] graphics demo off",
            # step 5D: combat_sample: its three claims in its init; a sonar check heard and one missed, a pattern
            # torpedo's second leg, an air strike dropped (1939: x0.5); the pattern kept by the save
            "[host] loaded 'combat_sample' (Combat sample by SH3 mod API samples), version 1, API 0.13, affects the simulation",
            "[combat_sample] claims: sonar ok, torpedoes ok, air strikes ok",
            "[combat_sample] pattern on: the player's next torpedoes run it",
            "[combat_sample] state: pattern on; sonar 1 echo(es) heard, 1 check(s) between echoes; 1 course order(s); "
            "air strikes 0 added, 1 dropped (date x0.50)",
            "[combat_sample] mission end: pattern on; sonar 1 echo(es) heard, 1 check(s) between echoes; 1 course "
            "order(s); air strikes 0 added, 1 dropped (date x0.50)",
            # step 5E: fleet_sample: its two claims; a hunting pair, a hunt extended, an escort fighting on, a zone
            # flooding faster and one pumped out; the locked target (unit 1) has no zones
            "[host] loaded 'fleet_sample' (Fleet sample by SH3 mod API samples), version 1, API 0.13, affects the simulation",
            "[fleet_sample] claims: unit AI ok, damage ok",
            "[fleet_sample] state: 1 hunting pair(s), 1 hunt(s) extended, 1 escort(s) fought on; flooding 1 faster, 1 "
            "pumped (zone frames)",
            "[fleet_sample] zones: target 00010002: none (-6)",
            "[fleet_sample] mission end: 1 hunting pair(s), 1 hunt(s) extended, 1 escort(s) fought on; flooding 1 "
            "faster, 1 pumped (zone frames)",
            # step 5F: campaign_sample: no schedule at the first start; the convoy queued when due (18:30), spawned by
            # the logic step, the schedule 72 hours on; the random groups; the convoy turned and removed; after the
            # save's load the career data still counts it
            "[host] loaded 'campaign_sample' (Campaign sample by SH3 mod API samples), version 1, API 0.13, affects the "
            "simulation",
            "[campaign_sample] career: no schedule yet (the first convoy comes 6 hours after the first logic step)",
            "[campaign_sample] convoy: 'Sample convoy 1' queued (ticket 1): 6 merchant(s) type 102, 2 escort(s) type 4, "
            "from 045 degrees",
            "[host] group 'Sample convoy 1' (8 units, leader 00010055): spawned by 'campaign_sample' (SpawnGroup)",
            "[campaign_sample] convoy 1: spawned, 8 unit(s), leader 00010055; the next in 72 hours",
            "[campaign_sample] schedule: on; 1 convoy(s) in this career, the next due in 4290 minute(s); this mission 1 "
            "spawned, 0 refused",
            "[campaign_sample] random group 1/2 'Patrol': category 0, 30% every 0 min, 0 on the move, 0 unit(s), 0 "
            "waypoint(s)",
            "[campaign_sample] turn: 0 (ticket 2), 22361 m to the boat",
            "[campaign_sample] remove: 0 (ticket 3)",
            "[host] unit 00010055 (3 units): removed by 'campaign_sample' (RemoveGroup)",
            "[campaign_sample] mission end: 1 convoy(s) spawned, 0 refused; 1 in this career",
            "[campaign_sample] career: 1 convoy(s) so far, the next due in 4680 minute(s)",
            # step 5G: career_sample: the watch system and the tonnage classes (the bonuses the game's); the career's
            # events; Ctrl+Shift+J: the counts, the last patrol's record and its first ship
            "[host] loaded 'career_sample' (Career sample by SH3 mod API samples), version 1, API 0.13, affects the "
            "simulation",
            "[career_sample] settings: 4 watches; renown x0.50 below 2000 GRT, x1.50 from 10000 GRT",
            "[career_sample] renown: 'Small Fry' (1500 GRT) 100.0 -> 50.0",
            "[career_sample] renown: 'Big One' (12000 GRT) 100.0 -> 150.0",
            "[career_sample] patrol 2 starts: area AN45",
            "[career_sample] patrol 1 ended: 2 ship(s), 13581 GRT, renown 77.0 (career 177.0)",
            "[career_sample] career saved for patrol 2",
            "[career_sample] this mission: 1 fatigue change(s) by the watch system (4 watches), 2 ship(s) weighed",
            "[career_sample] patrol 1: area BF12, 2 ship(s), 0 GRT, renown 77.0",
            "[career_sample] patrol 1's first ship: 'Athenia' (Liner), 13581 GRT",
            "[career_sample] mission end: 1 fatigue change(s), 2 ship(s) weighed",
            # step 5H: radio_sample: the BdU's traffic, a far contact lifted, a drop logged; Ctrl+Shift+K: the radio's
            # state (the fake game's), its log's last entry, time compression
            "[host] loaded 'radio_sample' (Radio sample by SH3 mod API samples), version 1, API 0.13, affects the "
            "simulation",
            "[radio_sample] settings: prefix 'Decoded:'; contacts beyond 20 km keep time compression (the policy "
            "claimed)",
            "[radio_sample] far contact: 'spawned0' at 22.4 km, enemy detected lifted",
            "[radio_sample] time compression 256 -> 8: enemy detected",
            "[radio_sample] radio: receiving; contact reports 0 (0 answered), patrol reports 1 (0 answered), 1 log "
            "entries",
            "[radio_sample] radio log's last: 12:30 Radio message: From BdU: war with England",
            "[radio_sample] time compression: 256 asked, 256 last frame, limit 1024 (maximum 1024)",
            "[radio_sample] this mission: 1 message(s) received, 1 rewritten, 1 far contact(s) lifted, 1 drop(s)",
            "[radio_sample] mission end: 1 message(s), 1 rewritten, 1 far contact(s) lifted, 1 drop(s)",
            # step 5I: director_sample: the game's music, a directed sinking; Ctrl+Shift+M: the situation (the fake
            # game's) and the event view
            "[host] loaded 'director_sample' (Director sample by SH3 mod API samples), version 1, API 0.13, "
            "presentation only",
            "[director_sample] settings: deep state -1, rise 60 m, exterior field of view 0; music claimed, director "
            "claimed",
            "[director_sample] music: state -1 -> 2 'Hunted', the game's track",
            "[director_sample] event view started: 'Ship Sink' (directed)",
            "[director_sample] situation 23 (deep); music state 2 'Hunted', data/sound/music/hunted2.ogg",
            "[director_sample] event view: 'Ship Sink', 6.0 s left (directed), the corner view, at height 5.0 m",
            "[director_sample] this mission: 1 track(s), 0 of them the mod's, 1 event view(s), 1 directed",
            "[director_sample] mission end: 1 track(s), 0 of them the mod's, 1 event view(s), 1 directed",
            "[host] fake shader destroy (0)",
            "[sky_sample] sky demo off",
            "[hud_sample] the game is closing"):
        if text not in slog:
            fail('samples: not in SH3Mods.log: %r\n--- log ---\n%s' % (text, slog))
    if 'API error' in slog or 'CRASH' in slog:
        fail('samples: an API error or a crash in SH3Mods.log:\n%s' % slog)
    # selftest_sample: its last summary (the game's close).  The fake game is not one consistent game: the checks it
    # fails are exactly those where the session's scripted events or the fake's data disagree with each other (the
    # self-test's teeth); every other check passes or has no situation in the session
    tail = slog[slog.rfind('[selftest_sample] summary: '):]
    failed = sorted(re.findall(r'\[selftest_sample\]   FAILED (\S+) ', tail))
    unseen = re.search(r'\[selftest_sample\]   not seen yet: ([^\n]*)', tail)
    unseen = sorted(unseen.group(1).split()) if unseen else []
    expected_failed = sorted((
        'logic.clock',      # the session's logic steps at 18:30, 19:00 and 12:33; the fake's clock stays at 12:30
        'camera',           # the fake's camera rotation is all 0
        'environment',      # the fake's sun direction is 0
        'sea.patch',        # the fake's sea heights (0, 0.25, ...) do not repeat at the last row and column
        'career',           # the fake's career is at patrol 3 with one patrol record
        'crew.members',     # the fake's crew records have no fatigue or morale range
        'ev.tc',            # the change 256 -> 8 is raised by hand; the fake's compression stays 256
        'ev.radio',         # radio_sample's rewritten text is not in the fake's radio log
        'ev.patrol'))       # a patrol start of patrol 2 a while after the mission's start; the career says 3
    expected_unseen = sorted('own.only sea.height zones ev.view.optics ev.torpedo ev.damage ev.ai ev.env.init '
                             'ev.airstrike ev.crew.tick ev.casualty ev.repaired f.ambient f.cloud.texture f.sonar '
                             'f.lightning'.split())
    if not tail.startswith('[selftest_sample] summary: 71 checks: ') or failed != expected_failed or unseen != expected_unseen:
        fail('samples: selftest_sample: failed %s (expected %s), not seen %s (expected %s)\n--- its summary ---\n%s'
             % (failed, expected_failed, unseen, expected_unseen, tail[:6000]))
    if slog.count('[selftest_sample] summary: ') < 3:   # (the key, the mission ends, the close)
        fail('samples: selftest_sample: %d summaries' % slog.count('[selftest_sample] summary: '))
    if slog.count('[host] fake rect 20 748') != 1:
        fail('samples: the panel was drawn %d times, expected once (it was hidden, and the save kept it hidden)'
             % slog.count('[host] fake rect 20 748'))
    own = open(os.path.join(samples, 'hud_sample', 'hud_sample.log'), encoding='utf-8').read()
    if 'logic step 19390903 1230: 5 sim steps, 1 commands' not in own or 'Our position: grid' not in own:
        fail('samples: hud_sample.log:\n%s' % own)
    if ('(2 logic steps replayed while the save loaded)' not in own or 'logic step 19390903 1232' in own
            or 'logic step 19390903 1233:' not in own):
        fail('samples: hud_sample.log, the replayed steps of the load:\n%s' % own)

    # 7. WP7: the hook table, generated from the host's own tables; the repository's copy must be current
    dump = os.path.join(out, 'hook_table.txt')
    if vs2022.run([exe, dump, '--hook-table'], out).returncode:
        fail('test_host --hook-table failed')
    try:
        text = hook_table.generate(dump)
    except hook_table.TableError as e:
        fail('hook table: %s' % e)
    current = open(hook_table.DOC, encoding='utf-8').read() if os.path.exists(hook_table.DOC) else ''
    if '--write-hooks' in sys.argv:
        open(hook_table.DOC, 'w', encoding='utf-8', newline='\n').write(text)
        print('ModApi: wrote %s' % hook_table.DOC)
    elif current != text:
        fail('%s is not current: run python -I src/tests/ModApi/run_tests.py --vs2022 --write-hooks' % hook_table.DOC)

    print('ModApi: all checks passed (%s)' % vs2022.ARCH)
    return 0


if __name__ == '__main__':
    sys.exit(main())
