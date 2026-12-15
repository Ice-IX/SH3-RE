r"""SH3Sim.act: .rdata order of the per-class strings of TUs 29-38 in an image (the original, or a
from-source relink of layouts/sh3sim_src.py), for the object-boundary question (docs/sh3sim.md "38 /GL
objects").  Prints each probe string's address and the order of the classes by address.

Usage: python re/tools/sim13_strs.py [image ...]     (default: the original)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'

# class -> a string only that class's object uses (runtime name / description)
PROBES = [('SimLabel', b'Label\0'), ('Extensible', b'Extension time [s].\0'), ('Snorkel', b'obj_Snorkel\0'),
          ('ConningTower', b'obj_ConningTower\0'), ('Pendulum', b'obj_Pendulum\0'),
          ('Funnel', b'Index of the attached shaft.\0'), ('Sensor', b'obj_Sensor\0'),
          ('LuTorpedo', b'straight_run\0'), ('FaTorpedo', b'leg_length\0'), ('Torpedo', b'max_dive_angle\0')]


def addresses(path):
    """{class: address} of each PROBES string (as a whole string) in the image's .rdata."""
    import pefile
    pe = pefile.PE(path)
    out = {}
    for s in pe.sections:
        if s.Name.rstrip(b'\0') != b'.rdata':
            continue
        data = s.get_data()
        base = pe.OPTIONAL_HEADER.ImageBase + s.VirtualAddress
        for name, probe in PROBES:
            k = data.find(probe)
            while k > 0 and data[k - 1] != 0:          # a whole string, not a suffix of another
                k = data.find(probe, k + 1)
            if k >= 0:
                out[name] = base + k
    pe.close()
    return out


def main(argv):
    for path in argv or [ORIGINAL]:
        a = addresses(path)
        print(path)
        print('  ' + ' '.join('%s %x' % (n, a[n]) for n, p in PROBES if n in a))
        print('  by address: ' + ' < '.join(sorted(a, key=a.get)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
