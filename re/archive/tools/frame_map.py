r"""Per-access frame map: which slot(s) of the original's stack frame each of our variables uses.

codegen-recipes item 64 (and items 29, 48, 50).  For one function of a TU, compile it with its
build.json flags plus /FAsc, read every `_name$N[esp+K]` / `tvN[esp+K]` / `$TN[esp+K]` operand of the
listing (the variable, its frame offset and the source line), align our instructions with the
original's (registers, relocated fields, branch targets and esp offsets normalized; difflib), and
print, for each of our frame objects, the original frame offset(s) its aligned accesses use, with
the source lines of each.

Reading it:
* ours == orig for every access: the object is at the original's place.
* **SPLIT**: one of our objects whose accesses go to two or more original slots, each for a
  contiguous line range, is that many variables in the original.  Typical source: a function-wide
  `int i` where the original declared some loops' own counter (`for (int i = ..)`: VC7.1 compiles
  with for-scope off, so inside a scope that already has an `i` this is a new variable), or a
  block-level `int n = ..` at the assignment.  Give that loop/block its own declaration, one
  candidate at a time, and keep what moves the frame toward the original.
  `split?` marks a second slot with a single access: usually alignment noise (an array's init
  stores, which the scheduler permutes, paired across elements), check the lines before acting.
* **SHARED** (`--by-orig`): several of our objects in one original slot.  Either the original packs
  them (disjoint live ranges, item 50), or they were one variable there.

Offsets are esp-relative after the prologue (the frame bottom, as the original's listing reads
at push depth 0: with four saved registers the lowest local is at 0x10).  For an access at our
operand `[esp+K]` the push depth is K minus our post-prologue depth D0 (the larger of `add esp, N`
+ 4 * pops before any `ret`); the original's offset is its displacement minus the same depth.  An
element offset folded into K (cl writes `_a$[esp+K+4]` as one number) cancels, so array accesses
give the array's base.  Assumption: aligned instructions have the same pending pushes in both
functions (true when the code agrees apart from the frame; a callee-saved push that one function
shrink-wraps and the other does not shifts the depth by 4 in that region).  Accesses whose
instruction is not aligned (not in an `equal` block; with --loose also equal-length `replace` blocks)
are counted as "unaligned" and not mapped.  Two adjacent loads that the two schedules order differently
are paired crosswise (one line "reads" a neighbour's slot): check a single-line SPLIT with --pairs.

Usage:
  frame_map.py <TU.cpp> <symbol-substring> <orig-addr> [options]
    --lines A-B   only accesses on source lines A..B
    --var S       only our objects whose name contains S (repeatable)
    --by-orig     also print the reverse map (original slot -> our objects)
    --loose       also pair equal-length 'replace' blocks instruction by instruction
    --verbose     list every access line per slot instead of ranges
    --pairs       also print every access with our and the original's instruction (with --lines/--var)
    --listing F   use an existing /FAsc listing and object instead of compiling (with --obj F)
The image comes from the TU's build.json "image" (sh3match.IMAGES).  The function's end in the
original is the next known function start (sh3match.known_function_starts).

API (tests/test_frame_map.py): compile_listing(cpp) -> (CoffObject, listing text);
parse_listing(text, sym) -> ListingFunc; map_frame(func, our_bytes, our_relocs, orig_bytes,
orig_relocs=None, loose=False) -> FrameMap; FrameMap.objects[name] = {orig offset: [lines]}.
Matching-side analysis tool (frame-layout DIFFs).
"""
import collections
import difflib
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import capstone  # noqa: E402
from capstone import x86  # noqa: E402

import sh3match  # noqa: E402
from sh3_regdiff import norm  # noqa: E402

LINE = re.compile(r'^; (\d+)\s*:')   # cl writes '; 583  :' but '; 10510:'
INSN = re.compile(r'^  ([0-9a-f]{5})\t((?:[0-9a-f]{2} ?)+)\t?(.*)$')
CONT = re.compile(r'^\t((?:[0-9a-f]{2} ?)+)\t(.*)$')
# a named frame operand: _name$, _name$NNN, tvNNN, $TNNN followed by [esp+...K]
OPER = re.compile(r'(?<![\w$?@])((?:_|\$T|tv)[\w$]*)\[esp\+([^\]]*?)(\d+)\]')


