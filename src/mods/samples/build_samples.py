r"""build_samples.py OUT [--x64] [--werror]: builds the mod API's sample mods (src/mods/samples) with VS2022 into OUT,
laid out as they go next to sh3.exe:

  OUT\hud_sample.sh3mod.dll      the sample presentation mod (every step-1 call)
  OUT\hud_sample\settings.ini    its settings
  OUT\hud_sample\compass.tga     a 64x64 compass rose, drawn by this script
  OUT\hud_sample\ping.wav        a short 880 Hz ping, made by this script
  OUT\sim_sample.sh3mod.dll      the minimal simulation mod
  OUT\filter_demo.sh3mod.dll     every hooked filter of step 2 with a visible change (none until its settings say)
  OUT\filter_demo\settings.ini   its settings
  OUT\weather_sample.sh3mod.dll  a weather provider: the game's weather passed through (or calm, or a storm)
  OUT\weather_sample\settings.ini its mode
  OUT\world_sample.sh3mod.dll    3D markers over the ships, snow for rain, a line added to the reports
  OUT\world_sample\settings.ini  its settings
  OUT\prize_sample.sh3mod.dll    AI unit control by keys (stop, escort, lead, release), impacts, a prop, unit data
  OUT\prize_sample\settings.ini  its prop model and UI control
  OUT\probe_sample.sh3mod.dll    the step 5A calls logged: the career and its data, random numbers, rounds, the AI
  OUT\sky_sample.sh3mod.dll      the step 5B calls: the optics, the sea, the sky's filters
  OUT\graphics_sample.sh3mod.dll the step 5C calls: stars in the sky layer, drops on the lens (a shader over the
                                 scene's picture), the moon's glow by the sky's visibility
  OUT\graphics_sample\drops.tga  its drop map, drawn by this script
  OUT\combat_sample.sh3mod.dll  the step 5D roles: a sonar with a ping cycle, a pattern-running torpedo, air
                                 cover by date
  OUT\fleet_sample.sh3mod.dll   the step 5E roles: an escort doctrine (hunting pairs, longer hunts, escorts that
                                 fight on), progressive flooding, a locked target's zones
  OUT\campaign_sample.sh3mod.dll  the step 5F calls: a convoy on a schedule kept in the career data
  OUT\campaign_sample\settings.ini  its convoy and schedule
  OUT\career_sample.sh3mod.dll  the step 5G calls: fatigue by a watch system, renown by tonnage class, the career's
                                 events and records
  OUT\career_sample\settings.ini  its watches and tonnage classes
  OUT\radio_sample.sh3mod.dll  the step 5H calls: the BdU's traffic rewritten, far contacts keep time compression
  OUT\radio_sample\settings.ini  its prefix and contact range
  OUT\director_sample.sh3mod.dll  the step 5I calls: music of the mod's folder, a directed sinking, the exterior
                                 field of view
  OUT\director_sample\settings.ini  its deep state, rise and field of view
  OUT\selftest_sample.sh3mod.dll  the self-test: checks the API's promises while you play (events, queries,
                                 presentation filters, saves) and keeps a tally; Ctrl+Shift+T shows it
  OUT\selftest_sample\         its folder (the tally goes there)

x86 by default (for the x86 game), --x64 for the x64 game: a mod must match the game (the host refuses the other
machine type).  --werror: warnings at /W4 are errors (the ModApi test builds them so).  Copy OUT's contents into the
game folder to play with them (docs/modernization/MOD_API_INGAME_CHECK.md).

The compiler: in a VS developer prompt of the same machine type, the prompt's cl.exe; otherwise the newest Visual
Studio with the C++ tools that vswhere finds (any version, any drive), set up with its vcvarsall.bat.  Nothing
else of the repository's build setup is needed.
"""
import math
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))

