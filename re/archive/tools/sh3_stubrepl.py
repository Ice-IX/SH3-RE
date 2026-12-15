"""sh3_stubrepl.py <file.cpp> <addr> <codefile> [<addr> <codefile> ...]
Replace the STUB block of <addr> (the '// STUB: SH3 0x00<addr> (not reconstructed...' line,
its comment lines and the 'void stub_<addr>() {...}' line) with the contents of <codefile>.
Keeps the file's line endings (CRLF or LF).  (Menu project helper, worker AH.)"""
import sys, re

path = sys.argv[1]
raw = open(path, 'rb').read()
crlf = b'\r\n' in raw
src = raw.decode('latin-1').replace('\r\n', '\n')
args = sys.argv[2:]
for i in range(0, len(args), 2):
    addr = args[i].lower().replace('0x', '').lstrip('0')
    code = open(args[i + 1], encoding='latin-1').read().replace('\r\n', '\n').rstrip('\n') + '\n'
    pat = re.compile(r'// STUB: SH3 0x0*%s \(not reconstructed[^\n]*\n(?://[^\n]*\n)*'
                     r'void stub_%s\(\) \{ menu_stub\(0x%s\); \}\n' % (addr, addr, addr))
    m = pat.search(src)
    if not m:
        sys.exit('stub %s not found' % addr)
    src = src[:m.start()] + code + src[m.end():]
    print('replaced', addr)
open(path, 'w', encoding='latin-1', newline='\r\n' if crlf else '\n').write(src)
