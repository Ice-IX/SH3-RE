"""ICF what-if for the anim.act / Particles.act relinks: mt_icf.py with this target's objects and
wanted survivors (docs/link710-icf.md).  Same options as mt_icf.py after the target name.

Usage: an_icf.py anim|particles [--drop ...] [--add POS:SIZE:NREL ...] [--search] [--refresh]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mt_icf  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TARGETS = {
    'anim': (r'E:\SH3\build\relink\anim', ['Anim.obj', 'ExtAnim.obj', 'Placeholder.obj'], {
        # fold group member -> the member whose copy anim.act keeps (by address)
        '?GetClassID@AnimationControl@@UAEIXZ': '?GetClassID@AnimationControlClass@@UAEIXZ',          # 0x10001000
        '?GetClassID@AnimationControlClass@@UAEIXZ': '?GetClassID@AnimationControlClass@@UAEIXZ',
        '?GetClassID@AnimationObjectClass@@UAEIXZ': '?GetClassID@AnimationObject@@UAEIXZ',            # 0x10001020
        '?GetClassID@AnimationObject@@UAEIXZ': '?GetClassID@AnimationObject@@UAEIXZ',
        '??_GAnimationObjectClass@@UAEPAXI@Z': '??_GAnimationObjectClass@@UAEPAXI@Z',                # 0x10001620
        '??_GAnimationControlClass@@UAEPAXI@Z': '??_GAnimationObjectClass@@UAEPAXI@Z',
        '??_GExtAnimLink@@UAEPAXI@Z': '??_GAnimNode@@UAEPAXI@Z',                                    # 0x10001d70
        '?GetClassID@ExtAnimCtlClass@@UAEIXZ': '?GetClassID@ExtAnimCtl@@UAEIXZ',                    # 0x10001f70
        '?GetClassID@ExtAnimCtl@@UAEIXZ': '?GetClassID@ExtAnimCtl@@UAEIXZ',
        '?GetClassID@MngExtAnim@@UAEIXZ': '?GetClassID@MngExtAnimClass@@UAEIXZ',                    # 0x100023f0
        '?GetMin@ExtAnimCtl@@UAEMXZ': '?GetMin@MngExtAnim@@UAEMXZ',                                 # 0x10002480
        '?GetMax@ExtAnimCtl@@UAEMXZ': '?GetMax@MngExtAnim@@UAEMXZ',                                 # 0x10002490
        '?SetInput@ExtAnimCtl@@UAEXPAM@Z': '?SetInput@MngExtAnim@@UAEXPAM@Z',                       # 0x10002780
        '?GetValue@ExtAnimCtl@@UAEMXZ': '?GetValue@MngExtAnim@@UAEMXZ',                             # 0x10002880
        '??_GExtAnimCtlClass@@UAEPAXI@Z': '??_GMngExtAnimClass@@UAEPAXI@Z',                         # 0x10002a30
        '??_GMngExtAnimClass@@UAEPAXI@Z': '??_GMngExtAnimClass@@UAEPAXI@Z',
    }),
    'particles': (r'E:\SH3\build\relink\particles', ['FastParticleGenerator.obj', 'ParticleGenerator.obj',
                                                     'Placeholder.obj'], {}),
}


def main(argv):
    t = argv[0] if argv and not argv[0].startswith('-') else 'anim'
    rest = argv[1:] if argv and not argv[0].startswith('-') else argv
    mt_icf.BUILD, mt_icf.OBJS, mt_icf.WANT = TARGETS[t]
    mt_icf.CACHE = os.path.join(HERE, 'an_icf_crt_%s.json' % t)
    mt_icf.main(rest)


if __name__ == '__main__':
    main(sys.argv[1:])
