"""sh3_crlf.py <file>...: normalise line endings to CRLF (no stray CR).

Usage: python re/tools/sh3_crlf.py FILE [FILE ...]

Rewrites each file in place: every CR is dropped, then every LF becomes CRLF.  Used to
repair CRLF sources/docs after an editor or tool wrote LF lines into them.
"""
import sys
for p in sys.argv[1:]:
    b = open(p, 'rb').read().replace(b'\r', b'').replace(b'\n', b'\r\n')
    open(p, 'wb').write(b)
