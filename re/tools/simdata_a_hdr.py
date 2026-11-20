"""Small SimData.h editing helpers (SIMDATA-A fork).

simdata_a_hdr.py fields <ClassName> <file-with-lines>   insert member lines right after
                                                       `class SIMDATA_API <ClassName> ... {\\npublic:`
simdata_a_hdr.py base <ClassName> <new base list>      replace the base-class list
Re-reads the header each time (another fork edits it too).
"""
import re
import sys

HDR = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SimData\SimData.h'


def main(argv):
    s = open(HDR, encoding='latin1').read()
    cls = argv[1]
    m = re.search(r'^class SIMDATA_API %s\b[^\n]*\n\{\npublic:\n' % re.escape(cls), s, re.M)
    if not m:
        raise SystemExit('class %s not found' % cls)
    if argv[0] == 'fields':
        lines = open(argv[2]).read()
        if not lines.endswith('\n'):
            lines += '\n'
        s = s[:m.end()] + lines + 'public:\n' + s[m.end():]
    elif argv[0] == 'base':
        head = s[m.start():m.end()]
        new = re.sub(r'(class SIMDATA_API %s)\b[^\n]*' % re.escape(cls), r'\1 : ' + argv[2], head, count=1)
        s = s[:m.start()] + new + s[m.end():]
    open(HDR, 'w', encoding='latin1').write(s)


if __name__ == '__main__':
    main(sys.argv[1:])
