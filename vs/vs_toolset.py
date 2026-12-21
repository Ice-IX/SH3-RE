r"""vs_toolset.py: the pinned VS2022 x86 toolset for the Python setup steps (vs\thirdparty\build_third_party.py,
vs\thirdparty\binkw32\make_binkw32_lib.py), found exactly as build_vs.ps1 finds it, so that a machine whose Visual
Studio has a newer default toolset still builds the third-party libraries with the pinned compiler:

  1. the pin from vs\Directory.Build.props (SH3PinVCToolsVersion, SH3PinWindowsSdk, the component names);
  2. vswhere (-all -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64): the first installation
     whose VC\Tools\MSVC\<pin>\bin\Hostx64\x86\cl.exe exists (not VC\Auxiliary\Build\...default.txt);
  3. the Windows SDK's InstallationFolder from the registry (WOW6432Node first), which must hold
     Include\<pinned SDK>\um\windows.h.
Each failure names the Visual Studio Installer component to add.  Library use: toolset() -> dict.

Unpinned (sh3paths.ini [toolset] pinned = 0, or SH3_PINNED_TOOLSET=0; re\tools\sh3config.py): for a contributor
without the pinned components, the newest MSVC toolset of the newest Visual Studio 2022 (vswhere -version [17,18))
and the newest Windows 10/11 SDK are used instead, with a warning; the environment's CL then holds
/DSH3_PIN_MSC_FULL_VER=0, which vs\shared\toolchain_check.h takes as "not pinned".  build_vs.cmd does the same
for MSBuild.  Results may differ from the reference builds (another compiler).
`python vs\vs_toolset.py` prints what it finds.
"""
import json
import os
import subprocess
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
PROPS = os.path.join(HERE, 'Directory.Build.props')
sys.path.insert(0, os.path.join(HERE, '..', 're', 'tools'))
import sh3config  # noqa: E402  (pinned = 0: the newest toolset instead of the pin)
_warned = False
VC_COMPONENT = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'


def pins(props=PROPS):
    """{SH3Pin*: value} from vs\\Directory.Build.props."""
    root = ET.parse(props).getroot()
    out = {}
    for el in root.iter():
        tag = el.tag.rsplit('}', 1)[-1]
        if tag.startswith('SH3Pin') and el.text and tag not in out:
            out[tag] = el.text.strip()
    for k in ('SH3PinVCToolsVersion', 'SH3PinWindowsSdk'):
        if k not in out:
            raise RuntimeError('vs\\Directory.Build.props has no %s' % k)
    return out


def _sdk_root():
    import winreg
    for key in (r'SOFTWARE\WOW6432Node\Microsoft\Microsoft SDKs\Windows\v10.0',
                r'SOFTWARE\Microsoft\Microsoft SDKs\Windows\v10.0'):
        try:
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, key) as k:
                return winreg.QueryValueEx(k, 'InstallationFolder')[0].rstrip('\\')
        except OSError:
            continue
    return None


def toolset(arch='x86'):
    """{'vs', 'version', 'msvc', 'bin', 'cl', 'lib', 'dumpbin', 'sdk', 'sdk_root', 'include', 'env'} of the pinned
    x86 toolset (host x64), or RuntimeError naming what to install.  arch='x64' (stage 3c, X1 audit / X2): the same
    pinned toolset's x64 compiler (bin\\Hostx64\\x64) and the x64 libraries."""
    if arch not in ('x86', 'x64'):
        raise RuntimeError('vs_toolset: arch must be x86 or x64, not %r' % arch)
    p = pins()
    if not sh3config.pinned():
        return _unpinned(arch, p)
    ver, sdk = p['SH3PinVCToolsVersion'], p['SH3PinWindowsSdk']
    tools_comp = p.get('SH3PinVCToolsComponent', 'MSVC v143 build tools ' + ver)
    sdk_comp = p.get('SH3PinWindowsSdkComponent', 'Windows SDK ' + sdk)
    vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                           r'Microsoft Visual Studio\Installer\vswhere.exe')
    if not os.path.exists(vswhere):
        raise RuntimeError('vswhere.exe not found (%s): install Visual Studio 2022 with the workload '
                           "'Desktop development with C++'" % vswhere)
    r = subprocess.run([vswhere, '-all', '-products', '*', '-requires', VC_COMPONENT, '-format', 'json', '-utf8'],
                       capture_output=True, text=True, encoding='utf-8', errors='replace')
    instances = json.loads(r.stdout or '[]')
    if not instances:
        raise RuntimeError('no Visual Studio with the C++ x86/x64 build tools found by vswhere: install Visual '
                           "Studio 2022 with 'Desktop development with C++' and the component %s" % tools_comp)
    vs, seen = None, []
    for i in instances:
        msvc_root = os.path.join(i['installationPath'], 'VC', 'Tools', 'MSVC')
        have = sorted(os.listdir(msvc_root)) if os.path.isdir(msvc_root) else []
        seen.append('  %s %s at %s: MSVC %s' % (i.get('displayName', '?'), i.get('installationVersion', '?'),
                                                i['installationPath'], ', '.join(have)))
        if vs is None and os.path.exists(os.path.join(msvc_root, ver, 'bin', 'Hostx64', 'x86', 'cl.exe')):
            vs = i['installationPath']
    if vs is None:
        raise RuntimeError('\n'.join(seen) + '\nnone of these Visual Studio installations has the pinned MSVC '
                           'toolset %s. Add it in the Visual Studio Installer (Modify, Individual components): %s'
                           % (ver, tools_comp))
    sdk_root = _sdk_root()
    if not sdk_root or not os.path.exists(os.path.join(sdk_root, 'Include', sdk, 'um', 'windows.h')):
        raise RuntimeError('the pinned Windows SDK %s is not installed%s. Add it in the Visual Studio Installer: %s'
                           % (sdk, ' (in %s)' % sdk_root if sdk_root else '', sdk_comp))
    return _toolset(arch, vs, ver, sdk_root, sdk, pinned=True)


