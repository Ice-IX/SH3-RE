"""Scratch copies of CameraBehavior (and other plugin projects) for the /Yu hypothesis (cbp pass).

    python re/tools/cbp_scratch.py make  PROJECT NAME        copy (prints the project path)
    python re/tools/cbp_scratch.py pch   PROJECT NAME "<item>|<item>|..." [--tus A,B]
                                                              write a PCH variant into the copy
    python re/tools/cbp_scratch.py order IMAGE PROJECT NAME   per-object order score (cbp_order)
    python re/tools/cbp_scratch.py relink PROJECT NAME        from-source residue of the copy
    python re/tools/cbp_scratch.py reset PROJECT NAME        back to the plain (non-PCH) copy
    python re/tools/cbp_scratch.py drop  NAME

PROJECT is a path below silenthunter3\\src (camera\\CameraBehavior, Particles, SH3Sound).  The copy
lives in E:\\SH3\\build\\tmp_cbp\\<NAME>, which stands for silenthunter3\\src: every sibling directory
is a junction to the real one, the project directory (and its parents) are real directories.  NAME
is padded to 30 characters so the copy's absolute directory has the length of the original's
`e:\\ubi_projects\\silenthunter_root\\silenthunter3\\src` (51): relative-included headers keep the
length of their __FILE__ strings (the content differs: compare copies with copies only).

PCH items: any '#include ...' line, KERNEL (= Kernel.h through ../../Kernel/Kernel.h relative to the
project), PROPERTY, CBCOMMON, DELONLY (an inline operator delete), INLINES<n> (n dummy inline
functions), OPS / OPSIMP (Kernel.h with KERNEL_DEFER_OPERATORS plus the client operators as plain
inlines; OPSIMP keeps the placement new dllimport), and the options @NODEFER (drop the
KERNEL_DEFER_OPERATORS define), @DROPDEL (blank the TUs' own operator delete lines), @DROPNEW (drop
the headers' own placement new).  The TUs (default: all .cpp but Placeholder*/StdAfx) get
`#include "StdAfx.h"` prepended to line 1 (no __LINE__ moves); build.json gets the "pch" block;
StdAfx.cpp is `#include "StdAfx.h"`; the src layouts with a "pch" block link StdAfx.obj in the
place of the last Placeholder (layouts/camerabehavior_src.py).
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
ROOT = r'E:\SH3\build\tmp_cbp'
LAYOUT = {'camera\\CameraBehavior': ('CB_PROJECT', r'E:\SH3\re\layouts\camerabehavior_src.py'),
          'Particles': ('PARTICLES_PROJECT', r'E:\SH3\re\layouts\particles.py'),
          'SH3Sound': ('SH3SOUND_PROJECT', r'E:\SH3\re\layouts\sh3sound.py')}


def pad(name):
    want = 51 - len(ROOT) - 1
    if len(name) > want:
        raise SystemExit('name too long')
    return name + 'x' * (want - len(name))


def make(project, name, fresh=True):
    """Create the copy: junctions for every sibling directory, real directories on the path to the
    project and a real copy of the project itself.  Returns the copy's project directory."""
    base = os.path.join(ROOT, pad(name))
    parts = project.split('\\')
    dst = os.path.join(base, *parts)
    if fresh and os.path.isdir(dst):
        shutil.rmtree(dst)
    real, cur = SRC, base
    for k, part in enumerate(parts):
        os.makedirs(cur, exist_ok=True)
        for d in os.listdir(real):
            p, q = os.path.join(real, d), os.path.join(cur, d)
            if d == part or not os.path.isdir(p) or os.path.exists(q):
                continue
            subprocess.run(['cmd', '/c', 'mklink', '/J', q, p], capture_output=True)
        real, cur = os.path.join(real, part), os.path.join(cur, part)
    if not os.path.isdir(dst):
        shutil.copytree(os.path.join(SRC, project), dst)
    return dst


def project_dir(project, name):
    return os.path.join(ROOT, pad(name), *project.split('\\'))


def render(items, project):
    """Expand the PCH item names (see the module docstring) into StdAfx.h lines."""
    up = '../' * (project.count('\\') + 1)
    out = []
    for c in items:
        if c == 'KERNEL':
            out.append('#include "%sKernel/Kernel.h"' % up)
        elif c == 'PROPERTY':
            out.append('#include "%sproperty/property.h"' % up)
        elif c == 'DELONLY':
            out.append('inline void __cdecl operator delete(void *p) { EngFree(p); }')
        elif c.startswith('INLINES'):
            out += ['inline int cbp_pch_inl%d(int x) { return x * %d + 1; }' % (i, i + 3) for i in range(int(c[7:]))]
        elif c == 'CBCOMMON':
            out.append('#include "CBCommon.h"')
        elif c in ('OPS', 'OPSIMP'):
            # Kernel.h with KERNEL_DEFER_OPERATORS, then the client operators as plain inlines
            # (OPSIMP: the placement new stays a dllimport inline as in EngOperators.h)
            out += ['#define KERNEL_DEFER_OPERATORS', '#include "%sKernel/Kernel.h"' % up,
                    'inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); }',
                    'inline void *__cdecl operator new[](unsigned int size) { return EngAlloc(size, 0, 0); }',
                    ('KERNEL_API ' if c == 'OPSIMP' else '') +
                    'inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }',
                    'inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }',
                    'inline void __cdecl operator delete(void *p) { EngFree(p); }',
                    'inline void __cdecl operator delete[](void *p) { EngFree(p); }']
        elif c:
            out.append(c)
    return out


