"""ICF what-if for the Particles.act relink: mt_icf.py (linkicf model) with Particles' objects and
the survivors the original keeps (docs/particles.md, docs/link710-icf.md).

Usage: pt_icf.py [--drop ...] [--add POS:SIZE:NREL ...] [--search] [--refresh]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mt_icf  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('particles', 'PT_ICF_BUILD')   # a fresh private relink unless $PT_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\particles)
OBJS = ['FastParticleGenerator.obj', 'ParticleGenerator.obj', 'Placeholder.obj']
# fold group member -> the member whose copy Particles.act keeps (by address)
WANT = {
    '?GetClassID@FastParticleGeneratorClass@@UAEIXZ': '?GetClassID@FastParticleGeneratorClass@@UAEIXZ',  # 0x10002000
    '?GetClassID@FastParticleGenerator@@UAEIXZ': '?GetClassID@FastParticleGeneratorClass@@UAEIXZ',
    '?GetClassID@ParticleGeneratorClass@@UAEIXZ': '?GetClassID@ParticleGenerator@@UAEIXZ',              # 0x10006880
    '?GetClassID@ParticleGenerator@@UAEIXZ': '?GetClassID@ParticleGenerator@@UAEIXZ',
    '?Reset@FastParticleGenerator@@UAEXXZ': '?Reset@ParticleGenerator@@UAEXXZ',                        # 0x10006ac0
    '?Reset@ParticleGenerator@@UAEXXZ': '?Reset@ParticleGenerator@@UAEXXZ',
    '??_GFastParticleGeneratorClass@@UAEPAXI@Z': '??_GFastParticleGeneratorClass@@UAEPAXI@Z',          # 0x100036e0
    '??_GParticleGeneratorClass@@UAEPAXI@Z': '??_GFastParticleGeneratorClass@@UAEPAXI@Z',
}


def main(argv):
    mt_icf.BUILD, mt_icf.OBJS, mt_icf.WANT = BUILD, OBJS, WANT
    mt_icf.CACHE = os.path.join(HERE, 'pt_icf_crt.json')
    mt_icf.main(argv)


if __name__ == '__main__':
    main(sys.argv[1:])
