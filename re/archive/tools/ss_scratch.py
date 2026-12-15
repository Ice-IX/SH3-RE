"""Scratch copy of a plugin project for relink experiments (SH3Sound, EffectManagers).

Creates E:\\SH3\\build\\ss_scratch\\<name>\\<Project> as a copy of
silenthunter3\\src\\<Project>, with a directory junction for every sibling project directory
(Kernel, Utils, ...) next to it, so that "../Kernel/Kernel.h" and `/I ../Utils/` resolve exactly as
in the real tree and `__FILE__` strings keep their spelling (the TUs are compiled as ".\\X.cpp").

The layouts read the copy through an environment override:
  SH3SOUND_PROJECT        layouts/sh3sound.py
  EFFECTMANAGERS_PROJECT  layouts/effectmanagers.py

  python re/tools/ss_scratch.py make  <Project> <name>       (prints the project path)
  python re/tools/ss_scratch.py relink <Project> <name> [--out DIR]   residue of the copy
  python re/tools/ss_scratch.py drop  <name>
<name>\\tus.txt (comma-separated TU list) sets EFFECTMANAGERS_TUS for the relink.
"""
import os
import re
import shutil
import subprocess
import sys

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
ROOT = r'E:\SH3\build\ss_scratch'
LAYOUT = {'SH3Sound': ('SH3SOUND_PROJECT', r'E:\SH3\re\layouts\sh3sound.py'),
          'EffectManagers': ('EFFECTMANAGERS_PROJECT', r'E:\SH3\re\layouts\effectmanagers.py'),
          'anim': ('ANIM_PROJECT', r'E:\SH3\re\layouts\anim.py'),
          'Particles': ('PARTICLES_PROJECT', r'E:\SH3\re\layouts\particles.py'),
          'camera': ('CAMERAMANAGER_PROJECT', r'E:\SH3\re\layouts\cameramanager.py'),
          'EventCamera': ('EVENTCAMERA_PROJECT', r'E:\SH3\re\layouts\eventcamera.py'),
          'StateMachineCtl': ('STATEMACHINECTL_PROJECT', r'E:\SH3\re\layouts\statemachinectl.py'),
          'LipsSync': ('LIPSSYNC_PROJECT', r'E:\SH3\re\layouts\lipssync.py')}


def make(project, name, fresh=True):
    """Create (fresh: recreate) the scratch copy with junctions to the sibling projects; its path."""
    base = os.path.join(ROOT, name)
    dst = os.path.join(base, project)
    if fresh and os.path.isdir(dst):
        shutil.rmtree(dst)
    os.makedirs(base, exist_ok=True)
    for d in os.listdir(SRC):
        p = os.path.join(SRC, d)
        q = os.path.join(base, d)
        if d == project or not os.path.isdir(p) or os.path.exists(q):
            continue
        subprocess.run(['cmd', '/c', 'mklink', '/J', q, p], capture_output=True)
    if not os.path.isdir(dst):
        shutil.copytree(os.path.join(SRC, project), dst)
    return dst


def relink(project, name, out=None):
    """Relink the copy through its layout (project env override); differing bytes or None."""
    var, layout = LAYOUT[project]
    dst = os.path.join(ROOT, name, project)
    out = out or os.path.join(ROOT, name, '_out')
    env = dict(os.environ, **{var: dst})
    tus = os.path.join(ROOT, name, 'tus.txt')       # optional TU list (EFFECTMANAGERS_TUS)
    if project == 'EffectManagers' and os.path.exists(tus):
        env['EFFECTMANAGERS_TUS'] = open(tus).read().strip()
    p = subprocess.run([sys.executable, r'E:\SH3\re\tools\relink.py', layout, '--out', out],
                       capture_output=True, text=True, env=env)
    m = re.search(r'(\d+) differing bytes', p.stdout + p.stderr)
    if not m:
        sys.stderr.write((p.stdout + p.stderr)[-3000:])
    return int(m.group(1)) if m else None


def drop(name):
    """Delete the scratch copy (junctions removed first so the live projects are never touched)."""
    base = os.path.join(ROOT, name)
    if not os.path.isdir(base):
        return
    for d in os.listdir(base):
        q = os.path.join(base, d)
        if os.path.isdir(q) and os.path.realpath(q) != os.path.abspath(q):   # junction
            os.rmdir(q)
    shutil.rmtree(base, ignore_errors=True)


def main(argv):
    if argv[0] == 'make':
        print(make(argv[1], argv[2]))
    elif argv[0] == 'relink':
        out = argv[argv.index('--out') + 1] if '--out' in argv else None
        print(relink(argv[1], argv[2], out), 'differing bytes')
    elif argv[0] == 'drop':
        drop(argv[1])


if __name__ == '__main__':
    main(sys.argv[1:])
