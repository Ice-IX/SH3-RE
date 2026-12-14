"""check_sh3_layout.py REFMAP NEWMAP (stage 3a WP6): a VC7.1 sh3.map against a VS2022 sh3.map: (1) the SeaFFT movaps
buffers 16-aligned; (2) inline functions (map 'f i') whose defining object differs.  (Until cleanup C6 also the offsets
of the globals SH3/CrewData.h's CCrewData overlay lay over; the overlay is gone, the pages name the globals.)"""
import re
import sys

MAPOBJ = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$', re.I)


def read(path):
    out = []
    for line in open(path, encoding='latin1'):
        m = MAPOBJ.match(line)
        if m and int(m.group(1), 16) > 0:
            out.append((m.group(3), int(m.group(4), 16), m.group(7), bool(m.group(5)), bool(m.group(6))))
    return out


def main():
    ref, new = read(sys.argv[1]), read(sys.argv[2])
    bad = 0
    for name in ('g_seaDisp', 'g_seaSlope_b2', 'g_seaHeight_a7', 'g_seaTmp0_g7', 'g_seaTmp1_m2', 'g_seaTwiddle_p0',
                 'g_sseSign', 'g_sseLast'):
        hits = [(n, a) for n, a, o, f, i in new if n.startswith('?%s@@' % name)]
        print('align %s: %s' % (name, ', '.join('%#x%s' % (a, '' if a % 16 == 0 else ' NOT 16-ALIGNED') for n, a in hits) or 'MISSING'))
        bad += (not hits) + sum(1 for n, a in hits if a % 16)
    # inline functions: the object that supplied the body
    robj = {}
    for n, a, o, f, i in ref:
        if f:
            robj.setdefault(n, set()).add(o)
    diff = []
    for n, a, o, f, i in new:
        if f and i and n in robj and o not in robj[n] and not any(':' in x for x in robj[n]) and ':' not in o:
            diff.append((n, sorted(robj[n]), o))
    for n, r, o in sorted(diff):
        print('INLINE from another object: %s ref %s new %s' % (n, r, o))
    print('inline functions whose body comes from another object: %d' % len(diff))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