def _version_key(v):
    return tuple(int(x) if x.isdigit() else 0 for x in v.split('.'))


def _unpinned(arch, p):
    """The newest MSVC toolset of the newest Visual Studio 2022 and the newest Windows SDK (pinned = 0)."""
    global _warned
    vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                           r'Microsoft Visual Studio\Installer\vswhere.exe')
    if not os.path.exists(vswhere):
        raise RuntimeError('vswhere.exe not found (%s): install Visual Studio 2022 with the workload '
                           "'Desktop development with C++'" % vswhere)
    r = subprocess.run([vswhere, '-all', '-products', '*', '-version', '[17.0,18.0)', '-requires', VC_COMPONENT,
                        '-format', 'json', '-utf8'], capture_output=True, text=True, encoding='utf-8', errors='replace')
    best = None
    for i in json.loads(r.stdout or '[]'):
        msvc_root = os.path.join(i['installationPath'], 'VC', 'Tools', 'MSVC')
        for v in (os.listdir(msvc_root) if os.path.isdir(msvc_root) else []):
            if os.path.exists(os.path.join(msvc_root, v, 'bin', 'Hostx64', arch, 'cl.exe')):
                if best is None or _version_key(v) > _version_key(best[1]):
                    best = (i['installationPath'], v)
    if best is None:
        raise RuntimeError('no Visual Studio 2022 with the C++ x86/x64 build tools found by vswhere: install Visual '
                           "Studio 2022 with 'Desktop development with C++'")
    sdk_root = _sdk_root()
    sdks = [v for v in (os.listdir(os.path.join(sdk_root, 'Include')) if sdk_root and
                        os.path.isdir(os.path.join(sdk_root, 'Include')) else [])
            if v.startswith('10.') and os.path.exists(os.path.join(sdk_root, 'Include', v, 'um', 'windows.h'))
            and os.path.exists(os.path.join(sdk_root, 'Lib', v, 'um', arch, 'kernel32.lib'))]
    if not sdks:
        raise RuntimeError('no Windows 10/11 SDK found: add one in the Visual Studio Installer (Individual components)')
    sdk = max(sdks, key=_version_key)
    if not _warned:
        _warned = True
        if (best[1], sdk) != (p['SH3PinVCToolsVersion'], p['SH3PinWindowsSdk']):
            sys.stderr.write('vs_toolset: WARNING: not pinned (sh3paths.ini pinned = 0): MSVC %s and Windows SDK %s '
                             'instead of the pinned %s / %s; results may differ from the reference builds\n'
                             % (best[1], sdk, p['SH3PinVCToolsVersion'], p['SH3PinWindowsSdk']))
    return _toolset(arch, best[0], best[1], sdk_root, sdk, pinned=False)


def _toolset(arch, vs, ver, sdk_root, sdk, pinned):
    msvc = os.path.join(vs, 'VC', 'Tools', 'MSVC', ver)
    b = os.path.join(msvc, 'bin', 'Hostx64', arch)
    inc = [os.path.join(msvc, 'include')] + [os.path.join(sdk_root, 'Include', sdk, x) for x in ('ucrt', 'um', 'shared')]
    libdirs = [os.path.join(msvc, 'lib', arch)] + [os.path.join(sdk_root, 'Lib', sdk, x, arch) for x in ('ucrt', 'um')]
    env = dict(os.environ, INCLUDE=';'.join(inc), LIB=';'.join(libdirs),
               PATH=b + ';' + os.path.join(msvc, 'bin', 'Hostx64', 'x64') + ';' + os.environ.get('PATH', ''))
    if not pinned:      # toolchain_check.h: 0 = not pinned (cl reads CL before its command line)
        env['CL'] = (env.get('CL', '') + ' /DSH3_PIN_MSC_FULL_VER=0').strip()
    return {'vs': vs, 'version': ver, 'msvc': msvc, 'bin': b, 'cl': os.path.join(b, 'cl.exe'),
            'lib': os.path.join(b, 'lib.exe'), 'link': os.path.join(b, 'link.exe'),
            'dumpbin': os.path.join(b, 'dumpbin.exe'), 'sdk': sdk, 'sdk_root': sdk_root, 'include': inc,
            'libdirs': libdirs, 'env': env, 'pinned': pinned}


# The compile flags every image of the VS2022 build shares (vs\props\sh3.common.props: the float model, the language
# mode), for tools that compile outside MSBuild (the native test suites' --vs2022 runs).  re\tests\test_vs_projects.py
# checks that sh3.common.props still has each of them.
FLAGS_3A = ['/arch:SSE2', '/fp:precise', '/std:c++17', '/permissive-', '/Zc:strictStrings-', '/EHsc']
# the forced include that checks the pinned compiler in every TU (vs\shared\toolchain_check.h)
TOOLCHAIN_CHECK = os.path.join(HERE, 'shared', 'toolchain_check.h')
# the forced include that sends the transcendental functions to our math library, sh3libm (vs\thirdparty\musl)
SH3_MATH = os.path.join(HERE, 'shared', 'sh3_math.h')
FTOL_COMPAT = os.path.join(HERE, 'shared', 'ftol_compat.cpp')


if __name__ == '__main__':
    try:
        t = toolset()
    except RuntimeError as e:
        sys.exit('vs_toolset: ERROR: %s' % e)
    for k in ('vs', 'version', 'cl', 'lib', 'sdk', 'sdk_root'):
        print('%-8s %s' % (k, t[k]))
