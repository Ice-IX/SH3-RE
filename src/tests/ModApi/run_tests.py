r"""run_tests.py [--vs2022] [--x64]: the mod API host test (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP1-WP5).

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


def mods_file(records, version=1):
    """A save's mods file (ModSave.cpp's format, written independently): records = [(id, version, flags, blocks)]."""
    def text(t):
        return struct.pack('<H', len(t)) + t.encode('ascii')
    body = b'SH3MODS\0' + struct.pack('<II', version, len(records))
    for mod_id, mod_version, flags, blocks in records:
        body += text(mod_id) + struct.pack('<III', mod_version, flags, len(blocks))
        for key, data in blocks:
            body += text(key) + struct.pack('<I', len(data)) + data
    h = 2166136261
    for b in body:
        h = ((h ^ b) * 16777619) & 0xffffffff
    return body + struct.pack('<I', h)


def parse_mods_file(data):
    """[(id, version, flags, [(key, bytes)])] of a mods file, or a string saying what is wrong."""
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
    if version != 1 or pos != len(body):
        return 'version %d, %d of %d bytes read' % (version, pos, len(body))
    return out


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
                os.path.join(MODAPI, 'ModActions.cpp'), os.path.join(MODAPI, 'ModSave.cpp')):
        o = os.path.join(obj, os.path.splitext(os.path.basename(src))[0] + '.obj')
        run([vs2022.cl()] + flags + ['/Fo' + o, src], out)
        objs.append(o)
    objs.append(vs2022.ftol_obj(obj))
    exe = os.path.join(out, 'test_host.exe')
    run([vs2022.link(), '/nologo', '/OUT:' + exe] + objs, out)

    # 2. the sample mods
    mods = {
        'good': [], 'zeta': ['/DTM_SIM'], 'disabled': [],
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
        f.write('[Mods]\nOrder=zeta\nDisable=disabled\n\n[ModKeys]\ngood.map=Shift+M\n')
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
        ('ghost', 3, 1, []), ('zeta', 6, 1, []), ('good', 7, 0, [('state', b'old'), ('count', b'5')])]))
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
        "[good] render layer 3 1920x1080",
        "[good] render layer 4 1920x1080",
        "[good] device reset size 4",
        "[good] mission start mode 7 mp 0",
        "[good] command 12 'Interior fore camera' 1 -2 3",
        "[good] command 99 '(null)' 0 0 0",
        "[good] mission end mode 0 mp 1",
        "[zeta] mission end mode 0 mp 1",
        "[good] frame 8 dt 1.000",           # (after the five frames of the WP4 key test)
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
        "[good] a draw outside render -3",
        "[zeta] game option 2 = 60",
        "[host] fake volume 2 60",
        "[host] game option 2: 'good' sets 40 over 'zeta''s 60",
        "[host] fake volume 2 40",
        "[good] a option 0 now 40; out of range -1",
        "[good] a own log 0",
        "[host] fake sound ping.wav 0.50",
        "[good] a sound 0; missing -5; outside -1",
        "[good] a locked 0 unit 00010002 speed 9",
        # WP5: saves (zeta is the simulation mod)
        "[host] loaded 'zeta' (zeta by test), version 7, API 0.1, affects the simulation",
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
        "[host] save 'other': loaded with a different set of simulation mods (warned)",
        "[host] fake message This save was made with a different set of simulation mods; the mission may not play on "
        "as it was saved. Not loaded: ghost 3. Changed: zeta 6 -> 7.",
        "[zeta] save loaded other flags 1 z -5 ''",
        "[good] save loaded other flags 1 state 0 'old'",
        "[host] save: simulation mod 'zeta' version 7 was not loaded when the save was made",
        "[host] fake message This save was made with a different set of simulation mods; the mission may not play on "
        "as it was saved. New: zeta.",
        "[good] save loaded none flags 3 state -5 ''",
        "\\saves\\bad.sh3mods is damaged; its data is not used",
        "[good] save loaded bad flags 3 state -5 ''",
        "\\saves\\newer.sh3mods is a newer format; its data is not used",
        "[good] save loaded newer flags 3 state -5 ''",
        "[good] mission start mode 1 mp 0; state -5 size 0",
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
    # WP4: each key event once (held, keyboard taken and wrong modifiers give none); the losing binding never fires
    if log.count('key pause binding') != 1 or log.count('key map binding') != 1 or 'key toggle binding' in log:
        fail('key events: pause %d, map %d (expected 1 each), toggle %d (expected 0)'
             % (log.count('key pause binding'), log.count('key map binding'), log.count('key toggle binding')))
    if not index_of('[good] a cap 0') < index_of('[host] fake cap 128'):
        fail('the time compression cap reached the game before a mod set it')
    if not index_of('[zeta] game option 2 = 60') < index_of("'good' sets 40 over"):
        fail('game options not applied in load order')
    # WP5: the file of save s1, read with this script's own reader; the failed save s2 left its old file alone; one
    # warning per load with other simulation mods; SAVE_LOADED only for the five loads that started a saved mission
    s1 = parse_mods_file(open(os.path.join(saves, 's1.sh3mods'), 'rb').read())
    if isinstance(s1, str) or [(r[0], r[1], r[2], [b[0] for b in r[3]]) for r in s1] != [
            ('zeta', 7, 1, ['z']), ('good', 7, 0, ['state', 'count'])] or s1[1][3][0][1] != b'abc' \
            or not s1[1][3][1][1].isdigit():
        fail('s1.sh3mods: %r' % (s1,))
    if open(os.path.join(saves, 's2.sh3mods'), 'rb').read() != b'old s2' or os.path.exists(os.path.join(saves, 's2.sh3mods.tmp')):
        fail('the failed save s2 changed its old mods file or left its temporary')
    if log.count('[host] fake message') != 4 or log.count('[good] save loaded') != 5 or log.count('save written') != 2:
        fail('messages %d (expected 4), SAVE_LOADED %d (expected 5), SAVE_WRITTEN %d (expected 2)'
             % (log.count('[host] fake message'), log.count('[good] save loaded'), log.count('save written')))
    own = os.path.join(game, 'good', 'good.log')
    if not os.path.exists(own) or open(own, 'rb').read() != b'own log line with a break\r\n':
        fail('good/good.log: %r' % (open(own, 'rb').read() if os.path.exists(own) else None))
    print('ModApi: all checks passed (%s)' % vs2022.ARCH)
    return 0


if __name__ == '__main__':
    sys.exit(main())
