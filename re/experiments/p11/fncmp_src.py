"""fncmp_src.py A.c B.c: compare the C function bodies of two versions of a source file (comments/whitespace
stripped); prints the functions that differ or exist on one side only."""
import re
import sys


def funcs(path):
    s = open(path, encoding='latin-1').read()
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    s = re.sub(r'//[^\n]*', '', s)
    out = {}
    # top-level definitions: name(...) { ... } with brace matching
    i = 0
    for m in re.finditer(r'\n([A-Za-z_][\w \*]*?)\b(\w+)\s*\(([^;{}]*?)\)\s*\{', s):
        if m.start() < i:
            continue
        depth = 0
        j = m.end() - 1
        while j < len(s):
            if s[j] == '{':
                depth += 1
            elif s[j] == '}':
                depth -= 1
                if depth == 0:
                    break
            j += 1
        name = m.group(2)
        body = re.sub(r'\s+', '', s[m.start():j + 1])
        out[name] = body
        i = j
    return out


a, b = funcs(sys.argv[1]), funcs(sys.argv[2])
for n in sorted(set(a) | set(b)):
    if n not in a:
        print('only B:', n)
    elif n not in b:
        print('only A:', n)
    elif a[n] != b[n]:
        print('DIFF  :', n)
