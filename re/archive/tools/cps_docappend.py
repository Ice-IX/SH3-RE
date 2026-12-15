"""Append a UTF-8 text file to a CRLF document, converting its line endings (cps pass helper).

Usage: cps_docappend.py TARGET.md PIECE.txt
"""
import sys

target, piece = sys.argv[1], sys.argv[2]
add = open(piece, encoding='utf-8', newline='').read().replace('\r\n', '\n').replace('\n', '\r\n')
raw = open(target, 'rb').read()
if not raw.endswith(b'\r\n'):
    raw += b'\r\n'
open(target, 'wb').write(raw + add.encode('utf-8'))
print('appended', len(add), 'chars to', target)
