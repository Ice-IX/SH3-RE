r"""delev.py IMAGE ORIGADDR: remove a function's entry from re/tools/data/func_eq/IMAGE.json (an emucheck --record
of one precision that the other precision does not confirm)."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
path = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', sys.argv[1] + '.json')
data = json.load(open(path))
print('removed' if data.pop(sys.argv[2].lower(), None) else 'not present')
with open(path, 'w', newline='\n') as f:
    json.dump(data, f, indent=1, sort_keys=True)
    f.write('\n')
