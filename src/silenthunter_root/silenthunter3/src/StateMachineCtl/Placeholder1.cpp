// Placeholder1.cpp - stands for the second code-less C++ object of the original link (the Rich
// header counts 12 objects of cl 13.10.3077 C++: the seven TUs, three CRT objects, StdAfx.obj and one
// that left no code after /OPT:REF).
//
// Its dead function supplies the two unused Kernel.dll imports of the original (Rich Import0 225
// against the 223 imports the image keeps).  Which Kernel functions they were is not attested
// (docs/statemachinectl.md).
#include "../Kernel/Kernel.h"

// Not recovered source: MatrixTranspose/VectorialProduct stand for the two unknown Kernel imports.
void SmcUnusedTransform(float (&m)[3][3], float (&v)[3])
{
    MatrixTranspose(m);
    VectorialProduct(v, v, v);
}
