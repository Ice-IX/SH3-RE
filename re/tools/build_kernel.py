r"""build_kernel.py OUT [--jobs N] [--audit] [--no-check] [--original DLL] [--keep-objs] [--no-gwx-collision]:
build Kernel.dll from source alone (functional build; docs/dll-rebuild/KERNEL_ASSESSMENT.md section 4.2).

Since 2026-11-21 (package s1a) this is `build_dll.py kernel OUT ...`: the machinery (compile exactly as
ltcgmatch.py / sh3match.py, link 7.10 /LTCG with the SDK and CRT libraries, check_dll.py, --audit =
kernel_audit.py) and the recipe (dll_recipes.RECIPES['kernel']) live there, for every game DLL.  This file
keeps the old command line and the old library names (RECIPES, build, compile_one, compile_all, link,
map_address) for build.ps1, the tests and the K* harnesses.  (The TEMPORARY GWX-collision layout device,
gwx_layout / write_pad_obj / PAD_SYMBOL / check_gwx_collision.py, was removed on 2026-11-27 with the
GWX-compatible build; it is on tag v1.3.  --no-gwx-collision is still accepted and does nothing.)

Writes OUT\Kernel.dll, Kernel.map, Kernel.lib (import library for the other projects), link.rsp,
link.log, check.json, build.json; objects in OUT\obj (recreated every run; --keep-objs reuses existing
ones).  Exit status: 0 = built, 0 unresolved, every check passed; 1 = a check failed; 2 = compile/link
failed.  --recipe NAME builds another recipe (an /LTCG image such as SH3Sim, QUESTIONS.md Q11).
Pipeline role: core, the functional from-source build of Kernel.dll.  Environment: SH3MATCH_TMP
(default OUT\tmp) is set if unset; SH3_TOOLS / SH3_VC71 / SH3_UBI / SH3_ROOT via toolpaths.py.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_dll  # noqa: E402
from build_dll import (RECIPES, SRC3, DXSDK_LIB, PSDK_LIB, UNRESOLVED, compile_one,  # noqa: E402,F401
                       compile_all, link, map_address, build, log)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('out')
    ap.add_argument('--recipe', default='kernel', choices=sorted(RECIPES))
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--audit', action='store_true', help='also run the logic audit on the result')
    ap.add_argument('--no-check', action='store_true', help='build only, no comparison with the original')
    ap.add_argument('--original', help='the original DLL to check against (default: the recipe\'s)')
    ap.add_argument('--keep-objs', action='store_true', help='reuse objects already in OUT\\obj')
    ap.add_argument('--no-gwx-collision', action='store_true',
                    help='accepted and ignored (the free layout is the only one since 2026-11-27; the GWX '
                         'collision layout device is on tag v1.3)')
    ap.add_argument('--stability', action='store_true', help='stage 2: the category A fixes (build_dll.py)')
    # since 2026-11-27 (native only, docs/stability/WRITING_FIXES.md): the stage-2 fixes are the default;
    # --no-stability gives the v1.3 behaviour
    ap.add_argument('--no-stability', action='store_true', help='without STAB_ENABLED (the original code)')
    a = ap.parse_args(argv)
    a.stability = not a.no_stability
    args = [a.recipe, a.out, '--jobs', str(a.jobs)]
    for flag, on in (('--audit', a.audit), ('--no-check', a.no_check), ('--keep-objs', a.keep_objs),
                     ('--no-stability', a.no_stability)):
        if on:
            args.append(flag)
    if a.original:
        args += ['--original', a.original]
    return build_dll.main(args)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
