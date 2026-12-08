r"""third_party.py [verify | extract | hashes] [--root DIR] [--downloads DIR]:
the public third-party sources the functional DLL builds compile (Sound.act's libogg / libvorbis, decision
Q10 b, and the LGPL parts of LAME 3.96.1's mpglib; docs/dll-rebuild/P11.md).  Nothing of them is in the
repository: the manifest
re/tools/data/third_party.json names each release archive (file name, URL, SHA-256), the folder it
extracts to, and the SHA-256 of every source / header file a build reads; and the static libraries the
recipes link (`tp:NAME` library tokens of dll_recipes.py): which package's sources, compiled with which
flags / defines / include folders.

Root (the extracted packages): --root, else the environment variable SH3_THIRD_PARTY, else
<SH3_ROOT>\third_party (git-ignored).  Layout: <root>\<package>\<archive's top folder>\...

Derived files (a package's `derived`): verbatim line ranges of the package's verified files, written to
<root>\<package>\<derived dir>\... and checked against their own SHA-256.  They let our TUs include parts
of a file (LAME's mpglib tables and DCTs) without a copy of them in the repository; the manifest holds
only file names, line numbers and hashes.  A build.json include `tp:<package>/<folder>` names such a
folder (toolpaths.tool_path).

  verify    every manifest file of every package below the root has its recorded SHA-256, and so has every
            derived file (exit 1 if not)
  extract   for a fresh clone (build.ps1's setup): each archive from --downloads (default <root>\_downloads)
            is checked against its SHA-256 and extracted into <root>\<package> (tar members with absolute
            paths or `..` are refused; nothing in the archive is run); the derived files are written; then
            `verify`.  An archive missing there is first looked for below each --search DIR (recursive,
            by size and SHA-256, any file name) and copied into --downloads; with --download, one still
            missing is fetched from the manifest's URL (checked by SHA-256 before it is used).  If an
            archive cannot be had, the error names its URL, size and SHA-256 and where to put it (the
            manual fallback).  A package whose tree already verifies is left alone.
  hashes    print the manifest's `files` maps recomputed from the extracted trees (maintenance only)
  --package NAME (repeatable): verify / extract only these packages (build.ps1: Sound.act's three; the
            VS2022 build's musl is not needed there)

Library use: build_lib(name, objdir, out_lib) compiles one manifest library (after verifying its
package) with the VC7.1 cl and archives it with `link /LIB`; build_dll.py calls it for `tp:NAME` tokens.
The sources are compiled as data from a verified tree; no script, makefile or configure of a package is
ever run.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402

MANIFEST = os.path.join(HERE, 'data', 'third_party.json')


def root_dir(root=None):
    return os.path.abspath(root or os.environ.get('SH3_THIRD_PARTY') or os.path.join(toolpaths.ROOT, 'third_party'))


def manifest():
    return json.load(open(MANIFEST, encoding='utf-8'))


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for blk in iter(lambda: f.read(1 << 16), b''):
            h.update(blk)
    return h.hexdigest()


def package_dir(pkg, root=None):
    m = manifest()['packages'][pkg]
    return os.path.join(root_dir(root), pkg, m['dir'])


def verify(packages=None, root=None):
    """[(package, problem)] for every manifest file missing or with another SHA-256."""
    bad = []
    for pkg, m in manifest()['packages'].items():
        if packages and pkg not in packages:
            continue
        d = package_dir(pkg, root)
        if not os.path.isdir(d):
            bad.append((pkg, 'not extracted: %s' % d))
            continue
        for rel, h in m['files'].items():
            p = os.path.join(d, rel.replace('/', os.sep))
            if not os.path.isfile(p):
                bad.append((pkg, 'missing %s' % rel))
            elif sha256(p) != h:
                bad.append((pkg, 'SHA-256 differs: %s' % rel))
        der = m.get('derived')
        if der:
            for rel, spec in der['files'].items():
                p = os.path.join(root_dir(root), pkg, der['dir'], rel.replace('/', os.sep))
                if not os.path.isfile(p):
                    bad.append((pkg, 'derived file missing (run extract): %s' % rel))
                elif sha256(p) != spec['sha256']:
                    bad.append((pkg, 'derived file SHA-256 differs: %s' % rel))
    return bad


def derive(pkg, root=None):
    """Write the package's derived files: line ranges [first, last] (1-based, inclusive) of its verified
    files, bytes unchanged.  Returns the paths written."""
    m = manifest()['packages'][pkg]
    der = m.get('derived')
    if not der:
        return []
    src = package_dir(pkg, root)
    out = []
    for rel, spec in der['files'].items():
        frm = spec['from']
        if frm not in m['files'] or sha256(os.path.join(src, frm.replace('/', os.sep))) != m['files'][frm]:
            raise RuntimeError('%s: derived %s: source %s does not verify' % (pkg, rel, frm))
        lines = open(os.path.join(src, frm.replace('/', os.sep)), 'rb').read().splitlines(True)
        data = b''.join(b''.join(lines[a - 1:b]) for a, b in spec['lines'])
        p = os.path.join(root_dir(root), pkg, der['dir'], rel.replace('/', os.sep))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(data)
        out.append(p)
    return out


def _safe_members(tf, dest):
    dest = os.path.abspath(dest)
    for mem in tf.getmembers():
        target = os.path.abspath(os.path.join(dest, mem.name))
        if not (target == dest or target.startswith(dest + os.sep)) or mem.issym() or mem.islnk():
            raise RuntimeError('refusing archive member %r' % mem.name)
        if mem.isdev():
            continue
        yield mem


def find_archive(m, search):
    """A file below one of the `search` folders with the archive's size and SHA-256 (any name), or None."""
    for top in search or ():
        if not os.path.isdir(top):
            continue
        for dp, dn, fn in os.walk(top):
            for f in sorted(fn, key=lambda n: n != m['archive']):      # the archive's own name first
                p = os.path.join(dp, f)
                try:
                    if os.path.getsize(p) != m.get('size', -1):
                        continue
                except OSError:
                    continue
                if sha256(p) == m['sha256']:
                    return p
    return None


