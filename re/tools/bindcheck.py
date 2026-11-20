r"""Independent check of sh3match's bindings (pb37).

sh3match binds byte-identical compiled functions (adjustor thunks, template twins, /OPT:ICF-identical
bodies) by reloc consistency and then by annotation-line order; when the twins' relocations point at
symbols nothing binds, a wrong order still reports MATCH (pb36: 11 of MisNet's 15 TMisNetMsg `??_E`
thunks bound to other classes' addresses, 260/260 reported).  This check re-derives every MATCH's
binding from keys the binding step did not use:

  * relocation targets, followed recursively: each relocation of a bound function names a symbol at
    the address the original bytes encode.  A symbol bound anywhere (this report, another report of
    the image for external names, the import table) must be bound there.  An unbound function of the
    object must itself match the original bytes at that address, recursively (a thunk's jmp target
    `??_E` -> its dtor / vftable stores -> ...).  An unbound data item of the object (vftable, RTTI,
    literal, const) must match the original bytes there, and its own relocations (vftable slots)
    are followed the same way: a slot naming a bound function must hold its bound address.
  * one address per symbol: two MATCHes of the object that encode different addresses for the same
    unbound symbol contradict each other.

A MATCH with any contradiction is a mis-binding candidate; `twin` marks the ones whose compiled
bytes (relocation fields masked) equal another MATCH's of the same object, the case sh3match can get
wrong silently.

    python bindcheck.py OBJ REPORT.json        # e.g. build/sh3recheck's kept objects and reports
    python bindcheck.py --tu path\to\X.cpp     # compile with sh3match into a scratch report dir

build/sh3recheck.py runs it on every TU (sh3match with SH3MATCH_OBJ_DIR) and counts a mis-binding
as a loss.  --progress DIR reads the other TUs' reports from DIR instead of re/progress.  Prints one
MISBIND line per contradicted binding; exit status 1 if there is any.  --tu works for sh3.exe TUs
only (the kept object is looked up below <scratch>\obj\sh3exe).  Matching-side verification tool.
"""
import glob
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from coff import CoffObject, SYM_CLASS_EXTERNAL  # noqa: E402
import sh3match  # noqa: E402
from sh3match import compiled_functions, read_upto, reloc_targets, similarity  # noqa: E402
from symbols import SymbolDB, imports_of  # noqa: E402

DIR32, REL32 = 0x06, 0x14
_IMG = {}
_DB = {}


def image(image_key='sh3exe'):
    if image_key not in _IMG:
        from image import Image
        _IMG[image_key] = Image(sh3match.IMAGES[image_key])
    return _IMG[image_key]


def import_db(image_key='sh3exe'):
    if image_key not in _DB:
        db = SymbolDB(os.devnull)
        db.attach_imports(imports_of(sh3match.IMAGES[image_key]))
        _DB[image_key] = db
    return _DB[image_key]


def report_bindings(progress=None, image_key='sh3exe'):
    """{normcase(tu): {symbol: address}} of the MATCH bindings of every report of the image."""
    out = {}
    root = os.path.join(progress or sh3match.PROGRESS, image_key)
    for p in glob.glob(os.path.join(root, '**', '*.json'), recursive=True):
        try:
            with open(p) as f:
                rep = json.load(f)
        except (ValueError, OSError):
            continue
        if 'tu' not in rep:
            continue
        # every bound annotation counts (a DIFF's address is its annotation's): a key, not a claim of bytes
        out[os.path.normcase(rep['tu'])] = {r['symbol']: int(r['address'], 16) for r in rep.get('functions', [])
                                            if r.get('symbol')}
    return out


def foreign_map(bindings, tu):
    """{symbol: address} bound by the other TUs (names bound at more than one address dropped)."""
    out, bad = {}, set()
    me = os.path.normcase(tu)
    for t, m in bindings.items():
        if t == me:
            continue
        for s, a in m.items():
            if out.setdefault(s, a) != a:
                bad.add(s)
    for s in bad:
        del out[s]
    return out


def masked_key(sec):
    data = bytearray(sec.data)
    for r in sec.relocs:
        data[r.offset:r.offset + 4] = b'\0\0\0\0'
    return bytes(data), tuple((r.offset, r.type) for r in sec.relocs)