MODAPI = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'ModApi')
SAMPLES = ('hud_sample', 'sim_sample', 'filter_demo', 'weather_sample', 'world_sample', 'prize_sample', 'probe_sample', 'sky_sample',
           'graphics_sample', 'combat_sample', 'fleet_sample', 'campaign_sample',
           'career_sample', 'radio_sample', 'director_sample', 'selftest_sample')


def compass_tga():
    """64x64, 32-bit, uncompressed, bottom-left origin (rows bottom-up): a ring with ticks and a red north mark, transparent outside."""
    size, px = 64, []
    for y in range(size - 1, -1, -1):
        for x in range(size):
            dx, dy = x - 31.5, y - 31.5
            r = math.hypot(dx, dy)
            ang = (math.degrees(math.atan2(dx, -dy)) + 360.0) % 360.0
            a, rgb = 0, (0, 0, 0)
            if 27.0 <= r <= 30.0:
                a, rgb = 220, (220, 220, 200)
            elif 21.0 <= r < 27.0 and min(ang % 45.0, 45.0 - ang % 45.0) < 2.5:
                a, rgb = 220, (220, 220, 200)
            if r < 27.0 and r > 12.0 and (ang < 6.0 or ang > 354.0):
                a, rgb = 255, (230, 40, 30)
            px.append(bytes((rgb[2], rgb[1], rgb[0], a)))
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, size, size, 32, 0x08)
    return header + b''.join(px)


def drops_tga():
    """256x256, 32-bit, uncompressed: water drops for graphics_sample's shader.  Red and green: how far the drop
    bends the view across and down (128: not at all; a drop works as a small lens, so the view inside it is turned
    over); alpha: the drop (its edge soft).  The same drops every time (a fixed generator)."""
    size = 256
    bend = [[(128, 128, 0)] * size for _ in range(size)]
    seed = 7
    def rnd():
        nonlocal seed
        seed = (seed * 1103515245 + 12345) & 0x7fffffff
        return seed / 0x80000000
    for _ in range(70):
        cx, cy, r = rnd() * size, rnd() * size, 3.0 + 11.0 * rnd() ** 2
        for y in range(max(0, int(cy - r) - 1), min(size, int(cy + r) + 2)):
            for x in range(max(0, int(cx - r) - 1), min(size, int(cx + r) + 2)):
                dx, dy = (x + 0.5 - cx) / r, (y + 0.5 - cy) / r
                d = math.hypot(dx, dy)
                if d >= 1.0:
                    continue
                a = int(255 * min(1.0, (1.0 - d) * 4.0))
                if a > bend[y][x][2]:
                    bend[y][x] = (int(128 - 120 * dx), int(128 - 120 * dy), a)
    px = []
    for y in range(size - 1, -1, -1):       # (rows bottom-up)
        for x in range(size):
            r, g, a = bend[y][x]
            px.append(bytes((128, g, r, a)))
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, size, size, 32, 0x08)
    return header + b''.join(px)


def ping_wav():
    rate, n = 22050, 3300                   # 0.15 s
    samples = b''.join(struct.pack('<h', int(12000 * math.sin(2 * math.pi * 880 * i / rate) * (1 - i / n)))
                       for i in range(n))
    return (b'RIFF' + struct.pack('<I', 36 + len(samples)) + b'WAVEfmt '
            + struct.pack('<IHHIIHH', 16, 1, 1, rate, rate * 2, 2, 16) + b'data' + struct.pack('<I', len(samples))
            + samples)