def download(m, dest, timeout=120):
    """Fetch the archive from the manifest's URL into dest (via dest.part, checked by SHA-256 first).
    Raises RuntimeError with the reason."""
    import urllib.request
    part = dest + '.part'
    try:
        req = urllib.request.Request(m['url'], headers={'User-Agent': 'sh3-build'})
        with urllib.request.urlopen(req, timeout=timeout) as r, open(part, 'wb') as f:
            for blk in iter(lambda: r.read(1 << 16), b''):
                f.write(blk)
    except Exception as e:      # URLError, HTTPError, socket timeout, OSError
        if os.path.exists(part):
            os.remove(part)
        raise RuntimeError('download failed: %s' % e)
    h = sha256(part)
    if h != m['sha256']:
        os.remove(part)
        raise RuntimeError('the downloaded file has SHA-256 %s, not the manifest\'s' % h)
    os.replace(part, dest)


def manual_hint(pkg, m, downloads, search):
    where = ' or '.join(['a folder below ' + s for s in search or ()] + [downloads])
    return ('%s: get %s yourself from %s (%s bytes, SHA-256 %s; licence: %s) and put it into %s, then run '
            'again' % (pkg, m['archive'], m['url'], '{:,}'.format(m['size']) if 'size' in m else '?',
                       m['sha256'], m.get('licence', 'see the archive'), where))


def fetch(root=None, downloads=None, search=(), allow_download=False, log=print, packages=None):
    """Make sure <downloads> holds every package's archive whose tree does not verify yet: already there,
    copied from below a `search` folder, or (allow_download) downloaded.  Raises RuntimeError listing every
    archive that could not be had, each with the manual fallback."""
    import shutil
    root = root_dir(root)
    downloads = downloads or os.path.join(root, '_downloads')
    problems = []
    for pkg, m in manifest()['packages'].items():
        if packages and pkg not in packages:
            continue
        if os.path.isdir(package_dir(pkg, root)) and not verify([pkg], root):
            continue
        arc = os.path.join(downloads, m['archive'])
        if os.path.isfile(arc) and sha256(arc) == m['sha256']:
            continue
        found = find_archive(m, search)
        if found:
            os.makedirs(downloads, exist_ok=True)
            if os.path.abspath(found) != os.path.abspath(arc):
                shutil.copyfile(found, arc)
            log('  ok  %s: %s' % (m['archive'], found))
            continue
        why = 'not found' + (' below ' + ', '.join(search) if search else '')
        if allow_download:
            os.makedirs(downloads, exist_ok=True)
            log('  downloading %s from %s ...' % (m['archive'], m['url']))
            try:
                download(m, arc)
                log('  ok  %s: downloaded, SHA-256 verified' % m['archive'])
                continue
            except RuntimeError as e:
                why += '; ' + str(e)
        else:
            why += '; download not allowed'
        problems.append('%s (%s)\n    %s' % (m['archive'], why, manual_hint(pkg, m, downloads, search)))
    if problems:
        raise RuntimeError('third-party archive(s) missing:\n  ' + '\n  '.join(problems))


