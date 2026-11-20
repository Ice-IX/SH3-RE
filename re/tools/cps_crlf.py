"""Normalise a text file to CRLF line endings (cps pass helper; sed -i drops CRs on this machine).

Usage: cps_crlf.py FILE [FILE ...]
"""
import sys

for p in sys.argv[1:]:
    b = open(p, 'rb').read()
    n = b.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
    if n != b:
        open(p, 'wb').write(n)
        print('CRLF:', p)
