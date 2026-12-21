"""Generate test_<dll>.cpp: one translation unit per engine DLL that references every
function/data symbol sh3.exe imports from that DLL, through the public headers.

Every reference is written from the *demangled* import name (sh3exe_imports.tsv), so a
declaration that differs in any way that affects decoration (class/struct, const,
calling convention, access, parameter types, static/virtual) either fails to compile
or produces a different symbol, which check_imports.py then reports.

  * non-virtual member / static / free function  -> called with exactly-typed arguments
  * virtual member function                      -> qualified (non-virtual) call
  * constructor                                  -> a helper class Tst_N derived from the
                                                    class whose out-of-line ctor calls it;
                                                    its vtable also references every
                                                    inherited virtual by its plain name
  * destructor                                   -> qualified explicit destructor call
  * data / vftable                               -> address taken / inline ctor of base

usage: python gen_tests.py            (writes test_*.cpp next to this script)
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
IMPORTS = os.path.join(HERE, '..', '..', '..', 're', 'analysis', 'sh3exe_imports.tsv')

DLLS = {
    'Kernel.dll': ('kernel', ['Kernel/Kernel.h']),
    'MessageNet.dll': ('messagenet', ['MessageNet/IMessageNet.h']),
    'SimData.dll': ('simdata', ['SimData/SimData.h']),
    'FileManager.dll': ('filemanager', ['FileManager/FileManager.h']),
    'Utils.dll': ('utils', ['Utils/Utils.h']),
    'DrawLib.dll': ('drawlib', ['DrawLib/DrawLib.h']),
    'StateMachine.dll': ('statemachine', ['StateMachine/StateMachine.h']),
    'MissionEngine.dll': ('missionengine', ['MissionEngine/MissionEngine.h']),
    'Intro.dll': ('intro', ['Intro/Intro.h']),
    'movietex.act': ('movietex', ['movietex/movietex.h']),
}
SRC = '../../silenthunter_root/silenthunter3/src/'


def split_params(s):
    s = s.strip()
    if s in ('', 'void'):
        return []
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch in '(<[':
            depth += 1
        elif ch in ')>]':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    out.append(cur.strip())
    return out


def find_params(s):
    """index of the '(' that opens the parameter list of the outermost declarator."""
    depth = 0
    # parameter list is the last top-level (...) group (possibly followed by 'const')
    end = len(s.rstrip())
    t = s.rstrip()
    if t.endswith('const'):
        t = t[:-5].rstrip()
    assert t.endswith(')'), s
    depth = 0
    for i in range(len(t) - 1, -1, -1):
        if t[i] == ')':
            depth += 1
        elif t[i] == '(':
            depth -= 1
            if depth == 0:
                return i, len(t), s[len(t):].strip() == 'const'
    raise ValueError(s)


def arg(t):
    t = t.strip()
    if t == '...':
        return None
    return 'Tst_Arg< %s >::v' % t


class Gen:
    def __init__(self):
        self.helpers = []
        self.body = []
        self.n = 0

    def emit(self, dem, mangled):
        self.n += 1
        n = self.n
        d = dem
        m = re.match(r'^(public|protected|private): ', d)
        member = m is not None
        if m:
            d = d[m.end():]
        if d.startswith('const ') and d.endswith("`vftable'"):
            cls = d[6:-len("::`vftable'")]
            self.helpers.append('struct Tst_%d : Tst_Pre, %s { Tst_%d(); };\nTst_%d::Tst_%d() {}' % (n, cls, n, n, n))
            self.body.append('    // %s: see Tst_%d' % (dem, n))
            return
        if "`default constructor closure'" in d:
            cls = d[d.index('__thiscall ') + 11:d.index("::`default")]
            # a member array is constructed by an inline loop calling the closure,
            # which is how sh3.exe references it
            self.helpers.append('struct Tst_%d { %s a[3]; Tst_%d(); };\nTst_%d::Tst_%d() {}' % (n, cls, n, n, n))
            self.body.append('    // %s: see Tst_%d' % (dem, n))
            return
        static = d.startswith('static ')
        if static:
            d = d[7:]
        virtual = d.startswith('virtual ')
        if virtual:
            d = d[8:]
        cc = re.search(r'__(thiscall|cdecl|stdcall|fastcall) ', d)
        if cc is None or (cc.start() > 0 and d[cc.start() - 1] == '('):
            # data symbol
            mm = re.match(r'^(.*?)\(__cdecl\* (\S+)\)\((.*)\)$', d)
            if mm:
                name = mm.group(2)
            else:
                name = d.split(' ')[-1]
            self.body.append('    // %s\n    { Tst_Sink = (const void *)&%s; }' % (dem, name))
            return
        ret = d[:cc.start()].strip()
        rest = d[cc.end():]
        i, j, const = find_params(rest)
        qual = rest[:i]
        params = split_params(rest[i + 1:j - 1])
        args = [arg(p) for p in params]
        args = [a for a in args if a is not None]
        parts = qual.rsplit('::', 1)
        if len(parts) == 2 and member:
            cls, name = parts
        else:
            cls, name = '', qual
        short = cls.rsplit('::', 1)[-1]
        call = ', '.join(args)
        if cls and name == short:   # constructor
            self.helpers.append('struct Tst_%d : %s { Tst_%d(); };\nTst_%d::Tst_%d() : %s(%s) {}'
                                % (n, cls, n, n, n, cls, call))
            self.body.append('    // %s: see Tst_%d' % (dem, n))
        elif cls and name == '~' + short:
            self.body.append('    // %s\n    { %s *p = Tst_Arg< %s * >::v; p->%s::~%s(); }' % (dem, cls, cls, cls, short))
        elif cls and not static:
            ptr = 'Tst_Arg< %s%s * >::v' % (cls, ' const' if const else '')
            self.body.append('    // %s\n    { %s->%s::%s(%s); }' % (dem, ptr, cls, name, call))
        elif cls:
            self.body.append('    // %s\n    { %s::%s(%s); }' % (dem, cls, name, call))
        else:
            self.body.append('    // %s\n    { %s(%s); }' % (dem, name, call))


def main():
    per = {}
    for ln in open(IMPORTS):
        p = ln.rstrip('\n').split('\t')
        if p[0] in DLLS:
            per.setdefault(p[0], []).append((p[2], p[3]))
    for dll, items in per.items():
        stem, headers = DLLS[dll]
        g = Gen()
        for mangled, dem in items:
            g.emit(dem, mangled)
        out = ['// Generated by gen_tests.py - references every import of sh3.exe from %s.' % dll,
               '// Checked by re\\archive\\tools\\check_imports.py.  Do not edit by hand.',
               '#include <windows.h>']
        out += ['#include "%s%s"' % (SRC, h) for h in headers]
        out += ['',
                '// Exactly-typed argument of any type (declared only; this TU is compiled, never linked).',
                'template <class T> struct Tst_Arg { static T v; };',
                'const void *volatile Tst_Sink;',
                '// non-inline first base: the imported base then stores its vftable, as in sh3.exe',
                'struct Tst_Pre { Tst_Pre(); virtual void Tst_f(); };',
                '']
        out += g.helpers
        out += ['', 'void Tst_ReferenceAll_%s()' % stem, '{']
        out += g.body
        out += ['}', '']
        with open(os.path.join(HERE, 'test_%s.cpp' % stem), 'w') as f:
            f.write('\n'.join(out))
        print('test_%s.cpp: %d references' % (stem, len(items)))


if __name__ == '__main__':
    main()
