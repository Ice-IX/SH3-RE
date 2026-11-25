r"""fncmp_dll.py A_DLL B_DLL [--show N]: re/experiments/kmsaa/fncmp.py (every function of two of OUR builds compared
instruction by instruction, relocations by name) for any image: A_DLL / B_DLL are build outputs with their .map
next to them (P4b: EnvSim before / after a source change, KERNEL_ASSESSMENT.md section 11)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'kmsaa'))
import fncmp as F  # noqa: E402
import pefile  # noqa: E402


_Base = F.Img


class Img(_Base):
    def __init__(self, dll):
        d, f = os.path.split(dll)
        stem = os.path.splitext(f)[0]
        real_join = os.path.join

        def join(a, b, *rest):
            if b == 'Kernel.dll':
                b = f
            elif b == 'Kernel.map':
                b = stem + '.map'
            return real_join(a, b, *rest)
        os.path.join = join
        try:
            _Base.__init__(self, d)
        finally:
            os.path.join = real_join


F.Img = Img

if __name__ == '__main__':
    sys.exit(F.main(sys.argv[1:]))
