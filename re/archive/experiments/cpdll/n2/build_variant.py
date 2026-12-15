"""build_variant.py OUT [--no-cp-define] [--no-plain] [build_dll args]: build_dll.py sh3sim OUT with a private
recipe change in this process only: --no-cp-define drops SH3SIM_CP from the recipe's defines, --no-plain drops
the plain TUs (CPSim.cpp).  Both: the end-of-stage-1 SH3Sim (N2's fncmp baseline)."""
import os
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import dll_recipes  # noqa: E402
import build_dll  # noqa: E402

args = sys.argv[1:]
r = dll_recipes.RECIPES['sh3sim']
if '--no-cp-define' in args:
    args.remove('--no-cp-define')
    r['defines'] = [d for d in r.get('defines', []) if d != 'SH3SIM_CP']
if '--no-plain' in args:
    args.remove('--no-plain')
    r['plain_tus'] = []
sys.exit(build_dll.main(['sh3sim'] + args))
