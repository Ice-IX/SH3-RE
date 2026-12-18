r"""Build and run the file-format and save round-trip tests (docs/modernization/TEST_PLAN.md T3 list 3 "file formats" and
T5 "saves"): the real TUs of the game (compiled as for matching, project build.json) linked into one test program per
format, every engine / DLL import they reference but the test does not exercise bound to a stand-in that aborts.

Usage: python run_tests.py [--vs2022] [name ...]
  (VC7.1: the TUs through re\tools\buildlib.compile_tu, the test and the stubs by cl 7.10 /MD, msvcr71;
   --vs2022: the TUs through vs2022.compile_tu, everything by the pinned VS2022 toolset with the 3a flags.)

The programs (PROGRAMS below):
  fmt_replay   Multiplayer.act's replay files (.sav / .rsf / .isf / save.tmp / replay.tmp): CReplayWriter -> file ->
               CReplayReader, header, seed and chunks equal; corrupted headers and chunks rejected
  fmt_crew     sh3.exe's crew file (crew_config_<save>.cfg, Crew_Career_<n>.cfg; the crew record g_crew, H.sie's
               record 1 included) and NavalAcademy.log through gameinfo.cpp's writers and readers and FileManager's
               real CIniFile
  fmt_colmsg   SH3Collisions.act's 8 damage messages (DamageMessages.cpp), the same round trip
  fmt_mission  SimData.dll's mission files (.mis: campaign layers, single / multiplayer missions, patrol patterns):
               CMission::Deserialize -> Serialize -> Deserialize -> Serialize on every shipped .mis, byte-identical
  fmt_simdata  SimData.dll's unit database (DefSide, CargoDef, the platforms, the roster): the shipped data loaded,
               saved, loaded and saved again into the run folder, every file byte-identical
  fmt_gameplay Utils.dll's GameplaySettings.cfg (presets, [Current], percentages, AlwaysAutotargeting, Init)
  fmt_files    FileManager's WriteBinaryFile / ReadBinaryFile and sh3.exe's save date record (.dte)
  fmt_envmsg   EnvSim's weather / time messages and Utils' time compression manager, the same round trip
  fmt_mpmsg    Multiplayer's session records (SPlayerId, SStartInfo) and the network tester's message, the same round trip
  fmt_sh3msg   sh3.exe's page / game messages (CPageNetObject, CTorpedoNet, CNetChat, CPNSTextMessage, CGameInfoTorpedo)
  fmt_misnet   sh3.exe's 15 mission messages (MisNet.cpp; four of them are the instant save's), the same round trip
  fmt_msgstream  the message stream (MessageNet CNetStream: the body of every .sav / .isf chunk and network packet) and
               SH3Sim.act's 21 network messages (SimMessages.cpp): read -> write -> read -> write, byte-identical;
               a truncated stream sets the error flag
Each program prints its result and FINDING lines (original behaviour a test found, reported only: they do not fail).

[Stability] CheckBrokenFiles (TEST_DECISIONS item 12, BROKEN-FILES in docs/stability/GAMEPLAY_FIXES.md): the five
programs of the broken-file readers are also built as <name>_stab (STAB_VARIANTS): every TU with STAB_ENABLED (sh3.exe's
TUs also STAB_EXE), the test with FMT_STAB (fmt_stab.h: the program is the exe and runs itself once per setting:
the fix, CheckBrokenFiles=0, Enabled=0).  The plain program runs 1.4b's code and checks 1.4b's silent load; the stab
program checks the refusal / default and its log line with the switch on, 1.4b's result with it off, and that every
intact file (the shipped ones where the program reads them) loads without a log line.
"""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_SRC = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(HERE, '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
import buildlib as S  # noqa: E402
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import vs2022  # noqa: E402

GAME = os.path.join(_SRC, r'silenthunter_root\silenthunter3\src')
MSVCRT_DIR = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
MSVCR71 = os.path.join(MSVCRT_DIR, '..', '..', 'SDK', 'v1.1', 'Bin')

ENG = {
    '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_stub_pEngAlloc',
    '__imp_?EngFree@@YAXPAX@Z': '_stub_pEngFree',
    '__imp_?WriteMessage@@3P6AXPAD@ZA': '_stub_pWriteMessageVar',
    # the TObjectCreator globals of the message classes register themselves at start-up
    '__imp_?Register@IObjectCreator@MsgNet@@SA_NPAV12@@Z': '_stub_pReturnTrue',
    '__imp_?UnRegister@IObjectCreator@MsgNet@@SA_NG@Z': '_stub_pReturnTrue',
    '__imp_?ExportClass@CRuntimeProps@@QAEXPAD0W4RuntimeCategory@@PAVCProperty@@@Z': '_stub_pThisNop4',
}

# name -> (project TUs below src\silenthunter_root\silenthunter3\src, the test source, stand-ins {symbol: stub},
#          extra include folders below GAME)
PROGRAMS = {
    'fmt_replay': (['Multiplayer\\Replay.cpp', 'Multiplayer\\FileTransfer.cpp', 'Multiplayer\\Client.cpp',
                    'Multiplayer\\NetworkTester.cpp', 'Multiplayer\\LobbyRemote.cpp'],
                   'test_fmt_replay.cpp', dict(ENG, **{
                       '__imp_?GetDefaultIDManager@MsgNet@@YAPAVIIDManager@1@XZ': '_stub_pGetDefaultIDManager',
                   }), ['Multiplayer', 'MessageNet']),
    'fmt_crew': (['game\\gameinfo.cpp', 'FileManager\\IniFile.cpp', 'FileManager\\CfgCrypt.cpp'],
                 'test_fmt_crew.cpp', dict(ENG, **{'__imp_?GetUserPath@@YAPADXZ': '_fmt_pGetUserPath'}), ['game', 'MessageNet', 'menubase', '..\\..\\lib\\include']),
    'fmt_msgstream': (['MessageNet\\Message.cpp', 'MessageNet\\MessageNet.cpp', 'MessageNet\\IDManager.cpp',
                       'MessageNet\\DefaultIDManager.cpp', 'SH3Sim\\SimMessages.cpp', 'SH3Sim\\SimNetEx.cpp'],
                      'test_fmt_msgstream.cpp', dict(ENG), ['SH3Sim', 'Sim', 'MessageNet', 'Utils']),
    'fmt_colmsg': (['MessageNet\\Message.cpp', 'MessageNet\\MessageNet.cpp', 'MessageNet\\IDManager.cpp',
                    'MessageNet\\DefaultIDManager.cpp', 'SH3Collisions\\DamageMessages.cpp',
                    'SH3Collisions\\DamageEffects.cpp'],
                   'test_fmt_colmsg.cpp', dict(ENG), ['SH3Collisions', 'MessageNet', 'Utils']),
    'fmt_mission': (['SimData\\' + t for t in ('SimData.cpp', 'Mission.cpp', 'MissionObjects.cpp', 'Units.cpp',
                                                    'UnitNames.cpp', 'Sides.cpp', 'Platforms.cpp', 'RandomUnits.cpp',
                                                    'Equipment.cpp', 'OrdnanceUnit.cpp', 'UnitsRoster.cpp')] +
                    ['FileManager\\IniFile.cpp', 'FileManager\\CfgCrypt.cpp', 'MessageNet\\IDManager.cpp',
                     'MessageNet\\DefaultIDManager.cpp'],
                    'test_fmt_mission.cpp', dict(ENG), ['SimData', '..\\..\\lib\\include']),
    'fmt_simdata': (['SimData\\' + t for t in ('SimData.cpp', 'Mission.cpp', 'MissionObjects.cpp', 'Units.cpp',
                                                    'UnitNames.cpp', 'Sides.cpp', 'Platforms.cpp', 'RandomUnits.cpp',
                                                    'Equipment.cpp', 'OrdnanceUnit.cpp', 'UnitsRoster.cpp')] +
                    ['FileManager\\IniFile.cpp', 'FileManager\\CfgCrypt.cpp', 'MessageNet\\IDManager.cpp',
                     'MessageNet\\DefaultIDManager.cpp'],
                    'test_fmt_simdata.cpp', dict(ENG), ['SimData', '..\\..\\lib\\include']),
    'fmt_gameplay': (['Utils\\GameplaySettings.cpp', 'FileManager\\IniFile.cpp', 'FileManager\\CfgCrypt.cpp'],
                     'test_fmt_gameplay.cpp', dict(ENG, **{'__imp_?GetUserPath@@YAPADXZ': '_fmt_pGetUserPath'}),
                     ['Utils']),
    'fmt_files': (['FileManager\\FileManager.cpp', 'FileManager\\LocalProto.cpp', 'FileManager\\fmutil.cpp', 'Menu\\MapTools.cpp'],
                  'test_fmt_files.cpp', dict(ENG), ['Menu', 'MessageNet', 'Utils', 'game', 'menubase',
                                                    '..\\..\\lib\\include']),
    'fmt_envmsg': (['MessageNet\\Message.cpp', 'MessageNet\\MessageNet.cpp', 'MessageNet\\IDManager.cpp',
                    'MessageNet\\DefaultIDManager.cpp', 'EnvSim\\SEnvMgr.cpp', 'Utils\\TimeCompr.cpp'],
                   'test_fmt_envmsg.cpp', dict(ENG), ['.', 'MessageNet']),   # (not EnvSim/: its Float.h hides <float.h>)
    'fmt_mpmsg': (['MessageNet\\Message.cpp', 'MessageNet\\MessageNet.cpp', 'MessageNet\\IDManager.cpp',
                   'MessageNet\\DefaultIDManager.cpp', 'Multiplayer\\SessionInfo.cpp', 'Multiplayer\\Client.cpp',
                   'Multiplayer\\NetworkTester.cpp', 'Multiplayer\\FileTransfer.cpp', 'Multiplayer\\LobbyRemote.cpp'],
                  'test_fmt_mpmsg.cpp', dict(ENG), ['Multiplayer', 'MessageNet']),
    'fmt_sh3msg': (['MessageNet\\Message.cpp', 'MessageNet\\MessageNet.cpp', 'MessageNet\\IDManager.cpp',
                    'MessageNet\\DefaultIDManager.cpp', 'SH3\\Pages\\PageBarracks.cpp', 'SH3\\Pages\\PageTorpedo.cpp',
                    'SH3\\Pages\\PageNetSync.cpp', 'Menu\\ListModelCtl.cpp', 'game\\GameInfoSensor.cpp',
                    'Mission\\MisContacts.cpp'],
                   'test_fmt_sh3msg.cpp', dict(ENG), ['MessageNet', 'Utils']),
    'fmt_misnet': (['MessageNet\\Message.cpp', 'MessageNet\\MessageNet.cpp', 'MessageNet\\IDManager.cpp',
                    'MessageNet\\DefaultIDManager.cpp', 'Mission\\MisNet.cpp',
                    'SH3\\Pages\\PageBarracks.cpp', 'SH3\\Pages\\PageTorpedo.cpp', 'Mission\\MisContacts.cpp',
                    'Menu\\SaveMsgs.cpp'],
                   # (SH3/Pages/NetStream.h's out-of-line CNetStream members: WriteInt 0x429230 from PageBarracks.cpp,
                   #  SerializeUChar 0x4100a0 from PageTorpedo.cpp, ReadBytes 0x4b36b0 from MisContacts.cpp)
                   'test_fmt_misnet.cpp', dict(ENG), ['Mission', 'MessageNet', 'Utils', 'game', 'menubase', 'Menu',
                                                      '..\\..\\lib\\include']),
}

# <name>_stab -> (the program, its TUs that are sh3.exe's: STAB_EXE)
STAB_VARIANTS = {
    'fmt_crew_stab': ('fmt_crew', ['game\\gameinfo.cpp']),
    'fmt_mission_stab': ('fmt_mission', []),
    'fmt_replay_stab': ('fmt_replay', []),
    'fmt_gameplay_stab': ('fmt_gameplay', []),
    'fmt_files_stab': ('fmt_files', ['Menu\\MapTools.cpp']),
}

STUB_C = r'''
#include <stdio.h>
#include <stdlib.h>
static void *EngAllocStub(unsigned size, const char *f, int l) { (void)f; (void)l; return malloc(size); }
static void EngFreeStub(void *p) { free(p); }
void *stub_pEngAlloc = (void *)EngAllocStub;
void *stub_pEngFree = (void *)EngFreeStub;
void (*stub_WriteMessage)(char *) = 0;
void *stub_pWriteMessageVar = &stub_WriteMessage;
int g_link_dummy;
static int ReturnTrue(void) { return 1; }
void *stub_pReturnTrue = (void *)ReturnTrue;
/* the constructors and destructors without arguments of the engine objects other TUs' globals hold (start-up and
   exit only): a __thiscall ctor returns this (ecx), a dtor does nothing */
static void *__fastcall CtorThis(void *self, void *edx) { (void)edx; return self; }
static void __fastcall DtorNop(void *self, void *edx) { (void)self; (void)edx; }
void *stub_pCtorThis = (void *)CtorThis;
void *stub_pDtorNop = (void *)DtorNop;
/* CRuntimeProps::ExportClass(char *, char *, RuntimeCategory, CProperty *): the controllers' runtime classes */
static void __fastcall Nop4(void *self, void *edx, void *a, void *b, int c, void *d) { (void)self; (void)edx; (void)a; (void)b; (void)c; (void)d; }
void *stub_pThisNop4 = (void *)Nop4;
/* the property tables' constructors CProperty / CGroupProp / ...(char *, char *, void *, CProperty *, CProperty *):
   a __thiscall popping five arguments, returning this (they only build the editor's property lists) */
static void *__fastcall PropCtor5(void *self, void *edx, void *a, void *b, void *c, void *d, void *e) { (void)edx; (void)a; (void)b; (void)c; (void)d; (void)e; return self; }
void *stub_pPropCtor5 = (void *)PropCtor5;
static void *__fastcall PropCtor7(void *self, void *edx, void *a, void *b, void *c, int d, int e, void *f, void *g) { (void)edx; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; return self; }
void *stub_pPropCtor7 = (void *)PropCtor7;
static void *__fastcall PropCtor6(void *self, void *edx, void *a, void *b, void *c, void *d, int e, void *f) { (void)edx; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return self; }
void *stub_pPropCtor6 = (void *)PropCtor6;
static void *__fastcall Ctor3(void *self, void *edx, void *a, int b, int c) { (void)edx; (void)a; (void)b; (void)c; return self; }
void *stub_pCtor3 = (void *)Ctor3;   /* sRuntimeClass(char *, unsigned short, RuntimeCategory): the runtime classes' registry */   /* CCopyProp(char *, char *, char *, void *, unsigned, CProperty *) */   /* CArrayProp(char *, char *, void *, unsigned, unsigned, CProperty *, CProperty *) */
/* set by the test program (test_fmt_*.cpp) when it needs the function */
void *(*fmt_GetDefaultIDManager)(void) = 0;
static void *GetDefaultIDManagerStub(void) { if (!fmt_GetDefaultIDManager) { printf("unexpected engine call: GetDefaultIDManager\n"); exit(2); } return fmt_GetDefaultIDManager(); }
void *stub_pGetDefaultIDManager = (void *)GetDefaultIDManagerStub;
'''

VS = False


def cl():
    return vs2022.cl() if VS else os.path.join(VC, 'bin', 'cl.exe')


def link_exe():
    return vs2022.link() if VS else os.path.join(VC, 'bin', 'link.exe')


def run(cmd, cwd):
    if VS:
        return vs2022.run(cmd, cwd)
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join([MSVCRT_DIR] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors='replace')


def must(r, what):
    if r.returncode:
        raise SystemExit('%s failed\n%s' % (what, (r.stdout + r.stderr)[-6000:]))
    return r


def compile_c(src, obj, includes, out, extra=()):
    flags = ['/nologo', '/c', '/O2', '/MD', '/W3', '/EHsc', '/DWIN32', '/DNDEBUG'] + list(extra)
    if VS:
        flags += vs2022.compile_flags()
    for i in includes:
        flags += ['/I', i]
    must(run([cl()] + flags + ['/Fo' + obj, src], out), 'compile %s' % os.path.basename(src))


def build_and_run(name, out_root, prog=None, test_dir=None):
    """Builds and runs one program (PROGRAMS[name], a STAB_VARIANTS name, or `prog` with its test source in `test_dir`:
    the layout runner's blocker test); returns True when it failed."""
    stab = STAB_VARIANTS.get(name) if prog is None else None
    tus, test, real, incs = prog or PROGRAMS[stab[0] if stab else name]
    out = os.path.join(out_root, name)
    os.makedirs(out, exist_ok=True)
    objs = []
    for tu in tus:
        cpp = os.path.join(GAME, tu)
        proj_dir, cfg = S.find_build_json(cpp)
        obj = os.path.join(out, os.path.splitext(os.path.basename(tu))[0] + '.obj')
        if stab:
            cfg = dict(cfg, defines=list(cfg.get('defines') or []) + ['STAB_ENABLED'] +
                       (['STAB_EXE'] if tu in stab[1] else []))
        if VS:
            vs2022.compile_tu(cpp, proj_dir, cfg, obj)
        else:
            S.compile_tu(cpp, proj_dir, cfg, obj)
        objs.append(obj)
    includes = [os.path.normpath(os.path.join(GAME, i)) for i in incs]
    stub = os.path.join(out, 'stubs.c')
    with open(stub, 'w', newline='\n') as f:
        f.write(STUB_C + (vs2022.VS_IMPLICIT_STUBS if VS else ''))
    for src in (os.path.join(test_dir or HERE, test), stub):
        obj = os.path.join(out, os.path.splitext(os.path.basename(src))[0] + '.obj')
        # (the test is the exe: a Stability.h it includes declares the exe's side, which fmt_stab.h defines)
        compile_c(src, obj, includes, out, ['/DFMT_STAB', '/DSTAB_ENABLED', '/DSTAB_EXE'] if stab else [])
        objs.append(obj)
    if VS:
        objs.append(vs2022.ftol_obj(out))
        real = dict(vs2022.VS_IMPLICIT, **real)
    exe = os.path.join(out, name + '.exe')
    libs = ['msvcrt.lib', 'kernel32.lib', 'user32.lib', 'advapi32.lib', 'shlwapi.lib', 'ws2_32.lib']
    cmd = [link_exe(), '/nologo', '/subsystem:console', '/map', '/nodefaultlib:msvcprt.lib', '/out:' + exe] + objs + libs
    # every unresolved symbol not in `real`: a stand-in that names it and exits 2 (an engine call the test did not
    # expect); `real` ones: the test's stand-ins
    r = run(cmd, out)
    alt = []
    for _ in range(3):
        if r.returncode == 0:
            break
        names = [n for n in vs2022.unresolved(r.stdout) if not any(a.startswith('/ALTERNATENAME:%s=' % n) for a in alt)]
        if not names:
            break
        src = os.path.join(out, 'unexpected_%d.c' % len(alt))
        with open(src, 'w', newline='\n') as f:
            f.write('#include <stdio.h>\n#include <stdlib.h>\n')
            for i, n in enumerate(names):
                if vs2022.arch_lookup(real, n):      # (x64: matched by signature, vs2022.sym_key)
                    alt.append('/ALTERNATENAME:%s=%s' % (n, vs2022.arch_lookup(real, n)))
                    continue
                if re.match(r'__imp_\?\?0[\w@]+@@Q(?:AE|EAA)@XZ$', n):
                    alt.append('/ALTERNATENAME:%s=_stub_pCtorThis' % n)
                    continue
                if re.match(r'__imp_\?\?0\w+@@Q(?:AE|EAA)@PE?AD0PE?AXPE?AV(CProperty@@|0@)2@Z$', n):
                    alt.append('/ALTERNATENAME:%s=_stub_pPropCtor5' % n)
                    continue
                if re.match(r'__imp_\?\?0\w+@@Q(?:AE|EAA)@PE?AD0PE?AXIIPE?AVCProperty@@2@Z$', n):
                    alt.append('/ALTERNATENAME:%s=_stub_pPropCtor7' % n)
                    continue
                if vs2022.sym_key(n) == vs2022.sym_key('__imp_?Remove@sAutoList@@QAEXXZ'):      # (exit: the globals' destructors leave their lists)
                    alt.append('/ALTERNATENAME:%s=_stub_pDtorNop' % n)
                    continue
                if vs2022.sym_key(n) == vs2022.sym_key('__imp_??0sRuntimeClass@@QAE@PADGW4RuntimeCategory@@@Z'):
                    alt.append('/ALTERNATENAME:%s=_stub_pCtor3' % n)
                    continue
                if re.match(r'__imp_\?\?0\w+@@Q(?:AE|EAA)@PE?AD00PE?AXIPE?AVCProperty@@@Z$', n):
                    alt.append('/ALTERNATENAME:%s=_stub_pPropCtor6' % n)
                    continue
                if re.match(r'__imp_\?\?1[\w@]+@@[QU](?:AE|EAA)@XZ$', n):
                    alt.append('/ALTERNATENAME:%s=_stub_pDtorNop' % n)
                    continue
                tag = '%d_%d' % (len(alt), i)
                f.write('void unexp_%s(void) { printf("unexpected engine call: %s\\n"); fflush(stdout); exit(2); }\n'
                        % (tag, n))
                if n.startswith('__imp_'):
                    f.write('void *unexp_p%s = (void *)unexp_%s;\n' % (tag, tag))
                    alt.append('/ALTERNATENAME:%s=_unexp_p%s' % (n, tag))
                elif 'Link@@3HA' in n:
                    alt.append('/ALTERNATENAME:%s=_g_link_dummy' % n)
                else:
                    alt.append('/ALTERNATENAME:%s=_unexp_%s' % (n, tag))
        obj = os.path.splitext(src)[0] + '.obj'
        compile_c(src, obj, [], out)
        cmd.insert(-len(libs), obj)
        r = run(cmd + alt, out)
    must(r, 'link %s' % name)
    if not VS:
        for dll in ('msvcr71.dll', 'msvcp71.dll'):
            if not os.path.exists(os.path.join(out, dll)):
                shutil.copy(os.path.join(MSVCR71, dll), os.path.join(out, dll))
    work = os.path.join(out, 'run')
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    r = subprocess.run([exe], cwd=work, capture_output=True, text=True, errors='replace')
    sys.stdout.write(r.stdout + r.stderr)
    print('%s: exit status %d' % (name, r.returncode))
    return r.returncode != 0


def main(argv):
    global VS
    VS = '--vs2022' in argv
    names = [a for a in argv if not a.startswith('--')] or list(PROGRAMS) + list(STAB_VARIANTS)
    out_root = os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022') if VS else 'vc71')
    bad = 0
    for n in names:
        bad += build_and_run(n, out_root)
    print('%d of %d format test program(s) failed' % (bad, len(names)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