def default_tus(dst):
    return sorted(os.path.splitext(f)[0] for f in os.listdir(dst) if f.lower().endswith('.cpp')
                  and not f.lower().startswith(('placeholder', 'stdafx')))


def write_pch(project, name, items, tus=None):
    """Write the variant into the copy, starting from the real project's files every time."""
    dst = project_dir(project, name)
    real = os.path.join(SRC, project)
    tus = tus or default_tus(real)
    opts = {c for c in items if c.startswith('@')}       # @NODEFER: drop KERNEL_DEFER_OPERATORS;
    items = [c for c in items if not c.startswith('@')]  # @DROPDEL: blank the TUs' own operator delete lines
    open(os.path.join(dst, 'StdAfx.h'), 'w', newline='').write(
        '// StdAfx.h - cbp candidate\r\n' + ''.join(l + '\r\n' for l in render(items, project)))
    open(os.path.join(dst, 'StdAfx.cpp'), 'w', newline='').write('#include "StdAfx.h"\r\n')
    for t in default_tus(real):
        b = open(os.path.join(real, t + '.cpp'), 'rb').read()
        if t in tus:
            b = b'#include "StdAfx.h" ' + b
        if '@DROPDEL' in opts:
            b = b.replace(b'inline void __cdecl operator delete(void *p) { EngFree(p); }', b'')
        open(os.path.join(dst, t + '.cpp'), 'wb').write(b)
    p1, p2 = os.path.join(dst, 'Placeholder1.cpp'), os.path.join(dst, 'Placeholder2.cpp')
    if os.path.exists(p1) and os.path.exists(p2):
        # StdAfx.obj takes Placeholder2's Rich slot; its phantom caller moves into Placeholder1.obj
        b = open(os.path.join(real, 'Placeholder1.cpp'), 'rb').read()
        open(p1, 'wb').write(b + b'#include "Placeholder2.inc"\r\n')
        os.replace(p2, os.path.join(dst, 'Placeholder2.inc'))
    if '@DROPNEW' in opts:       # Particles: ParticleGenerator.h's own placement new (EngOperators.h has it)
        for h in os.listdir(real):
            if h.lower().endswith('.h') and h.lower() != 'stdafx.h':
                b = open(os.path.join(real, h), 'rb').read()
                b2 = re.sub(rb'KERNEL_API inline void \*__cdecl operator new\(unsigned int size, char const \*file, int line\)[^\r\n]*', b'', b)
                open(os.path.join(dst, h), 'wb').write(b2)
    cfg = json.load(open(os.path.join(real, 'build.json')))
    if '@NODEFER' in opts:
        cfg['defines'] = [d for d in cfg['defines'] if d != 'KERNEL_DEFER_OPERATORS']
    cfg['pch'] = {'header': 'StdAfx.h', 'source': 'StdAfx.cpp', 'users': [t + '.cpp' for t in tus]}
    json.dump(cfg, open(os.path.join(dst, 'build.json'), 'w'), indent=1)
    return dst


def reset(project, name):
    """Back to the plain (non-PCH) copy of the real project."""
    dst = project_dir(project, name)
    real = os.path.join(SRC, project)
    for f in ('StdAfx.h', 'StdAfx.cpp'):
        if os.path.exists(os.path.join(dst, f)) and not os.path.exists(os.path.join(real, f)):
            os.remove(os.path.join(dst, f))
    for f in os.listdir(real):
        if os.path.isfile(os.path.join(real, f)):
            shutil.copyfile(os.path.join(real, f), os.path.join(dst, f))


def relink(project, name, out=None):
    """Relink the project's from-source layout against the copy (its *_PROJECT env var points at the
    copy) and return the differing byte count (None on failure).  The output dir is removed."""
    var, layout = LAYOUT[project]
    dst = project_dir(project, name)
    out = out or os.path.join(ROOT, pad(name) + '_out')
    env = dict(os.environ, **{var: dst})
    p = subprocess.run([sys.executable, r'E:\SH3\re\tools\relink.py', layout, '--out', out],
                       capture_output=True, text=True, env=env)
    m = re.search(r'(\d+) differing bytes', p.stdout + p.stderr)
    if not m:
        sys.stderr.write((p.stdout + p.stderr)[-3000:])
    shutil.rmtree(out, ignore_errors=True)
    return int(m.group(1)) if m else None


def drop(name):
    """Delete a copy, unlinking its junctions first so their targets are never touched."""
    base = os.path.join(ROOT, pad(name))
    if not os.path.isdir(base):
        return

    def walk(d):
        for e in os.listdir(d):
            q = os.path.join(d, e)
            if os.path.isjunction(q) or os.path.islink(q):
                os.rmdir(q)          # junction: remove the link only, never its target
            elif os.path.isdir(q):
                walk(q)
    walk(base)
    shutil.rmtree(base, ignore_errors=True)


def main(argv):
    tus = None
    if '--tus' in argv:
        i = argv.index('--tus'); tus = argv[i + 1].split(','); del argv[i:i + 2]
    cmd = argv[0]
    if cmd == 'make':
        print(make(argv[1], argv[2]))
    elif cmd == 'pch':
        print(write_pch(argv[1], argv[2], argv[3].split('|'), tus))
    elif cmd == 'reset':
        reset(argv[1], argv[2])
    elif cmd == 'order':
        sys.path.insert(0, HERE)
        import cbp_order
        d = project_dir(argv[2], argv[3])
        cbp_order.score(argv[1], d, tus or default_tus(d), 6, '--show' in argv)
    elif cmd == 'relink':
        print(relink(argv[1], argv[2]), 'differing bytes')
    elif cmd == 'drop':
        drop(argv[1])


if __name__ == '__main__':
    main(sys.argv[1:])
