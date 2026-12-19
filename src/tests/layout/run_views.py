r"""layout/run_views.py (stage 3c X3): a module's two views of its classes must have the same layout.

Usage: python run_views.py [--vs2022]

Kernel.h, FileManager.h, IMessageNet.h, property.h and StateMachine.h declare their classes twice: the DLL's own view
(<MODULE>_EXPORTS: the real member types, header inlines) and the client view every other image compiles against
(1.4b's ints where the DLL has pointers, opaque stand-ins).  On x86 both have the same sizes and offsets; on x64 an
int in one view and a pointer in the other split them (X3 found sKeyController::source and sConicLight's padding:
the x64 K1 test crashed on the first).  For every header the VS2022 compiler reports every class layout
(/d1reportAllClassLayout, /Zs) once without and once with the export macro; every class in both reports must have
the same size and member offsets, except a client stand-in of size 1 (declared but opaque: sBiCubicEvaluator,
sVisSector).  Without --vs2022 (the VC7.1 column) the x86 layouts are checked; --vs2022 checks x86 and x64 (the
x64 column of run_all.py --x64 shows that run).  Always the VS2022 compilers: VC7.1 lays out x86 as VS2022 x86 does
(LAYOUT_TABLE.tsv's x86 column is checked on both).  Exit status 0 = equal.

Foreign views (X3 round 2a, FOREIGN below): a module that reads another module's object through its own partial
declaration (padding up to the members it uses) must find each member where the real class has it.  The view's TU
and the real class's TU are compiled apart (/Zs, layout only, D12's /we left out: part of the real headers belongs
to modules not yet ported), and each pair (view member, real member) must have the same offset on x86 and x64.  A
real member `name+Np` is N pointer-sized slots after `name` (an array element), `name+Nb` N bytes (a member of an
embedded struct, which the layout report does not expand); `(size)` is the class size, and
a third element 'ge' accepts a view at least as large (storage for the real object).

Foreign virtual views (X3 round 5): a module that calls another module's virtual function through its own
declaration (FOREIGN_VIRTUAL below) must have it in the real function's vftable slot (the layout report's vftable)
and with its return type (a static_assert in the same compile): on x86 and x64.

X3 round 6 (STAGE3C_WORKPLAN section 13, the inventories of vs/classid_casts.py and vs/view_structs.py): a foreign
virtual view may also give its parameters' calling-convention classes (ABI below), checked on both sides: an int the
view passes for a pointer or a float is the same slot on x86 and another register / half a stack slot on x64.  Each
distinct TU of the virtual views is compiled once.  A TU line starting with '#' is written as is (a #define the view
needs).  --part=headers|foreign|virtual runs one part.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, TESTS)
import thistree  # noqa: E402,F401
import vs2022  # noqa: E402

GAME = os.path.normpath(os.path.join(TESTS, '..', r'silenthunter_root\silenthunter3\src'))
LIBINC = os.path.normpath(os.path.join(GAME, '..', '..', 'lib', 'include'))
# (header below GAME, its export macro)
HEADERS = [
    (r'Kernel\Kernel.h', 'KERNEL_EXPORTS'),
    (r'FileManager\FileManager.h', 'FILEMANAGER_EXPORTS'),
    (r'MessageNet\IMessageNet.h', 'MESSAGENET_EXPORTS'),
    (r'property\property.h', 'PROPERTY_EXPORTS'),
    (r'StateMachine\StateMachine.h', 'STATEMACHINE_EXPORTS'),
    # X3 round 2a: the plugins and DLLs with a client view
    (r'BezierWaypoint\BezierWaypoint.h', 'BEZIERWAYPOINT_EXPORTS'),
    (r'camera\CameraManager.h', 'CAMERAMANAGER_EXPORTS'),
    (r'Intro\Intro.h', 'INTRO_EXPORTS'),
    (r'DrawLib\DrawLib.h', 'DRAWLIB_EXPORTS'),
    (r'Sound\SoundCommon.h', 'SOUND_EXPORTS'),
    # X3 round 2b
    (r'SimData\SimData.h', 'SIMDATA_EXPORTS'),
    (r'MissionEngine\MissionEngine.h', 'MISSIONENGINE_EXPORTS'),
]
# what a header needs in front of it when its DLL's StdAfx.h order is not windows.h first
PRELUDE = {
    'SIMDATA_EXPORTS': '#include <stddef.h>\n#include "%s"\n' % os.path.join(GAME, r'Kernel\Kernel.h'),
}
OPAQUE = 1      # the size of a client stand-in (an empty struct)
# Foreign views: (name, the view's TU includes, view class, the real class's TU includes, real class,
# [(view member, real member)]); includes below GAME, '<x>' a system header.
FOREIGN = [
    ('EffectManagers IDamageState / CShipDamageState', ['<map>', '<string>', r'EffectManagers\EffectManagers.h'],
     'IDamageState', [r'SH3Collisions\ShipDamageState.h'], 'CShipDamageState',
     [('m_pHull', 'm_pColObject'), ('m_unused_50', 'm_pZones'), ('m_nHitPoints', 'm_nHitPoints')]),
    ('EffectManagers SHullState / ColisionableObject', ['<map>', '<string>', r'EffectManagers\EffectManagers.h'],
     'SHullState', [r'SH3Collisions\ColisionableObject.h'], 'ColisionableObject',
     [('m_fMax', 'm_fHitPoints'), ('m_fCurrent', 'm_fHitPointsLeft')]),
    ('EffectManagers SParticleCtl / ParticleGeneratorBase', [r'EffectManagers\InteriorEffectsManager.cpp'],
     'SParticleCtl', [r'Particles\ParticleGenerator.h'], 'ParticleGeneratorBase',
     [('m_nTime', 'm_fAge'), ('m_bStopping', 'm_bStopped')]),
    ('EffectManagers ISoundCtl / SoundSourceCtl', [r'EffectManagers\InteriorEffectsManager.cpp'],
     'ISoundCtl', [r'Sound\SSource.h'], 'SoundSourceCtl', [('m_bLoop', 'loop')]),
    ('LipsSync MorphCtl / sFloatArrayController', [r'LipsSync\LipsSync.h'], 'MorphCtl', [r'Kernel\Kernel.h'],
     'sFloatArrayController',
     [('m_pSource', 'source'), ('m_fTime', 'time'), ('m_nLastKey', 'lastKey'), ('m_nKeys', 'keyCount'),
      ('m_pTimes', 'keyTimes'), ('m_pValues', 'keyValues'), ('m_nFlags', 'flags'), ('m_pTargets', 'frameInfo'),
      ('m_unused_60', 'frameInfo+1p'), ('m_unused_64', 'frameInfo+2p'), ('m_nTargets', 'frameInfo+3p')]),
    ('LipsSync MorphSetData / AnimationObject', [r'LipsSync\EyeBall.cpp'], 'MorphSetData', [r'anim\anim.h'],
     'AnimationObject', [('m_pData', 'm_pData'), ('m_nSize', 'm_nSize')]),
    ('Multiplayer Master.cpp CPageNetSession / Pages.h', [r'Multiplayer\Master.cpp'], 'CPageNetSession',
     [r'Multiplayer\Pages.h'], 'CPageNetSession', [('(size)', '(size)')]),
    ('Multiplayer Master.cpp CPageModeA / Pages.h', [r'Multiplayer\Master.cpp'], 'CPageModeA',
     [r'Multiplayer\Pages.h'], 'CPageModeA', [('(size)', '(size)')]),
    ('Multiplayer Master.cpp CPageModeB / Pages.h', [r'Multiplayer\Master.cpp'], 'CPageModeB',
     [r'Multiplayer\Pages.h'], 'CPageModeB', [('(size)', '(size)', 'ge')]),   # x86: 0x14 / 0x10, room to spare
    ('Multiplayer Master.cpp CPageModeC / Pages.h', [r'Multiplayer\Master.cpp'], 'CPageModeC',
     [r'Multiplayer\Pages.h'], 'CPageModeC', [('(size)', '(size)')]),
    # X3 round 3: sh3.exe's views of other modules' objects (and of its own CGameSim / CGameInfo / sObject, read
    # through flat x86-offset structs in Sensors.cpp)
    ('sh3 Sensors SUnitObject / CGameSim', [r'Sensors\Sensors.cpp'], 'SUnitObject', [r'game\GameSim.h'], 'CGameSim',
     [('m_water', 'm_water'), ('m_fSunLight', 'm_fogAbove'), ('m_fMoonLight', 'm_fogAbove+4b'),
      ('m_fVisibility', 'm_fogDistance'), ('m_pTerrain', 'm_colManager'), ('m_pCrew', 'm_gameInfo')]),
    ('sh3 Sensors SUnitNode / sObject', [r'Sensors\Sensors.cpp'], 'SUnitNode', [r'Kernel\Kernel.h'], 'sObject',
     [('m_pBox', 'geometry'), ('m_fBaseY', 'local+40b'), ('m_fX', 'world+36b'), ('m_fY', 'world+40b'),
      ('m_fZ', 'world+44b')]),
    ('sh3 Sensors SGeomBox / sGeometry', [r'Sensors\Sensors.cpp'], 'SGeomBox', [r'Kernel\Kernel.h'], 'sGeometry',
     [('m_fBottom', 'bboxMin+4b'), ('m_fTop', 'bboxMax+4b')]),
    ('sh3 Sensors SCrewState / CGameInfo', [r'Sensors\Sensors.cpp'], 'SCrewState', [r'game\gameinfo.h'], 'CGameInfo',
     [('m_fSonarOperator', 'm_sonarSkill'), ('m_fRadioOperator', 'm_sonarSkill+4b'), ('m_fWatch74', 'm_compSkill'),
      ('m_fWatch7c', 'm_compSkill+8b'), ('m_fWatch98', 'm_compSkill+36b'), ('m_fWatch9c', 'm_compSkill+40b')]),
    ('sh3 PageComLobby CUbiSession / SRemoteSession', [r'SH3\Pages\PageComLobby.cpp'], 'CUbiSession',
     [r'Multiplayer\RemoteSession.h'], 'SRemoteSession',
     [('m_maxPlayers', 'm_nMaxPlayers'), ('m_password', 'm_szPassword'), ('m_gameType', 'm_Game'),
      ('m_difficulty', 'm_Game+4b'), ('m_locked', 'm_Game+8b'), ('m_id', 'm_nId'), ('m_host', 'm_szVersion+5b'),
      ('m_players', 'm_unused_c0'), ('m_ping', 'm_nPing')]),
    ('sh3 NetSettings INetPlayer / CGSConnectInfo', [r'SH3\Pages\NetSettings.h'], 'INetPlayer',
     [r'Multiplayer\Lobbies.h'], 'CGSConnectInfo', [('m_name', 'm_szUser')]),
    ('sh3 NetSettings CNetRequest / SPageEntry', [r'SH3\Pages\NetSettings.h'], 'CNetRequest',
     [r'Multiplayer\Pages.h'], 'SPageEntry',
     [('m_name', 'm_Name'), ('m_password', 'm_Text'), ('m_session', 'm_nValue'), ('(size)', '(size)')]),
    ('sh3 NetSettings CNetSessionDesc / CPageRecord', [r'SH3\Pages\NetSettings.h'], 'CNetSessionDesc',
     [r'Multiplayer\Pages.h'], 'CPageRecord',
     [('m_password', 'm_szPassword'), ('m_lastMission', 'm_szDescText'), ('m_hostName', 'm_szHostName'),
      ('m_flags', 'm_nFlags'), ('m_maxPlayers', 'm_nMaxPlayers'), ('m_seed', 'm_nDescNumber'),
      ('m_started', 'm_bStarted'), ('m_sessionType', 'm_nGameMode'), ('m_realism', 'm_nGameType'),
      ('m_port', 'm_nPort')]),
    ('sh3 NetSessionInfo CNetSessionInfo / CPageRecord', [r'SH3\Pages\NetSessionInfo.h'], 'CNetSessionInfo',
     [r'Multiplayer\Pages.h'], 'CPageRecord',
     [('m_password', 'm_szPassword'), ('m_infoError', 'm_bBadDesc'), ('m_players', 'm_nFlags'),
      ('m_maxPlayers', 'm_nMaxPlayers'), ('m_seed', 'm_nDescNumber'), ('m_inProgress', 'm_bStarted'),
      ('m_locked', 'm_bLocked'), ('m_gameType', 'm_nGameMode'), ('m_realism', 'm_nGameType'), ('m_port', 'm_nPort'),
      ('m_ping', 'm_nPing'), ('m_id', 'm_nId'), ('(size)', '(size)')]),
    ('sh3 NetSettings CNetPlayerInfo / SPagePlayer', [r'SH3\Pages\NetSettings.h'], 'CNetPlayerInfo',
     [r'Multiplayer\Pages.h'], 'SPagePlayer',
     [('m_name', 'm_szName'), ('m_boatName', 'm_unused_10'), ('m_side', 'm_unused_20'), ('m_ready', 'm_unused_22'),
      ('m_joined', 'm_bLeft'), ('m_ping', 'm_nPing'), ('m_id', 'm_nId')]),
    ('sh3 PageNetSync CSyncUnit / CUnit', [r'SH3\Pages\PageNetSync.cpp'], 'CSyncUnit', [r'SimData\SimData.h'], 'CUnit',
     [('m_pObject', 'm_pObject')]),
    ('sh3 PageNetSync CSyncMission / CMisUnitsConfig', [r'SH3\Pages\PageNetSync.cpp'], 'CSyncMission',
     [r'Mission\MisUnitsConfig.h'], 'CMisUnitsConfig', [('m_units', 'm_pPlayers')]),
    # X3 round 6 (STAGE3C_WORKPLAN section 13: vs/view_structs.py's inventory, docs/modernization/X64_VIEW_STRUCTS.tsv)
    ('sh3 scene SFogUserData / FogParameters', [r'game\scene.cpp'], 'SFogUserData', [r'SH3Controllers\Fog.h'],
     'FogParameters', [('fog', 'm_Params'), ('(size)', '(size)')]),
    ('property sBind / Kernel sBind', [r'property\property.cpp'], 'sBind', [r'Kernel\Kernel.h', r'Kernel\KernelImpl.h'],
     'sBind', [('target', 'target'), ('userData', 'user'), ('(size)', '(size)')]),
    ('sh3commands CamTargetMsg / CameraManager sActivateParams', [r'sh3commands\InOutCmd\CameraCmd_decls.h'],
     'CamTargetMsg', ['#define CAMERAMANAGER_EXPORTS', r'camera\CameraManager.cpp'], 'sActivateParams',
     [('id', 'type'), ('target', 'target'), ('flag', 'keepPosition')]),
    ('sh3 GameInfoSensor STorpA0 / sh3commands STorpedoTarget', [r'game\GameInfoSensor_decls.h'], 'STorpA0',
     [r'sh3commands\InOutCmd\SubCmd_decls.h'], 'STorpedoTarget',
     [('m_zoneCategory', 'part'), ('m_targetIdLo', 'id'), ('m_targetIdHi', 'id+4b')]),
]
FOREIGN_INC = ['MessageNet', 'FileManager', 'Utils', 'property', 'SimData', 'StateMachine', 'SH3', 'Menubase', 'Menu']
# Foreign virtual views (X3 round 5, STAGE3C_WORKPLAN section 11): a module that calls another module's virtual
# function through its own declaration must name the real function's vftable slot and return type.  The x87 float
# returners return x87float (double on x64): a view that still said float would read a double's low half on x64.
# (name, the view's TU includes, view class, view function, the real class's TU includes, real class, function, the
# return type both must have ('view type|real type': two that return alike, e.g. two pointers)[, the parameters'
# calling-convention classes, ABI above: X3 round 6, a 0 passed as int for an int * or an int for a float lands in
# another register or half a stack slot on x64])
_CFONT = [r'Kernel\Kernel.h', r'game\font.h']
_SME = [r'Kernel\Kernel.h', r'StateMachine\StateMachine.h']
FOREIGN_VIRTUAL = [
    ('sh3 Sensors SWaterSurface::GetHeight / CWaterObject', [r'Sensors\Sensors.cpp'], 'SWaterSurface', 'GetHeight',
     [r'game\GameSim.h'], 'CWaterObject', 'GetHeight', 'x87float'),
    ('SH3Sim CSimSea::Height / CWaterObject', [r'Kernel\Kernel.h', r'SH3Sim\SimMessages.h', r'SH3Sim\SimCalls.h'],
     'CSimSea', 'Height', [r'game\GameSim.h'], 'CWaterObject', 'GetHeight', 'x87float'),
    # X3 round 6 (STAGE3C_WORKPLAN section 13: the virtual views of X64_CLASSID_CASTS.tsv / X64_VIEW_STRUCTS.tsv)
    ('EffectManagers ISoundCtl::Enable / SoundSourceCtl::Play', [r'EffectManagers\InteriorEffectsManager.cpp'],
     'ISoundCtl', 'Enable', [r'Sound\SSource.h'], 'SoundSourceCtl', 'Play', 'void', 'i i'),
    ('LipsSync CSpeechCtl::Speak / SdSpeechCtl::Speak', [r'Kernel\Kernel.h', r'LipsSync\LipsSyncCtl.h'], 'CSpeechCtl',
     'Speak', [r'SH3Sound\SdSpeechCtl.cpp'], 'SdSpeechCtl', 'Speak', 'void', 'p'),
    ('sh3 SoundSM ISpeechCtl::Play / SMActionInst::PlayPhrase', [r'Menu\SoundSM.cpp'], 'ISpeechCtl', 'Play',
     [r'StateMachineCtl\StateMachineCtl.h'], 'SMActionInst', 'PlayPhrase', 'bool', 'p'),
    ('sh3 SoundSM ISpeechCtl::PlayNumber / SMActionInst::SayNumber', [r'Menu\SoundSM.cpp'], 'ISpeechCtl', 'PlayNumber',
     [r'StateMachineCtl\StateMachineCtl.h'], 'SMActionInst', 'SayNumber', 'bool', 'i p'),
    ('sh3 Game ICameraManager::Query / CCameraManager::Message', [r'SH3\Game.h'], 'ICameraManager', 'Query',
     [r'camera\CameraManager.h'], 'CCameraManager', 'Message', 'intptr_t', 'i p p'),
    ('sh3 Game ICameraManager::Activate / CCameraManager::Reset', [r'SH3\Game.h'], 'ICameraManager', 'Activate',
     [r'camera\CameraManager.h'], 'CCameraManager', 'Reset', 'void', ''),
    ('sh3 Game ICameraManager::Release / CCameraManager::Stop', [r'SH3\Game.h'], 'ICameraManager', 'Release',
     [r'camera\CameraManager.h'], 'CCameraManager', 'Stop', 'void', ''),
    ('sh3 Game ICameraManager::SetFreeCamera / CCameraManager::SetSettings', [r'SH3\Game.h'], 'ICameraManager',
     'SetFreeCamera', [r'camera\CameraManager.h'], 'CCameraManager', 'SetSettings', 'void', 'i'),
    ('StateMachineCtl IAnimationControl::Play / AnimationControl', [r'StateMachineCtl\StateMachineCtl.h'],
     'IAnimationControl', 'Play', [r'anim\anim.h'], 'AnimationControl', 'Play', 'int', 'p i f'),
    ('StateMachineCtl IAnimationControl::SetSpeed / AnimationControl', [r'StateMachineCtl\StateMachineCtl.h'],
     'IAnimationControl', 'SetSpeed', [r'anim\anim.h'], 'AnimationControl', 'SetSpeed', 'bool', 'p f'),
    ('StateMachineCtl IAnimationControl::IsPlaying / AnimationControl', [r'StateMachineCtl\StateMachineCtl.h'],
     'IAnimationControl', 'IsPlaying', [r'anim\anim.h'], 'AnimationControl', 'IsPlaying', 'bool', ''),
    ('StateMachineCtl ILipsSync::Say / LipsSync ILipsSync', [r'StateMachineCtl\StateMachineCtl.h'], 'ILipsSync', 'Say',
     [r'Kernel\Kernel.h', r'LipsSync\LipsSyncCtl.h'], 'ILipsSync', 'Say', 'bool', 'p'),
    ('StateMachineCtl ILipsSync::ChangeSet / LipsSync ILipsSync', [r'StateMachineCtl\StateMachineCtl.h'], 'ILipsSync',
     'ChangeSet', [r'Kernel\Kernel.h', r'LipsSync\LipsSyncCtl.h'], 'ILipsSync', 'ChangeSet', 'bool', 'p'),
    ('StateMachineCtl IFacial::ChangeSet / LipsSync IFacial', [r'StateMachineCtl\StateMachineCtl.h'], 'IFacial',
     'ChangeSet', [r'Kernel\Kernel.h', r'LipsSync\FacialExpression.h'], 'IFacial', 'ChangeSet', 'bool', 'p'),
    ('StateMachineCtl IEyeball::SetTarget / LipsSync IEyeball', [r'StateMachineCtl\StateMachineCtl.h'], 'IEyeball',
     'SetTarget', [r'Kernel\Kernel.h', r'LipsSync\EyeBall.h'], 'IEyeball', 'SetTarget', 'void', 'p i'),
    ('DrawLib IFontDraw::Draw / CFontBase::Render', ['#define DRAWLIB_EXPORTS', r'Kernel\Kernel.h', r'DrawLib\DrawLib.h',
     r'DrawLib\DrawingObjects.h'], 'IFontDraw', 'Draw', _CFONT, 'CFontBase', 'Render', 'void|int',
     'p f f f f p i i f f i p p i'),
    ('SH3Controllers IRadarFont::Print / CFontBase::Render', [r'SH3Controllers\RadarView.cpp'],
     'IRadarFont', 'Print', _CFONT, 'CFontBase', 'Render', 'void|int', 'p f f f f p i i f f i p p i'),
    ('SH3Controllers IRadarFont::GetHeight / CFontBase::GetLineHeight', [r'SH3Controllers\RadarView.cpp'],
     'IRadarFont', 'GetHeight', _CFONT, 'CFontBase', 'GetLineHeight', 'int', 'f'),
    ('Utils IEngLoaderCallbacks::LoadQuiet / CSceneEngLoader', [r'Utils\Language.cpp'], 'IEngLoaderCallbacks',
     'LoadQuiet', [r'game\scene.h'], 'CSceneEngLoader', 'LoadQuiet', 'void', 'p'),
    ('sh3commands CSMOwner::GetUnit / SME::IStateMachine::GetUserData', [r'Kernel\Kernel.h', r'StateMachine\StateMachine.h',
     r'sh3commands\InOutCmd\SMOwner.h'], 'CSMOwner', 'GetUnit', _SME, 'SME::IStateMachine', 'GetUserData',
     'sRefTarget *|void *', ''),
    ('SH3Controllers SMOwner::GetUnit / SME::IStateMachine::GetUserData', [r'SH3Controllers\SM_WatchMan.cpp'], 'SMOwner',
     'GetUnit', _SME, 'SME::IStateMachine', 'GetUserData', 'sRefTarget *|void *', ''),
    ('sh3 SM_Mission ISMOwner::GetObject / SME::IStateMachine::GetUserData', [r'Mission\SM_Mission.cpp'], 'ISMOwner',
     'GetObjectA', _SME, 'SME::IStateMachine', 'GetUserData', 'sRefTarget *|void *', ''),     # (windows.h's GetObject macro)
    ('sh3 PageEventCamera CEventViewCam::Update / sCamera::ComputeCurrentSector', [r'SH3\Pages\PageEventCamera.cpp'],
     'CEventViewCam', 'Update', [r'Kernel\Kernel.h'], 'sCamera', 'ComputeCurrentSector', 'void', 'p'),
    ('sh3 PageEventCamera CEventViewCam::SetActive / sCamera', [r'SH3\Pages\PageEventCamera.cpp'], 'CEventViewCam',
     'SetActive', [r'Kernel\Kernel.h'], 'sCamera', 'SetActive', 'void', ''),
    ('sh3 PagesF ISelection::GetData / CSimController::GetSimMan', [r'SH3\Pages\PagesF_ext.h'], 'ISelection', 'GetData',
     [r'Kernel\Kernel.h', r'Sim\Sim.h'], 'CSimController', 'GetSimMan', 'char *|_SimMan *', ''),
    ('camera FollowPath sBezier::GetPoint / BezierWaypoint sBezier', [r'Kernel\Kernel.h', r'camera\CameraBehavior\FollowPath.h'],
     'sBezier', 'GetPoint', [r'Kernel\Kernel.h', r'BezierWaypoint\BezierWaypoint.h'], 'sBezier', 'GetPoint', 'void', 'p f'),
]


def inc_line(h):
    """a foreign TU's line for h: '<x>' a system header, '#...' the line itself (a #define the view needs), else a
    header below GAME"""
    if h.startswith('#'):
        return h + '\n'
    return '#include %s\n' % (h if h.startswith('<') else '"%s"' % os.path.join(GAME, h))


def layouts(src, out, defs, foreign=False):
    flags, inc = vs2022.compile_flags(), []
    if foreign:
        flags = [f for f in flags if not f.startswith('/we')]
        for d in FOREIGN_INC:
            inc += ['/I', os.path.join(GAME, d)]
    r = vs2022.run([vs2022.cl(), '/nologo', '/c', '/Zs', '/MD', '/O2', '/I', GAME, '/I', os.path.join(GAME, 'Kernel'), '/I', LIBINC]
                   + inc + flags + defs + ['/d1reportAllClassLayout', src], out)
    if r.returncode:
        raise SystemExit('views: %s %s does not compile\n%s' % (src, ' '.join(defs), '\n'.join(l for l in (r.stdout + r.stderr).splitlines() if ' error ' in l)[:3000]))
    res, cur = {}, None
    for line in r.stdout.splitlines():
        m = re.match(r'class (\S+)\tsize\((\d+)\):', line)
        if m:
            cur = m.group(1)
            res[cur] = {'(size)': int(m.group(2))}
            continue
        m = re.match(r'\s*(\d+)\t\|((?: \|)*) (?:[A-Za-z_][^|]*\s)?(\w+)$', line)     # 'name' or 'Type name'
        if cur and m:
            res[cur]['%d:%s' % (len(m.group(2)) // 2, m.group(3))] = int(m.group(1))
    return res


def check(arch, out):
    vs2022.set_arch(arch)
    fails = 0
    for hdr, macro in HEADERS:
        src = os.path.join(out, 'views_%s.cpp' % macro.lower())
        with open(src, 'w') as f:
            f.write(PRELUDE.get(macro, '#include <windows.h>\n#include <stddef.h>\n') +
                    '#include "%s"\n' % os.path.join(GAME, hdr))
        a, b = layouts(src, out, []), layouts(src, out, ['/D' + macro])
        both = sorted(set(a) & set(b))
        bad = []
        for c in both:
            if a[c]['(size)'] == OPAQUE and b[c]['(size)'] != OPAQUE:
                continue
            d = [(k, a[c][k], b[c][k]) for k in a[c] if k in b[c] and a[c][k] != b[c][k]]
            if d:
                bad.append('%s: client / DLL %s' % (c, ', '.join('%s %d / %d' % x for x in d[:4])))
        for line in bad:
            print('FAIL %s %s %s' % (arch, hdr, line))
        print('%s %s: %d classes in both views, %d differ' % (arch, hdr, len(both), len(bad)))
        fails += len(bad)
    return fails


def member(cls, name, ptr):
    """The offset of member `name` (`name+Np`: N pointer slots on) in a layout, the outermost occurrence."""
    if name == '(size)':
        return cls['(size)']
    m = re.match(r'(\w+)(?:\+(\d+)([pb]))?$', name)
    hits = sorted((int(k.split(':')[0]), v) for k, v in cls.items() if k.split(':', 1)[-1] == m.group(1))
    if not hits:
        return None
    return hits[0][1] + int(m.group(2) or 0) * (ptr if m.group(3) == 'p' else 1)


def check_foreign(arch, out):
    vs2022.set_arch(arch)
    ptr = 8 if arch == 'x64' else 4
    fails = 0
    for i, (name, vinc, vcls, rinc, rcls, pairs) in enumerate(FOREIGN):
        lay = []
        for side, incs, cls in (('view', vinc, vcls), ('real', rinc, rcls)):
            src = os.path.join(out, 'foreign_%d_%s.cpp' % (i, side))
            with open(src, 'w') as f:
                f.write('#include <windows.h>\n#include <stddef.h>\n')
                for h in incs:
                    f.write(inc_line(h))
            res = layouts(src, out, [], foreign=True)
            if cls not in res:
                raise SystemExit('views: %s: no layout of %s (%s)' % (name, cls, side))
            lay.append(res[cls])
        bad = []
        for pair in pairs:
            vm, rm = pair[:2]
            a, b = member(lay[0], vm, ptr), member(lay[1], rm, ptr)
            if a is None or b is None or (a < b if pair[2:] == ('ge',) else a != b):
                bad.append('%s %s / %s %s' % (vm, a, rm, b))
        for line in bad:
            print('FAIL %s foreign %s: %s' % (arch, name, line))
        print('%s foreign %s: %d members, %d differ' % (arch, name, len(pairs), len(bad)))
        fails += len(bad)
    return fails


# a parameter's calling-convention class (FOREIGN_VIRTUAL's args, both sides): i an integer of up to 4 bytes (one
# slot either way), p pointer-sized (pointers, references, intptr_t), q 8 bytes, f float, d double
ABI = {'i': '4', 'p': '(int)sizeof(void *)', 'q': '8', 'f': '104', 'd': '108'}


def side_of(text, i):
    """'A|B' (view | real) or one text for both"""
    return text.split('|')[i].strip() if '|' in text else text


def vslots(src, out, incs, checks):
    """{(cls, fn): vftable index} of one /Zs compile of the includes, and the set of failed checks: checks is
    [(tag, cls, fn, ret, args)] (args None: not checked), each a static_assert on cls::fn's return type and, with
    args, its parameter types (X3 round 6: a float the view passes as an int arrives in another register on x64)"""
    with open(src, 'w') as f:
        f.write('#include <windows.h>\n#include <stddef.h>\n')
        for h in incs:
            f.write(inc_line(h))
        f.write('#include <tuple>\n#include <type_traits>\n'
                'template <class T> struct sh3_ret_of;\n'
                'template <class T> struct sh3_abi { enum { value = std::is_reference<T>::value ? (int)sizeof(void *) : '
                'std::is_floating_point<T>::value ? 100 + (int)sizeof(T) : sizeof(T) <= 4 ? 4 : (int)sizeof(T) }; };\n'
                'template <class R, class C, class... A> struct sh3_ret_of<R (C::*)(A...)> { typedef R type; '
                'typedef std::tuple<std::integral_constant<int, sh3_abi<A>::value>...> args; };\n')
        for tag, cls, fn, ret, args in checks:
            f.write('static_assert(std::is_same<sh3_ret_of<decltype(&%s::%s)>::type, %s>::value, "SH3_VIEW_RET_%s");\n'
                    % (cls, fn, ret, tag))
            if args is not None:
                f.write('static_assert(std::is_same<sh3_ret_of<decltype(&%s::%s)>::args, std::tuple<%s>>::value, "SH3_VIEW_ARGS_%s");\n'
                        % (cls, fn, ', '.join('std::integral_constant<int, %s>' % ABI[c] for c in args.split()), tag))
    flags = [f for f in vs2022.compile_flags() if not f.startswith('/we')]
    inc = []
    for d in FOREIGN_INC:
        inc += ['/I', os.path.join(GAME, d)]
    r = vs2022.run([vs2022.cl(), '/nologo', '/c', '/Zs', '/MD', '/O2', '/I', GAME, '/I', os.path.join(GAME, 'Kernel'),
                    '/I', LIBINC] + inc + flags + ['/d1reportAllClassLayout', src], out)
    text = r.stdout + r.stderr
    errors = [l for l in text.splitlines() if ' error ' in l]
    failed = set(m.group(1) for l in errors for m in [re.search(r'SH3_VIEW_(?:RET|ARGS)_(\w+)', l)] if m)
    if r.returncode and any('SH3_VIEW_' not in l for l in errors):
        raise SystemExit('views: %s does not compile\n%s' % (src, '\n'.join(l for l in errors if 'SH3_VIEW_' not in l)[:3000]))
    want = {(c[1], c[2]) for c in checks}
    slots, cur = {}, None
    for line in r.stdout.splitlines():
        m = re.match(r'([\w:]+)::\$vftable@', line)
        if m:
            cur = m.group(1)
            continue
        m = re.match(r'\s*(\d+)\t\| &.*::(\w+)\s*$', line)
        if m and (cur, m.group(2)) in want:
            slots[(cur, m.group(2))] = int(m.group(1))
    return slots, failed


def check_virtual(arch, out):
    vs2022.set_arch(arch)
    fails = 0
    res = {}        # (side, i) -> (slot, failed)
    for s, side in enumerate(('view', 'real')):
        groups = {}
        for i, e in enumerate(FOREIGN_VIRTUAL):
            incs = tuple(e[1] if s == 0 else e[4])
            groups.setdefault(incs, []).append(i)
        for g, (incs, idx) in enumerate(sorted(groups.items())):
            checks = []
            for i in idx:
                e = FOREIGN_VIRTUAL[i]
                cls, fn = (e[2], e[3]) if s == 0 else (e[5], e[6])
                checks.append(('%d' % i, cls, fn, side_of(e[7], s), side_of(e[8], s) if len(e) > 8 else None))
            slots, failed = vslots(os.path.join(out, 'virtual_%s_%d.cpp' % (side, g)), out, incs, checks)
            for i, c in zip(idx, checks):
                res[(side, i)] = (slots.get((c[1], c[2])), c[0] in failed)
    for i, e in enumerate(FOREIGN_VIRTUAL):
        name = e[0]
        (vs, vbad), (rs, rbad) = res[('view', i)], res[('real', i)]
        bad = []
        if vs is None or vs != rs:
            bad.append('slot %s / %s' % (vs, rs))
        for b, side in ((vbad, 'view'), (rbad, 'real')):
            if b:
                bad.append('the %s does not return %s%s' % (side, side_of(e[7], side == 'real'),
                                                            ' or take (%s)' % side_of(e[8], side == 'real') if len(e) > 8 else ''))
        for line in bad:
            print('FAIL %s foreign virtual %s: %s' % (arch, name, line))
        print('%s foreign virtual %s: slot %s, returns %s%s: %s' % (arch, name, rs, e[7], ' (%s)' % e[8] if len(e) > 8 else '',
                                                                 'ok' if not bad else 'differ'))
        fails += len(bad)
    return fails


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    out = os.path.join(HERE, 'build', 'views')
    os.makedirs(out, exist_ok=True)
    archs = ['x86', 'x64'] if '--vs2022' in argv else ['x86']
    parts = [a.split('=', 1)[1] for a in argv if a.startswith('--part=')] or ['headers', 'foreign', 'virtual']   # (--part=X: one part only)
    fails = 0
    for part, fn in (('headers', check), ('foreign', check_foreign), ('virtual', check_virtual)):
        if part in parts:
            fails += sum(fn(arch, out) for arch in archs)
    print('views: %s' % ('passed' if not fails else 'FAILED (%d)' % fails))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
