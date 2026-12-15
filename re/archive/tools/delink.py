"""Reference recovery for delinking: turns references that cross piece
boundaries into COFF relocations, and names the symbols they target.

A *piece* is one future link input (blob object or library member) owning
address ranges of the original image.  References inside a piece need no
relocation (its bytes are verbatim).  References that cross pieces become
relocations, which is what makes link.exe pull library members (and generate
import thunks) in the same order as the original link.

Sources of references:
  * IAT operands (iatrefs.iat_sites)                    -> DIR32 __imp_X
  * Ghidra flow references (calls / jumps, rel32)        -> REL32 target
  * Ghidra data references from code or data (abs32)     -> DIR32 target

Library (no command line) used by the relink layouts and hybrid.py: relinking stage.
"""
import bisect
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
import coff  # noqa: E402

FLOW_TYPES = ('UNCONDITIONAL_CALL', 'UNCONDITIONAL_JUMP', 'CONDITIONAL_JUMP', 'CONDITIONAL_CALL')


class PieceMap:
    """Address -> owning piece name, from [(name, start, end)] ranges."""

    def __init__(self, ranges):
        self.ranges = sorted(ranges, key=lambda r: r[1])
        self.starts = [r[1] for r in self.ranges]
        for a, b in zip(self.ranges, self.ranges[1:]):
            if a[2] > b[1]:
                raise ValueError('overlapping pieces %s and %s at %#x' % (a[0], b[0], b[1]))

    def owner(self, va):
        i = bisect.bisect_right(self.starts, va) - 1
        if i >= 0 and self.ranges[i][1] <= va < self.ranges[i][2]:
            return self.ranges[i][0]
        return None


def rel32_field(img, frm, target):
    """Offset of the rel32 field of the branch at frm reaching target, or None."""
    code = img.read(frm, 6)
    for k in (1, 2):
        if frm + k + 4 <= frm + 6:
            disp = struct.unpack_from('<i', code, k)[0]
            if (frm + k + 4 + disp) & 0xFFFFFFFF == target:
                return frm + k
    return None


def abs32_field(img, frm, target, is_code):
    """Address of the 4-byte field at/inside frm whose value is target."""
    if not is_code:
        return frm if img.u32(frm) == target else None
    code = img.read(frm, 16)
    k = code.find(struct.pack('<I', target))
    return frm + k if k >= 0 else None


class Delinker:
    def __init__(self, img, pieces, code_ranges, refs, iat_sites, iat_symbol, names=None):
        """pieces: PieceMap; code_ranges: [(start,end)] of executable bytes;
        refs: iterable of (from, to, reftype); iat_sites: {field: slot};
        iat_symbol: {slot: '__imp_...'}; names: {va: preferred symbol name}."""
        self.img, self.pieces = img, pieces
        self.code = sorted(code_ranges)
        self.refs, self.iat_sites, self.iat_symbol = refs, iat_sites, iat_symbol
        self.names = dict(names or {})
        self.relocs = {}          # piece -> {site: (symbol, type, target)}
        self.intra = {}           # piece -> [(from, to, reftype)]: references inside one piece (no reloc
        #                           needed while the piece is laid out as one; hybrid COMDAT splices use them)
        self.defined = {}         # piece -> {symbol: va}
        self.unplaced = []        # references we could not turn into a field

    def is_code(self, va):
        for a, b in self.code:
            if a <= va < b:
                return True
        return False

    def symbol_for(self, va):
        """The symbol name for a target address (preferred name, else f_XXXXXX / d_XXXXXX);
        records it as defined by the owning piece."""
        name = self.names.get(va)
        if name is None:
            name = ('f_%06x' if self.is_code(va) else 'd_%06x') % va
            self.names[va] = name
        owner = self.pieces.owner(va)
        if owner is not None:
            self.defined.setdefault(owner, {})[name] = va
        return name

    def add(self, site, symbol, rtype, target):
        piece = self.pieces.owner(site)
        if piece is None:
            return
        prev = self.relocs.setdefault(piece, {}).get(site)
        if prev and prev[0] != symbol:
            raise ValueError('conflicting relocations at %#x: %s / %s' % (site, prev[0], symbol))
        self.relocs[piece][site] = (symbol, rtype, target)

    def run(self):
        """Fill relocs / intra / defined / unplaced from the IAT sites and the references."""
        for site, slot in self.iat_sites.items():
            self.add(site, self.iat_symbol[slot], coff.IMAGE_REL_I386_DIR32, slot)
        for frm, to, rtype in self.refs:
            src, dst = self.pieces.owner(frm), self.pieces.owner(to)
            if src is not None and src == dst:
                self.intra.setdefault(src, []).append((frm, to, rtype))
            if src is None or src == dst:
                continue
            if dst is None and to not in self.names:
                continue  # target is neither in a piece nor a known external (thunk/CRT) symbol
            if rtype in FLOW_TYPES:
                site = rel32_field(self.img, frm, to)
                kind = coff.IMAGE_REL_I386_REL32
            else:
                site = abs32_field(self.img, frm, to, self.is_code(frm))
                kind = coff.IMAGE_REL_I386_DIR32
            if site is None:
                self.unplaced.append((frm, to, rtype))
                continue
            self.add(site, self.symbol_for(to), kind, to)
        return self
