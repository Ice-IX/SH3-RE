"""sh3_fnvar.py <file.cpp> <func-def-substring> <old> <new>: replace text inside one function
body (from the substring to the next line '}'), '\\n' in old/new = newline; CRLF kept.
Edits the file in place (source-variant helper of the sh3.exe matching passes)."""
import sys
p, f, a, b = sys.argv[1:5]
a = a.replace('\\n', '\n'); b = b.replace('\\n', '\n')
raw = open(p, 'rb').read().decode('latin-1')
crlf = '\r\n' in raw
s = raw.replace('\r\n', '\n')
i = s.index(f); j = s.index('\n}\n', i)
body = s[i:j]
if a not in body:
    sys.exit('old text not found')
s = s[:i] + body.replace(a, b, 1) + s[j:]
if crlf: s = s.replace('\n', '\r\n')
open(p, 'wb').write(s.encode('latin-1'))
