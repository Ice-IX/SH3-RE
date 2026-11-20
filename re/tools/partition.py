"""Assign items of a secondary section (.rdata, .data, .text$x, ...) to pieces.

The linker emits every section's contributions in the same global object
order, so within one section the owning piece is a non-decreasing function of
the address.  Given per-item evidence (how strongly each piece claims the
item), we pick the non-decreasing labelling that maximises total agreement
(dynamic programming, O(items * pieces)).

Library (no command line) used by the relink layouts to split .rdata/.data among pieces;
relinking stage.  Tested by tests/test_partition.py.
"""


def isotonic_labels(evidence, npieces, allowed=None):
    """evidence: list of dict {piece_index: weight}; returns list of labels.

    allowed: optional list of sets restricting the labels per item.
    Items without evidence take whatever keeps the sequence monotone (the
    earliest feasible piece, i.e. boundaries are pushed as late as possible).
    """
    n = len(evidence)
    NEG = float('-inf')
    # best[p] = best score of a prefix whose last label is <= p (running max)
    score = [[NEG] * npieces for _ in range(n)]
    back = [[0] * npieces for _ in range(n)]
    for i, ev in enumerate(evidence):
        for p in range(npieces):
            if allowed and p not in allowed[i]:
                continue
            gain = ev.get(p, 0) - sum(w for q, w in ev.items() if q != p)
            if i == 0:
                score[i][p] = gain
                back[i][p] = p
                continue
            best, arg = NEG, 0
            for q in range(p + 1):
                if score[i - 1][q] > best:
                    best, arg = score[i - 1][q], q
            if best == NEG:
                continue
            score[i][p] = best + gain
            back[i][p] = arg
    p = max(range(npieces), key=lambda k: (score[n - 1][k], -k))
    labels = [0] * n
    for i in range(n - 1, -1, -1):
        labels[i] = p
        p = back[i][p]
    return labels


def boundaries(addresses, labels, piece_names, section_end):
    """Collapse per-item labels into {piece: (start, end)} ranges."""
    out = {}
    for i, (a, lab) in enumerate(zip(addresses, labels)):
        name = piece_names[lab]
        if name not in out:
            out[name] = [a, None]
    order = [n for n in piece_names if n in out]
    for cur, nxt in zip(order, order[1:]):
        out[cur][1] = out[nxt][0]
    if order:
        out[order[-1]][1] = section_end
    return {k: tuple(v) for k, v in out.items()}
