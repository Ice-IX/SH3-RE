r"""tools/c2corpus.py: the c2 decision corpus (re/progress/c2_corpus.md).

* the parsers of the three tracer formats (c2il with its RegForTemp lines, c2col, c2frame) on inline samples;
* record building (colourer nodes get their defining instruction's shape; loads are split into tree temp / optimizer
  temp / named variable);
* query predicates and the `like` grouping on synthetic records;
* when the generated corpus exists: every record is well formed and the MATCH coverage is not trivially small.

No compiler run (the build itself needs cl.exe / c2.dll 13.10.3077 under the debugger and takes over an hour).

Run: python -m pytest re/tests/test_c2corpus.py
Reads the generated corpus (c2corpus.OUT, re/progress/c2_corpus.jsonl.gz) when it exists; writes nothing.
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import c2corpus  # noqa: E402

IL = r"""exit 0
---- function start (cursor reset) ?F@@YAXXZ
   B2  001  eax                            <- k2
   B13 001  v323=t359*                     <- ebx
t359   op 001 pref ebx    cursor eax->ecx busy ecx,esi,ebx,ebp intf ecx,esi,ebx,ebp => eax  rot
   B13 012  t321*                          <- k3
t321   op 012 pref -      cursor edx->eax busy ebx,ebp         intf ebx,ebp         => edx  rot
   B14 001  v40=esi                        <- [v32=ecx+10]
   B14 001  v41=edi                        <- [v32=ecx+14]
   B14 001  t50                            <- [v40=esi+8]
t50    op 001 pref eax    cursor eax->eax busy ecx             intf ecx             => eax  pref
---- function start (cursor reset) ?G@@YAXXZ
   B2  001  t70                            <- [4a0]
