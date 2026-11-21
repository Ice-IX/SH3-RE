r"""The K3 evidence runs (docs/dll-rebuild/K3.md) against our build (env K3_NEW, default build\kernel\Kernel.dll).
Writes K3_LOG\evidence.log: per run the command tail and
the summary lines (cases / returns / coverage)."""
import os
import subprocess
import sys

K = os.path.dirname(os.path.abspath(__file__))
NEW = os.environ.get('K3_NEW', os.path.join(K, '..', '..', '..', 'build', 'kernel', 'Kernel.dll'))
LOGDIR = os.environ.get('K3_LOG', os.path.join(K, '..', '..', '..', 'build', 'k3emu'))
GEO = os.path.join(K, 'geo.py')


def map_va(sym):
    """our address of SYM (hex string) from NEW's link map.  The out-of-line ComposeTransform has no report
    binding, so k3emu needs ORIGVA=NEWVA; it was written as the build-3 address 0x10004400, which named another
    function in every later layout (kcompose, KERNEL_ASSESSMENT.md section 13)."""
    for line in open(os.path.splitext(NEW)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym:
            return p[2]
    raise SystemExit('evidence.py: %s not in the map' % sym)


CT = map_va('?ComposeTransform@@YAXAAUTransform3D@@00@Z')
CMN = '--region 20000000:0x4000:f32:-4:4 --region 21000000:0x4000:f32:-1:1 --region 22000000:0x2000:u16:0:9 ' \
      '--args k:0x20000000,k:0x21000000,k:0x22000000,i:1:16,f:0.05:0.5 --max-insns 2000000'
RAY = '--gen %s --ecx k:0x30000000 --region 32000000:0x1000:f32:-2:2 --region 32001000:0x1000:f32:-1:1 ' \
      '--region 32002000:0x1000:f32:5:50 --args k:0x32000000,k:0x32001000,f:-5:0,k:0x32002000,i:0:1 ' \
      '--follow 1000ad30 --follow 1000afe0' % GEO
SETP = '--ecx k:0x33000000 --region 33000000:0x1000:f32:0:1 --args f:0:0.4,f:0:0.4,f:0.6:1,f:0.6:1,f:100:1000,' \
       'f:0.1:2,f:0.5:2,f:0.5:2,f:-0.5:0.5,f:-0.5:0.5'
TXT = '--gen %s --ecx k:0x33000000 --region 33000000:0x1000:p --args i:-50:600,i:-50:400,i:0:5,k:0x34000000,x,' \
      'i:-5:300 --max-insns 3000000' % os.path.join(K, 'text.py')
RUNS = [
    ('1000a670', '--ecx k:0x33000000 --region 33000000:0x1000:f32:-1:1 --args f:-4:4,f:-4:4,f:-4:4,i:0:5 --cases 200', {}),
    ('1000a670', '--ecx k:0x33000000 --region 33000000:0x1000:f32:-1:1 --args z,f:-4:4,z,i:0:5 --cases 60 --seed 2', {}),
    ('1000a670', '--ecx k:0x33000000 --region 33000000:0x1000:f32:-1:1 --args f:-4:4,z,f:-4:4,i:0:5 --cases 60 --seed 3', {}),
    ('1000afe0', '--fill floats --cases 200', {}),
    ('1000afe0', '--fill floats --args p,p,p,p,p,z --cases 100 --seed 2', {}),
    ('1000b200', '--fill floats --args p,p,p,p,p,f:-1:1,p --cases 200', {}),
    ('1000b200', '--fill floats --args p,p,p,p,p,f:-1:1,z --cases 100 --seed 2', {}),
    ('1000bd60', '--fill floats --cases 200', {}),
    ('1000bf20', '--args f:-4:4,f:-4:4,p,p --cases 200', {}),
    ('1000bf20', '--args f:-4:4,f:-4:4,z,p --cases 60 --seed 2', {}),
    ('1000bf20', '--args f:-4:4,f:-4:4,p,z --cases 60 --seed 3', {}),
    ('1000bf20', '--args f:-4:4,f:-4:4,p,p --cases 100 --seed 4 --fpcw 0x037f', {}),
    ('1000bf20', '--args f:-4:4,f:-4:4,p,p --cases 100 --seed 5 --fpcw 0x007f', {}),
    ('1000c050', CMN + ' --cases 100', {}),
    ('1000c050', CMN + ' --cases 60 --seed 2 --fpcw 0x037f', {}),
    ('1000c050', CMN + ' --cases 60 --seed 3 --fpcw 0x007f', {}),
    ('1000d110', '--gen %s --ecx k:0x30000000 --cases 200' % GEO, {}),
    ('1000d4e0', RAY + ' --cases 300', {}),
    ('1000dac0', '--gen %s --ecx k:0x30000000 --cases 100 --follow 1000d900 --max-insns 5000000' % GEO, {}),
    ('1000dac0', '--gen %s --ecx k:0x30000000 --cases 40 --seed 2 --follow 1000d900 --max-insns 5000000' % GEO,
     {'GEO_NVMIN': '3', 'GEO_NVMAX': '5', 'GEO_NFMIN': '4', 'GEO_NFMAX': '24', 'GEO_DEG': '0'}),
    ('1000eba0', '--gen %s --ecx k:0x37400000 --args k:0x37000000 --cases 100 --follow 1000eb20 --follow 10001180=%s --pop 00a000c0=12 --pop 00a000b0=4' % (os.path.join(K, 'obj.py'), CT), {'K3ZERORET': '1'}),
    ('1000eca0', '--ecx k:0x36000000 --region 36000000:0x1000:p --args i:0:7 --cases 100', {'K3ZERORET': '0.3'}),
    ('1000eff0', '--cases 100 --seed 3', {'K3ZERORET': '0.4'}),
    ('1000f070', '--ecx k:0x33000000 --cases 60', {}),
    ('1000f1c0', '--ecx k:0x33000000 --args x,x,f,f,f,x,p,p --cases 100', {}),
    ('1000f1c0', '--ecx k:0x33000000 --args x,x,f,f,f,x,z,z --cases 40 --seed 2', {}),
    ('1000f7d0', SETP + ' --cases 100', {}),
    ('1000f7d0', SETP + ' --cases 40 --seed 2 --fpcw 0x037f', {}),
    ('10010020', TXT + ' --cases 100', {'K3ZERORET': '0.3'}),
    ('1000fe30', '--ecx k:0x33000000 --region 33000000:0x1000:p --args i:0:1600,i:0:1200,p,p,p,p --cases 100', {}),
    ('1000fe30', '--ecx k:0x33000000 --region 33000000:0x1000:p --args i:0:1600,i:0:1200,z,z,z,z --cases 40 --seed 2', {}),
    ('10010860', '--gen %s --args p,f:0:100,p --cases 100 --follow 1000bbb0' % os.path.join(K, 'sort.py'), {}),
    ('10010860', '--gen %s --args z,f:0:100,p --cases 60 --seed 2 --follow 1000bbb0' % os.path.join(K, 'sort.py'), {}),
    ('1000a320', '--ecx k:0x33000000 --region 33000000:0x1000:f32:-1:1 --args i:0:3,f:-4:4,i:0:1 --cases 100 --follow 1000a930', {}),
]
only = sys.argv[1:]
os.makedirs(LOGDIR, exist_ok=True)
with open(os.path.join(LOGDIR, 'evidence.log'), 'a') as log:
    for va, args, env in RUNS:
        if only and va not in only:
            continue
        cmd = [sys.executable, os.path.join(K, 'k3emu.py'), va, '--new', NEW, '--show', '2'] + args.split()
        p = subprocess.run(cmd, capture_output=True, text=True, env=dict(os.environ, **env), cwd=K)
        lines = [l for l in (p.stdout + p.stderr).splitlines()
                 if 'cases:' in l or 'coverage' in l or 'returns' in l or 'DIFFERENT' in l or 'Error' in l]
        txt = '%s rc=%d env=%s args=%s\n  %s\n' % (va, p.returncode, env, args, '\n  '.join(lines))
        log.write(txt)
        log.flush()
        print(txt, flush=True)
