"""ftol.py: the original's libvorbis calls MSVCR71 _ftol (VC6), ours the static __ftol2 (cl 13.10).  Evidence that
the conversion is the same: libvorbis 1.0 _book_maptype1_quantvals (sharedbook.c; original 0x100149d0, not
annotated: no game function), which converts floor(pow(entries, 1/dim)) with the helper, run on both sides with
entries 1 .. 65536 and dim 1 .. 8 (exact roots, roots just under and over an integer, the 0x7fff..ffff range),
both x87 precisions.  Both helpers are emulated for real by emucheck."""
import os
import struct
import sys

import p11lib as L

os.environ['P11_FTOL'] = '1'     # p11emu.py: our real __ftol2 runs, the original's _ftol is emucheck's model

V = []
for dim in (1, 2, 3, 4, 8):
    for entries in (1, 2, 8, 9, 15, 16, 17, 26, 27, 80, 81, 255, 256, 625, 1000, 4095, 4096, 65535, 65536):
        V.append(['--mem', '30000000=%s' % struct.pack('<ii', dim, entries).hex(), '--args', 'k:0x30000000'])
fails = L.run_set('sound', L.P2_OUT + '/log/cov_ftol.log', '100149d0=__book_maptype1_quantvals', V,
                  common=['--ret', 'int'], cases=1)
sys.exit(1 if fails else 0)