class Checker:
    """Recursive relocation/data consistency checks of one object against the original image.
    own = this report's bindings, foreign = other TUs' {symbol: address}, db = import table."""

    def __init__(self, obj, own, foreign, img, db):
        self.obj, self.own, self.foreign, self.img, self.db = obj, own, foreign, img, db
        self.funcs = dict(compiled_functions(obj))
        self.memo = {}
        self.active = set()
        # data items: per section, sorted symbol offsets (item extents)
        self.offsets = {}
        for s in obj.symbols:
            if s.secnum > 0:
                self.offsets.setdefault(s.secnum, set()).add(s.value)
        self.offsets = {k: sorted(v) for k, v in self.offsets.items()}
        self.defined = {}
        for s in obj.symbols:
            if s.secnum > 0:
                self.defined.setdefault(s.name, s)

    def known(self, name):
        """Bound address of a symbol (own report, then other TUs for external names, then imports) or None."""
        if name in self.own:
            return self.own[name]
        sym = self.defined.get(name)
        external = sym is None or sym.sclass == SYM_CLASS_EXTERNAL
        if external and name in self.foreign:
            return self.foreign[name]
        return self.db.address_of(name)

    def ref(self, name, found, addend=0, depth=0):
        """Contradictions of `name` sitting at `found` (the address the original encodes)."""
        k = self.known(name)
        if k is not None:
            if k == found:
                return []
            # an own binding contradicted by the original's encoding: the suspects are that binding
            # and whatever this report binds at the encoded address; otherwise the chain's root
            blame = frozenset([name] + [n for n, a in self.own.items() if a == found]) if name in self.own else None
            return [('%s encoded at %#x, bound at %#x' % (name, found, k), blame)]
        if depth > 6:
            return []
        if name in self.funcs:
            return self.func(name, found, depth + 1)
        sym = self.defined.get(name)
        if sym is not None:
            return self.data(sym, found, addend, depth + 1)
        return []

    def func(self, name, addr, depth=0):
        """Contradictions found by following the relocations of compiled function `name` placed at addr
        (only when its bytes equal the original there; memoised, cycles cut)."""
        key = (name, addr)
        if key in self.memo:
            return self.memo[key]
        if key in self.active:
            return []
        self.active.add(key)
        sec = self.funcs[name]
        out = []
        try:
            orig = read_upto(self.img, addr, len(sec.data))
        except Exception:
            orig = b''
        if len(orig) < len(sec.data) or similarity(sec, orig) < 1.0:
            # an unbound copy that differs from the original there is no key either way (an inline
            # copy compiled differently, a callee another TU owns): stop, do not contradict
            pass
        else:
            for t, found in reloc_targets(self.obj, sec, addr, self.img):
                if t == name:
                    continue
                out += [('%s -> %s' % (name, c), b) for c, b in self.ref(t, found, 0, depth)]
        self.active.discard(key)
        self.memo[key] = out
        return out

    def data(self, sym, found, addend, depth):
        """found = the address of `sym` the original encodes; check the item at sym + addend."""
        sec = self.obj.section(sym.secnum)
        if sec.chars & 0x80 or not sec.data:         # .bss / uninitialized
            return []
        loc = sym.value + addend
        offs = self.offsets.get(sym.secnum, [0])
        start = max([o for o in offs if o <= loc] or [0])
        end = min([o for o in offs if o > loc] or [len(sec.data)])
        key = (sec.index, found + start - sym.value)
        if key in self.memo:
            return self.memo[key]
        if key in self.active:
            return []
        self.active.add(key)
        va = found + start - sym.value
        out = []
        try:
            orig = self.img.read(va, end - start)
        except Exception:
            orig = None
        if orig is not None:
            covered = set()
            relocs = [r for r in sec.relocs if start <= r.offset < end]
            for r in relocs:
                covered.update(range(r.offset, r.offset + 4))
            readonly = not sec.chars & 0x80000000
            if readonly and any(orig[i - start] != sec.data[i] for i in range(start, end) if i not in covered):
                out.append(('%s+%#x: data bytes differ at %#x' % (sym.name, start - sym.value, va), None))
            else:
                for r in relocs:
                    if r.type != DIR32 or r.offset + 4 > end:
                        continue
                    t = self.obj.symbol_by_index[r.symidx]
                    add = struct.unpack_from('<i', sec.data, r.offset)[0]
                    got = (struct.unpack_from('<I', orig, r.offset - start)[0] - add) & 0xFFFFFFFF
                    out += [('%s+%#x -> %s' % (sym.name, r.offset - sym.value, c), b)
                            for c, b in self.ref(t.name, got, add, depth)]
        self.active.discard(key)
        self.memo[key] = out
        return out


