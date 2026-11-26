r"""f_cases6.py [cases6 args] FUNC...: eosB fork F's runs added to P6's evidence (EOS1_eosB.md, audit 4): P6's own
p6col/cases6.py (imported, unchanged) with extra input generators registered under the same function address
(the package's generator is replaced by eosB's for that address in this process only).  Run it like cases6.py
(--cov LOG, --fpcw both ...), or with the generic recorder (PYTHONPATH=eosB/site, EOSB_COV_LOG) for functions
whose first bytes are equal on both sides."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
P6 = os.path.join(HERE, '..', 'p6col')
sys.path.insert(0, P6)
import cases6 as C  # noqa: E402
from h6 import F  # noqa: E402

_orig = dict(C.CASES)
# Kernel VectorInverseTransform(out, xform, in) as code copying in to out (the identity transform): the stub
# returned nothing, so the object-local point was undefined and the grid lookup always empty
VIT = 'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z'
VIT_COPY = '8B4424048B4C240C8B1189108B51048950048B510889500' '8C3'


def isbb(cell):
    """IntersectSphereWithBB as code: true, the box point (x, 0, z) in grid cell 0 / 5 / 10 (P6's grid() runs) or
    14 (empty); P6's ISBB always gave (0.5, 0, 4), an empty cell"""
    import struct
    x, z = {'c0': (-6.0, -6.0), 'c5': (-2.0, -2.0), 'c10': (2.0, 2.0), 'c14': (0.5, 4.0)}[cell]
    h = lambda v: struct.pack('<f', v).hex()
    return '8B442410' 'C700' + h(x) + 'C74004' + h(0.0) + 'C74008' + h(z) + 'B001' 'C3'


def extra(addr):
    def deco(fn):
        C.CASES[addr] = fn
        return fn
    return deco


@extra('10013b00')
def scollide_in():
    """CStaticObject::Collide with the sphere INSIDE the grid (P6's generated pos / radius pointers fell outside
    it, so the cell range was always empty): the candidate gather loop, the 0x30 cap, the empty-run test and the
    per-candidate hit loop."""
    nm = C.names_of('10013b00', ['s_pCandidates'])
    for o in C.product(pos=((0.0, 0.0, 0.0), (-6.0, 1.0, -6.0)), rad=(0.5, 12.0),
                       bb=(0, 'c0', 'c5', 'c10', 'c14'), hit=(0, 1)):
        m = C.Mem()
        g, objs = C.grid(m)
        this = m.obj({0x2c: m.obj({}), 0x4c: g})
        p = m.obj({0: F(o['pos'][0]), 4: F(o['pos'][1]), 8: F(o['pos'][2])})
        r = m.obj({0: F(o['rad']), 4: F(o['rad']), 8: F(o['rad'])})
        code = {'imp:utils.dll!?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z': isbb(o['bb']) if o['bb'] else 'B000C3',
                VIT: VIT_COPY}
        ret = {'?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z': m.obj({}) if o['hit'] else 0}
        yield ('in %s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d' % (p, r), names=nm, code=code, ret_of=ret,
                                 follow=C.FOLLOW_GRID))


VIR = 'imp:kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z'


@extra('10013cd0')
def scollide2_in():
    """CStaticObject::Collide2 with the ray in the grid's own space (VectorInverseTransform / -Rotate as copying
    code; P6's stubs left the local ray undefined, so the cell march never ran): origins inside the grid,
    directions along / across the cells, the start inside the box or entering it (RayBoxExit), RayHit hitting
    or not."""
    for o in C.product(org=((-7.0, 0.0, -7.0), (-1.0, 0.5, 3.0)), dir=((1.0, 0.0, 0.0), (0.0, 0.0, 1.0),
                       (0.7071, 0.0, 0.7071), (-0.6, 0.0, -0.8)), length=(3.0, 30.0), inbox=(0, 1), hit=(0, 1)):
        m = C.Mem()
        g, objs = C.grid(m)
        this = m.obj({0x2c: m.obj({}), 0x4c: g})
        ray = m.obj({4: F(o['org'][0]), 8: F(o['org'][1]), 0xc: F(o['org'][2]),
                     0x10: F(o['dir'][0]), 0x14: F(o['dir'][1]), 0x18: F(o['dir'][2]), 0x20: F(o['length'])})
        ret = {'?PointInBox@@YA_NPAM0@Z': o['inbox'], '?RayBoxExit@@YAMPAM00M0@Z': 0,
               '?RayHit@@YAHPAUsObject@@IPAPAUCZoneState@@PAM@Z': o['hit']}
        code = {VIT: VIT_COPY, VIR: VIT_COPY}
        yield ('in %s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % ray, ret_of=ret, code=code,
                                 follow=C.FOLLOW_GRID))


if __name__ == '__main__':
    C.main(sys.argv[1:])
