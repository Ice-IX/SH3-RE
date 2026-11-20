"""ICF experiment harness for Kernel.dll lib mode.

Model input = the real link's sort-0 array (kernel_icfdump.py), d3dx9.lib nodes with real contents, game
(CIL) nodes grouped by our map address (same address + same key = identical), others opaque.
variant(edit) -> survivors; score against the original's survivors (WANT) and the base model's own
groups (score() reports groups whose survivor changed).

Usage: python re/tools/kernel_icfexp.py DUMP.json BUILDDIR
  DUMP.json: kernel_icfdump.py output; BUILDDIR: the Kernel relink with link.log and Kernel.map.
  Prints the base score and the fixed what-ifs (no fillers, cServer-like nodes before atonexit).
Also imported as a library (kernel_icffit.py uses Model).
"""
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kernel_icfmodel as kmodel, linkicf

HERE = os.path.dirname(os.path.abspath(__file__))
WANT = {   # group (identified by a member name) -> the original's survivor
    '?c_D3DXVec4Normalize@@YGPAUD3DXVECTOR4@@PAU1@PBU1@@Z': '?c_D3DXQuaternionNormalize@@YGPAUD3DXQUATERNION@@PAU1@PBU1@@Z',
    '??1CTokenize@D3DXShader@@QAE@XZ': '?Print@CNodeValue@D3DXShader@@UAEXXZ',
    '??0CLockVolume@D3DXTex@@QAE@XZ': '??0CTAlloc@D3DXShader@@QAE@XZ',
    '??_GCCodec_A8R3G3B2@D3DXTex@@UAEPAXI@Z': '??_GCCodec@D3DXTex@@UAEPAXI@Z',
    '?sse_D3DXPlaneNormalize@@YGPAUD3DXPLANE@@PAU1@PBU1@@Z': '?sse2_D3DXPlaneNormalize@@YGPAUD3DXPLANE@@PAU1@PBU1@@Z',
    '?sse_D3DXMatrixMultiplyTranspose@@YGPAUD3DXMATRIX@@PAU1@PBU1@1@Z': '?sse2_D3DXMatrixMultiplyTranspose@@YGPAUD3DXMATRIX@@PAU1@PBU1@1@Z',
    '?sse2_D3DXMatrixDeterminant@@YGMPBUD3DXMATRIX@@@Z': '?sse_D3DXMatrixDeterminant@@YGMPBUD3DXMATRIX@@@Z',
}


class Model:
    """linkicf model input built from a real-link dump; base = fold map of the unedited input."""

    def __init__(self, dump, builddir, mapname='Kernel.map'):
        S = json.load(open(dump))
        rem = kmodel.removed_from_log(os.path.join(builddir, 'link.log'))
        self.secs, self.aux, self.info = kmodel.build(S, rem)
        addr = {}
        for line in open(os.path.join(builddir, mapname)):
            m = re.match(r'\s*0001:([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8})', line)
            if m:
                addr.setdefault(m.group(2), int(m.group(3), 16))
        # CIL nodes: identical when same map address and key
        for s in self.secs:
            i = self.info[s['name']]
            if i['mod'].strip() == 'CIL module' and i['name'] in addr and not s.get('removed'):
                tag = addr[i['name']]
                s['data'] = (tag.to_bytes(4, 'little') * (i['size'] // 4 + 1))[:i['size']]
                s['relocs'] = [(4 * j, 6, '<cil%x_%d>' % (tag, j)) for j in range(i['nrel'])]
        self.byname = {}
        for s in self.secs:
            self.byname.setdefault(self.info[s['name']]['name'], s['name'])
        self.base = self.run(self.secs)
        self.base_groups = self.groups(self.base, self.secs)

    def run(self, secs):
        return linkicf.fold(secs, aux=self.aux)

    def groups(self, fold, secs):
        """{frozenset(members): survivor} of the live fold groups with more than one member."""
        g = {}
        for s in secs:
            if s.get('removed') or s['name'] not in fold:
                continue
            g.setdefault(fold[s['name']], []).append(s['name'])
        return {frozenset(v): k for k, v in g.items() if len(v) > 1}

    def score(self, fold, secs):
        """(wanted groups right, list of wanted wrong, other groups changed)"""
        right, wrong, changed = 0, [], []
        for mem, rep in self.base_groups.items():
            some = next(iter(mem))
            sv = fold.get(some)
            want = None
            for k, v in WANT.items():
                if self.byname[k] in mem:
                    want = self.byname[v]
            if want:
                if sv == want:
                    right += 1
                else:
                    wrong.append(self.info[sv]['name'][:40])
            elif sv != rep:
                changed.append((self.info[rep]['name'][:40], self.info[rep]['mod'][-14:], self.info[sv]['name'][:40]))
        return right, wrong, changed

    def node(self, nid, size, nrel, bucket='.text', removed=True):
        """A synthetic COMDAT node with the given key (size, relocation count)."""
        return {'name': nid, 'data': (b'\x5a' + nid.encode() * (size // max(1, len(nid)) + 2))[:size],
                'relocs': [(4 * j, 6, '<%s_%d>' % (nid, j)) for j in range(nrel)], 'bucket': bucket,
                'removed': removed}

    def index_of_mod(self, mod_sub):
        for k, s in enumerate(self.secs):
            if mod_sub in self.info[s['name']]['mod']:
                return k
        raise KeyError(mod_sub)


def fmt(sc):
    r, w, c = sc
    return 'want %d/7 wrong=%s changed=%d %s' % (r, w, len(c), c[:6])


if __name__ == '__main__':
    M = Model(sys.argv[1], sys.argv[2])
    print('groups', len(M.base_groups))
    print('base     ', fmt(M.score(M.base, M.secs)))
    fill = [s for s in M.secs if 'K.fillers' in M.info[s['name']]['mod']]
    nofill = [s for s in M.secs if s not in fill]
    print('no fillers', fmt(M.score(M.run(nofill), nofill)))
    cs_keys = [(2, 38), (5, 170), (6, 315), (0, 17), (1, 45), (3, 45), (14, 616), (7, 272), (2, 97)]
    at = M.index_of_mod('atonexit')
    cs = [dict(M.node('cs%d' % k, sz, nr), removed=False) for k, (nr, sz) in enumerate(cs_keys)]
    v = M.secs[:at] + cs + M.secs[at:]
    print('+cServer ', fmt(M.score(M.run(v), v)))
    v2 = [s for s in v if s not in fill]
    print('+cServer -fillers', fmt(M.score(M.run(v2), v2)))
