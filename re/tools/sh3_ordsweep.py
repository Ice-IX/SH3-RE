"""Ordinal-pin sweep (worker AN): prepend N unused typedef names (0..63) to line 1 of a TU
(same line, so __LINE__ is unchanged), run sh3match, and print per N the match count and the
status of the given addresses.  The TU is restored afterwards.

Usage: sh3_ordsweep.py <TU.cpp> <addr> [<addr> ...] [--max 64]
       sh3_ordsweep.py <TU.cpp> --restore      (only recover the TU from a killed sweep)

Restoring (2026-11-03): a sweep stopped with TaskStop/TerminateProcess never reaches `finally`
and used to leave its typedef pin at the top of the TU.  The original is now also saved to
BACKUP_DIR ($ORDSWEEP_BACKUP_DIR, default E:\\SH3\\build\\ordsweep_bak) before the first write; every start (and --restore) first recovers a TU whose backup
is still present, and the backup is deleted only after the original is written back.
Ctrl-C / SIGTERM / SIGBREAK are turned into SystemExit so `finally` runs for them too.
tests/test_ordsweep_restore.py.
"""
import hashlib
import os
import re
import signal
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BACKUP_DIR = os.environ.get('ORDSWEEP_BACKUP_DIR') or r'E:\SH3\build\ordsweep_bak'
PIN_RE = re.compile(rb'^typedef int OrdPinZ0(,OrdPinZ\d+)*; ')


def backup_path(cpp):
    key = hashlib.sha1(os.path.normcase(os.path.abspath(cpp)).encode()).hexdigest()[:12]
    return os.path.join(BACKUP_DIR, '%s.%s.bak' % (os.path.basename(cpp), key))


def recover(cpp):
    """Restore cpp from a leftover backup (killed sweep).  Returns True if it restored."""
    bak = backup_path(cpp)
    if not os.path.exists(bak):
        return False
    data = open(bak, 'rb').read()
    if not data.strip():
        raise SystemExit('ordsweep backup %s is empty; not restoring' % bak)
    write_atomic(cpp, data)
    os.remove(bak)
    print('ordsweep: restored %s from the backup of an interrupted sweep' % cpp, flush=True)
    return True


def write_atomic(path, data):
    tmp = path + '.ordsweep_tmp'
    with open(tmp, 'wb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())    # a VM crash right after replace must not leave a zero-filled TU
    os.replace(tmp, path)


def _raise_exit(signum, frame):
    raise SystemExit('ordsweep: interrupted by signal %d' % signum)


def main(argv):
    mx = 64
    if '--max' in argv:
        i = argv.index('--max')
        mx = int(argv[i + 1])
        del argv[i:i + 2]
    cpp = argv[0]
    recover(cpp)
    if '--restore' in argv:
        return
    addrs = [a.lower().replace('0x', '').zfill(8) for a in argv[1:]]
    orig = open(cpp, 'rb').read()
    if PIN_RE.match(orig):
        raise SystemExit('ordsweep: %s starts with an OrdPinZ pin but no backup exists; '
                         'remove the pin by hand first' % cpp)
    os.makedirs(BACKUP_DIR, exist_ok=True)
    bak = backup_path(cpp)
    write_atomic(bak, orig)
    for s in ('SIGINT', 'SIGTERM', 'SIGBREAK'):
        if hasattr(signal, s):
            try:
                signal.signal(getattr(signal, s), _raise_exit)
            except (ValueError, OSError):
                pass
    try:
        for n in range(mx):
            pin = b''
            if n:
                pin = b'typedef int ' + b','.join(b'OrdPinZ%d' % k for k in range(n)) + b'; '
            write_atomic(cpp, pin + orig)
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), cpp],
                               capture_output=True, text=True)
            out = r.stdout
            m = re.search(r'(\d+)/(\d+) annotated functions match', out)
            st = []
            for a in addrs:
                line = [l for l in out.splitlines() if (' %s ' % a) in l]
                if line and line[0].startswith('MATCH'):
                    st.append('M')
                else:
                    d = re.search(r'(\d+) byte diffs', line[0]) if line else None
                    st.append(d.group(1) if d else '?')
            print('%2d %s %s' % (n, m.group(0).split()[0] if m else '?', ' '.join(st)), flush=True)
    finally:
        write_atomic(cpp, orig)
        if open(cpp, 'rb').read() == orig and os.path.exists(bak):
            os.remove(bak)


if __name__ == '__main__':
    main(sys.argv[1:])
