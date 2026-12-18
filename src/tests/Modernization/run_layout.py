r"""run_layout.py [--vs2022]: layout invariants of the modernization's UI scaling on the menu data the game ships
(TEST_PLAN.md T7; test_mod_layout.cpp has the invariants).

For each install found (read only, never copied; an absent folder is skipped):
    Steam    E:\SteamLibrary\steamapps\common\Silent Hunter 3   (env SH3_GAME)    UILayoutSize 1024,768
    GWX      E:\SH3\GWX                                         (env SH3_GWX)     UILayoutSize 1920,1080
    OneAlex  E:\SH3\OneAlex Extended 1.5.2                      (env SH3_ONEALEX) UILayoutSize 1920,1080
the menu file data\Menu\menu_1024_768.ini is read (ItemID, ParentID, Pos of every item; the absolute rectangle is
the sum of the parents' positions, as MenuItem::GetAbsPos adds them) together with the loading routes (every
media.cfg [Loading] Path, and the LoadingPathDefault of the install's profile), written to build\<tc>\layout_<name>.txt
and checked by test_mod_layout.exe (ModCalc.cpp linked as the exe has it).  The UILayoutSize of each install is the
one its profile states (dist/communitypatches.ini: GWX's 1920,1080; dist/communitypatches_onealex.ini; the vanilla
1024,768 for Steam), and the file's own page rectangles must agree with it (Pos=0,<H>,<W>,<H>).
"""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import thistree  # noqa: E402,F401
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
MOD = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'Modernization')
INSTALLS = [
    ('Steam', os.environ.get('SH3_GAME', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3'), None),
    ('GWX', os.environ.get('SH3_GWX', r'E:\SH3\GWX'), r'dist\communitypatches.ini'),
    ('OneAlex', os.environ.get('SH3_ONEALEX', r'E:\SH3\OneAlex Extended 1.5.2'), r'dist\communitypatches_onealex.ini'),
]
VANILLA = {'UILayoutSize': '1024,768', 'LoadingPathDefault': '59,690,250,690,550,690'}     # ModCalc / CP vanilla


def profile_value(profile, section, key):
    if not profile:
        return VANILLA[key]
    sec = None
    for line in open(os.path.join(ROOT, profile), encoding='latin-1'):
        line = line.strip()
        m = re.match(r'^\[(\w+)\]', line)
        if m:
            sec = m.group(1)
        elif sec == section and line.startswith(key + '='):
            return line.split('=', 1)[1].split(';')[0].strip()
    raise SystemExit('%s: no [%s] %s' % (profile, section, key))


def read_menu(path):
    items, order, sec = {}, [], None
    cur = None
    for line in open(path, encoding='latin-1'):
        line = line.rstrip('\r\n')
        m = re.match(r'^\[(.*)\]', line)
        if m:
            sec = m.group(1)
            cur = {}
            order.append((sec, cur))
            continue
        if cur is not None and '=' in line and not line.lstrip().startswith(';'):
            k, v = line.split('=', 1)
            cur.setdefault(k.strip(), v.split(';')[0].strip())
    byid = {}
    for sec, d in order:
        if 'ItemID' not in d or 'Pos' not in d:
            continue
        try:
            iid = int(d['ItemID'], 0)
            pid = int(d.get('ParentID', '0') or '0', 0)
            pos = [float(x) for x in d['Pos'].split(',')[:4]]
        except ValueError:
            continue
        if len(pos) == 4 and iid not in byid:
            byid[iid] = (sec, pid, pos)
    out, broken = [], 0
    for iid, (sec, pid, pos) in byid.items():
        x, y = pos[0], pos[1]
        seen, p = {iid}, pid
        ok = True
        while p:
            if p in seen or p not in byid:
                ok = False
                break
            seen.add(p)
            _, pp, ppos = byid[p]
            x += ppos[0]
            y += ppos[1]
            p = pp
        if ok:
            out.append((x, y, pos[2], pos[3], sec))
        else:
            broken += 1
    return out, broken


def routes(root, default):
    pts = []
    d = default.split(',')
    for i in range(0, len(d) - 1, 2):
        pts.append((float(d[i]), float(d[i + 1]), 'LoadingPathDefault'))
    for base, _, files in os.walk(os.path.join(root, 'data')):
        for f in files:
            if f.lower() != 'media.cfg':
                continue
            p = os.path.join(base, f)
            sec = None
            for line in open(p, encoding='latin-1'):
                line = line.strip()
                m = re.match(r'^\[(\w+)\]', line)
                if m:
                    sec = m.group(1).lower()
                elif sec == 'loading' and line.lower().startswith('path='):
                    for tok in line.split('=', 1)[1].split(';')[0].split():
                        xy = tok.split(',')
                        if len(xy) == 2:
                            pts.append((float(xy[0]), float(xy[1]), os.path.relpath(p, root).replace(' ', '_')))
    return pts


def build(use_vs, out):
    cfg = json.load(open(os.path.join(MOD, 'build.json')))
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + \
        ['/D' + d for d in cfg.get('defines', []) + ['MOD_ENABLED']] + ['/EHsc']
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cl, extra = os.path.join(VC, 'bin', 'cl.exe'), []
    os.makedirs(out, exist_ok=True)
    if use_vs:
        import vs2022
        flags = vs2022.fix_flags(flags)
        env, cl = vs2022.tools()['env'], vs2022.cl()
        ftol = os.path.join(out, 'ftol_compat.obj')
        r = vs2022.run([cl, '/nologo', '/c', '/O2', '/MT'] + vs2022.compile_flags() +
                       ['/Fo' + ftol, vs2022.vs_toolset.FTOL_COMPAT], out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        extra = [ftol]
    exe = os.path.join(out, 'test_mod_layout.exe')
    r = subprocess.run([cl] + flags + ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, 'test_mod_layout.cpp'),
                                       os.path.join(MOD, 'ModCalc.cpp')] + extra + ['kernel32.lib'],
                       env=env, capture_output=True, text=True, cwd=out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr + '\ntest_mod_layout: BUILD FAILED')
    return exe


def main(argv=()):
    use_vs = '--vs2022' in argv
    out = os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022') if use_vs else '', 'layout')
    exe = build(use_vs, out)
    files, bad = [], 0
    for name, root, profile in INSTALLS:
        menu = os.path.join(root, 'data', 'Menu', 'menu_1024_768.ini')
        if not os.path.exists(menu):
            print('SKIP %s: %s not found' % (name, menu))
            continue
        lw, lh = [int(v) for v in profile_value(profile, 'Display', 'UILayoutSize').split(',')]
        pages = sum(1 for line in open(menu, encoding='latin-1') if line.strip() == 'Pos=0,%d,%d,%d' % (lh, lw, lh))
        if not pages:
            print('FAIL %s: no page rectangle Pos=0,%d,%d,%d in the menu file: the profile\'s UILayoutSize %d,%d is '
                  'not the size the file is made for' % (name, lh, lw, lh, lw, lh))
            bad += 1
        elems, broken = read_menu(menu)
        pts = routes(root, profile_value(profile, 'Misc', 'LoadingPathDefault'))
        p = os.path.join(out, 'layout_%s.txt' % name)
        with open(p, 'w', encoding='latin-1', newline='\n') as f:
            f.write('L %d %d %d %s\n' % (lw, lh, lh, name))
            for x, y, w, h, sec in elems:
                f.write('E %r %r %r %r %s\n' % (x, y, w, h, sec))
            for x, y, src in pts:
                f.write('P %r %r %s\n' % (x, y, src))
        print('%s: %d items read, %d with a missing or cyclic parent (skipped), %d page rectangles of %dx%d, %d route '
              'points' % (name, len(elems), broken, pages, lw, lh, len(pts)))
        files.append(p)
    if not files:
        print('no install found: nothing checked')
        return 0
    r = subprocess.run([exe] + files, capture_output=True, text=True, cwd=out)
    print(r.stdout.strip())
    return 1 if r.returncode or bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
