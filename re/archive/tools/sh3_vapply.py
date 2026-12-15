"""sh3_vapply.py <TU.cpp> <variants.py> <name>: apply one variant of a sh3_variants.py file permanently."""
import sys
cpp, vfile, name = sys.argv[1:4]
ns = {}
exec(open(vfile).read(), ns)
s = open(cpp, encoding='latin1').read()
assert s.count(ns['OLD']) == 1, 'OLD must occur exactly once'
open(cpp, 'w', encoding='latin1').write(s.replace(ns['OLD'], ns['VARIANTS'][name]))
print('applied', name)
