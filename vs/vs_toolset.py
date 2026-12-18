r"""vs_toolset.py: the pinned VS2022 x86 toolset for the Python setup steps (vs\thirdparty\build_third_party.py,
vs\thirdparty\binkw32\make_binkw32_lib.py), found exactly as build_vs.ps1 finds it, so that a machine whose Visual
Studio has a newer default toolset still builds the third-party libraries with the pinned compiler:

  1. the pin from vs\Directory.Build.props (SH3PinVCToolsVersion, SH3PinWindowsSdk, the component names);
  2. vswhere (-all -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64): the first installation
     whose VC\Tools\MSVC\<pin>\bin\Hostx64\x86\cl.exe exists (not VC\Auxiliary\Build\...default.txt);
  3. the Windows SDK's InstallationFolder from the registry (WOW6432Node first), which must hold
     Include\<pinned SDK>\um\windows.h.
Each failure names the Visual Studio Installer component to add.  Library use: toolset() -> dict.
`python vs\vs_toolset.py` prints what it finds.
"""
import json
import os
import subprocess
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
PROPS = os.path.join(HERE, 'Directory.Build.props')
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
    msvc = os.path.join(vs, 'VC', 'Tools', 'MSVC', ver)
    b = os.path.join(msvc, 'bin', 'Hostx64', arch)
    inc = [os.path.join(msvc, 'include')] + [os.path.join(sdk_root, 'Include', sdk, x) for x in ('ucrt', 'um', 'shared')]
    libdirs = [os.path.join(msvc, 'lib', arch)] + [os.path.join(sdk_root, 'Lib', sdk, x, arch) for x in ('ucrt', 'um')]
    env = dict(os.environ, INCLUDE=';'.join(inc), LIB=';'.join(libdirs),
               PATH=b + ';' + os.path.join(msvc, 'bin', 'Hostx64', 'x64') + ';' + os.environ.get('PATH', ''))
    return {'vs': vs, 'version': ver, 'msvc': msvc, 'bin': b, 'cl': os.path.join(b, 'cl.exe'),
            'lib': os.path.join(b, 'lib.exe'), 'link': os.path.join(b, 'link.exe'),
            'dumpbin': os.path.join(b, 'dumpbin.exe'), 'sdk': sdk, 'sdk_root': sdk_root, 'include': inc,
            'libdirs': libdirs, 'env': env}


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
