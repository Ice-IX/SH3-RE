"""Multiplayer.act (sixteenth pass): keep a `__LINE__` anchor of a TU on its line by adding or removing blank lines of
a padding run (a run of empty lines just before a marker line).

Usage: python re/tools/mp16_pad.py FILE ANCHOR_TEXT LINE MARKER_TEXT
  e.g. mp16_pad.py GameServer.cpp "new(__FILE__, __LINE__) ServerPlayer" 363 "template class TGSList<CGSItemBig>;"
"""
import sys


def main(argv):
    path, anchor, line, marker = argv[0], argv[1], int(argv[2]), argv[3]
    b = open(path, 'rb').read()
    nl = '\r\n' if b'\r\n' in b else '\n'
    lines = b.decode('latin1').split(nl)
    at = [i for i, l in enumerate(lines) if anchor in l]
    mk = [i for i, l in enumerate(lines) if marker in l]
    if len(at) != 1 or len(mk) != 1 or mk[0] > at[0]:
        sys.exit('anchor/marker not unique or marker after anchor')
    delta = at[0] + 1 - line
    j = mk[0]
    if delta > 0:
        for _ in range(delta):
            if lines[j - 1] != '' or lines[j - 2] != '':
                sys.exit('padding run exhausted')
            del lines[j - 1]
            j -= 1
    else:
        lines[j:j] = [''] * -delta
    open(path, 'wb').write(nl.join(lines).encode('latin1'))
    print('%s: %+d lines of padding' % (path, -delta))


if __name__ == '__main__':
    main(sys.argv[1:])
