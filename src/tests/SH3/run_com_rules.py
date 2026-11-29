r"""run_com_rules.py [--keep]: the differential test of SH3/Pages/ComAccountRules.h (stage 3a WP6, decision 7).

ATL 14 (VS2022) has no atlrx.h, so the VS2022 build of CPageComMain::Validate (SH3/Pages/PageComMain.cpp) checks the
account name, password and e-mail with ComAccountRules.h instead of CAtlRegExp.  This test feeds the same samples to
  * com_rules\com_rules_atl.cpp: the three original patterns with the real ATL 7.1 atlrx.h, built by VC7.1
    (<tools>\vs2003\atlmfc\include, read only), and
  * com_rules\com_rules_new.cpp: ComAccountRules.h, built by the pinned VS2022 toolset (and by VC7.1 too),
and requires identical answers on every sample.  The samples: hand-picked cases, every string of up to 5 characters
over a 9-character alphabet, every byte 0x01..0x7f alone / after a valid prefix / inside a valid e-mail, and seeded
random and structured strings.  Bytes >= 0x80 are not compared: ATL 7.1 indexes its range bit field with a
sign-extended char there (out of bounds); ComAccountRules.h rejects them (its header says so).
"""
import os
import random
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import toolpaths  # noqa: E402

SRC = os.path.join(HERE, 'com_rules')
OUT = os.path.join(HERE, 'build', 'com_rules')
ATL = os.path.join(toolpaths.TOOLS, 'vs2003', 'atlmfc')
IESDK = os.path.join(toolpaths.TOOLS, 'psdk2003', 'iesdk', 'include')


def samples():
    word = 'abzAZ059_.-'
    out = ['', 'a', 'ab', 'abc', 'Abc', 'a1', 'a1b', '1ab', '_ab', 'ab_', 'a.b', 'a-b', 'a b', 'abcdefghijklmno',
           'abcdefghijklmnop', 'Kaleun', 'U-96', 'Prien_47', 'x9', '9x', '__9x__', '...a1...', 'abcdef', 'abc123',
           '123456', 'secret1', 'Secret', '-1a', 'a-1', '1-a', 'pass word1', 'p@ss1', 'a@b.c', 'a@b.cd',
           'user@example.com', 'user.name@mail.example.co.uk', 'u_ser-1.x@a-b.c-d.e', 'a@b', 'a@.b', 'a@b.',
           '@b.c', 'a@@b.c', 'a@b..c', 'a@b.-c', 'a@b-.c', 'a@b-c', 'a@b-c.d', 'a@b.c-d', 'a@b.c.d', '.a@b.c',
           '_a@b.c', 'a.@b.c', 'a_@b.c', 'a-@b.c', 'a@b_c.d', 'a@1.2', '1@2.3', 'a@b.c ', ' a@b.c', 'a@b.c\t',
           'A@B.C', 'ab@cd@ef.gh', 'name@domain', 'name@domain.', 'name@-domain.com', 'name@domain-.com',
           'name@do--main.com', 'name@do-.main.com', 'name@do.-main.com', 'n@d.c.', 'n@d.c-', 'n@d-c.e-f.g']
    alpha = 'aZ5_.-@ !'
    cur = ['']
    for n in range(5):
        cur = [s + c for s in cur for c in alpha]
        out += cur
    for b in range(1, 128):
        c = chr(b)
        if c == '\n':
            continue
        out += [c, 'ab' + c, 'a1' + c, c + 'ab1', 'ab' + c + 'c1', 'ab' + c + '@cd.ef', 'ab@cd' + c + 'ef.gh',
                'ab@cd.e' + c + 'f', 'ab@cd.ef' + c]
    rnd = random.Random(1937)
    for _ in range(40000):
        out.append(''.join(rnd.choice(word + '@ !') for _ in range(rnd.randint(1, 14))))
    for _ in range(20000):   # structured e-mail addresses with mutations
        def run(k):
            return ''.join(rnd.choice('abZ09') for _ in range(rnd.randint(1, k)))
        local = run(4) + ''.join(rnd.choice('_.-a1') for _ in range(rnd.randint(0, 4)))
        dom = run(4) + ''.join(rnd.choice('.-') + run(3) for _ in range(rnd.randint(0, 3)))
        s = local + '@' + dom + rnd.choice(['.', '-', '.', '_', '']) + run(4)
        if rnd.random() < 0.3:
            i = rnd.randint(0, len(s))
            s = s[:i] + rnd.choice('.-_@a1 ') + s[i:]
        if rnd.random() < 0.15 and len(s) > 1:
            i = rnd.randrange(len(s))
            s = s[:i] + s[i + 1:]
        out.append(s)
    for _ in range(20000):   # passwords
        out.append(''.join(rnd.choice('aZ09_.-') for _ in range(rnd.randint(1, 18))))
    return out


