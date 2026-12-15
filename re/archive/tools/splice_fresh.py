"""Self-healing sh3match / ltcgmatch reports for the hybrid splice layouts.

The hybrid relinks (tools/es_splice.py, tools/cb_actblob.py, tools/sim2_splice.py) splice the
functions a TU's progress report marks MATCH.  re/progress is generated and not under git, so a
report can be missing (cleanup, restart) or stale (source edited since).  Before splicing, every
TU whose report is missing or older than the TU's source or any of its project headers is
re-verified: sh3match for ordinary TUs, ltcgmatch over the whole TU list for /GL images.

Project headers = *.h / *.hpp under the TU's project directory (the directory of its build.json,
recursively, skipping scratch copies) plus build.json "includes" directories inside the source
tree that are not shared engine projects (e.g. SH3Sim's ../Sim/).  Shared engine headers are not
tracked: changes to them go through header_guard.py, which re-runs everything.

sh3match binds against the other TUs' reports (cross-TU ownership), so when more than one report
of an image is regenerated the regenerated set is run a second time, with every sibling present.

Set SPLICE_FRESH=0 to disable (reports are then used as they are).  Relinking-side library (called by
the splice layouts); no command line.  Reports are written where sh3match writes them (SH3MATCH_PROGRESS).
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE_DIRS = {'utils', 'messagenet', 'kernel', 'property', 'simdata', 'filemanager', 'statemachine',
               'menu', 'menubase', 'game', 'sh3', 'mission', 'drawlib'}
_SKIP = ('_scratch', 'scratch', '_col', '_tmp')


def _enabled():
    return os.environ.get('SPLICE_FRESH', '1') != '0'


def _headers_newest(cpp):
    """Newest mtime of the TU's project headers (0 if none)."""
    sys.path.insert(0, HERE)
    import sh3match
    proj, cfg = sh3match.find_build_json(cpp)
    dirs = [proj]
    src = os.path.normcase(os.path.abspath(sh3match.SRC_ROOT))
    for inc in cfg.get('includes') or ():
        d = os.path.normpath(os.path.join(proj, inc))
        if not os.path.normcase(d).startswith(src) or not os.path.isdir(d):
            continue
        if os.path.basename(d.rstrip('\\/')).lower() in ENGINE_DIRS:
            continue
        dirs.append(d)
    newest = 0.0
    for d in dirs:
        for root, subs, files in os.walk(d):
            subs[:] = [s for s in subs if not s.lower().startswith(_SKIP)]
            for f in files:
                if f.lower().endswith(('.h', '.hpp')):
                    newest = max(newest, os.path.getmtime(os.path.join(root, f)))
    return newest


def src_path(cpp):
    """The TU's path under E:\\SH3\\src, also for the E:\\ubi_projects junction spelling (layouts such
    as sh3sim.py use the junction; ltcgmatch would derive a report path outside re/progress from it)."""
    sys.path.insert(0, HERE)
    import sh3match
    p = os.path.abspath(cpp)
    i = p.lower().find('silenthunter_root\\')
    if i < 0:
        return p
    return os.path.join(sh3match.SRC_ROOT, p[i:])


def report_path(image_key, cpp, ltcg=False):
    sys.path.insert(0, HERE)
    import sh3match
    tu = os.path.relpath(src_path(cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    return os.path.join(sh3match.PROGRESS, image_key, os.path.splitext(tu)[0] + ('.ltcg.json' if ltcg else '.json'))


def is_stale(image_key, cpp, ltcg=False):
    p = report_path(image_key, cpp, ltcg)
    if not os.path.exists(p) or os.path.getsize(p) == 0:
        return True
    t = os.path.getmtime(p)
    return os.path.getmtime(cpp) > t or _headers_newest(cpp) > t


def _run(args, log=None):
    r = subprocess.run([sys.executable] + args, capture_output=True, text=True, errors='replace')
    if log is not None:
        tail = [ln for ln in r.stdout.splitlines() if 'annotated functions match' in ln or 'MATCH' in ln[:6]]
        msg = 'splice_fresh: re-verified %s -> exit %d %s\n' % (os.path.basename(args[-1]), r.returncode,
                                                                 (tail[-1] if tail else '').strip())
        log.write(msg) if hasattr(log, 'write') else log(msg)
    return r.returncode


def ensure_sh3match(image_key, cpps, log=None):
    """Re-run sh3match on the TUs whose reports are missing or stale.  Returns the re-run TUs."""
    if not _enabled():
        return []
    stale = [c for c in cpps if is_stale(image_key, c)]
    passes = 2 if len(stale) > 1 else 1
    for _ in range(passes):
        for c in stale:
            _run([os.path.join(HERE, 'sh3match.py'), src_path(c)], log)
    return stale


def ensure_ltcg(image_key, cpps, log=None):
    """Re-run ltcgmatch over the whole TU list if any TU's report is missing or stale."""
    if not _enabled():
        return False
    if not any(is_stale(image_key, c, ltcg=True) for c in cpps):
        return False
    # ltcgmatch binds with the prior reports of the image (prior_bindings): with reports missing,
    # one run binds less (SH3Sim Airplane 37 instead of 39); a second run with them present settles
    missing = any(not os.path.exists(report_path(image_key, c, ltcg=True)) for c in cpps)
    for _ in range(2 if missing else 1):
        _run([os.path.join(HERE, 'ltcgmatch.py')] + [src_path(c) for c in cpps], log)
    return True
