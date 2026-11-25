r"""p1ec.py EMUCHECK-ARGS... [--impdata IMPORT=HEX ...] [--trace N]: emucheck.py with two harness additions of
package P1 (docs/dll-rebuild/P1.md); without them it is emucheck.py unchanged.

  --impdata IMPORT=HEX  initial bytes of an IMPORTED datum on both sides.  emucheck binds every IAT slot to a fake
                        target in its zero-filled import page, so a plugin's `mov eax, [__imp_X]; mov eax, [eax]`
                        always reads 0 (sRuntimeInstance::globallist, sMaterial::globallist, ...): a list walk
                        over Kernel data is never entered.  IMPORT is the import as emucheck names it without
                        the "imp:" prefix (`kernel.dll!?globallist@sRuntimeInstance@@2PAU1@A`); the bytes go to
                        that import's fake target (16 bytes per import).  Reads there stay uncompared (the IAT
                        slot read before it is compared), as in emucheck.
  --trace N             print both sides' outcome and call trace of the first N cases (to see which callees a
                        hand-made input reaches, and their names for --ret-of / --code).
  --trace-writes LO:HI  with --trace: also the bytes written in [LO, HI) (hex).
  --pair-strings        name the string literals the function refers to on both sides, paired by content.
  P1COV=FILE            append both sides' executed block edges to FILE (for branchcov.py IMAGE FILE FUNC).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402

IMPDATA = {}
TRACE = {'n': 0, 'max': 0, 'writes': None}


def _install():
    import unicorn as U
    real_map = U.Uc.mem_map

    def mem_map(self, address, size, perms=U.UC_PROT_ALL):
        r = real_map(self, address, size, perms)
        if address == E.IMP_BASE:
            for name, data in IMPDATA.items():
                a = E.imp_target(name)
                assert len(data) <= 16, name
                self.mem_write(a, data)
        return r
    U.Uc.mem_map = mem_map

    real_emulate = E.emulate

    def emulate(side, *a, **k):
        r = real_emulate(side, *a, **k)
        if TRACE['n'] < 2 * TRACE['max']:
            TRACE['n'] += 1
            print('  [trace %s] outcome %s, %d bytes written' % (side.label, r.get('outcome'), len(r.get('writes', ()))))
            for c in r.get('calls', ()):
                print('     ', str(c)[:220])
            if TRACE['writes']:
                lo, hi = TRACE['writes']
                w = r.get('writes', {})
                print('      writes in range:', ' '.join('%08x=%02x' % (x, w[x] if isinstance(w[x], int) else 0)
                                                        for x in sorted(w) if isinstance(x, int) and lo <= x < hi))
        return r
    E.emulate = emulate


def _install_cov(path):
    """Branch-edge recording for branchcov.py (P1COV=log file): like kbool/sitecustomize.py, but the side is
    taken from emucheck's emulate(side, ...) call instead of the code bytes at the start address (which are
    the same on both sides when the two builds' prologues agree, and then nothing was recorded)."""
    import atexit
    import json
    import unicorn as U
    edges = {'orig': set(), 'new': set()}
    cur = {'side': None}
    real_start = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        if cur['side'] and not getattr(self, '_p1cov', None):
            st = {'prev': None, 'side': cur['side']}
            self._p1cov = st

            def on_block(uc, addr, size, data, st=st):
                if st['prev'] is not None:
                    edges[st['side']].add((st['prev'], addr))
                st['prev'] = addr + size
            self.hook_add(U.UC_HOOK_BLOCK, on_block, None, 0x10000000, 0x1fffffff)
        return real_start(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start
    real_emulate = E.emulate

    def emulate(side, *a, **k):
        cur['side'] = 'orig' if side.label == 'original' else 'new'
        try:
            return real_emulate(side, *a, **k)
        finally:
            cur['side'] = None
    E.emulate = emulate

    @atexit.register
    def dump():
        if edges['orig'] or edges['new']:
            with open(path, 'a') as f:
                f.write(json.dumps({'starts': {}, 'edges': {k: sorted(v) for k, v in edges.items()}}) + '\n')


def _pair_strings(func, image, new_dll):
    """--pair-strings: name the string literals the function refers to on both sides, paired by content.
    Unnamed .rdata strings (`__FILE__` for EngAlloc, section and key names) sit at other addresses in our build;
    emucheck compares a pointer to unnamed read-only data by value, so a stored or passed string address differs
    although it names the same text (a harness artefact).  Only strings that occur once on each side are paired."""
    import re
    import shutil
    import tempfile
    import capstone
    import dll_recipes
    r = dll_recipes.RECIPES[image]
    tmp = tempfile.mkdtemp()
    try:
        copy = os.path.join(tmp, os.path.basename(r['original']))
        shutil.copyfile(r['original'], copy)
        orig = E.Side('original', copy, image=r['image'])
        new = E.Side('new', new_dll, map_path=os.path.splitext(new_dll)[0] + '.map')
        ova, nva, _, _ = E.find_function(func, orig, new, r['image'])
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

        def strings(side, va):
            out = {}
            end = side.extent(va)
            for ins in md.disasm(side.pe.read(va, end - va), va):
                for h in re.findall(r'0x[0-9a-f]{7,8}', ins.op_str):
                    v = int(h, 16)
                    if not (side.lo <= v < side.hi) or side.in_image(v) and v in side.code_starts:
                        continue
                    raw = side.pe.read(v, 256) or b''
                    s = raw.split(b'\0', 1)[0]
                    if len(s) >= 2 and len(s) < len(raw) and all(32 <= c < 127 for c in s):
                        out.setdefault(s, set()).add(v)
            return out
        so, sn = strings(orig, ova), strings(new, nva)
        n = 0
        for s, vs in so.items():
            if len(vs) == 1 and len(sn.get(s, ())) == 1:
                a, b_ = next(iter(vs)), next(iter(sn[s]))
                # (named also when the addresses agree: a name only on the moved ones would change how the
                # translator locates the unnamed data between them)
                E.NAMES.append(('str_' + re.sub(r'\W', '_', s.decode())[:40] + '_%x' % a, a, b_))
                n += 1
        print('  p1ec: %d string literals paired by content' % n)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main(argv):
    if os.environ.get('P1COV'):
        _install_cov(os.environ['P1COV'])
    if '--pair-strings' in argv:
        argv = [x for x in argv if x != '--pair-strings']
        img = argv[argv.index('--image') + 1]
        new = argv[argv.index('--new') + 1]
        _pair_strings(argv[0], img, new)
    rest = []
    i = 0
    while i < len(argv):
        if argv[i] == '--impdata':
            n, h = argv[i + 1].rsplit('=', 1)
            IMPDATA[n] = bytes.fromhex(h)
            i += 2
        elif argv[i] == '--trace':
            TRACE['max'] = int(argv[i + 1])
            i += 2
        elif argv[i] == '--trace-writes':
            TRACE['writes'] = tuple(int(x, 16) for x in argv[i + 1].split(':'))
            i += 2
        else:
            rest.append(argv[i])
            i += 1
    if IMPDATA or TRACE['max']:
        _install()
    return E.main(rest)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