def check(obj_path, report, foreign, image_key='sh3exe', img=None, db=None):
    """([(address, symbol, twin, [contradictions])] for every bound symbol of `report` (a dict) that a
    MATCH's independent keys contradict, number of MATCH twins).  foreign = {symbol: address} of the
    other TUs; obj_path may be a loaded CoffObject, img/db stand-ins for tests."""
    obj = obj_path if isinstance(obj_path, CoffObject) else CoffObject.load(obj_path)
    img = img or image(image_key)
    db = db or import_db(image_key)
    own = {r['symbol']: int(r['address'], 16) for r in report.get('functions', []) if r.get('symbol')}
    rows = [r for r in report.get('functions', []) if r.get('status') == 'MATCH' and r.get('symbol')]
    ck = Checker(obj, own, foreign, img, db)
    groups = {}
    for r in rows:
        if r['symbol'] in ck.funcs:
            groups.setdefault(masked_key(ck.funcs[r['symbol']]), []).append(r['symbol'])
    twins = {s for g in groups.values() if len(g) > 1 for s in g}
    bad = {}
    # one address per unbound symbol across the object's MATCHes
    enc = {}
    for r in rows:
        name, addr = r['symbol'], int(r['address'], 16)
        if name not in ck.funcs:
            continue
        c = ck.func(name, addr)
        for text, blame in c:
            # every binding the contradiction involves is a suspect (the root, the contradicted
            # binding, the one bound at the encoded address); twins first: a unique body's bytes
            # already verify its binding
            who = {name} | set(blame or ())
            if who & twins:
                who &= twins
            for n in sorted(who):
                bad.setdefault(n, []).append(text if n == name else 'via %s: %s' % (name, text))
        for t, found in reloc_targets(obj, ck.funcs[name], addr, img):
            if ck.known(t) is None and t != name:
                enc.setdefault(t, {}).setdefault(found, set()).add(name)
    for t, by in enc.items():
        if len(by) > 1:
            for found, names in by.items():
                for n in names:
                    bad.setdefault(n, []).append('%s encoded at %#x here, at %s by %s' % (
                        t, found, ', '.join('%#x' % f for f in sorted(by) if f != found),
                        ', '.join(sorted(m for f, ms in by.items() if f != found for m in ms))))
    return [(own[n], n, n in twins, c) for n, c in sorted(bad.items(), key=lambda kv: own[kv[0]])], len(twins)


def main(argv):
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument('obj', nargs='?')
    ap.add_argument('report', nargs='?')
    ap.add_argument('--tu')
    ap.add_argument('--progress', default=None, help='reports of the other TUs (default re/progress)')
    a = ap.parse_args(argv)
    if a.tu:
        import subprocess
        import tempfile
        work = tempfile.mkdtemp(prefix='bindcheck_', dir=r'E:\SH3\build')
        env = dict(os.environ, SH3MATCH_REPORT_DIR=work, SH3MATCH_OBJ_DIR=os.path.join(work, 'obj'))
        subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), a.tu], env=env, capture_output=True)
        tu = os.path.relpath(os.path.abspath(a.tu), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        a.obj = os.path.join(work, 'obj', 'sh3exe', os.path.splitext(tu)[0] + '.obj')
        a.report = os.path.join(work, 'sh3exe', os.path.splitext(tu)[0] + '.json')
    with open(a.report) as f:
        rep = json.load(f)
    foreign = foreign_map(report_bindings(a.progress, rep.get('image', 'sh3exe')), rep['tu'])
    bad, ntw = check(a.obj, rep, foreign, rep.get('image', 'sh3exe'))
    for addr, name, twin, c in bad:
        print('MISBIND %08x %s%s' % (addr, name, '  [twin]' if twin else ''))
        for x in c[:6]:
            print('    ' + x)
    print('%s: %d MATCH twins, %d contradicted bindings (%d twins)' % (rep['tu'], ntw, len(bad),
                                                                      sum(1 for b in bad if b[2])))
    if a.tu:
        import shutil
        shutil.rmtree(work, ignore_errors=True)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
