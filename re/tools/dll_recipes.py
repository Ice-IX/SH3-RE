r"""dll_recipes.py: the per-image recipes of the functional from-source DLL builds (build_dll.py; docs/dll-rebuild/
DLL_OVERVIEW.md "Build tooling").  Data only, no side effects on import.

One entry per game DLL / plugin, keyed by its re/progress image name.  The TU lists, precompiled-header use,
link order and libraries follow the image's from-source layout (re/layouts/<image>_src.py, else
re/layouts/<image>.py; the `layout` key names it), with every byte-identity device left out (QUESTIONS.md
Q6): no blob, no POST step (TimeDateStamp / Rich header as link writes them), no hint-patched import
library, no import-order object, no measurement filler, no LateLib.  Kept: the FITTED Placeholder*.cpp TUs
of the layouts.  They are source (dead code that /OPT:REF discards) and reproduce the original's import set
where the original imports names only discarded code referenced; check_dll.py tolerates such "phantom"
imports either way (an import no code references is reported, not failed).

Keys:
  dll        output file name (also the module name of the import library other images link)
  image      re/progress/<image> (the original's names for check_dll.py / emucheck.py)
  project    the project directory (below src/silenthunter_root/silenthunter3/src)
  gl_tus     TUs compiled /GL as ltcgmatch.py compiles them (link /LTCG); empty = a plain link
  plain_tus  TUs compiled with their build.json as sh3match.py compiles them, in link order after gl_tus.
             An entry is a path (relative to `project`) or a dict:
               cpp      the path
               pch      'create' (/Yc<header>: compiled before every other TU) or 'use' (/Yu<header>)
               header   the PCH header (default StdAfx.h)
               defines  extra /D names of this TU (e.g. one Placeholder.cpp compiled three times)
               obj      the object's name (default the source's stem)
  rc         a resource script in `project` (rc.exe + cvtres.exe), linked after the TUs
  libs       link libraries in order:
               dll:NAME    the import library of OUR build of the game DLL NAME (build_dll.py finds it in
                           --implib-dir, else builds the dependency into OUT\deps\<image>)
               implib:NAME re/tools/data/sh3exe_build/implib/NAME.json made with implibdata.py (committed
                           names: MSVCP71's import library, which the toolkit lacks)
               vc7:F / vc71:F / psdk:F / dx:F   F in the VC7.1 SDK lib, the toolkit's lib, the Platform SDK's
                           Lib or the DirectX 9.0a SDK's Lib directory
               bink        binkw32.lib from RAD's binkw32.dll export names (third-party DLL read as data,
                           mt_implib.py without hint patching)
               tp:NAME     a static library compiled from public third-party release sources, verified by
                           SHA-256 against re/tools/data/third_party.json (third_party.py; Sound.act's
                           libvorbis / libogg, Q10 b)
               an absolute path
  flags      extra link flags (after /DLL /LTCG? /OPT:REF /BASE)
  def_name   link a .def that only names the module (LIBRARY "<dll>"), as the layouts do for the .act
  defines    functional-build switches added to every TU (Kernel only so far)
  base       preferred base (every game DLL: 0x10000000)
  original   the original image the check compares against (the Steam copy; read as data only)
  missing    not buildable from source yet: [what is missing, ...].  build_dll.py compiles what exists,
             tries the link (/FORCE:UNRESOLVED into a scratch file), prints this list and the link's
             unresolved names and exits 3.  No blob is ever linked.
  layout     the re/layouts module the recipe follows (documentation, tests)
  gwx_collision / audit   Kernel only (build_dll.py docstring)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402

SRC3 = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src')
STEAM = os.path.join(toolpaths.VANILLA, 'steam')
DXSDK_LIB = os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Lib')     # DirectX 9.0a SDK (read-only)
PSDK_LIB = os.path.join(toolpaths.PSDK, 'Lib')
BASE = 0x10000000

# the CRT tail every msvcr71 image links (DLL startup, the default DllMain, _ftol2, the EH helpers)
CRT = ['vc7:msvcrt.lib', 'vc7:oldnames.lib']


def _original(*cands):
    for c in cands:
        if os.path.exists(c):
            return c
    return cands[0]


def _steam(dll):
    return _original(os.path.join(STEAM, dll), os.path.join(toolpaths.GWX, dll))


def _pch(cpp, mode, **kw):
    d = {'cpp': cpp, 'pch': mode}
    d.update(kw)
    return d


def _recipe(image, dll, project, plain_tus, libs, layout, **kw):
    r = {'image': image, 'dll': dll, 'project': os.path.join(SRC3, project), 'gl_tus': [],
         'plain_tus': list(plain_tus), 'libs': list(libs), 'flags': [], 'base': BASE,
         'original': _steam(dll), 'layout': layout}
    r.update(kw)
    return r


RECIPES = {
    # ------------------------------------------------------------------ Kernel.dll (/LTCG; K0 + kfinal)
    'kernel': {
        'dll': 'Kernel.dll',
        'image': 'kernel',                     # re/progress/<image> (names of the original's functions)
        'project': os.path.join(SRC3, 'Kernel'),
        'layout': 'kernel',
        # the original's object (= link) order (re/layouts/kernel.py TUS)
        'gl_tus': ['Kernel.cpp', 'UserInput.cpp', 'Lights.cpp', 'Load.cpp', 'Math.cpp', 'Object.cpp',
                   'OTLENG_dx.CPP', 'Runtime.cpp', 'TEXMGR_dx.CPP', 'tga.cpp'],
        'plain_tus': [os.path.join('cServer', 'cServer.cpp'), 'ActionOrder.cpp', 'MultiSample.cpp'],
        # functional-build switches, defined for every TU of this build only (ltcgmatch and the hybrid
        # relink compile without them): KERNEL_K1_ACTION_ORDER = sTransform3DController::Action calls
        # ActionOrder.cpp (the original's summation order; Kernel.cpp, KERNEL_ASSESSMENT.md section 9);
        # KERNEL_MSAA = the multisample-antialiasing hooks of KernelImpl_D3D.h, implemented by the plain
        # object MultiSample.cpp, which adds the two exports SetMultiSampling / GetMultiSampling
        # (check_dll.py ALLOWED_NEW_EXPORTS; KERNEL_ASSESSMENT.md section 11)
        'defines': ['KERNEL_K1_ACTION_ORDER', 'KERNEL_MSAA'],
        'libs': [os.path.join(DXSDK_LIB, 'd3d9.lib'), os.path.join(DXSDK_LIB, 'd3dx9.lib'),
                 os.path.join(toolpaths.VC7LIB, 'msvcrt.lib'), os.path.join(toolpaths.VC7LIB, 'oldnames.lib'),
                 os.path.join(toolpaths.VC71, 'lib', 'kernel32.lib')] +
                [os.path.join(PSDK_LIB, n) for n in ('User32.Lib', 'Gdi32.Lib', 'AdvAPI32.Lib',
                                                    'WSock32.Lib', 'Uuid.Lib')],
        'base': BASE,
        'flags': ['/OPT:ICF'],
        'original': _original(os.path.join(STEAM, 'Kernel.dll'), os.path.join(toolpaths.GWX, 'Kernel.dll')),
        'audit': os.path.join(HERE, 'kernel_audit.py'),
        # TEMPORARY (GWX-DLL compatibility): remove when our own SH3Collisions applies CollisionDamageFactor
        # in ColisionableObject::HitDamage.  GWX's SH3Collisions.act (H.sie "Collision Damages Fix") scales
        # collision damage only when a stack slot holds a return address ending in 0xe8a0: the one
        # sObject::Action (MATCH) leaves when it calls a child (+0xc0 into the function; original 0x1000e8a0).
        # A filler object of int3 bytes linked before Object.obj moves the function to an address ending in
        # 0xe7e0 (mod 0x10000); its size is measured from a first link.  --no-gwx-collision: no filler (free
        # layout).  Checked by check_gwx_collision.py (KERNEL_ASSESSMENT.md section 12).
        'gwx_collision': {'symbol': '?Action@sObject@@UAEXM@Z', 'low16': 0xe7e0,
                          'pad': 'GwxCollisionPad.obj'},
    },

    # ------------------------------------------------------------------ engine DLLs
    'drawlib': _recipe('drawlib', 'DrawLib.dll', 'DrawLib',
                       ['DrawingBase.cpp', 'DrawingLayer.cpp', 'DrawingObjects.cpp', 'Placeholder.cpp'],
                       ['dll:Kernel.dll', 'vc71:kernel32.lib'] + CRT, 'drawlib'),
    'property': _recipe('property', 'property.dll', 'property', ['property.cpp', 'Placeholder.cpp'],
                        ['dll:Kernel.dll', 'vc71:kernel32.lib'] + CRT, 'property'),
    # static CRT (/MT): libcmt / libcpmt, imports KERNEL32 only.  The layout's second copy of
    # Placeholder.obj (Rich header only) is left out.
    'statemachine': _recipe('statemachine', 'StateMachine.dll', 'StateMachine',
                            ['StateMachine.cpp', 'Placeholder.cpp'],
                            ['vc7:kernel32.lib', 'vc7:libcmt.lib', 'vc71:libcpmt.lib', 'vc7:oldnames.lib'],
                            'statemachine'),
    'messagenet': _recipe('messagenet', 'MessageNet.dll', 'MessageNet',
                          [_pch('MessageNet.cpp', 'use'), _pch('IDManager.cpp', 'use'), _pch('Message.cpp', 'use'),
                           _pch('DefaultIDManager.cpp', 'use'), _pch('StdAfx.cpp', 'create'), 'Placeholder2.cpp'],
                          # kernel32: only the stage-2 build uses it (Stability.h StabOn: GetModuleHandleA /
                          # GetProcAddress); the original imports nothing from it, and without --stability nothing does
                          ['psdk:ShLwApi.Lib', 'vc7:msvcrt.lib', 'implib:msvcprt', 'vc7:oldnames.lib', 'vc7:kernel32.lib'],
                          'messagenet', flags=['/OPT:ICF', '/OPT:WIN98']),
    'filemanager': _recipe('filemanager', 'FileManager.dll', 'FileManager',
                           ['Placeholder.cpp', 'BigFile.cpp', 'CfgCrypt.cpp', 'FileManager.cpp', 'fmutil.cpp',
                            'FolderManager.cpp', 'IniFile.cpp', 'Archive.cpp', 'LocalProto.cpp', 'StdFile.cpp',
                            'UserPath.cpp',
                       'CPFileManager.cpp'],
                           ['dll:Kernel.dll', 'vc71:kernel32.lib', 'psdk:User32.Lib', 'implib:msvcprt'] + CRT,
                           'filemanager'),
    'utils': _recipe('utils', 'Utils.dll', 'Utils',
                     ['Placeholder3.cpp', 'DatStream.cpp', 'RuntimeCtl.cpp', 'Utils.cpp', 'GameplaySettings.cpp',
                      _pch('InitManager.cpp', 'use'), 'ObjectUtils.cpp', 'Language.cpp', 'MiniDumper.cpp',
                      'CString.cpp', 'Geometry.cpp', 'ObjectLibrary.cpp', _pch('TimeCompr.cpp', 'use'), 'Log.cpp',
                      'VarSet.cpp', _pch('StdAfx.cpp', 'create')],
                     ['dll:Kernel.dll', 'vc71:kernel32.lib', 'psdk:User32.Lib', 'dll:MessageNet.dll',
                      'dll:FileManager.dll', 'implib:msvcprt'] + CRT, 'utils', rc='Utils.rc',
                     # the original's .rsrc is read-only (0x40000040); cvtres's object section is writable
                     flags=['/SECTION:.rsrc,R']),
    'simdata': _recipe('simdata', 'SimData.dll', 'SimData',
                       [_pch('MissionObjects.cpp', 'use'), _pch('Sides.cpp', 'use'),
                        {'cpp': 'Placeholder.cpp', 'defines': ['SIMDATA_PLACEHOLDER=1'], 'obj': 'Placeholder1'},
                        _pch('Equipment.cpp', 'use'), _pch('Mission.cpp', 'use'), _pch('UnitNames.cpp', 'use'),
                        _pch('OrdnanceUnit.cpp', 'use'),
                        {'cpp': 'Placeholder.cpp', 'defines': ['SIMDATA_PLACEHOLDER=2'], 'obj': 'Placeholder2'},
                        _pch('Platforms.cpp', 'use'), _pch('RandomUnits.cpp', 'use'), _pch('UnitsRoster.cpp', 'use'),
                        _pch('SimData.cpp', 'use'), _pch('StdAfx.cpp', 'create'), _pch('Units.cpp', 'use'),
                        {'cpp': 'Placeholder.cpp', 'defines': ['SIMDATA_PLACEHOLDER=3'], 'obj': 'Placeholder3'}],
                       ['dll:Kernel.dll', 'vc71:kernel32.lib', 'psdk:AdvAPI32.Lib', 'dll:MessageNet.dll',
                        'dll:FileManager.dll', 'implib:msvcprt'] + CRT, 'simdata'),
    'missionengine': _recipe('missionengine', 'MissionEngine.dll', 'MissionEngine',
                             [_pch('MissionEngine.cpp', 'use'), _pch('StdAfx.cpp', 'create'), 'Placeholder.cpp'],
                             ['dll:Kernel.dll', 'vc71:kernel32.lib', 'dll:SimData.dll'] + CRT, 'missionengine'),

    # ------------------------------------------------------------------ plugins (.act)
    'movietex': _recipe('movietex', 'movietex.act', 'movietex', ['movietex.cpp', 'Placeholder.cpp'],
                        ['dll:Kernel.dll', 'psdk:Vfw32.Lib', 'bink', 'dll:property.dll'] + CRT +
                        ['vc71:kernel32.lib'], 'movietex'),
    'bezierwaypoint': _recipe('bezierwaypoint', 'BezierWaypoint.act', 'BezierWaypoint',
                              ['BezierWaypoint.cpp', 'Placeholder.cpp'],
                              ['vc71:kernel32.lib', 'dll:Kernel.dll', 'dll:property.dll'] + CRT, 'bezierwaypoint'),
    'anim': _recipe('anim', 'anim.act', 'anim', ['Anim.cpp', 'ExtAnim.cpp', 'Placeholder.cpp'],
                    ['dll:Kernel.dll', 'dll:property.dll', 'dll:Utils.dll', 'vc7:msvcrt.lib', 'vc71:kernel32.lib'],
                    'anim'),
    'lipssync': _recipe('lipssync', 'LipsSync.act', 'LipsSync',
                        ['EyeBall.cpp', 'FacialExpression.cpp', _pch('StdAfx.cpp', 'create'),
                         _pch('LipsSync.cpp', 'use'), 'Morph.cpp', 'Placeholder.cpp'],
                        ['dll:Kernel.dll', 'vc71:kernel32.lib', 'dll:property.dll', 'implib:msvcprt'] + CRT,
                        'lipssync', flags=['/OPT:WIN98']),
    'eventcamera': _recipe('eventcamera', 'EventCamera.act', 'EventCamera',
                           ['EventCamera.cpp', 'EvLaunch.cpp', 'Placeholder.cpp'],
                           ['dll:Kernel.dll', 'vc71:kernel32.lib', 'dll:property.dll', 'dll:FileManager.dll',
                            'dll:Utils.dll'] + CRT, 'eventcamera'),
    'cameramanager': _recipe('cameramanager', 'CameraManager.act', 'camera',
                             ['CameraManager.cpp', 'GameCameras.cpp', 'Placeholder.cpp'],
                             ['dll:Kernel.dll', 'vc71:kernel32.lib', 'dll:property.dll', 'dll:Utils.dll'] + CRT,
                             'cameramanager'),
    'camerabehavior': _recipe('camerabehavior', 'CameraBehavior.act', os.path.join('camera', 'CameraBehavior'),
                              ['AxisRender.cpp', 'AxisRotation.cpp', 'CameraEffects.cpp', 'CameraParams.cpp',
                               'CameraPositioner.cpp', 'CommandForward.cpp', 'EditObjPos.cpp', 'ElasticPendulum.cpp',
                               'FollowPath.cpp', 'FollowPathMonitor.cpp', 'FollowPathMsgMonitor.cpp', 'FreeMove.cpp',
                               'HideObj.cpp', 'Optical.cpp', 'ReportCamera.cpp', 'RestrictedRotation.cpp',
                               'ShocksCollision.cpp', 'Spherical.cpp', 'Springs.cpp', 'SubFolow.cpp',
                               'Placeholder1.cpp', 'Placeholder2.cpp',
                       'CPCamera.cpp'],
                              ['dll:StateMachine.dll', 'dll:Kernel.dll', 'vc71:kernel32.lib', 'dll:property.dll',
                               'dll:CameraManager.act', 'dll:Utils.dll'] + CRT, 'camerabehavior_src', def_name=True),
    'statemachinectl': _recipe('statemachinectl', 'StateMachineCtl.act', 'StateMachineCtl',
                               [_pch('FakeActionCtl.cpp', 'use'), _pch('StateMachineCtl.cpp', 'use'),
                                _pch('VarActions.cpp', 'use'), _pch('SMActionInst.cpp', 'use'),
                                _pch('AnimActions.cpp', 'use'), _pch('StateMachineWrapper.cpp', 'use'),
                                _pch('ObjFind.cpp', 'use'), _pch('StdAfx.cpp', 'create'), 'Placeholder1.cpp'],
                               ['dll:Kernel.dll', 'dll:property.dll', 'dll:StateMachine.dll', 'vc71:kernel32.lib',
                                'dll:Utils.dll', 'implib:msvcprt'] + CRT, 'statemachinectl', flags=['/OPT:WIN98']),
    'particles': _recipe('particles', 'Particles.act', 'Particles',
                         ['FastParticleGenerator.cpp', 'ParticleGenerator.cpp', 'Placeholder.cpp'],
                         ['dll:Kernel.dll', 'vc71:kernel32.lib', 'dll:property.dll', 'vc7:msvcrt.lib'], 'particles'),
    'sh3sound': _recipe('sh3sound', 'SH3Sound.act', 'SH3Sound',
                        ['SdAirplane.cpp', 'SdAlgo.cpp', 'SdAmbient.cpp', 'SdDetect.cpp', 'SdMenu.cpp', 'SdMusic.cpp',
                         'SdProxyStop.cpp', 'SdShipCtl.cpp', 'SdSpeechCtl.cpp', 'SdSplashWave.cpp', 'SdSubCtl.cpp',
                         'SHSound.cpp', 'SonarCtl.cpp', 'Placeholder.cpp',
                       'CPSound.cpp'],
                        ['dll:Kernel.dll', 'dll:property.dll', 'vc71:kernel32.lib', 'dll:FileManager.dll',
                         'dll:Utils.dll'] + CRT, 'sh3sound'),
    'effectmanagers': _recipe('effectmanagers', 'EffectManagers.act', 'EffectManagers',
                              [_pch('EffectLauncher.cpp', 'use'), _pch('InteriorEffectsManager.cpp', 'use'),
                               _pch('InteriorActions.cpp', 'use'), _pch('InteriorSMProxy.cpp', 'use'),
                               _pch('LightEffect.cpp', 'use'), _pch('Timers.cpp', 'use'),
                               _pch('TextureChanger.cpp', 'use'), _pch('StdAfx.cpp', 'create')],
                              ['dll:Kernel.dll', 'dll:property.dll', 'dll:StateMachine.dll', 'vc71:kernel32.lib',
                               'dll:Utils.dll', 'implib:msvcprt'] + CRT, 'effectmanagers', flags=['/OPT:WIN98']),
    'envsim': _recipe('envsim', 'EnvSim.act', 'EnvSim',
                      ['Clouds.cpp', 'DisableTransparentSorting.cpp', 'EnvColors.cpp', 'Flash.cpp', 'Float.cpp',
                       'Fog.cpp', 'FogDistance.cpp', 'GeneratorControl.cpp', 'GlobalWind.cpp', 'Moon.cpp', 'Rain.cpp',
                       'RangeFog.cpp', 'SEnvMgr.cpp', 'ShipWake.cpp', 'ShipWakeRender.cpp', 'Sky.cpp', 'Sun.cpp',
                       'VisualDamage.cpp', 'VisualDamageManager.cpp',
                       'Placeholder1.cpp', 'Placeholder2.cpp', 'Placeholder3.cpp', 'Placeholder4.cpp',
                       'CPEnvSim.cpp'],     # community-patch features (docs/community-patches/NATIVE_DLLS.md)
                      ['dll:Kernel.dll', 'dll:property.dll', 'dll:MessageNet.dll', 'dll:SimData.dll',
                       'dll:FileManager.dll', 'dll:Utils.dll', 'vc7:msvcrt.lib', 'vc71:kernel32.lib',
                       'vc7:oldnames.lib'], 'envsim_src',
                      # ENVSIM_CP: the community-patch hooks (Fog.cpp, SEnvMgr.cpp), functional build only: without it the
                      # TUs compile as the byte-level tools (sh3match, the hybrid relink) expect
                      defines=['ENVSIM_CP']),
    'sh3collisions': _recipe('sh3collisions', 'SH3Collisions.act', 'SH3Collisions',
                             ['AmmoDamageInfo.cpp', 'ColisionableObject.cpp', 'DamageEffects.cpp', 'Debris.cpp',
                              'Explossive.cpp', 'ObjectRemains.cpp', 'RestrictMovement.cpp',
                              'ScalableParticleEffect.cpp', 'SH3CollisionEffects.cpp', 'SH3CollisionsCommands.cpp',
                              'SH3ColManager.cpp', 'SH3ZonesCtrl.cpp', 'SH3ZonesProps.cpp', 'ShipDamageState.cpp',
                              'SinkingEffects.cpp', 'StaticObject.cpp', 'TerrainCollider.cpp', 'DamageMessages.cpp',
                              'Placeholder1.cpp', 'Placeholder2.cpp', 'Placeholder3.cpp', 'Placeholder4.cpp',
                       'CPCollisions.cpp'],
                             ['dll:Kernel.dll', 'dll:property.dll', 'vc71:kernel32.lib', 'dll:MessageNet.dll',
                              'dll:FileManager.dll', 'dll:Utils.dll', 'implib:msvcprt'] + CRT, 'sh3collisions_src',
                             def_name=True),
    'sh3controllers': _recipe('sh3controllers', 'SH3Controllers.act', 'SH3Controllers',
                              ['AimCannon.cpp', 'BirdCtrl.cpp', 'Blend.cpp', 'BumpMap.cpp', 'Caustics.cpp',
                               'CityLights.cpp', 'ClipPlane.cpp', 'ConfigureBumpMap.cpp', 'Dial.cpp',
                               'EffectChoices.cpp', 'EnvData.cpp', 'EnvMap.cpp', 'FadeObject.cpp', 'Flag.cpp',
                               'FloatingObject.cpp', 'Focusable3DObj.cpp', 'Fog.cpp', 'FollowParent.cpp',
                               'GenControl.cpp', 'InteriorLight.cpp', 'Label.cpp', 'Lod.cpp', 'LookAt.cpp',
                               'MeshAnimation.cpp', 'MipMapBias.cpp', 'MoveCannon.cpp', 'RadarView.cpp',
                               'RayTracedHalo.cpp', 'SearchLightEffect.cpp', 'SelfColor.cpp', 'SensorData.cpp',
                               'ShellCounter.cpp', 'ShellManager.cpp', 'ShiftTexture.cpp', 'SM_WatchMan.cpp',
                               'SpecularMask.cpp', 'UnderWaterObj.cpp', 'UnitMark.cpp', 'VisibleUnderWater.cpp',
                               'WatchMan.cpp', 'WaterInteraction.cpp', 'WaterReflection.cpp'],
                              ['dll:Kernel.dll', 'dll:property.dll', 'dll:StateMachine.dll', 'dll:FileManager.dll',
                               'dll:Utils.dll', 'vc7:msvcrt.lib', 'implib:msvcprt', 'vc71:kernel32.lib',
                               'vc7:oldnames.lib'], 'sh3controllers_src', flags=['/OPT:ICF'], def_name=True),
    # /LTCG (38 of 41 objects /GL in the original; sh3sim_src.py compiles the 36 written TUs; the FITTED
    # caller stand-in SimRefs.cpp is not linked)
    'sh3sim': _recipe('sh3sim', 'SH3Sim.act', 'SH3Sim',
                      ['CPSim.cpp'],        # community-patch features, not /GL (docs/community-patches/NATIVE_DLLS.md)
                      ['dll:Kernel.dll', 'dll:property.dll', 'dll:DrawLib.dll', 'dll:MessageNet.dll',
                       'dll:SimData.dll', 'dll:FileManager.dll', 'dll:Utils.dll', 'vc7:msvcrt.lib',
                       'vc71:kernel32.lib', 'vc7:oldnames.lib'], 'sh3sim_src',
                      gl_tus=[t + '.cpp' for t in (
                          'Sim', 'Airplane', 'CostalDefense', 'Hydro', 'Ship', 'Submarine', 'BoldsLauncher',
                          'Cannon', 'DCRack', 'Hedgehog', 'KGun', 'Searchlight', 'SubTorpedoSys', 'Turret',
                          'AIAirplane', 'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'Bold',
                          'Bomb', 'DepthCharge', 'Shell', 'Torpedo', 'LuTorpedo', 'FaTorpedo', 'AcousticTorpedo',
                          'SimNetEx', 'SimMessages', 'SimNet', 'SimLabel', 'Extensible', 'Funnel', 'Sensor',
                          'SimUnit')],
                      # SH3SIM_CP: the community-patch hooks (Reload, Detect, vf41, vf42, the obj_Sensor copy ctor), functional
                      # build only: without it the TUs compile as the byte-level tools expect
                      defines=['SH3SIM_CP']),

    # ------------------------------------------------------------------ Sound.act (P11, Q10 b)
    # The game TUs, then the wave reader (Wave.c) and the mpglib port (mpglib\, both game-compiled code in
    # the original: 0x10008ef0-0x1000e804), then libvorbis 1.0 + vorbisfile (tp:sound_vorbis, where the
    # original's VC6 library sat) and libogg 1.0 (tp:sound_ogg), compiled from the verified public release
    # sources (third_party.py; docs/dll-rebuild/P11.md).  mpglib's dct64.cpp / layer2.cpp / layer3.cpp include
    # LAME 3.96.1's tables and DCTs (LGPL) from the third-party folder (Sound\build.json's tp: include).
    # There is no EAX library: the EAX property sets are Sound.cpp's.
    'sound': _recipe('sound', 'Sound.act', 'Sound',
                     ['Mp3Stream.cpp', 'Playlist.cpp', 'SdPlaylist.cpp', 'SMicrophone.cpp', 'Sound.cpp',
                      'SoundFile.cpp', 'SoundList.cpp', 'SoundMgr.cpp', 'SSource.cpp', 'SysMain.cpp',
                      'Wave.c'] +
                     [os.path.join('mpglib', t) for t in ('common.cpp', 'dct64.cpp',
                                                          'decode.cpp', 'interface.cpp',
                                                          'layer2.cpp', 'layer3.cpp', 'tabinit.cpp')] +
                     ['Placeholder.cpp'],
                     ['dll:Kernel.dll', 'dx:dsound.lib', 'psdk:WinMM.Lib', 'dll:property.dll', 'vc71:kernel32.lib',
                      'psdk:User32.Lib', 'psdk:Ole32.Lib', 'tp:sound_vorbis', 'dll:Utils.dll'] + CRT +
                     ['tp:sound_ogg', 'psdk:Uuid.Lib'],
                     'sound_src', def_name=True),
    'multiplayer': _recipe('multiplayer', 'Multiplayer.act', 'Multiplayer',
                           ['Client.cpp', 'FileTransfer.cpp', 'LobbyRemote.cpp', 'LobbyLan.cpp', 'Lobby.cpp',
                            'Master.cpp', 'NetworkMonitor.cpp', 'NetworkTester.cpp', 'SessionInfo.cpp', 'Replay.cpp',
                            'Pages.cpp', 'PageNetSession.cpp', 'PageModes.cpp', 'IcfFolds.cpp', 'StdAfx.cpp'] +
                           # the ubi.com SDK (Q10 c, P12): its written configuration objects and the graceful
                           # stand-in of the three SDK classes the game calls (docs/dll-rebuild/P12.md)
                           [os.path.join('GameServiceSDK', t) for t in (
                               'GSConfig.cpp', 'GSIniFile.cpp', 'GSLobbyStub.cpp', 'Placeholder.cpp')] +
                           [os.path.join('GameService', 'Source', t) for t in (
                               'GameClient.cpp', 'GSBitStream.cpp', 'GSLobbySettings.cpp', 'GameLobbyLan.cpp',
                               'GameLobbyRemote.cpp', 'GameServer.cpp', 'GSSocket.cpp', 'GSAddress.cpp',
                               'GSMessage.cpp', 'GSPacker.cpp', 'GSTimer.cpp', 'ClientPlayerList.cpp',
                               'SimpleCrypt.cpp', 'GSTrace.cpp', 'GSPlayerList.cpp', 'GSByteOrder.cpp',
                               'ClientPlayer.cpp', 'GSItem.cpp', 'GSString.cpp', 'GSLobby.cpp', 'GSTimerBase.cpp',
                               'GSSession.cpp', 'GSSessionList.cpp', 'GSConnect.cpp', 'GSLinkMsg.cpp',
                               'GSLinkPack.cpp', 'GSLobbyMsgs.cpp', 'GSLobbyInfo.cpp', 'GSLink.cpp', 'GSRegistry.cpp',
                               'GSResult.cpp', 'ServerPlayer.cpp', 'GSSelect.cpp', 'GSNames.cpp', 'GSService.cpp')],
                           ['dll:Kernel.dll', 'psdk:WS2_32.Lib', 'dll:property.dll', 'psdk:WinInet.Lib',
                            'vc71:kernel32.lib', 'dll:MessageNet.dll', 'dll:FileManager.dll', 'dll:Utils.dll',
                            'implib:msvcprt'] + CRT, 'multiplayer_src'),
    # static CRT (/MT: libcmt) and static ATL 7.1 (atls.lib: CAtlBaseModule, its initializer); the DirectShow
    # GUIDs from the DirectX SDK's strmiids.lib (re/docs/intro.md, re/layouts/intro.py)
    'intro': _recipe('intro', 'Intro.dll', 'Intro',
                     [_pch('Intro.cpp', 'use', header='Windowless_pch.h'),
                      _pch('Windowless_pch.cpp', 'create', header='Windowless_pch.h'),
                      _pch('Windowless.cpp', 'use', header='Windowless_pch.h')],
                     [os.path.join(DXSDK_LIB, 'strmiids.lib'), toolpaths.ATLS_LIB, 'vc7:libcmt.lib',
                      'vc7:kernel32.lib', 'psdk:User32.Lib', 'psdk:Gdi32.Lib', 'psdk:Ole32.Lib',
                      'vc7:oldnames.lib'], 'intro'),
}

# The community-patch hooks of the small four plugins (docs/community-patches/NATIVE_DLLS.md, N4), functional build
# only: without the define the existing TUs compile as the byte-level tools expect.
for _k, _d in (('camerabehavior', 'CAMERABEHAVIOR_CP'), ('sh3collisions', 'SH3COLLISIONS_CP'),
               ('sh3sound', 'SH3SOUND_CP'), ('filemanager', 'FILEMANAGER_CP')):
    RECIPES[_k]['defines'] = list(RECIPES[_k].get('defines') or []) + [_d]


def by_dll(name):
    """The recipe key of a DLL file name (case-insensitive), or None."""
    for k, r in RECIPES.items():
        if r['dll'].lower() == name.lower():
            return k
    return None


def tu_entries(recipe):
    """[(entry dict, gl)] in link order; every entry has cpp, pch, header, defines, obj."""
    out = []
    for gl, lst in ((True, recipe.get('gl_tus') or []), (False, recipe.get('plain_tus') or [])):
        for t in lst:
            e = dict(t) if isinstance(t, dict) else {'cpp': t}
            e.setdefault('pch', None)
            e.setdefault('header', 'StdAfx.h')
            e.setdefault('defines', [])
            e.setdefault('obj', os.path.splitext(os.path.basename(e['cpp']))[0])
            out.append((e, gl))
    return out


def dependencies(recipe):
    """[recipe key] of the game DLLs whose import libraries the recipe links (from our builds)."""
    out = []
    for lib in recipe.get('libs') or []:
        if isinstance(lib, str) and lib.startswith('dll:'):
            k = by_dll(lib[4:])
            if k is None:
                raise KeyError('no recipe builds %s' % lib[4:])
            out.append(k)
    return out


def build_order(keys=None):
    """Recipe keys in dependency order (each after the images it links against)."""
    keys = list(keys or RECIPES)
    done, out = set(), []

    def visit(k, stack=()):
        if k in done:
            return
        if k in stack:
            raise ValueError('dependency cycle: %s' % ' -> '.join(stack + (k,)))
        for d in dependencies(RECIPES[k]):
            visit(d, stack + (k,))
        done.add(k)
        out.append(k)
    for k in keys:
        visit(k)
    return out
