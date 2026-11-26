r"""c_one.py FUNC ARGS...: one p11emu.py run (P11's cov.sh, its edge log to $P11_OUT/log/cov_eosC_one.log) of FUNC
against $P11_DLL with the given emucheck / p11emu arguments, its full output printed (fork C's triage helper)."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
P11 = os.path.join(HERE, '..', 'p11')
os.environ.pop('P11_RECORD', None)
out = os.environ.get('P11_OUT', 'E:/SH3/build/eosB/p11')
cmd = ['sh', os.path.join(P11, 'cov.sh'), out + '/log/cov_eosC_one.log', 'sound', os.environ['P11_DLL']] + sys.argv[1:]
p = subprocess.run(cmd, capture_output=True, text=True, timeout=1200)
print(p.stdout[-20000:])
print(p.stderr[-3000:])