def find_toolset(arch):
    """(cl, environment) for arch ('x86' / 'x64'), or SystemExit naming what is missing."""
    if os.environ.get('VSCMD_ARG_TGT_ARCH') == arch:       # a developer prompt for this machine type
        cl = shutil.which('cl.exe')
        if cl:
            return cl, dict(os.environ)
    vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                           r'Microsoft Visual Studio\Installer\vswhere.exe')
    if not os.path.exists(vswhere):
        raise SystemExit('build_samples: vswhere.exe not found (%s): install Visual Studio 2022 (or its Build Tools) '
                         "with 'Desktop development with C++', or run this from a developer prompt" % vswhere)
    r = subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                        'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'],
                       capture_output=True, text=True, errors='replace')
    vcvars = os.path.join(r.stdout.strip(), 'VC', 'Auxiliary', 'Build', 'vcvarsall.bat')
    if not r.stdout.strip() or not os.path.exists(vcvars):
        raise SystemExit('build_samples: no Visual Studio with the C++ x86/x64 tools found: install the workload '
                         "'Desktop development with C++', or run this from a developer prompt")
    r = subprocess.run('"%s" %s >nul && set' % (vcvars, arch), shell=True, capture_output=True, text=True,
                       errors='replace')
    env = dict(line.split('=', 1) for line in r.stdout.splitlines() if '=' in line and not line.startswith('='))
    cl = shutil.which('cl.exe', path=env.get('Path') or env.get('PATH'))
    if r.returncode or not cl:
        raise SystemExit('build_samples: %s %s failed:\n%s%s' % (vcvars, arch, r.stdout[-2000:], r.stderr))
    return cl, env


def build(out, werror=False, arch='x86', toolset=None):
    """Builds the samples into out for arch; toolset (cl, environment) overrides find_toolset (the ModApi test passes
    the project's pinned toolset).  Returns 0, or prints the compiler output and returns 1."""
    cl, env = toolset or find_toolset(arch)
    os.makedirs(out, exist_ok=True)
    obj = os.path.join(out, 'obj')
    os.makedirs(obj, exist_ok=True)
    for name in SAMPLES:
        src = os.path.join(HERE, name, name + '.c')
        dll = os.path.join(out, name + '.sh3mod.dll')
        flags = ['/nologo', '/LD', '/O2', '/W4', '/MD', '/I' + MODAPI] + (['/WX'] if werror else [])
        r = subprocess.run([cl] + flags + ['/Fo' + obj + '\\', '/Fe' + dll, src, '/link', '/NOIMPLIB', '/NOEXP'],
                           cwd=out, env=env, capture_output=True, text=True, errors='replace')
        if r.returncode or not os.path.exists(dll):
            print(r.stdout)
            print('build_samples: %s failed' % name)
            return 1
    folder = os.path.join(out, 'hud_sample')
    os.makedirs(folder, exist_ok=True)
    shutil.copyfile(os.path.join(HERE, 'hud_sample', 'settings.ini'), os.path.join(folder, 'settings.ini'))
    open(os.path.join(folder, 'compass.tga'), 'wb').write(compass_tga())
    open(os.path.join(folder, 'ping.wav'), 'wb').write(ping_wav())
    for name in ('filter_demo', 'weather_sample', 'world_sample', 'prize_sample', 'campaign_sample', 'career_sample',
                 'radio_sample', 'director_sample'):     # (their settings files)
        folder = os.path.join(out, name)
        os.makedirs(folder, exist_ok=True)
        shutil.copyfile(os.path.join(HERE, name, 'settings.ini'), os.path.join(folder, 'settings.ini'))
    os.makedirs(os.path.join(out, 'selftest_sample'), exist_ok=True)   # (its tally's folder)
    folder = os.path.join(out, 'graphics_sample')
    os.makedirs(folder, exist_ok=True)
    open(os.path.join(folder, 'drops.tga'), 'wb').write(drops_tga())
    shutil.rmtree(obj, ignore_errors=True)
    return 0


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 1:
        print(__doc__)
        return 2
    arch = 'x64' if '--x64' in sys.argv else 'x86'
    r = build(os.path.abspath(args[0]), '--werror' in sys.argv, arch)
    if not r:
        print('build_samples: %s -> %s' % (arch, os.path.abspath(args[0])))
    return r


if __name__ == '__main__':
    sys.exit(main())
