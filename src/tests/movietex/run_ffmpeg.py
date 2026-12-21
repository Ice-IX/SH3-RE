r"""run_ffmpeg.py (stage 3c X3, D5-D7): movietex's x64 Bink playback on FFmpeg 9.x (movietex/bink_ffmpeg.h).

Usage: python run_ffmpeg.py [--vs2022] [--x64] [--ffmpeg DIR] [--frames N]

x86 plays Bink with RAD's binkw32.dll, unchanged: without --x64 there is nothing to test (SKIP).  With --x64 (run_all's
x64 column) test_ffmpeg.cpp is built by the VS2022 x64 compiler and run:
  * missing DLLs (D6): from an empty folder BinkOpen still opens Back1.bik, every frame is black (all bytes 0), the
    log gets exactly one line, nothing crashes; a missing file gives NULL.  Needs only the movie.
  * with FFmpeg (the folder of --ffmpeg, else of the environment variable SH3_FFMPEG_DIR: a "shared" FFmpeg 9.x
    build's bin folder, read in place and never copied): the Steam installation's Back1.bik is 256x256, 1619 frames,
    25 fps; the FFmpeg ABI reads find the binkvideo stream; N frames (default 50) in movietex's NO_PRELOAD_LOOP
    order equal the same frames in NO_PRELOAD_SEQUENTIAL order; the loop (every frame to the last, then 1 and 2
    again) gives the first pass's frames; guard bytes around the W*H*4 buffer stay untouched; every A byte is 0;
    and the frames equal FFmpeg's default conversion: `ffmpeg -i Back1.bik -f rawvideo -pix_fmt rgba` (ffmpeg.exe of
    the same folder), its rows reversed (bottom-up) and A set to 0, byte for byte.
  * byte and row order against RAD: when bink_ref.py's needs are there (unicorn, pefile, the Steam binkw32.dll, read
    as data and emulated, never run natively), the first frames RAD gives movietex are compared with ours: the two
    decoders differ by small amounts, ours must be closest to RAD's as it is (not with R and B swapped, not with
    the rows the other way up).
The movie or FFmpeg absent: those parts are SKIPPED (the missing-DLL part needs only the movie).
Exit status 0 = PASS (or SKIP).
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, TESTS)
sys.path.insert(0, HERE)
import vs2022  # noqa: E402
import thistree  # noqa: E402,F401
import toolpaths  # noqa: E402

REPO = os.path.abspath(os.path.join(TESTS, '..', '..'))
MOVIETEX = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'movietex')
WORK = os.path.join(REPO, 'build', 'movietex_ffmpeg')
STEAM_BIK = os.path.join(toolpaths.folder('GAME'), 'data', 'Movies', 'BackGrnd', 'Back1.bik')
W, H, FRAMES, FPS = 256, 256, 1619, '25/1'
DLLS = ('avformat-63.dll', 'avcodec-63.dll', 'avutil-61.dll', 'swscale-10.dll')
RAD_FRAMES = 3


def build():
    vs2022.set_arch('x64')
    os.makedirs(WORK, exist_ok=True)
    exe = os.path.join(WORK, 'test_ffmpeg.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/MD', '/EHsc', '/W3'] + vs2022.compile_flags()
                   + ['/I', MOVIETEX, '/Fe' + exe, '/Fo' + os.path.join(WORK, 'test_ffmpeg.obj'),
                      os.path.join(HERE, 'test_ffmpeg.cpp')], WORK)
    if r.returncode or not os.path.isfile(exe):
        raise SystemExit('FAIL: test_ffmpeg.cpp does not build\n' + (r.stdout + r.stderr)[-3000:])
    return exe


def run(exe, args):
    r = subprocess.run([exe] + args, cwd=WORK, capture_output=True, text=True, errors='replace', timeout=1800)
    vals = {}
    for line in r.stdout.splitlines():
        k, _, v = line.partition(' ')
        vals.setdefault(k, v)
    fails = [ln for ln in r.stdout.splitlines() if ln.startswith('FAIL')]
    if r.returncode and not fails:
        fails = ['FAIL test_ffmpeg %s: exit %d\n%s' % (args[0], r.returncode, (r.stdout + r.stderr)[-2000:])]
    return r.stdout, vals, fails


def flip_rows(frame):
    rows = [frame[y * W * 4:(y + 1) * W * 4] for y in range(H)]
    return b''.join(reversed(rows))


def zero_alpha(frame):
    b = bytearray(frame)
    b[3::4] = bytes(len(b) // 4)
    return bytes(b)


def swap_rb(frame):
    b = bytearray(frame)
    b[0::4], b[2::4] = frame[2::4], frame[0::4]
    return bytes(b)


def mean_abs(a, b):
    return sum(abs(x - y) for x, y in zip(a, b)) / float(len(a))


def check_rad(ours, fails):
    """Our first frames against RAD's (emulated); None when it cannot run here."""
    try:
        import bink_ref
        import unicorn  # noqa: F401
        import pefile  # noqa: F401
    except ImportError as e:
        print('SKIP RAD order check: %s' % e)
        return
    if not os.path.isfile(bink_ref.DEFAULT_DLL):
        print('SKIP RAD order check: %s absent' % bink_ref.DEFAULT_DLL)
        return
    with open(STEAM_BIK, 'rb') as f:
        ref = bink_ref.BinkRef(bink_ref.DEFAULT_DLL, f.read())
    for i in range(RAD_FRAMES):
        ref.do_frame()
        rad = ref.copy()
        ref.next_frame()
        ours_i = ours[i * W * H * 4:(i + 1) * W * H * 4]
        d = {'as is': mean_abs(ours_i, rad), 'R and B swapped': mean_abs(swap_rb(ours_i), rad),
             'rows the other way up': mean_abs(flip_rows(ours_i), rad)}
        print('RAD frame %d: mean |ours - RAD| %s' % (i + 1, ', '.join('%s %.2f' % kv for kv in d.items())))
        if min(d, key=d.get) != 'as is' or d['as is'] > 8:
            fails.append('FAIL frame %d: ours is not closest to RAD as it is (%s)' % (i + 1, d))
    ref.close()


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--x64', action='store_true')
    ap.add_argument('--ffmpeg', default=toolpaths.FFMPEG)
    ap.add_argument('--frames', type=int, default=50)
    a = ap.parse_args(argv)
    if not a.x64:
        print('SKIP: x86 plays Bink with binkw32.dll (unchanged); the FFmpeg loader is x64 only (--x64)')
        return 0
    if not os.path.isfile(STEAM_BIK):
        print('SKIP: %s absent' % STEAM_BIK)
        return 0
    exe = build()
    fails = []
    # D6: no DLLs
    empty = os.path.join(WORK, 'no_ffmpeg')
    shutil.rmtree(empty, ignore_errors=True)
    os.makedirs(empty)
    out, vals, f = run(exe, ['missing', empty, STEAM_BIK])
    fails += f
    print('missing DLLs: %s x %s, %s frames, log lines %s%s' % (vals.get('width'), vals.get('height'),
                                                                 vals.get('frames'), vals.get('log_lines'),
                                                                 ', black' if not f else ''))
    for line in out.splitlines():
        if line.startswith('log '):
            print('  ' + line)
    # with FFmpeg
    if not a.ffmpeg or not all(os.path.isfile(os.path.join(a.ffmpeg, d)) for d in DLLS):
        print('SKIP FFmpeg part: no FFmpeg 9.x folder (--ffmpeg or SH3_FFMPEG_DIR with %s)' % ', '.join(DLLS))
    else:
        raw = os.path.join(WORK, 'frames.rgba')
        out, vals, f = run(exe, ['frames', a.ffmpeg, STEAM_BIK, raw, str(a.frames)])
        fails += f
        print('FFmpeg: %s' % ', '.join('%s %s' % (k, vals.get(k)) for k in
                                       ('width', 'height', 'frames', 'fps', 'streams', 'codec_id', 'frame_format',
                                        'decoded_to', 'log_lines')))
        got = (vals.get('width'), vals.get('height'), vals.get('frames'), vals.get('fps'))
        if got != (str(W), str(H), str(FRAMES), FPS):
            fails.append('FAIL size / frames / fps %s, want %s' % (got, (W, H, FRAMES, FPS)))
        if not f and os.path.isfile(raw):
            with open(raw, 'rb') as fh:
                ours = fh.read()
            n = len(ours) // (W * H * 4)
            if n != a.frames:
                fails.append('FAIL %d frames written, want %d' % (n, a.frames))
            if any(ours[3::4]):
                fails.append('FAIL A bytes not all 0')
            ffm = os.path.join(a.ffmpeg, 'ffmpeg.exe')
            if os.path.isfile(ffm):
                r = subprocess.run([ffm, '-v', 'error', '-i', STEAM_BIK, '-frames:v', str(n), '-f', 'rawvideo',
                                    '-pix_fmt', 'rgba', '-'], capture_output=True, timeout=600)
                ref = r.stdout
                if r.returncode or len(ref) != len(ours):
                    fails.append('FAIL ffmpeg.exe: exit %d, %d bytes (want %d)' % (r.returncode, len(ref), len(ours)))
                else:
                    sz = W * H * 4
                    bad = [i + 1 for i in range(n)
                           if zero_alpha(flip_rows(ref[i * sz:(i + 1) * sz])) != ours[i * sz:(i + 1) * sz]]
                    print('ffmpeg -pix_fmt rgba (rows reversed, A 0): %d of %d frames equal' % (n - len(bad), n))
                    if bad:
                        fails.append('FAIL frames %s differ from FFmpeg\'s default conversion' % bad[:10])
            else:
                print('SKIP default-conversion check: %s absent' % ffm)
            check_rad(ours, fails)
    for line in fails:
        print(line)
    print('movietex FFmpeg: %s' % ('PASS' if not fails else 'FAILED (%d)' % len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
