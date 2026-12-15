r"""pairdiff.py IMAGE NEWDLL ORIGVA=NEWVA ...: instruction diff (sbs.dis normalisation, labels dropped) of
original / our function pairs given by address (unannotated code)."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import difflib
import os
import re
import sys

sys.path.insert(0, _HERE)
sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import sbs  # noqa: E402

img, newp = sys.argv[1:3]
o = E.Side('o', sbs.ORIG[img], image=img)
n = E.Side('n', newp, map_path=os.path.splitext(newp)[0] + '.map')
for spec in sys.argv[3:]:
    a, b = (int(x, 16) for x in spec.split('='))
    x = [re.sub(r' L[0-9a-f]+', ' L', s) for _, s in sbs.dis(o, a, o.extent(a), a)]
    y = [re.sub(r' L[0-9a-f]+', ' L', s) for _, s in sbs.dis(n, b, n.extent(b), b)]
    sm = difflib.SequenceMatcher(None, x, y, autojunk=False)
    print('%s  %s  %d/%d  %.3f' % (spec, sorted(n.pe.names.get(b, ['?']))[0][:90], len(x), len(y), sm.ratio()))
    for t, i1, i2, j1, j2 in sm.get_opcodes():
        if t != 'equal':
            print('   %s  %s  ||  %s' % (t, ' ; '.join(x[i1:i2])[:160], ' ; '.join(y[j1:j2])[:160]))
