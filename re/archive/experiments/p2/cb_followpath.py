"""CFollowPath::Initialize (CameraBehavior 0x10005880) on a hand-made CFollowPath (this = 0x20000000):
m_pTarget (+0x90) set / NULL, m_szTarget (+0x64) empty / 'WP1', the target found / not found (FindSubObjectByID
-> hand-made fp 0x20001000 or NULL), EngAlloc NULL, GetFirstBezierWP NULL; the IsKindOf(9) walk (target NULL,
a two-object parent chain answering false, m_pRoot set / NULL); the CCameraTarget vftable named on both sides.
Every hand-made object has the p2lib vftable (real callee pops; no call lands on address 0, the harness
artefact of generated NULL vftables)."""
import re, struct, sys
from p2lib import run_set, DLLS, VT, vt_args, slot_target
# CCameraTarget's vftable: unnamed in the original (0x1000da48, the vftable stored by its inlined ctor), ours by map
CT_VT = re.search(r'\s\?\?_7CCameraTarget@@6B@\s+([0-9a-f]{8})',
                  open(DLLS['camerabehavior'].replace('.act', '.map'), encoding='latin1').read()).group(1)
THIS, FP, TGT, OBJ, OBJ2 = 0x20000000, 0x20001000, 0x20003000, 0x20005000, 0x20006000


def obj_bytes(extra=()):
    b = bytearray(0xa4)
    struct.pack_into('<I', b, 0, VT)
    for off, v in extra:
        struct.pack_into('<I', b, off, v)
    return b


variants = []
FSO = 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
for has_target in (1, 0):
    for name in (b'WP1', b''):
        for found in (FP, 0):
            for alloc0 in (0, 1):
                for wp0 in (0, 1):
                    this = obj_bytes([(0x2c, OBJ), (0x88, 0x20007000), (0x90, TGT if has_target else 0)])
                    this[0x64:0x64 + len(name) + 1] = name + b'\0'
                    v = ['--mem', '%08x=%s' % (THIS, this.hex()), '--mem', '%08x=%s' % (FP, obj_bytes([(0x2c, 0x20009000)]).hex()),
                         '--mem', '%08x=%s' % (OBJ, obj_bytes([(0x2c, 0)]).hex()),
                         '--mem', '%08x=%s' % (TGT, obj_bytes().hex()), '--ret-of', '%s=%d' % (FSO, found),
                         '--ret-of', 'indirect:0x%08x=1' % slot_target(2)]
                    if alloc0:
                        v += ['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0']
                    if wp0:
                        v += ['--ret-of', '?GetFirstBezierWP@CFollowPath@@QAEPAVIBezierWP@@XZ=0']
                    variants.append(v)
for tgt in (0, OBJ):
    for root in (0x20007000, 0):
        this = obj_bytes([(0x2c, tgt), (0x88, root), (0x90, 0)])
        this[0x64:0x68] = b'WP1\0'
        variants.append(['--mem', '%08x=%s' % (THIS, this.hex()), '--mem', '%08x=%s' % (OBJ, obj_bytes([(0x2c, OBJ2)]).hex()),
                         '--mem', '%08x=%s' % (OBJ2, obj_bytes([(0x2c, 0)]).hex()),
                         '--ret-of', 'indirect:0x%08x=0' % slot_target(2), '--ret-of', '%s=%d' % (FSO, FP),
                         '--mem', '%08x=%s' % (FP, obj_bytes([(0x2c, 0x20009000)]).hex())])
run_set('camerabehavior', sys.argv[1], '10005880', variants, cases=3, fpcws=('0x037f', '0x027f', '0x007f'),
        common=['--reg', 'ecx=0x%08x' % THIS, '--pair-statics', '--name', '??_7CCameraTarget@@6B@=1000da48,%s' % CT_VT]
        + vt_args())
