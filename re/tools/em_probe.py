"""EffectManagers.act helper: compile a TU variant (em_try.build) and summarise how the
std::map<std::string, float> / <std::string, sObject *> instances came out: size and the calls of
_Buynode(value), erase(iterator), _Insert (the functions whose inlining differs in the original:
docs/effectmanagers.md, "The second map instance").

Usage: python em_probe.py <TU.cpp | X.obj> [--flags "..."] [--D NAME ...] [--nopch] [--all | --src]
--all also lists insert/operator[]/find/_Node functions; --src lists the other functions by size.
A .cpp is compiled into E:\\SH3\\build\\tmp_em2\\probe.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import em_try  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402

STR = 'basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@'
KINDS = (('@MU?$less', 'float'), ('PAUsObject@@U?$less', 'sObject'))
NAMES = ('?_Buynode@', '?erase@', '?_Insert@', '?insert@', '??A?$map', '?find@', '??0_Node@')


def kind(name):
    for k, v in KINDS:
        if k in name:
            return v
    return None


def short_target(n):
    k = kind(n)
    n = n.replace(STR, 'S')
    if n.startswith('__imp_'):
        return n[:40]
    for p in NAMES + ('?_Min@', '?_Max@', '?_Lbound@', '?_Lrotate@', '?_Rrotate@', '?_Inc@', '?_Dec@', '??2@', '??3@'):
        if n.startswith(p):
            return p.strip('?@') + ('' if p.startswith('??2') or p.startswith('??3') else '<%s>' % k)
    return n[:40]


def summary(objpath, show_all=False):
    """Lines 'function kind args size call-targets' for the map functions of an object."""
    obj = CoffObject.load(objpath)
    out = []
    for name, sec in sh3match.compiled_functions(obj):
        if show_all == 'src' and not name.startswith(NAMES):
            out.append('%-40s %4x' % (name[:40], len(sec.data)))
            continue
        if not name.startswith(NAMES) or kind(name) is None:
            continue
        if not show_all and not name.startswith(('?_Buynode@', '?erase@', '?_Insert@')):
            continue
        tg = []
        for r in sec.relocs:
            t = short_target(obj.symbol_by_index[r.symidx].name)
            if t.startswith(('__except', '__ehhandler', '___Cxx', '$T', '__CxxThrow', '??_C@', '__TI', '??_7', '__imp_??0exception')):
                continue
            if t not in tg:
                tg.append(t)
        args = 'value' if 'ABU?$pair' in name else ('head' if name.startswith('?_Buynode') else '')
        out.append('%-9s %-8s %-5s %4x  %s' % (name.split('@')[0].strip('?'), kind(name), args, len(sec.data), ' '.join(tg)))
    return out


def main(argv):
    flags, defs, pch, show_all = '', [], True, False
    args = []
    i = 0
    while i < len(argv):
        if argv[i] == '--flags':
            flags = argv[i + 1]; i += 2
        elif argv[i] == '--D':
            defs.append(argv[i + 1]); i += 2
        elif argv[i] == '--nopch':
            pch = False; i += 1
        elif argv[i] == '--all':
            show_all = True; i += 1
        elif argv[i] == '--src':
            show_all = 'src'; i += 1
        else:
            args.append(argv[i]); i += 1
    if args[0].endswith('.obj'):
        o = args[0]
    else:
        out = os.path.join(r'E:\SH3\build\tmp_em2', 'probe')
        o = em_try.build(args[0], out, flags, defs, pch)
    for line in summary(o, show_all):
        print(line)


if __name__ == '__main__':
    main(sys.argv[1:])