t70    op 001 pref -      cursor eax->edx busy eax             intf eax             => ecx  rot
"""
COL = r"""exit 0
==== ?F@@YAXXZ
  NEW  n1 #0 kind 13
  NEW  n2 #40 kind 3
  NEW  n3 #41 kind 4
  NEW  n4 #40 kind 3   SPLIT of n2
  POP  n2(#40 k3)         prio  132 benefit   44 tie   8 refs 22
  PICK n2(#40 k3)         avail ecx,ebx,ebp,esi,edi         pref [esi x1] cost eax:0 ecx:0 edx:0 esi:-1 edi:0 ebx:0 ebp:0  => esi
  POP  n3(#41 k4)         prio   35 benefit   10 tie  26 refs 5
  PICK n3(#41 k4)         avail ebx,ebp,edi                 pref [] cost eax:0 ecx:0 edx:0 esi:0 edi:0 ebx:0 ebp:0  => edi
  POP  n4(#40 k3)         prio    0 benefit    0 tie  27 refs 1
       -> skip (benefit <= 0)
==== ?G@@YAXXZ
"""
FRAME = r"""==== ?F@@YAXXZ
  cand  _c                       k4  size 1    weight 3
  cand  _y                       k4  size 4    weight 3
  cand  _color                   k5  size 4    weight 1
  cand  _buf                     k4  size 256  weight 2
  group _c                       (groups so far 0)
  group _y                       (groups so far 1)
  group _buf                     (groups so far 2)
  sort [0, 2] ebp-frame 0  (key = weight*1000/size, descending)
  final _c                       k4  off -261
  final _y                       k4  off -260
  final _color                   k5  off 0
  final _buf                     k4  off -256
"""


class Parsers(unittest.TestCase):
    def test_shape(self):
        s = c2corpus.shape
        self.assertEqual([s('eax'), s('v32=esi*'), s('t99'), s('$10'), s('k2'), s('[v32=ecx+10]'), s('[esi+8]'), s('[4a0]'),
                          s('[t5+v6=eax]')],
                         ['reg', 'var', 'tmp', 'imm', 'k2', 'mem[var]', 'mem[reg]', 'mem[abs]', 'mem[tmp]'])
        self.assertEqual(c2corpus.split_ops('v1=eax,[v2=ecx+t3,4],$0'), ['v1=eax', '[v2=ecx+t3,4]', '$0'])

    def test_il(self):
        il = c2corpus.parse_il(IL)
        f = il['?F@@YAXXZ']
        self.assertEqual(f['nins'], 6)
        self.assertEqual([(r['t'], r['op'], r['src'], r['dst'], r['how'], r['got'], r['skip'], r['hit']) for r in f['rft']],
                         [(359, '001', 'reg', 'var', 'rot', 'eax', 0, 0), (321, '012', 'k3', 'tmp', 'rot', 'edx', 0, 0),
                          (50, '001', 'mem[var]', 'tmp', 'pref', 'eax', 0, 1)])
        self.assertEqual(f['defs']['40'], ('001', 'mem[var]'))
        self.assertEqual(f['loads'][0], 1)                    # t50
        self.assertEqual(f['loadvars'], ['40', '41'])
        g = il['?G@@YAXXZ']['rft'][0]
        self.assertEqual((g['src'], g['skip'], g['nbusy']), ('mem[abs]', 1, 1))

    def test_col(self):
        n = c2corpus.parse_col(COL)['?F@@YAXXZ']
        self.assertEqual([(x['s'], x['kind'], x['why'], x['got'], x['split']) for x in n],
                         [(0, 13, '-', '-', 0), (40, 3, 'pref', 'esi', 0), (41, 4, 'first', 'edi', 0), (40, 3, 'skip', '-', 1)])
        self.assertEqual((n[1]['navail'], n[1]['npref'], n[1]['hit'], n[1]['prio'], n[1]['refs']), (5, 1, 1, 132, 22))

    def test_region_pass(self):
        col = COL + """==== ?H@@YAXXZ
  NEW  n1 #16 kind 4
  NEW  n2 #16 kind 4  RGN
  RGN  region pass (uncoloured webs are re-split over the blocks where they are live)
  RGN    def  #16 at B25 op 063: new web
  RGN    use  #16 at B40 op 001: last use read from memory (no reload)
  RGN    use  #16 at B41 op 02d: no live web -> new web (reload here)
"""
        n = c2corpus.parse_col(col)['?H@@YAXXZ']
        self.assertEqual([(x['n'], x['split'], x['why']) for x in n],
                         [(1, 0, '-'), (2, 1, '-'), (-1, 1, 'newdef'), (-1, 1, 'memuse'), (-1, 1, 'reload')])
        syms = {'?H@@YAXXZ': ('00401200', 'MATCH', 300)}
        r = c2corpus.records(r'x\game\A.cpp', syms, '', col, '')[0]
        self.assertEqual([(x['kind'], x['defop']) for x in r['col'][2:]], [(4, '063'), (4, '001'), (4, '02d')])
        f = c2corpus.fn_row(r)
        self.assertEqual((f['nsplit'], f['nreload'], f['nmemuse']), (1, 1, 1))

    def test_frame(self):
        f = c2corpus.parse_frame(FRAME)['?F@@YAXXZ']
        self.assertEqual(f, dict(fcands=4, fgroups=3, fjoin=0, fsort=1, frame=261))

    def test_records(self):
        syms = {'?F@@YAXXZ': ('00401000', 'MATCH', 120), '?G@@YAXXZ': ('00401100', 'DIFF', 40)}
        recs = {r['sym']: r for r in c2corpus.records(r'x\game\A.cpp', syms, IL, COL, FRAME)}
        f = recs['?F@@YAXXZ']
        self.assertEqual((f['tu'], f['dir'], f['status'], f['loads']), ('A.cpp', 'game', 'MATCH', [1, 1, 1]))
        self.assertEqual([(x['defop'], x['defsrc']) for x in f['col'][1:3]], [('001', 'mem[var]'), ('001', 'mem[var]')])
        self.assertEqual(recs['?G@@YAXXZ']['status'], 'DIFF')


class Query(unittest.TestCase):
    def setUp(self):
        syms = {'?F@@YAXXZ': ('00401000', 'MATCH', 120), '?G@@YAXXZ': ('00401100', 'DIFF', 40)}
        self.recs = c2corpus.records(r'x\game\A.cpp', syms, IL, COL, FRAME)

    def q(self, *a):
        out = []
        r = c2corpus.query(list(a), self.recs, out.append)
        return r, out

    def test_rft(self):
        self.assertEqual(self.q('rft', 'how=rot')[0], (2, 1))
        self.assertEqual(self.q('rft', 'how=rot', '--status', 'any')[0], (3, 2))
        self.assertEqual(self.q('rft', 'op=001', 'src=mem[var]|mem[abs]', '--status', 'any')[0], (2, 2))
        self.assertEqual(self.q('rft', 'how!=rot')[0], (1, 1))
        self.assertEqual(self.q('rft', 'sym=G@@', '--status', 'DIFF')[0], (1, 1))

    def test_col_fn(self):
        self.assertEqual(self.q('col', 'kind=3', 'why=pref')[0], (1, 1))
        self.assertEqual(self.q('col', 'split=1')[0], (1, 1))
        self.assertEqual(self.q('fn', 'fsort=1', 'frame>256')[0], (1, 1))
        self.assertEqual(self.q('fn', 'frame>300')[0], (0, 0))
        (_, _), out = self.q('rft', '--count', 'how,got', '--status', 'any')
        self.assertIn('how=rot  got=eax', out[0] + out[1] + out[2])

    def test_like(self):
        out = []
        g = c2corpus.like(['A.cpp', '401100', 't70'], self.recs, out.append)      # 001 mem[abs] tmp: no MATCH twin
        self.assertEqual(len(g), 0)
        g = c2corpus.like(['A.cpp', '401000', '#41'], self.recs, out.append)
        self.assertEqual(list(g), [('first', 'edi')])


class Generated(unittest.TestCase):
    @unittest.skipUnless(os.path.exists(c2corpus.OUT), 'corpus not generated')
    def test_corpus(self):
        recs = c2corpus.load()
        self.assertGreater(len(recs), 1000)
        m = [r for r in recs if r['status'] == 'MATCH']
        self.assertGreater(len(m), 0.5 * len(recs))
        for r in recs[:200]:
            for x in r['rft']:
                self.assertIn(x['how'], ('rot', 'pref', 'other', 'data'))
            for x in r['col']:
                self.assertIn(x['why'], ('pref', 'cost', 'first', 'skip', 'noreg', '-', 'reload', 'memuse', 'newdef'))
        self.assertTrue(os.path.exists(c2corpus.MD))


if __name__ == '__main__':
    unittest.main()
