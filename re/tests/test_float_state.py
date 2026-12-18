"""The SSE control register at the start of every frame (Modernization/FloatState.h, STAGE3_PLAN 3b step 2):

  * DoFrame (SH3/Main.cpp) calls SH3_FRAME_MXCSR() on the line that resets the x87 control word, and the header is
    included in front of that use;
  * SEnvMgr.cpp's JulianDay sets the same x87 precision, SH3_X87_PC (53-bit in VS2022, 64-bit in VC7.1);
  * built as the VS2022 images are (/arch:SSE2), the macro puts back 0x1F80 after the control register was changed
    (flush-to-zero, denormals-are-zero, round up, an unmasked exception, sticky flags), and a denormal survives
    arithmetic again afterwards; the VC7.1 / x87 form is an empty statement.
Skips the native part without the pinned VS2022 toolset."""
import os
import subprocess
import sys

import pytest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SRC = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src')
sys.path.insert(0, os.path.join(REPO, 'vs'))


def test_doframe_resets_mxcsr():
    main = open(os.path.join(SRC, 'SH3', 'Main.cpp'), encoding='latin-1').read()
    assert '    SH3_SET_X87_PC(); SH3_FRAME_MXCSR();' in main          # (SH3_SET_X87_PC: _controlfp(SH3_X87_PC, _MCW_PC), x86 only)
    # the header comes before its use (Cleanup C9 removed the file's #line directive, which it used to precede)
    assert main.index('#include "../Modernization/FloatState.h"') < main.index('SH3_FRAME_MXCSR();')
    assert main.count('SH3_FRAME_MXCSR()') == 1
    envmgr = open(os.path.join(SRC, 'EnvSim', 'SEnvMgr.cpp'), encoding='latin-1').read()
    assert '    SH3_SET_X87_PC();' in envmgr          # JulianDay: the same precision
    assert '../Modernization/FloatState.h' in open(os.path.join(SRC, 'EnvSim', 'CPEnvSim.h')).read()


PROGRAM = r'''
#include <stdio.h>
#include <xmmintrin.h>
#include "FloatState.h"
int main(void)
{
    volatile float tiny = 1e-39f, two = 2.0f;
    unsigned before, after;
    _mm_setcsr(0x8000 | 0x0040 | 0x4000 | 0x1F00 | 0x003F);   /* FTZ, DAZ, round up, invalid unmasked, sticky flags */
    _mm_setcsr(_mm_getcsr() | 0x0080);                        /* (invalid masked again, so nothing traps below) */
    before = _mm_getcsr();
    SH3_FRAME_MXCSR();
    after = _mm_getcsr();                                     /* before the denormal arithmetic sets its flag */
    printf("%04x %04x %d\n", before, after, (float)(tiny * two) != 0.0f);
    printf("%x\n", (unsigned)SH3_X87_PC);
    return 0;
}
'''


def test_macro_restores_the_default(tmp_path):
    import vs_toolset
    try:
        t = vs_toolset.toolset()
    except RuntimeError as e:
        pytest.skip(str(e))
    src = tmp_path / 'mx.c'
    src.write_text(PROGRAM)
    out = {}
    for arch in ('/arch:SSE2', '/arch:IA32'):
        exe = str(tmp_path / ('mx%s.exe' % arch[6:]))
        r = subprocess.run([t['cl'], '/nologo', '/O2', '/fp:precise', '/MD', arch,
                            '/I' + os.path.join(SRC, 'Modernization'), str(src), '/Fe' + exe, '/Fo' + exe[:-4] + '.obj'],
                           cwd=str(tmp_path), env=t['env'], capture_output=True, text=True)
        assert r.returncode == 0, r.stdout + r.stderr
        out[arch] = subprocess.run([exe], capture_output=True, text=True).stdout.split()
    assert out['/arch:SSE2'] == ['dfff', '1f80', '1', '10000'], out   # SH3_X87_PC: _PC_53
    assert out['/arch:IA32'][:2] + out['/arch:IA32'][3:] == ['dfff', 'dfff', '10000'], out          # no SSE code: the macro does nothing
