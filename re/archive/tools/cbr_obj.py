"""Compile one plugin TU as sh3match does and list its functions in emission order (cbr pass).

    python re/tools/cbr_obj.py TU.cpp [--refs SUBSTR]

Per function: size and name.  --refs lists the functions whose relocations name a symbol containing
SUBSTR (who keeps an out-of-line copy alive).  Objects go to a private temp dir under %TEMP%.
"""
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    refs = None
    if '--refs' in argv:
        i = argv.index('--refs')
        refs = argv[i + 1]
        del argv[i:i + 2]
    cpp = os.path.abspath(argv[0])
    proj = os.path.dirname(cpp)
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    out = tempfile.mkdtemp(prefix='cbro_', dir=os.environ.get('TEMP'))
    try:
        o = os.path.join(out, 'tu.obj')
        sh3match.compile_tu(cpp, proj, cfg, o)
        co = CoffObject.load(o)
        for n, sec in sh3match.compiled_functions(co):
            names = [co.symbol_by_index[r.symidx].name for r in sec.relocs]
            if refs is None:
                print('%5d %s' % (len(sec.data), n))
            elif any(refs in x for x in names):
                print('%5d %s -> %s' % (len(sec.data), n, ' '.join(sorted({x for x in names if refs in x}))))
    finally:
        shutil.rmtree(out, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
