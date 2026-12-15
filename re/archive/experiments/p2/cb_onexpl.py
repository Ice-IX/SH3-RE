"""CMechShocksPendulum::OnExplosion (CameraBehavior 0x1000a030): data[0xB] below / above the 10000 threshold,
above the 7.0 clamp, inf, NaN; VectorInverseTransform stand-in copies the position (data + 3) into v."""
import sys
from p2lib import run_set, f32, u32
VIT = 'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z=' \
      '8B4424048B4C240C8B11891 08B5104895004 8B5108895008C3'.replace(' ', '')
variants = []
for v in (0.0, 5000.0, 10000.0, 20000.0, 650000.0, 700000.0, 2e6, float('inf'), float('nan'), -3e5):
    variants.append(['--args', 'k:0x20000000', '--mem', '2000002c=' + f32(v), '--code', VIT])
run_set('camerabehavior', sys.argv[1], '1000a030', variants, cases=20)