def short(name):
    """_pos$64841 -> pos$64841, _i$ -> i, tv3658 -> tv3658."""
    if name.startswith('_'):
        name = name[1:]
    return name[:-1] if name.endswith('$') else name


class ListingFunc:
    """One PROC of a /FAsc listing: name and {offset: (source line, object name, K)}."""

    def __init__(self, name):
        self.name = name
        self.ops = {}
        self.lines = {}     # offset -> source line of every instruction

    def __repr__(self):
        return 'ListingFunc(%s, %d frame operands)' % (self.name, len(self.ops))


def parse_listing(text, sym):
    """The first PROC whose decorated name contains `sym`."""
    lines = text.splitlines()
    func = None
    cur_line = 0
    pending = None      # [offset, text]

    def flush():
        if pending is None:
            return
        off, txt = pending
        func.lines[off] = cur_line
        m = OPER.search(txt)
        if m:
            func.ops[off] = (cur_line, short(m.group(1)), int(m.group(3)))

    for ln in lines:
        if func is None:
            m = re.match(r'^(\S+)\s+PROC NEAR', ln)
            if m and sym in m.group(1):
                func = ListingFunc(m.group(1))
            continue
        if re.match(r'^\S+\s+ENDP', ln):
            flush()
            break
        m = LINE.match(ln)
        if m:
            flush()
            pending = None
            cur_line = int(m.group(1))
            continue
        m = INSN.match(ln)
        if m:
            flush()
            pending = [int(m.group(1), 16), m.group(3)]
            continue
        m = CONT.match(ln)
        if m and pending is not None:
            pending[1] += ' ' + m.group(2)
    if func is None:
        raise KeyError('no PROC matching %r in the listing' % sym)
    return func


def disasm(data):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    return list(md.disasm(data, 0))


def esp_disp(ins):
    for op in ins.operands:
        if op.type == x86.X86_OP_MEM and op.mem.base == x86.X86_REG_ESP:
            return op.mem.disp
    return None


def post_prologue_depth(insns):
    """Bytes between the entry esp and the post-prologue esp: the largest `add esp, N` + 4 * pops
    in front of a `ret`, else the prologue's `sub esp, N` + pushes (no epilogue seen)."""
    best = None
    for k, ins in enumerate(insns):
        if ins.mnemonic != 'ret':
            continue
        j, d = k - 1, 0
        if j >= 0 and insns[j].mnemonic == 'add' and insns[j].op_str.startswith('esp, '):
            d += int(insns[j].op_str.split(', ')[1], 0)
            j -= 1
        while j >= 0 and insns[j].mnemonic == 'pop':
            d += 4
            j -= 1
        best = d if best is None else max(best, d)
    if best is not None:
        return best
    d = 0
    for ins in insns[:16]:
        if ins.mnemonic == 'sub' and ins.op_str.startswith('esp, '):
            d += int(ins.op_str.split(', ')[1], 0)
        elif ins.mnemonic == 'push' and ins.op_str in ('ebx', 'ebp', 'esi', 'edi'):
            d += 4
    return d


class FrameMap:
    def __init__(self):
        self.objects = collections.defaultdict(lambda: collections.defaultdict(list))  # name -> orig -> lines
        self.ours = {}              # name -> our offset (post-prologue)
        self.unaligned = collections.Counter()
        self.d0_ours = self.d0_orig = 0
        self.aligned = self.total = 0
        self.accesses = []          # (line, name, our offset, orig offset or None, our insn, orig insn)

    def split(self):
        return {n: dict(v) for n, v in self.objects.items() if len(v) > 1}

    def agreement(self):
        """(aligned accesses whose original offset equals ours, all aligned accesses): a frame score."""
        same = total = 0
        for n, v in self.objects.items():
            for o, ls in v.items():
                total += len(ls)
                same += len(ls) if o == self.ours.get(n) else 0
        return same, total

    def by_orig(self):
        out = collections.defaultdict(lambda: collections.defaultdict(list))
        for n, v in self.objects.items():
            for o, ls in v.items():
                out[o][n] += ls
        return out


