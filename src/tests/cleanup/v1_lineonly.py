"""v1_lineonly.py V1JSON: checks that every function v1_compare.py --json reports as changed differs only in
__LINE__ immediates (push imm8 / imm32) and the branch offsets their size shifts (C9: comment and padding edits)."""
import json, sys, re, collections
j = json.load(open(sys.argv[1])); c = collections.Counter(); odd = []
def norm(x):
    x = re.sub(r'L\+[0-9a-f]+', 'L', x)
    x = re.sub(r'^push (6a[0-9a-f]{2}|68[0-9a-f]{8}) (line)?\s*$', 'push imm', x)
    x = re.sub(r'^(j[a-z]+) (7[0-9a-f]00|eb00|0f8[0-9a-f]00000000|e900000000) ', r'\1 ', x)
    return x
for im, r in j.items():
    for e in r['changed']:
        b, a = e['before'], e['after']
        if len(b) != len(a): odd.append((im, e['name'], 'len', len(b), len(a))); continue
        bad = [(x, y) for x, y in zip(b, a) if norm(x) != norm(y)]
        if bad: odd.append((im, e['name'], bad[:2]))
        else: c[im] += 1
print(sum(c.values()), 'functions: line immediates / branch offsets only'); print(len(odd), 'other')
for o in odd: print(str(o)[:300])
