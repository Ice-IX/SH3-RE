"""bisect.py TAG FILE...: build SH3Sim (b0's deps) with the SH3SIM_CP hooks of the given source files (relative to
src/silenthunter_root/silenthunter3/src) switched off by a temporary edit (`#ifdef SH3SIM_CP ` -> `#if 0 // `,
restored byte for byte afterwards), then fncmp against build/n2/b0.  (N2: which hook moves other functions.)"""
import os
import subprocess
import sys

ROOT = r'E:\SH3'
SRC = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
tag, files = sys.argv[1], sys.argv[2:]
saved = {}
try:
    for f in files:
        p = os.path.join(SRC, f)
        b = open(p, 'rb').read()
        saved[p] = b
        open(p, 'wb').write(b.replace(b'#ifdef SH3SIM_CP ', b'#if 0 // '))
    out = os.path.join(ROOT, 'build', 'n2', 'bx_' + tag)
    subprocess.run(['rm', '-rf', out])
    with open(out + '.log', 'w') as log:
        subprocess.run([sys.executable, os.path.join(ROOT, 're', 'experiments', 'cpdll', 'n2', 'build_variant.py'),
                        out, '--keep-objs', '--jobs', '2', '--implib-dir', os.path.join(ROOT, 'build', 'n2', 'b0', 'deps')],
                       stdout=log, stderr=subprocess.STDOUT, timeout=1200)
finally:
    for p, b in saved.items():
        open(p, 'wb').write(b)
subprocess.run([sys.executable, os.path.join(ROOT, 're', 'experiments', 'p8sim', 'fncmp.py'),
                os.path.join(ROOT, 'build', 'n2', 'b0', 'SH3Sim.act'), os.path.join(out, 'SH3Sim.act')])
