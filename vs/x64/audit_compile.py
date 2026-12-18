r"""audit_compile.py [--x86-obj <dir>] [--out <dir>] [--arch x64|x86|both] [--jobs N] [--tools <dir>]

Stage 3c step X1 (docs/modernization/STAGE3C_WORKPLAN.md): compile every translation unit of sh3.sln for x64 with
the pointer-truncation warnings on, without an x64 configuration in the generated projects (that is step X2).

How: an x86 build of sh3.sln (build_vs.cmd) leaves each project's exact cl command lines in
<obj>\<project>\<project>.tlog\CL.command.1.tlog.  This script replays every one of them with the pinned toolset's
x64 compiler (vs\vs_toolset.py toolset('x64'): bin\Hostx64\x64\cl.exe, the same version), changed only where the
architecture needs it:
  * /arch:SSE2 is dropped (implicit on x64), /GL and /Zi are dropped (compile only; no link here),
  * /Fo and /Fd point into --out (the x86 build's intermediates are not touched),
  * vs\x64\audit_asserts.h is forced in first: a failing ENG_ASSERT_SIZE / ENG_ASSERT_OFFSET becomes warning C4996
    "SH3_X64_AUDIT_ASSERT_FAILS" at its line instead of an error that stops the TU after 100 errors,
  * the audit warnings are added at level 1: C4311 C4312 C4302 (pointer truncation / widening), C4267 (size_t to
    smaller), C4244 (conversions; the 64-bit ones are filtered by the report), C4826 (sign extension of a pointer
    conversion), C4334 (32-bit shift result widened to 64 bits), C4319 ('~' zero-extending).
INCLUDE is the toolset's (MSVC include, atlmfc include, the pinned Windows SDK's ucrt / um / shared / winrt) and the
June 2010 D3DX Include after it, as sh3.common.props sets it.  The working directory is the project's folder, as
MSBuild's.

--arch both (the default) also replays the same commands with the x86 compiler and the same added warnings, so the
report can list the warnings that only x64 has (the x86 build's own /W3 warnings are not findings of the audit).

Output in --out (default <repo>\build\x64_audit):
  <arch>\<project>\*.obj, <arch>\<project>.log    the raw compiler output per project
  findings_<arch>.tsv   project, file (repo-relative), line, kind (warning/error), code, message (deduplicated)
  x64_only.tsv          the x64 findings with no x86 finding of the same file, line and code
Nothing is linked and nothing in the repository or the x86 build changes.
"""
import argparse
import concurrent.futures
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
VS = os.path.dirname(HERE)
REPO = os.path.dirname(VS)
sys.path.insert(0, VS)
import vs_toolset  # noqa: E402

# the layout assertions as warnings (C4996 SH3_X64_AUDIT_ASSERT_FAILS), so a failing one does not stop the TU
ASSERT_SHIM = os.path.join(HERE, 'audit_asserts.h')
AUDIT_WARNINGS = ['4311', '4312', '4302', '4267', '4244', '4826', '4334', '4319']
DIAG = re.compile(r'^(?P<file>.*?)\((?P<line>\d+)(?:,(?P<col>\d+))?\)\s*:\s*(?P<kind>warning|error|fatal error)\s+'
                  r'(?P<code>C\d+)\s*:\s*(?P<msg>.*)$')
DIAG_NOLINE = re.compile(r'^(?P<file>.*?)\s*:\s*(?P<kind>warning|error|fatal error)\s+(?P<code>[CD]\d+)\s*:\s*(?P<msg>.*)$')


def read_tlog(path):
    """[(source, command)] of a CL.command.1.tlog (UTF-16; '^SOURCE' then the command line)."""
    data = open(path, 'rb').read().decode('utf-16')
    out, src = [], None
    for line in data.splitlines():
        if line.startswith('^'):
            src = line[1:]
        elif src and line.strip():
            for s in src.split('|'):
                out.append((s, line))
            src = None
    return out


def project_dir(name):
    hits = glob.glob(os.path.join(VS, '**', name + '.vcxproj'), recursive=True)
    return os.path.dirname(hits[0]) if hits else VS


def transform(cmd, arch, objdir, idx):
    c = cmd
    c = re.sub(r'\s/Fo"[^"]*"', ' ', c)
    c = re.sub(r'\s/Fd"[^"]*"', ' ', c)
    c = re.sub(r'\s/(GL|Zi)(?=\s)', ' ', c)
    if arch == 'x64':
        c = re.sub(r'\s/arch:SSE2(?=\s)', ' ', c)
    extra = ' '.join('/w1' + w for w in AUDIT_WARNINGS) + ' /FI"%s"' % ASSERT_SHIM
    # cl reads its options up to the source file; the source path is the last token of the tlog line
    return '%s /Fo"%s\\%04d.obj" /Fd"%s\\vc.pdb" %s' % (extra, objdir, idx, objdir, c.strip())


