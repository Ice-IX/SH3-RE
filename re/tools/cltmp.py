r"""cl's TMP/TEMP: one fixed-length, per-process scratch directory for every cl.exe run.

The LENGTH of the TMP path cl sees changes c1xx's heap layout (the .pch gets one 64 KB block more
or less) and with it pointer-ordered output: SimData StdAfx.obj's adjustor thunks rotate by class
family in bands of ~16 characters (22..32, 33..48, 49..60, ...; docs/simdata.md "Tenth pass",
docs/cl-emission-order.md).  A TMP whose length depends on the pid, the caller's root directory or
the user's %TEMP% makes a build nondeterministic, so every cl.exe invocation in re/ (tools,
layouts, tests) gets its TMP and TEMP from this module, always exactly TMP_LEN characters long.

TMP_LEN = 34 is the length sh3match.make_workdir('cl') produced in the common case
(E:\SH3\build\tmp\cl.<5-digit pid>.<8 random chars>), i.e. what every relink residue and match
report was measured with.  The original build's TMP is unknown; this length is the reference and
must never vary per TU (docs/decomp-guide.md).

    with cltmp.tmpdir() as t:                       # E:\SH3\build\tmp\cl.01234.abcdefgh
        subprocess.run([cl, ...], env=cltmp.env(t, my_env))
    r = cltmp.run([cl, ...], env=my_env, ...)       # the same in one call

The directory name is <tag>.<pid % 100000 as 5 digits>.<random filler>, the filler sized so the
whole path is TMP_LEN characters whatever the root (SH3_CLTMP_ROOT overrides the default
<SH3_ROOT>\build\tmp, i.e. E:\SH3\build\tmp).  Core library of the whole pipeline (matching,
relinking, from-source build); no command line.
It is unique per call (random filler, exclusive mkdir) and removed afterwards.

link.exe /LTCG runs the code generator (c2) in-process with link's TMP, so /LTCG links go through
run() too (relink.run_link, ltcgmatch.link).  /Yc compiles: run() deletes the exact /Fp target
first (drop_stale_pch), since cl reuses an existing .pch and keeps its old thunk order.
"""
import contextlib
import os
import random
import shutil
import subprocess

TMP_LEN = 34
ROOT = os.environ.get('SH3_CLTMP_ROOT') or os.path.join(os.environ.get('SH3_ROOT') or os.path.abspath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')), 'build', 'tmp')     # <checkout>\build\tmp
# SH3_CLTMP_ANYLEN=1 (set by build.ps1 for the functional builds of SH3-Premodernization): any root, and a
# TMP of root + an 8-character unique name.  The generated code may then differ in order between machines;
# the functional builds do not need byte-identical output.  The matching / relink tools and re/tests leave
# it unset and keep the fixed TMP_LEN.
ANY_LEN = os.environ.get('SH3_CLTMP_ANYLEN') == '1'
_CHARS = 'abcdefghijklmnopqrstuvwxyz0123456789_'


def make(tag='cl', root=None, pid=None, length=TMP_LEN):
    """Create and return a fresh directory whose full path is exactly `length` characters (the
    caller removes it; tmpdir() does that).  `pid` and `length` exist for tests only."""
    root = os.path.abspath(root or ROOT)
    pid = os.getpid() if pid is None else pid
    head = os.path.join(root, '%s.%05d.' % (tag, pid % 100000))
    if ANY_LEN and length == TMP_LEN:
        length = len(head) + 8          # SH3_CLTMP_ANYLEN: no fixed length
    n = length - len(head)
    if n < 4:
        raise ValueError('cltmp: root %r too long for a %d-character TMP' % (root, length))
    os.makedirs(root, exist_ok=True)
    rng = random.SystemRandom()
    for _ in range(1000):
        p = head + ''.join(rng.choice(_CHARS) for _ in range(n))
        try:
            os.mkdir(p)
        except FileExistsError:
            continue
        assert len(p) == length
        return p
    raise FileExistsError('cltmp: no free name below %s' % root)


@contextlib.contextmanager
def tmpdir(tag='cl', **kw):
    """A make() directory, removed on exit."""
    p = make(tag, **kw)
    try:
        yield p
    finally:
        shutil.rmtree(p, ignore_errors=True)


def env(tmp, base=None):
    """`base` (default os.environ; e.g. a caller's dict with INCLUDE/PATH) with TMP and TEMP set
    to `tmp`."""
    e = dict(os.environ if base is None else base)
    e['TMP'] = e['TEMP'] = tmp
    return e


def pch_target(args, cwd=None):
    """The exact .pch file a /Yc command line writes: its /Fp<file>, made absolute against `cwd`
    (default: the current directory).  None without /Yc, without /Fp (cl's default name is not
    guessed) or when /Fp names a directory (ends in a path separator)."""
    args = [a for a in args if isinstance(a, str)]
    if not any(a[:3] in ('/Yc', '-Yc') for a in args):
        return None
    fp = None
    for a in args:
        if a[:3] in ('/Fp', '-Fp'):
            fp = a[3:].strip('"')
    if not fp or fp.endswith(('\\', '/')):
        return None
    return os.path.normpath(os.path.join(cwd or os.getcwd(), fp))


def drop_stale_pch(args, cwd=None):
    """Delete the /Fp target of a /Yc command line (that one file only) if it exists.  /Yc over an
    existing .pch is history-dependent: cl reuses the old file and keeps the thunk order of the
    TMP it was made under, whatever its TMP now is (docs/simdata.md "Tenth pass", correction).
    run() calls this; callers of tmpdir()/env() that run a /Yc compile must call it too."""
    p = pch_target(args, cwd)
    if p and os.path.isfile(p):
        os.remove(p)
    return p


def run(args, env=None, tag='cl', **kw):
    """subprocess.run(args, **kw) for a cl.exe (or link.exe /LTCG: c2 runs inside link) command
    line, with TMP/TEMP merged into `env` (default os.environ) pointing at a private fixed-length
    directory removed afterwards.  A /Yc compile first loses its stale /Fp target (drop_stale_pch)."""
    drop_stale_pch(args, kw.get('cwd'))
    with tmpdir(tag) as t:
        return subprocess.run(args, env=_env(t, env), **kw)


_env = env
