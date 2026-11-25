"""CameraManager.act DIFF functions (P2): 0x10001f40 ??_G CRuntimeCamUserData (ours stores its own vftable before
~CRuntimeProps, which stores CRuntimeProps' first: a stand-in for the import writes a vftable to [ecx] so the
final writes compare), 0x10002510 the configurator's ??_G (both dtors followed), 0x10002610 TRuntime ??_G."""
import re, sys
from p2lib import run_set, DLLS
mp = open(DLLS['cameramanager'].replace('.act', '.map'), encoding='latin1').read()


def va(sym):
    return re.search(r'\s%s\s+([0-9a-f]{8})' % re.escape(sym), mp).group(1)


G_CFG = va('??_G?$TConfiguratorCtl@VCCamUserData@@$0CMJPJND@VCRuntimeCamUserData@@@@UAEPAXI@Z')
D_CFG = va('??1?$TConfiguratorCtl@VCCamUserData@@$0CMJPJND@VCRuntimeCamUserData@@@@UAE@XZ')
G_RT = va('??_G?$TRuntime@V?$TConfiguratorCtl@VCCamUserData@@$0CMJPJND@VCRuntimeCamUserData@@@@$0CMJPJND@UsController@@VCRuntimeCamUserData@@@@UAEPAXI@Z')
G_RCU = va('??_GCRuntimeCamUserData@@UAEPAXI@Z')
VT = 'imp:property.dll!??1CRuntimeProps@@UAE@XZ=C70178563412C3'      # mov dword [ecx], 0x12345678; ret
flags = [['--args', 'i:0:3']]
log = sys.argv[1]
run_set('cameramanager', log, '10001f40=%s' % G_RCU, flags, common=['--pair-statics', '--code', VT], cases=50,
        fpcws=('0x027f',))
run_set('cameramanager', log, '10002510=%s' % G_CFG, flags, common=['--pair-statics', '--follow', '10001f90=%s' % D_CFG],
        cases=50, fpcws=('0x027f',))
run_set('cameramanager', log, '10002610=%s' % G_RT, flags, common=['--pair-statics'], cases=50, fpcws=('0x027f',))