def env_for(arch, tools):
    t = vs_toolset.toolset(arch)
    msvc, sdk, sdk_root = t['msvc'], t['sdk'], t['sdk_root']
    inc = [os.path.join(msvc, 'include'), os.path.join(msvc, 'atlmfc', 'include')] + \
          [os.path.join(sdk_root, 'Include', sdk, x) for x in ('ucrt', 'um', 'shared', 'winrt', 'cppwinrt')] + \
          [os.path.join(tools, 'dxsdk_jun10', 'Include')]
    env = dict(t['env'], INCLUDE=';'.join(inc))
    return t['cl'], env


def norm(path):
    p = os.path.normcase(os.path.abspath(path))
    r = os.path.normcase(REPO)
    if p.startswith(r + os.sep):
        return os.path.relpath(p, r).replace('\\', '/').lower()
    return p.replace('\\', '/').lower()


def run_arch(arch, x86_obj, out, jobs, tools):
    cl, env = env_for(arch, tools)
    work = []
    for tlog in sorted(glob.glob(os.path.join(x86_obj, '*', '*.tlog', 'CL.command.1.tlog'))):
        proj = os.path.basename(os.path.dirname(os.path.dirname(tlog)))
        objdir = os.path.join(out, arch, proj)
        os.makedirs(objdir, exist_ok=True)
        cwd = project_dir(proj)
        for i, (src, cmd) in enumerate(read_tlog(tlog)):
            work.append((proj, src, transform(cmd, arch, objdir, i), cwd))

    def one(item):
        proj, src, args, cwd = item
        r = subprocess.run('"%s" %s' % (cl, args), cwd=cwd, env=env, capture_output=True, text=True,
                           errors='replace', shell=False)
        return proj, src, r.returncode, r.stdout + r.stderr

    results = {}
    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        for proj, src, rc, text in ex.map(one, work):
            results.setdefault(proj, []).append((src, rc, text))
    findings, failed = {}, []
    for proj, items in sorted(results.items()):
        with open(os.path.join(out, arch, proj + '.log'), 'w', encoding='utf-8', newline='\n') as f:
            for src, rc, text in items:
                f.write('==== %s (exit %d)\n%s\n' % (src, rc, text))
                if rc:
                    failed.append((proj, norm(src)))
                for line in text.splitlines():
                    m = DIAG.match(line.strip())
                    if m:
                        key = (proj, norm(m['file']), int(m['line']), m['kind'], m['code'])
                    else:
                        m = DIAG_NOLINE.match(line.strip())
                        if not m:
                            continue
                        key = (proj, norm(m['file']), 0, m['kind'], m['code'])
                    findings.setdefault(key, m['msg'].strip())
    with open(os.path.join(out, 'findings_%s.tsv' % arch), 'w', encoding='utf-8', newline='\n') as f:
        f.write('project\tfile\tline\tkind\tcode\tmessage\n')
        for k in sorted(findings):
            f.write('%s\t%s\t%d\t%s\t%s\t%s\n' % (k + (findings[k],)))
    print('%s: %d TUs, %d failed, %d distinct diagnostics' % (arch, len(work), len(failed), len(findings)))
    return findings, failed


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--x86-obj', default=os.path.join(REPO, 'build', 'vs2022', 'Release', 'obj'),
                    help='the obj folder of an x86 build_vs.cmd build (its CL tlogs are replayed)')
    ap.add_argument('--out', default=os.path.join(REPO, 'build', 'x64_audit'))
    ap.add_argument('--arch', default='both', choices=('x64', 'x86', 'both'))
    ap.add_argument('--jobs', type=int, default=os.cpu_count())
    ap.add_argument('--tools', default=os.environ.get('SH3_TOOLS', os.path.join(REPO, 'tools')))
    a = ap.parse_args(argv)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    res = {}
    for arch in (('x86', 'x64') if a.arch == 'both' else (a.arch,)):
        res[arch] = run_arch(arch, os.path.abspath(a.x86_obj), out, a.jobs, os.path.abspath(a.tools))
    if a.arch == 'both':
        x86 = {(k[1], k[2], k[4]) for k in res['x86'][0]}
        only = {k: v for k, v in res['x64'][0].items() if (k[1], k[2], k[4]) not in x86}
        with open(os.path.join(out, 'x64_only.tsv'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('project\tfile\tline\tkind\tcode\tmessage\n')
            for k in sorted(only):
                f.write('%s\t%s\t%d\t%s\t%s\t%s\n' % (k + (only[k],)))
        print('x64 only: %d diagnostics -> %s' % (len(only), os.path.join(out, 'x64_only.tsv')))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
