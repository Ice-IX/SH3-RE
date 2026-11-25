r"""bindcheck.py: P1's version of re/experiments/p6col/bindcheck6.py: for every report binding of the P1 images
(MissionEngine, movietex, BezierWaypoint, anim, FileManager, MessageNet, LipsSync, EventCamera), the symbol's
member name must appear in the source within 12 lines below its annotation; otherwise the binding is suspect (an
annotation followed by a comment block can be bound by similarity to an unrelated function).  Annotations in the
in-class / compiler-generated lists name the member in a comment line, which is part of the window."""
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC = os.path.join(ROOT, '..', 'src', 'silenthunter_root')
IMAGES = ['missionengine', 'movietex', 'bezierwaypoint', 'anim', 'filemanager', 'messagenet', 'lipssync',
          'eventcamera']
sys.path.insert(0, os.path.join(ROOT, '..', 're', 'experiments', 'p6col'))


def member(sym):
    """the member / function name of a decorated symbol (ctor / dtor / ??_G / ??_E: the class name)"""
    if re.match(r'_\$E\d+$', sym):
        return '$E'
    m = re.match(r'\?\?_[GE]\??\$?([A-Za-z_0-9]+)@', sym)
    if m:
        return m.group(1)
    m = re.match(r'\?\?([01])\??\$?([A-Za-z_0-9]+)@', sym)
    if m:
        return m.group(2)
    m = re.match(r'\?\?\$([A-Za-z_0-9]+)@', sym)
    if m:
        return m.group(1)
    m = re.match(r'\?([A-Za-z_0-9]+)@', sym)
    if m:
        return m.group(1)
    if re.match(r'^_?[A-Za-z_][A-Za-z_0-9@]*$', sym):
        return sym.lstrip('_').split('@')[0]
    return None


def main(argv):
    bad = 0
    total = 0
    for img in argv or IMAGES:
        for rp in glob.glob(os.path.join(ROOT, 'progress', img, '**', '*.json'), recursive=True):
            rep = json.load(open(rp))
            rel = os.path.relpath(rp, os.path.join(ROOT, 'progress', img))
            cpp = os.path.join(SRC, os.path.splitext(rel)[0] + '.cpp')
            if not os.path.exists(cpp):
                continue
            lines = open(cpp, encoding='latin1').read().splitlines()
            # the annotation's line in the source as it is now (the report's line can be stale)
            at = {}
            for i, l in enumerate(lines):
                m = re.search(r'// (?:FUNCTION|STUB): \w+ 0x([0-9a-fA-F]+)', l)
                if m:
                    at.setdefault(m.group(1).lower(), i + 1)
            for f in rep['functions']:
                total += 1
                sym = f.get('symbol') or ''
                nm = member(sym)
                ln = at.get(f['address'].lower(), f['line'])
                win = ' '.join(lines[ln:ln + 12])
                if nm == '$E':
                    nm = 'initializer' if 'initializer' in win else ('atexit' if 'atexit' in win else '$E?')
                if nm is None or nm not in win:
                    bad += 1
                    print('%s %s:%d %s %s %s: "%s" not below the annotation' % (
                        img, os.path.basename(cpp), ln, f['address'], f['status'], sym[:70], nm))
    print('%d of %d binding(s) suspect' % (bad, total))


if __name__ == '__main__':
    main(sys.argv[1:])