def extract(root=None, downloads=None, search=(), allow_download=False, log=print, packages=None):
    root = root_dir(root)
    downloads = downloads or os.path.join(root, '_downloads')
    fetch(root, downloads, search, allow_download, log, packages)
    for pkg, m in manifest()['packages'].items():
        if packages and pkg not in packages:
            continue
        dest = os.path.join(root, pkg)
        if os.path.isdir(os.path.join(dest, m['dir'])) and not verify([pkg], root):
            continue
        arc = os.path.join(downloads, m['archive'])
        if not os.path.isfile(arc):
            raise RuntimeError('%s: archive missing: %s (from %s)' % (pkg, arc, m['url']))
        if sha256(arc) != m['sha256']:
            raise RuntimeError('%s: archive SHA-256 differs: %s' % (pkg, arc))
        os.makedirs(dest, exist_ok=True)
        with tarfile.open(arc, 'r:*') as tf:
            kw = {'filter': 'data'} if hasattr(tarfile, 'data_filter') else {}     # Python 3.12+: also refuse odd modes
            tf.extractall(dest, members=list(_safe_members(tf, dest)), **kw)
        derive(pkg, root)
    return verify(packages, root=root)


def hashes(root=None):
    out = {}
    for pkg, m in manifest()['packages'].items():
        d = package_dir(pkg, root)
        files = {rel: sha256(os.path.join(d, rel.replace('/', os.sep))) for rel in m['files']
                 if os.path.isfile(os.path.join(d, rel.replace('/', os.sep)))}
        for sub in m.get('hash_dirs', []):
            for dp, dn, fn in os.walk(os.path.join(d, sub)):
                for f in sorted(fn):
                    if f.lower().endswith(('.c', '.h')):
                        p = os.path.join(dp, f)
                        files[os.path.relpath(p, d).replace(os.sep, '/')] = sha256(p)
        out[pkg] = dict(sorted(files.items()))
    return out


def build_lib(name, objdir, out_lib, root=None, log=print):
    """Compile manifest library `name` into objdir and archive it as out_lib; returns out_lib."""
    lib = manifest()['libs'][name]
    pkgs = [lib['package']] + [i.split('/', 1)[0][1:] for i in lib.get('includes', []) if i.startswith('@')]
    bad = verify(pkgs, root)
    if bad:
        raise RuntimeError('third-party sources do not verify (%s): %s; run re\\tools\\third_party.py extract'
                           % (root_dir(root), '; '.join('%s: %s' % b for b in bad[:5])))
    src_dir = package_dir(lib['package'], root)
    incs = []
    for i in lib.get('includes', []):
        if i.startswith('@'):
            pkg, _, rel = i[1:].partition('/')
            incs.append(os.path.join(package_dir(pkg, root), rel))
        else:
            incs.append(os.path.join(src_dir, i))
    import sh3match
    env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES),
               PATH=os.path.join(toolpaths.VC71, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    os.makedirs(objdir, exist_ok=True)
    flags = lib['flags'].split() + ['/D' + d for d in lib.get('defines', [])]
    for inc in incs:
        flags += ['/I', inc]
    objs = []
    for src in lib['sources']:
        obj = os.path.join(objdir, os.path.splitext(os.path.basename(src))[0] + '.obj')
        r = subprocess.run([os.path.join(toolpaths.VC71, 'bin', 'cl.exe')] + flags +
                           ['/Fo' + obj, os.path.join(src_dir, src.replace('/', os.sep))],
                           cwd=objdir, env=env, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('third-party compile failed: %s\n%s' % (src, r.stdout + r.stderr))
        objs.append(obj)
    r = subprocess.run([os.path.join(toolpaths.VC71, 'bin', 'link.exe'), '/LIB', '/NOLOGO', '/OUT:' + out_lib] + objs,
                       cwd=objdir, env=env, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('third-party lib failed: %s\n%s' % (name, r.stdout + r.stderr))
    log('  third-party %s: %d sources -> %s' % (name, len(objs), out_lib))
    return out_lib


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('cmd', choices=['verify', 'extract', 'hashes'])
    ap.add_argument('--root')
    ap.add_argument('--downloads')
    ap.add_argument('--search', action='append', default=[],
                    help='extract: look for missing archives below this folder (by size and SHA-256)')
    ap.add_argument('--download', action='store_true',
                    help='extract: fetch archives still missing from the manifest\'s URLs')
    ap.add_argument('--package', action='append', default=[],
                    help='verify / extract: only this package (repeatable; default: every package)')
    a = ap.parse_args(argv)
    if a.cmd == 'hashes':
        json.dump(hashes(a.root), sys.stdout, indent=1)
        print()
        return 0
    unknown = sorted(set(a.package) - set(manifest()['packages']))
    if unknown:
        print('ERROR: not in the manifest: %s' % ', '.join(unknown))
        return 1
    packages = a.package or None
    if a.cmd == 'extract':
        try:
            bad = extract(a.root, a.downloads, [os.path.abspath(s) for s in a.search], a.download,
                          packages=packages)
        except RuntimeError as e:
            print('ERROR: %s' % e)
            return 1
    else:
        bad = verify(packages, root=a.root)
    for pkg, why in bad:
        print('%s: %s' % (pkg, why))
    print('third-party sources: %s' % ('OK' if not bad else '%d problem(s)' % len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
