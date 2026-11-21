"""build_base.py OUT: build_kernel.py's recipe without KERNEL_MSAA and MultiSample.cpp (the functional build of
the current sources as before the MSAA work), the reference for fncmp.py
(docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11)."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import build_kernel  # noqa: E402

r = dict(build_kernel.RECIPES['kernel'])
r['defines'] = [d for d in r['defines'] if d != 'KERNEL_MSAA']
r['plain_tus'] = [t for t in r['plain_tus'] if t != 'MultiSample.cpp']
build_kernel.RECIPES['base'] = r
dll, unres, rc = build_kernel.build(sys.argv[1], 'base', 2)
print(dll, unres, rc)
sys.exit(1 if (rc or unres) else 0)
