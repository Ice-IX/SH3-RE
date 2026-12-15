"""Executable model of link.exe 7.10.3077 identical-COMDAT folding (/OPT:ICF).

Reverse engineered from link.exe (see docs/link710-icf.md):

* Candidates.  With /OPT:REF alone only code COMDATs are folded.  /OPT:ICF also
  folds read-only data COMDATs, such as vftables.  Each candidate is a node in one
  array (a "bucket"; all .text COMDATs of the image share one), initially in
  contribution order: objects in link order, sections in object order.
* Pass structure (link 0x448f00).  P = 2 (the ICF iteration count):

      for outer in range(P):
          changed = True
          for inner in range(P):
              if not changed: break
              if outer > 0: recompute every node's signature (0x448e30)
              qsort(array, key)        # msvcr71 qsort, unstable; the array keeps its order
              changed = False
              for run in runs of consecutive equal keys (0x44a680):
                  for i < j in run order (0x449da0):
                      if neither is folded and sig[i] == sig[j] and equal(i, j):
                          fold j into i; changed = True

  key (comparator 0x4490f0) = (relocation count, size).  Nodes compare by
  relocation count first, then by size.  Sections that /OPT:REF discards are
  still in the array with their normal key (they take part in the sort, which
  is why unused-but-emitted COMDATs move other groups' survivors), but they
  are never folded (0x449da0 skips nodes without the live flag 0x2000).
  Lib members' COMDATs (e.g. the CRT's) follow the objects, in load order.
* Survivor.  The node that comes first in the *current sorted order* of its
  run.  Because the qsort is unstable, that depends on every other candidate's
  key, as with the IAT sort.
* Signature (0x448e30).  It is a hash of the relocation targets' representatives.
  Before outer pass 1 it is 0 for every node, so it only filters.  Inside outer
  pass >= 1 it is recomputed before each sort.
* Equality (0x449e80).  Same relocation count and size (nonzero), same bytes, same
  relocation offsets/types, and targets equal after following fold chains.

API
---
fold(sections, data_too=False, passes=2) -> {name: survivor_name}
    sections: list, in contribution order, of dicts
        {'name', 'data' (bytes), 'relocs': [(offset, type, target_name)],
         'kind': 'code' | 'rdata', 'bucket': section name ('.text', '.text$x'),
         'comdat': bool, 'associative': bool (COMDAT selection 5), 'chars',
         'removed': bool (discarded by /OPT:REF)}
    data_too: True for an explicit /OPT:ICF (rdata COMDATs fold too)
    Targets that are not candidates (externals, imports, non-COMDAT
    sections) compare by name.

Library (no command line); used by the ICF what-if tools (icf_*.py, *_icf.py,
fullarray_icf.py) and tests/test_linkicf.py.  Relinking analysis.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from linkorder import crt_qsort  # noqa: E402

PASSES = 2


def fold(sections, data_too=False, passes=PASSES, aux=None):
    """Run the ICF model (module doc) and return {section name: survivor name}.
    aux: {name: section dict} of non-candidate sections (e.g. .xdata$x) that relocation
    targets may be compared through structurally."""
    cand = [s for s in sections if s.get('comdat', True) and (s.get('kind', 'code') == 'code' or data_too)]
    # one array per kind (code COMDATs in one bucket; rdata in another when /OPT:ICF)
    rep = {s['name']: s['name'] for s in sections}

    def find(n):
        while rep.get(n, n) != n:
            n = rep[n]
        return n

    byname = {s['name']: s for s in cand}
    # one array ("bucket") per output section contribution group: '.text', '.text$x' (EH
    # funclets), ... ('bucket' key, default the kind); processed in name order inside each
    # outer pass (link 0x448f40: for outer: for bucket: for inner)
    buckets = {}
    for s in cand:
        buckets.setdefault(s.get('bucket', s.get('kind', 'code')), []).append(s['name'])

    def key(n):
        s = byname[n]
        return (len(s['relocs']), len(s['data']))

    def cmp(a, b):
        ka, kb = key(a), key(b)
        if ka[0] != kb[0]:
            return ka[0] - kb[0]
        return ka[1] - kb[1]

    aux = aux or {}
    current = set()          # candidates of the bucket being processed

    def sec_of(n):
        return byname.get(n) or aux.get(n)

    def equal(a, b, visiting=None):
        """0x449e80: contents and relocations.  A relocation target that is a candidate of
        the bucket being processed compares by its representative; any other section
        (another bucket's candidate such as an EH funclet, or a non-candidate such as
        .xdata$x) is compared structurally, recursively (0x4496e0)."""
        sa, sb = sec_of(a), sec_of(b)
        if sa is None or sb is None:
            return False
        if len(sa['data']) == 0 or sa['data'] != sb['data'] or len(sa['relocs']) != len(sb['relocs']):
            return False
        if sa.get('chars') != sb.get('chars'):
            return False
        visiting = visiting or set()
        for (oa, ta, xa), (ob, tb, xb) in zip(sa['relocs'], sb['relocs']):
            if oa != ob or ta != tb:
                return False
            ra, rb = find(xa), find(xb)
            if ra == rb:
                continue
            # structural comparison only into another bucket's candidates (EH funclets) and
            # associative COMDATs (.xdata$x EH tables); other sections compare by identity
            def deep(n):
                return (n in byname and n not in current) or (aux.get(n) or {}).get('associative')
            if ra in current or rb in current or not deep(ra) or not deep(rb):
                return False
            pair = (ra, rb)
            if pair in visiting:
                continue
            if not equal(ra, rb, visiting | {pair}):
                return False
        return True

    def sig(n):
        return tuple(find(t) for _, _, t in byname[n]['relocs'])

    folded = set()
    sigs = {n: () for arr in buckets.values() for n in arr}
    for outer in range(passes):
        for bname in sorted(buckets):
            arr = buckets[bname]
            current.clear()
            current.update(arr)
            changed = True
            for inner in range(passes):
                if not changed:
                    break
                if outer > 0:
                    for n in arr:
                        sigs[n] = sig(n)
                crt_qsort(arr, cmp)
                changed = False
                i = 0
                while i < len(arr):
                    j = i + 1
                    while j < len(arr) and key(arr[j]) == key(arr[i]):
                        j += 1
                    run = arr[i:j]
                    for a in range(len(run)):
                        na = run[a]
                        if na in folded or byname[na].get('removed'):
                            continue
                        for b in range(a + 1, len(run)):
                            nb = run[b]
                            if nb in folded or nb == na or byname[nb].get('removed'):
                                continue
                            if sigs[na] == sigs[nb] and equal(na, nb):
                                rep[nb] = na
                                folded.add(nb)
                                sigs[nb] = sigs[na]
                                changed = True
                    i = j
    return {n: find(n) for n in rep}