def vc71(src, exe, extra_inc=(), extra_lib=(), libs=()):
    env = dict(os.environ, INCLUDE=os.pathsep.join(list(extra_inc) + SYSTEM_INCLUDES),
               LIB=os.pathsep.join(list(extra_lib) + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cmd = [os.path.join(VC, 'bin', 'cl.exe'), '/nologo', '/O2', '/MT', '/EHsc', '/W3', '/DWIN32', '/DNDEBUG',
           '/Fo' + OUT + '\\', '/Fe' + exe, src] + list(libs)
    r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=OUT)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr + '\nVC7.1 build failed: ' + src)


def vs22(src, exe):
    import vs2022
    obj = os.path.join(OUT, 'vs_' + os.path.splitext(os.path.basename(src))[0] + '.obj')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/MD', '/EHsc'] + vs2022.compile_flags() +
                   ['/Fo' + obj, '/Fe' + exe, src], OUT)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr + '\nVS2022 build failed: ' + src)


def answers(exe, data):
    r = subprocess.run([exe], input=data, capture_output=True, timeout=1800)
    if r.returncode:
        raise SystemExit('%s exited with %d' % (exe, r.returncode))
    return r.stdout.decode('ascii').split()


def main():
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    smp = samples()
    data = ''.join(s.encode('latin1').hex() + '\n' for s in smp).encode('ascii')
    atl = os.path.join(OUT, 'com_rules_atl.exe')
    vc71(os.path.join(SRC, 'com_rules_atl.cpp'), atl, [os.path.join(ATL, 'include'), IESDK],
         [os.path.join(ATL, 'lib')])
    new71 = os.path.join(OUT, 'com_rules_new_vc71.exe')
    vc71(os.path.join(SRC, 'com_rules_new.cpp'), new71)
    new22 = os.path.join(OUT, 'com_rules_new_vs2022.exe')
    vs22(os.path.join(SRC, 'com_rules_new.cpp'), new22)
    ref = answers(atl, data)
    fails = 0
    for name, exe in (('ComAccountRules.h (VS2022)', new22), ('ComAccountRules.h (VC7.1)', new71)):
        got = answers(exe, data)
        bad = [i for i in range(len(smp)) if got[i] != ref[i]]
        print('%s against ATL 7.1 atlrx.h (VC7.1): %d samples, %d differ' % (name, len(smp), len(bad)))
        for i in bad[:20]:
            print('  %r: atl %s new %s' % (smp[i], ref[i], got[i]))
        fails += bool(bad) or len(got) != len(ref)
    acc = [sum(a[k] == '1' for a in ref) for k in range(3)]
    print('accepted by ATL: name %d, password %d, e-mail %d (of %d)' % (acc[0], acc[1], acc[2], len(smp)))
    if '--keep' not in sys.argv:
        shutil.rmtree(OUT, ignore_errors=True)
    print('com rules: %s' % ('FAIL' if fails else 'PASS'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
