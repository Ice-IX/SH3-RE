// Placeholder1.cpp - stands for the second code-less C++ object of the original link (the Rich
// header counts 12 objects of cl 13.10.3077 C++: the seven TUs, three CRT objects, StdAfx.obj and one
// that left no code after /OPT:REF).
//
// Its dead function supplies the two phantom imports of the original (Rich Import0 225 against the
// 223 imports the image keeps; the utils.md phantom model).  The DLL is attested indirectly: two
// Kernel.dll phantoms keep every import run's FirstThunk and give the best IAT order of the
// candidates tried (Utils.dll exact, Kernel.dll one slot closer, MSVCR71.dll/StateMachine.dll
// unchanged); MSVCR71.dll, KERNEL32.dll or StateMachine.dll phantoms make the IAT order worse.
// Which Kernel functions they were is not attested (docs/statemachinectl.md).
#include "../Kernel/Kernel.h"

// FITTED (not recovered source): MatrixTranspose/VectorialProduct are chosen to fit Rich Import0
// and the IAT order; the original's two phantom Kernel functions are unknown
// (docs/statemachinectl.md, "Fitted, not recovered").
void SmcUnusedTransform(float (&m)[3][3], float (&v)[3])
{
    MatrixTranspose(m);
    VectorialProduct(v, v, v);
}
