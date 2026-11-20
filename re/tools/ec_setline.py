"""Replace the (single) line of a file that starts with PREFIX by TEXT (experiment aid).

Usage: ec_setline.py <file> <prefix> <text>
"""
import sys


def main(argv):
    path, prefix, text = argv
    lines = open(path).read().split('\n')
    hits = [i for i, l in enumerate(lines) if l.startswith(prefix)]
    if len(hits) != 1:
        raise SystemExit('%d lines start with %r' % (len(hits), prefix))
    lines[hits[0]] = text
    open(path, 'w').write('\n'.join(lines))


if __name__ == '__main__':
    main(sys.argv[1:])
