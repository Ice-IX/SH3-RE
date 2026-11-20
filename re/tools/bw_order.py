r"""BezierWaypoint.act helper: compare the emission order of a compiled TU with the original
function order (by symbol name), print the LCS score and the out-of-place functions.

Usage: bw_order.py <TU.cpp> [extra cl flags via BW_EXTRA_FLAGS]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import bw_cmp  # noqa: E402
import sh3match as sm  # noqa: E402

# original .text order of the DLL's own functions (re/docs/bezierwaypoint.md)
TARGET = [
    '?Init@sBezier@', '?Draw@sBezier@', '??0sBezier@@QAE@ABU0@@Z', '??4sBezier@',
    '??0CBezierWPProps@', '?GetClassID@BezierWP@', '?GetRuntimeClass@BezierWP@', '?Action@BezierWP@',
    '?DrawPath@BezierWP@', '?FindInHierarchy@', '?GetSpeed@BezierWP@', '?SetSpeed@BezierWP@',
    '?IsLinInterpSpeed@BezierWP@', '?SetLinInterpSpeed@BezierWP@', '?GetNext@BezierWP@', '?GetBezier@BezierWP@',
    '?GetWaitTime@BezierWP@', '?GetLink@BezierWP@', '?GetTangent@BezierWP@', '?GetEventCount@BezierWP@',
    '?GetEventCoef@BezierWP@', '?GetEventName@BezierWP@', '?GetName@BezierWP@', '?Message@BezierWP@',
    '?Load@BezierWP@', '?GetData@BezierWP@', '?Rotate@', '?Sub@',
    '??_GCGroupProp@', '??_GCListProp@', '??_GCCopyProp@', '??_GCAllocStrProp@',
    '??0sBezier@@QAE@XZ', '?GetPoint@sBezier@', '?GetTangent@sBezier@', '?GetLength@sBezier@',
    '??_GCBezierWPProps@', '??0BezierWP@', '?IsKindOf@BezierWP@', '?Assign@BezierWP@', '??1BezierWP@',
    '?Draw@BezierWP@', '?SetTangent@BezierWP@', '?UpdateBezier@BezierWP@', '?SetLink@BezierWP@',
    '?ClearLink@BezierWP@', '?CreateInstance@CBezierWPProps@', '??_GBezierWP@',
]


def key(name):
    for t in TARGET:
        if name.startswith(t) or ('@' in t and t in name):
            return t
    return None


def lcs(a, b):
    """Longest common subsequence of two key lists; returns the set of keys it keeps."""
    n, m = len(a), len(b)
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(n):
        for j in range(m):
            dp[i + 1][j + 1] = dp[i][j] + 1 if a[i] == b[j] else max(dp[i][j + 1], dp[i + 1][j])
    i, j, keep = n, m, set()
    while i and j:
        if a[i - 1] == b[j - 1]:
            keep.add(a[i - 1]); i -= 1; j -= 1
        elif dp[i - 1][j] >= dp[i][j - 1]:
            i -= 1
        else:
            j -= 1
    return dp[n][m], keep


def main(argv):
    obj = bw_cmp.compile_any(argv[0])
    ours = []
    for n, s in sm.compiled_functions(obj):
        k = key(n)
        if k and k not in ours:
            ours.append(k)
    tgt = [t for t in TARGET if t in ours]
    score, keep = lcs(ours, tgt)
    print('LCS %d / %d (missing: %s)' % (score, len(TARGET), ', '.join(t for t in TARGET if t not in ours) or '-'))
    print('ours: ' + '  '.join(('' if k in keep else '*') + k.strip('?@').split('@')[0] for k in ours))


if __name__ == '__main__':
    main(sys.argv[1:])
