r"""dxsdk_jun10.py --exe DXSDK_Jun10.exe [--tools DIR | --dest DIR] [--check]

The setup step for D3DX (STAGE3A_WORKPLAN decision 2): the June 2010 DirectX SDK's D3DX headers and the
x86 / x64 import libraries of d3dx9_43.dll, extracted from Microsoft's DXSDK_Jun10.exe the same way on every
machine.  The exe is never run.  Its two MSCF cabinets are carved out of it (found by their headers and
checked by SHA-256), then Windows' own expand.exe extracts only these patterns:

    d3dx9*.h   d3dx9math.inl   dxsdkver.h   d3dx9.lib

That gives 14 files (11 + 1 + 1 + Lib\x86 and Lib\x64 d3dx9.lib), all from the first cabinet's
DXSDK\Include and DXSDK\Lib.  They are verified by SHA-256 and copied to

    <dest>\Include\d3dx9.h, d3dx9anim.h, ..., d3dx9math.inl, dxsdkver.h
    <dest>\Lib\x86\d3dx9.lib
    <dest>\Lib\x64\d3dx9.lib

dest: --dest, else <tools>\dxsdk_jun10 with tools = --tools, else %SH3_TOOLS%, else sh3paths.ini tools, else <repo>\tools.
The exe: --exe, else %SH3_DXSDK_JUN10_EXE%, else %USERPROFILE%\Downloads\DXSDK_Jun10.exe.
(Microsoft's download: DirectX SDK (June 2010), DXSDK_Jun10.exe, 599,455,936 bytes, SHA-256 below.)

A dest whose files all verify is left alone (exit 0).  A dest that holds any of the 14 files with another
content is not touched (exit 1): the script never overwrites an existing file.  --check only verifies dest.
Nothing in the SDK is run; the work folder (dest\..\_dxsdk_jun10_work, removed afterwards) holds the
carved cabinets and expand's output.
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

EXE_NAME = 'DXSDK_Jun10.exe'
EXE_SIZE = 599455936
EXE_SHA256 = '705271dc83bfee54d9b94e028426e288d5f070784b7446d164f48ecfbb2a02cb'

# The two cabinets inside the exe: (offset, size, SHA-256).  The second one (the installer's own files:
# setup.exe's helpers, the redistributables) holds none of the files below; it is carved and checked
# all the same, so that the exe's layout is confirmed as a whole.
CABINETS = [
    (0x0005f800, 512847737, '9338bd388286629906d56a7198bb24da0db0330ae232e101640e1798280215e0'),
    (0x1e976779, 86207903, '8db5d4f2aeec07596fa081fac5aa1e6d31aeb2d0ab21fdf3d153898e7312cf86'),
]

PATTERNS = ['d3dx9*.h', 'd3dx9math.inl', 'dxsdkver.h', 'd3dx9.lib']

# dest-relative path -> (path inside the cabinet, size, SHA-256)
FILES = {
    'Include/d3dx9.h':        ('DXSDK/Include/d3dx9.h', 1937, '7b20fea554f2aaef744d17e31ddf303b7c6b4bd4c8d279bad8cb2998781cab79'),
    'Include/d3dx9anim.h':    ('DXSDK/Include/d3dx9anim.h', 43369, '13e3d815d23e6daddde706dafef769bb40416e5c6c5ba817296377595a9716b2'),
    'Include/d3dx9core.h':    ('DXSDK/Include/d3dx9core.h', 23921, '7e360611940e9520c9dd983dbe9e48a78df8b723d95de1a57a63580de52a0207'),
    'Include/d3dx9effect.h':  ('DXSDK/Include/d3dx9effect.h', 42312, '72d6665d54c425b8a99fe0716518b2711f7cece6a3b2f8e7c6fc307e0a3fae26'),
    'Include/d3dx9math.h':    ('DXSDK/Include/d3dx9math.h', 59604, '27ac937a3eb64f9ed917a4265ac4e1f6817a94bd15ca7a5cc1eb63c2cb9ea1d9'),
    'Include/d3dx9math.inl':  ('DXSDK/Include/d3dx9math.inl', 45267, '51ae36e6cbec27c7ecd8be77b9587ca6e32e541228e8580a20bad08c5289abf6'),
    'Include/d3dx9mesh.h':    ('DXSDK/Include/d3dx9mesh.h', 128409, '9430487b9a0f6cbbb6839e27811bb70bbcd2d958666fc75c8da9d20ccc60bc41'),
    'Include/d3dx9shader.h':  ('DXSDK/Include/d3dx9shader.h', 39300, '235bf935a1381c68d0847cfb8d5422f33cdd92d33acee5a59befeef6afad78d4'),
    'Include/d3dx9shape.h':   ('DXSDK/Include/d3dx9shape.h', 7943, '481ce5fc79bba00750dce857e6d0507cb0b7b82013bcea1728b1abfdc5fe9a7b'),
    'Include/d3dx9tex.h':     ('DXSDK/Include/d3dx9tex.h', 61840, '64dfa1f26d6df792f6cf261c79f737e6e5c7670787ba6abfe0f76aba348e9422'),
    'Include/d3dx9xof.h':     ('DXSDK/Include/d3dx9xof.h', 12012, '145c211ccbcd880f411195e66881a9172df52ac495f309dc7c97875ba73d3c55'),
    'Include/dxsdkver.h':     ('DXSDK/Include/dxsdkver.h', 486, '2863f617e58597bd8ee5971101b99be23a0b59bbefe6ae985dc8b723b1f75e70'),
    'Lib/x86/d3dx9.lib':      ('DXSDK/Lib/x86/d3dx9.lib', 87600, '0b1cd009d5e5ed15080c4d7ad0245a273242da07e0747921e80ac3ccf9bc0fc2'),
    'Lib/x64/d3dx9.lib':      ('DXSDK/Lib/x64/d3dx9.lib', 81324, '3ffdfb74ad1aa478bfdec55a18050c24b05867349bd2b427958f09b41acf6545'),
}


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for blk in iter(lambda: f.read(1 << 20), b''):
            h.update(blk)
    return h.hexdigest()


def native(rel):
    return rel.replace('/', os.sep)


def check_dest(dest):
    """(ok, missing, wrong): the dest-relative paths that are missing / have another SHA-256."""
    missing, wrong = [], []
    for rel, (_, size, h) in FILES.items():
        p = os.path.join(dest, native(rel))
        if not os.path.isfile(p):
            missing.append(rel)
        elif os.path.getsize(p) != size or sha256_file(p) != h:
            wrong.append(rel)
    return not missing and not wrong, missing, wrong


def find_cabinets(exe):
    """[(offset, size)] of every MSCF 1.3 cabinet header in the exe (scanned, not assumed)."""
    import mmap
    found = []
    with open(exe, 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        _scan(data, found)
    return found


def _scan(data, found):
    i = 0
    while True:
        i = data.find(b'MSCF\0\0\0\0', i)
        if i < 0:
            break
        cb, = struct.unpack_from('<I', data, i + 8)
        vmin, vmaj = data[i + 24], data[i + 25]
        if vmaj == 1 and vmin == 3 and i + cb <= len(data):
            found.append((i, cb))
            i += cb
        else:
            i += 4


def expand_exe():
    p = os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32', 'expand.exe')
    if not os.path.isfile(p):
        raise RuntimeError('Windows expand.exe not found: %s' % p)
    return p


def _rmtree(path):
    """rmtree that also removes the read-only files expand.exe writes (the cabinet's attributes)."""
    import stat

    def onerr(func, p, _):
        os.chmod(p, stat.S_IWRITE)
        func(p)
    if os.path.exists(path):
        if sys.version_info >= (3, 12):
            shutil.rmtree(path, onexc=onerr)
        else:
            shutil.rmtree(path, onerror=onerr)


def extract(exe, dest, log=print):
    if os.path.getsize(exe) != EXE_SIZE:
        raise RuntimeError('%s: %d bytes, not %d' % (exe, os.path.getsize(exe), EXE_SIZE))
    h = sha256_file(exe)
    if h != EXE_SHA256:
        raise RuntimeError('%s: SHA-256 %s, not %s' % (exe, h, EXE_SHA256))
    log('  ok  %s (SHA-256 verified)' % exe)
    cabs = find_cabinets(exe)
    if [(o, s) for o, s in cabs] != [(o, s) for o, s, _ in CABINETS]:
        raise RuntimeError('cabinets found at %s, expected %s' %
                           (['0x%x+%d' % c for c in cabs], ['0x%x+%d' % c[:2] for c in CABINETS]))
    work = os.path.join(os.path.dirname(os.path.abspath(dest)), '_dxsdk_jun10_work')
    _rmtree(work)
    os.makedirs(work)
    try:
        cab_paths = []
        with open(exe, 'rb') as f:
            for n, (off, size, ch) in enumerate(CABINETS):
                f.seek(off)
                blob = f.read(size)
                if hashlib.sha256(blob).hexdigest() != ch:
                    raise RuntimeError('cabinet %d (0x%x) has another SHA-256' % (n, off))
                p = os.path.join(work, 'cab%d.cab' % n)
                with open(p, 'wb') as o:
                    o.write(blob)
                cab_paths.append(p)
                log('  ok  cabinet %d: 0x%x, %d bytes (SHA-256 verified)' % (n, off, size))
        out = os.path.join(work, 'out')
        os.makedirs(out)
        exp = expand_exe()
        for cab in cab_paths:
            for pat in PATTERNS:
                r = subprocess.run([exp, cab, '-F:' + pat, out], capture_output=True, text=True, errors='replace')
                if r.returncode:
                    raise RuntimeError('expand %s -F:%s failed:\n%s' % (cab, pat, r.stdout + r.stderr))
        got = sorted(os.path.relpath(os.path.join(dp, f), out).replace(os.sep, '/')
                     for dp, _, fn in os.walk(out) for f in fn)
        want = sorted(src for src, _, _ in FILES.values())
        if [g.lower() for g in got] != [w.lower() for w in want]:
            raise RuntimeError('expand produced %s, expected %s' % (got, want))
        for rel, (src, size, h) in FILES.items():
            p = os.path.join(out, native(src))
            if os.path.getsize(p) != size or sha256_file(p) != h:
                raise RuntimeError('extracted %s has another SHA-256' % src)
        for rel, (src, _, _) in FILES.items():
            t = os.path.join(dest, native(rel))
            if os.path.exists(t):
                continue                       # verified equal by the caller's check_dest
            os.makedirs(os.path.dirname(t), exist_ok=True)
            shutil.copyfile(os.path.join(out, native(src)), t)
    finally:
        _rmtree(work)
    ok, missing, wrong = check_dest(dest)
    if not ok:
        raise RuntimeError('after extraction: missing %s, different %s' % (missing, wrong))


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--exe', help='DXSDK_Jun10.exe (default: %%SH3_DXSDK_JUN10_EXE%%, else Downloads)')
    ap.add_argument('--tools', help='the tools folder (dest = <tools>\\dxsdk_jun10)')
    ap.add_argument('--dest', help='the output folder itself')
    ap.add_argument('--check', action='store_true', help='only verify dest')
    a = ap.parse_args(argv)
    if not a.tools:
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 're', 'tools'))
        import sh3config
    tools = a.tools or sh3config.get('tools') or os.path.join(sh3config.ROOT, 'tools')
    dest = os.path.abspath(a.dest or os.path.join(tools, 'dxsdk_jun10'))
    ok, missing, wrong = check_dest(dest)
    if ok:
        print('dxsdk_jun10: %s: all %d files verify' % (dest, len(FILES)))
        return 0
    if wrong:
        print('ERROR: %s holds files with another content (not overwritten): %s' % (dest, ', '.join(wrong)))
        return 1
    if a.check:
        print('dxsdk_jun10: %s: missing %s' % (dest, ', '.join(missing)))
        return 1
    exe = a.exe or os.environ.get('SH3_DXSDK_JUN10_EXE') or \
        os.path.join(os.environ.get('USERPROFILE', ''), 'Downloads', EXE_NAME)
    if not os.path.isfile(exe):
        print('ERROR: %s not found.  Download the DirectX SDK (June 2010) from Microsoft (%s, %s bytes, '
              'SHA-256 %s) and pass --exe; it is only read, never run.' % (exe, EXE_NAME, '{:,}'.format(EXE_SIZE),
                                                                        EXE_SHA256))
        return 1
    try:
        extract(exe, dest)
    except RuntimeError as e:
        print('ERROR: %s' % e)
        return 1
    print('dxsdk_jun10: %s: %d files extracted and verified' % (dest, len(FILES)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