def map_frame(func, our_bytes, our_relocs, orig_bytes, orig_relocs=None, loose=False):
    """our_relocs / orig_relocs: sets of byte offsets covered by relocations (orig_relocs for an
    'original' taken from an object file, None for an image)."""
    L = disasm(our_bytes)
    R = disasm(orig_bytes)
    fm = FrameMap()
    fm.d0_ours = post_prologue_depth(L)
    fm.d0_orig = post_prologue_depth(R)
    ln = [norm(i, False, True, our_relocs) for i in L]
    rn = [norm(i, False, True, orig_relocs) for i in R]
    sm = difflib.SequenceMatcher(None, ln, rn, autojunk=False)
    pairs = {}
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal' or (loose and tag == 'replace' and i2 - i1 == j2 - j1):
            for k in range(i2 - i1):
                pairs[i1 + k] = j1 + k
    fm.aligned = sum(b.size for b in sm.get_matching_blocks())
    fm.total = max(len(L), len(R))
    for k, ins in enumerate(L):
        op = func.ops.get(ins.address)
        if op is None:
            continue
        line, name, K = op
        d = esp_disp(ins)
        if d is None:
            continue
        if d - K > 0:
            # an argument symbol (`_k$ = 8`): cl's listing counts K for these from one dword
            # below the entry esp (probe: `_k$[esp+36]` at push depth 40 for the first argument)
            K += 4
        depth = K - fm.d0_ours              # pending pushes (+ a folded element offset)
        fm.ours.setdefault(name, d - depth)
        j = pairs.get(k)
        od = esp_disp(R[j]) if j is not None else None
        fm.accesses.append((line, name, d - depth, None if od is None else od - depth, ins,
                            R[j] if j is not None else None))
        if od is None:
            fm.unaligned[name] += 1
            continue
        fm.objects[name][od - depth].append(line)
    return fm


def ranges(lines):
    """Compact 'a-b,c' text of a set of line numbers."""
    s = sorted(set(lines))
    out, a, b = [], None, None
    for x in s:
        if a is None:
            a = b = x
        elif x - b <= 3:
            b = x
        else:
            out.append((a, b))
            a = b = x
    if a is not None:
        out.append((a, b))
    return ', '.join('%d' % a if a == b else '%d-%d' % (a, b) for a, b in out)


def report(fm, verbose=False, by_orig=False, out=sys.stdout):
    """Print a FrameMap: per object of ours the original slots and lines (SPLIT marks), optionally the reverse map."""
    w = out.write
    w('aligned %d of %d instructions; post-prologue depth ours %#x, orig %#x\n'
      % (fm.aligned, fm.total, fm.d0_ours, fm.d0_orig))
    same, total = fm.agreement()
    w('%d of %d aligned accesses at the original offset\n' % (same, total))
    names = sorted(set(fm.ours) | set(fm.objects), key=lambda n: (fm.ours.get(n, 1 << 30), n))
    for n in names:
        slots = fm.objects.get(n, {})
        strong = sum(1 for ls in slots.values() if len(ls) >= 2)
        mark = '  SPLIT' if strong >= 2 else '  split?' if len(slots) > 1 else ''
        o = fm.ours.get(n)
        head = '%-6s %-14s' % ('%#x' % o if o is not None else '?', n)
        if not slots:
            w('%s -> (no aligned access; %d unaligned)\n' % (head, fm.unaligned[n]))
            continue
        parts = []
        for so in sorted(slots, key=lambda s: min(slots[s])):
            ls = slots[so]
            tag = '=' if so == o else ''
            body = ' '.join(str(x) for x in sorted(ls)) if verbose else ranges(ls)
            parts.append('%s%#x x%d [%s]' % (tag, so, len(ls), body))
        un = '  (+%d unaligned)' % fm.unaligned[n] if fm.unaligned[n] else ''
        w('%s -> %s%s%s\n' % (head, '; '.join(parts), un, mark))
    if by_orig:
        w('\noriginal slot -> our objects\n')
        bo = fm.by_orig()
        for so in sorted(bo):
            objs = bo[so]
            mark = '  SHARED' if len(objs) > 1 else ''
            w('%#6x  %s%s\n' % (so, '; '.join('%s x%d [%s]' % (n, len(ls), ranges(ls))
                                              for n, ls in sorted(objs.items(), key=lambda kv: min(kv[1]))), mark))


