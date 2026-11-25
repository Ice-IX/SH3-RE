"""StateMachineCtl.act small DIFFs: the two GetRuntimeClass (the runtime-class objects named on both sides: the
.bss order differs) and FindInHierarchy (generated, and a hand-made 3-object hierarchy with FindSubObjectByID
returning 0, the bool both ways)."""
import re, struct, sys
from p2lib import run_set, DLLS
log = sys.argv[1]
mp = open(DLLS['statemachinectl'].replace('.act', '.map'), encoding='latin1').read()
ours = {n: re.search(r'\s\?%s@@3V%s@@A\s+([0-9a-f]{8})' % (n, n[2:]), mp).group(1)
        for n in ('g_StateMachineWrapperClass', 'g_StateMachineClassClass')}
# the original's objects: 0x100091e4 built by ??0StateMachineWrapperClass (initializer 0x10005800), 0x10009200
# by sRuntimeClass("StateMachineClass") (initializer 0x10005820)
names = ['--name', 'WrapperClassObj=100091e4,%s' % ours['g_StateMachineWrapperClass'],
         '--name', 'ClassClassObj=10009200,%s' % ours['g_StateMachineClassClass']]
run_set('statemachinectl', log, '10003ee0', [names], cases=5, fpcws=('0x027f',))
run_set('statemachinectl', log, '10004010', [names], cases=5, fpcws=('0x027f',))
a = bytearray(0x40)
struct.pack_into('<II', a, 0x30, 0x20000100, 0x20000200)
z = '00' * 0x40
hier = ['--mem', '20000000=' + a.hex(), '--mem', '20000100=' + z, '--mem', '20000200=' + z,
        '--ret-of', 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z=0']
run_set('statemachinectl', log, '100050b0',
        [['--args', 'p,x,i:0:1'], hier + ['--args', 'k:0x20000000,x,k:0'], hier + ['--args', 'k:0x20000000,x,k:1']],
        cases=50, fpcws=('0x027f',))
