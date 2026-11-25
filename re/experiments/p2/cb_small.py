"""CameraBehavior: CRestrictedRotation::Init (no branches), CSpring::Action (dt halving recursion: dt small /
large / zero / negative), CRuntimeRotSpring::CreateInstance (EngAlloc result / NULL)."""
import sys
from p2lib import run_set, f32
log = sys.argv[1]
run_set('camerabehavior', log, '10009150', [[]], common=['--pair-statics'], cases=100)
run_set('camerabehavior', log, '1000aa90', [['--args', 'f:0:0.05'], ['--args', 'f:0.05:2'], ['--args', 'k:0'],
                                            ['--args', 'f:-1:0'], []], common=['--pair-statics'], cases=40)
run_set('camerabehavior', log, '1000aeb0', [[], ['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0']],
        common=['--pair-statics'], cases=40)