def compile_listing(cpp, keep_dir=None):
    """(CoffObject, /FAsc listing text) of one TU compiled with its build.json flags."""
    from coff import CoffObject
    proj_dir, cfg = sh3match.find_build_json(cpp)
    cfg = dict(cfg)
    if keep_dir is None:
        os.makedirs(sh3match.TMP_ROOT, exist_ok=True)
    tmp = keep_dir or tempfile.mkdtemp(prefix='frame_map.', dir=sh3match.TMP_ROOT)
    try:
        asm = os.path.join(tmp, 'out.cod')
        obj = os.path.join(tmp, 'out.obj')
        cfg['flags'] = cfg.get('flags', sh3match.DEFAULT_FLAGS) + ' /FAsc /Fa' + asm
        sh3match.compile_tu(cpp, proj_dir, cfg, obj)
        with open(asm, encoding='latin1') as f:
            text = f.read()
        return CoffObject.load(obj), text
    finally:
        if keep_dir is None:
            shutil.rmtree(tmp, ignore_errors=True)


def function_section(obj, decorated):
    for n, sec in sh3match.compiled_functions(obj):
        if n == decorated:
            return sec
    raise KeyError(decorated)


def reloc_offsets(sec):
    s = set()
    for r in sec.relocs:
        s.update(range(r.offset, r.offset + 4))
    return s


def original_bytes(image_key, addr, size_hint):
    from image import Image
    img = Image(sh3match.IMAGES[image_key])
    starts = sorted(s for s in sh3match.known_function_starts(image_key, img) if s > addr)
    end = starts[0] if starts else addr + size_hint + 0x400
    end = min(end, addr + 2 * size_hint + 0x1000)
    data = img.read(addr, end - addr)
    return data.rstrip(b'\xcc')


def main(argv):
    opts = {'lines': None, 'var': [], 'by_orig': False, 'loose': False, 'verbose': False,
            'listing': None, 'obj': None, 'pairs': False}
    pos = []
    k = 0
    while k < len(argv):
        a = argv[k]
        if a in ('--lines', '--var', '--listing', '--obj'):
            v = argv[k + 1]
            k += 2
            if a == '--var':
                opts['var'].append(v)
            elif a == '--lines':
                lo, hi = v.split('-')
                opts['lines'] = (int(lo), int(hi))
            else:
                opts[a[2:]] = v
            continue
        if a in ('--by-orig', '--loose', '--verbose', '--pairs'):
            opts[a[2:].replace('-', '_')] = True
        elif a in ('-h', '--help'):
            print(__doc__)
            return 0
        else:
            pos.append(a)
        k += 1
    if len(pos) != 3:
        print(__doc__)
        return 2
    cpp, sym, addr = pos[0], pos[1], int(pos[2], 16)
    if opts['listing']:
        from coff import CoffObject
        obj = CoffObject.load(opts['obj'])
        text = open(opts['listing'], encoding='latin1').read()
    else:
        obj, text = compile_listing(cpp)
    func = parse_listing(text, sym)
    sec = function_section(obj, func.name)
    data = bytes(sec.data)
    _, cfg = sh3match.find_build_json(cpp)
    orig = original_bytes(cfg.get('image', 'sh3exe'), addr, len(data))
    fm = map_frame(func, data, reloc_offsets(sec), orig, loose=opts['loose'])
    if opts['lines'] or opts['var']:
        lo, hi = opts['lines'] or (0, 1 << 30)
        for n in list(fm.objects):
            if opts['var'] and not any(v in n for v in opts['var']):
                del fm.objects[n]
                fm.ours.pop(n, None)
                continue
            for so in list(fm.objects[n]):
                ls = [x for x in fm.objects[n][so] if lo <= x <= hi]
                if ls:
                    fm.objects[n][so] = ls
                else:
                    del fm.objects[n][so]
            if not fm.objects[n]:
                del fm.objects[n]
                fm.ours.pop(n, None)
        for n in list(fm.ours):
            if n not in fm.objects:
                fm.ours.pop(n)
    print('%s: ours %d bytes, original %#x %d bytes' % (func.name, len(data), addr, len(orig)))
    report(fm, opts['verbose'], opts['by_orig'])
    if opts['pairs']:
        lo, hi = opts['lines'] or (0, 1 << 30)
        print('\naccesses (line, object, ours -> orig, our insn | orig insn)')
        for line, name, oo, so, a, b in fm.accesses:
            if lo <= line <= hi and (not opts['var'] or any(v in name for v in opts['var'])):
                print('%5d %-14s %#6x -> %-7s +%04x %s %s | %s' % (line, name, oo, '%#x' % so if so is not None else '-',
                      a.address, a.mnemonic, a.op_str, ('+%04x %s %s' % (b.address, b.mnemonic, b.op_str)) if b is not None else '(unaligned)'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
