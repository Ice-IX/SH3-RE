"""dump_part.py OUT_JSON [MEMBERS|-] : the sh3exe layout's data partition (PART) and .text ranges for the
default full members (+ MEMBERS, comma-separated), as {section: {member: [start, end]}}.  The partition depends
on the full members (_fit_full_sizes), so pass the same set as the link.  Set BUILDTUS_OUT to a private dir.

Relinking analysis helper.  With MEMBERS, SH3_FULL_MEMBERS is set to run_members.py's DEFAULT + MEMBERS
(unless already set); the output also holds '_full' (the full members) and '_order' (ALL_PIECES)."""
import os, sys, json
sys.path.insert(0, r'E:\SH3\re\tools'); sys.path.insert(0, r'E:\SH3\re\layouts')
out = sys.argv[1]
extra = [m for m in (sys.argv[2] if len(sys.argv) > 2 else '-').split(',') if m and m != '-']
if extra and 'SH3_FULL_MEMBERS' not in os.environ:
    import ast   # run_members.py's DEFAULT (= the layout's FULL_MEMBERS)
    src = open(r'E:\SH3\re\tools\run_members.py').read()
    node = next(n for n in ast.parse(src).body if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') == 'DEFAULT')
    os.environ['SH3_FULL_MEMBERS'] = ','.join(ast.literal_eval(node.value) + extra)
import sh3exe as L
res = {sec: {m: list(r) for m, r in d.items()} for sec, d in L.PART.items()}
res['.text'] = {m: [list(x) for x in rs] for m, rs in L.TEXT.items()}
res['_full'] = list(L.FULL_MEMBERS)
res['_order'] = list(L.ALL_PIECES)
json.dump(res, open(out, 'w'), indent=0)
print('wrote', out, len(L.FULL_MEMBERS), 'full')
