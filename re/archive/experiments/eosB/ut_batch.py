r"""ut_batch.py OUT IMAGE LOGS ADDR,ADDR,... [--show]: untaken.py over many records of one image with the edge logs
loaded once (fork E, EOS1_eosB.md audit 4).  Output: untaken.py's per-site lines for each record in turn."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cov  # noqa: E402
import untaken  # noqa: E402


def main(argv):
    out, image, logs, addrs = argv[0], argv[1], argv[2], argv[3].split(',')
    rest = argv[4:]
    edges = cov.load_edges(logs, image)
    real = cov.load_edges
    cov.load_edges = lambda spec, img: edges
    try:
        for a in addrs:
            print('######## %s' % a, flush=True)
            try:
                untaken.main([out, image, a, logs] + rest)
            except Exception as e:     # one record's failure must not stop the batch
                print('ERROR %s: %r' % (a, e))
            sys.stdout.flush()
    finally:
        cov.load_edges = real


if __name__ == '__main__':
    main(sys.argv[1:])
