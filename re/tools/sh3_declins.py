"""sh3_declins.py <file> <anchor-line-substring> <line>...: insert lines after the first line
containing the anchor; works on LF or CRLF files and writes CRLF."""
import sys
p, anchor = sys.argv[1], sys.argv[2]
s = open(p, 'rb').read().decode('latin-1').replace('\r\n', '\n')
lines = s.split('\n')
for i, l in enumerate(lines):
    if anchor in l:
        lines[i + 1:i + 1] = sys.argv[3:]
        break
else:
    sys.exit('anchor not found')
open(p, 'wb').write('\r\n'.join(lines).encode('latin-1'))
