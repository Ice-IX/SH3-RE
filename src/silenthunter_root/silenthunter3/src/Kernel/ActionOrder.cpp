// ActionOrder.cpp - sTransform3DController::Action's two ComposeTransform calls with 1.4b's
// summation order (docs/dll-rebuild/K1.md section 3 and KERNEL_ASSESSMENT.md section 9).
//
// 1.4b's Action inlines ComposeTransform(target, pivot, tr) and ComposeTransform(target, target,
// post) (KernelImpl.h) and sums rows y / z of the two translations in a fixed association (the
// compiler may reorder the operands of `+` chains whatever the source order is).  At 53-bit
// x87 precision every order agrees; at D3D's 24-bit precision (the game's mode) about 20 % of the
// transforms differ by 1 ulp in a translation component.  This object does the same work as the two
// inlines, statement for statement: translation of the first call (stores t[2], t[0], t[1]),
// MatrixProduct(target.m, pivot.m, tr.m), translation of the second call from the stored target.t,
// MatrixProduct(target.m, target.m, post.m).  The volatile doubles keep 1.4b's summation order
// (behaviour on any compiler); they hold the partial sums of float operands exactly, so no value changes.
//
// Transform3D layout: float m[3][3], float t[3], bool flag.

void MatrixProduct(float (&r)[3][3], float (&a)[3][3], float (&b)[3][3]);   // Math.cpp, exported

#define M(p, i, j) ((p)[3 * (i) + (j)])
#define T(p, i) ((p)[9 + (i)])
#define MAT(p) (*(float (*)[3][3])(p))
// ((a0 * b0 + a1 * b1) + a2 * b2) + t, rounded to float at the end, as 1.4b's x87 code
#define DOT(a0, b0, a1, b1, a2, b2, t) \
    (s = (double)(a0) * (b0) + (double)(a1) * (b1), u = s + (double)(a2) * (b2), (float)(u + (t)))

extern "C" void ActionComposeOriginal(float *target, float *pivot, float *tr, float *post)
{
    volatile double s, u;
    // ComposeTransform(target, pivot, tr)
    float x = DOT(M(tr, 0, 1), T(pivot, 1), M(tr, 0, 2), T(pivot, 2), M(tr, 0, 0), T(pivot, 0), T(tr, 0));
    float y = DOT(M(tr, 1, 0), T(pivot, 0), M(tr, 1, 1), T(pivot, 1), M(tr, 1, 2), T(pivot, 2), T(tr, 1));
    T(target, 2) = DOT(M(tr, 2, 0), T(pivot, 0), M(tr, 2, 1), T(pivot, 1), M(tr, 2, 2), T(pivot, 2), T(tr, 2));
    T(target, 0) = x;
    T(target, 1) = y;
    MatrixProduct(MAT(target), MAT(pivot), MAT(tr));
    // ComposeTransform(target, target, post)
    float z = T(target, 2);
    x = T(target, 0);
    y = T(target, 1);
    float x2 = DOT(M(post, 0, 2), z, M(post, 0, 1), y, M(post, 0, 0), x, T(post, 0));
    float y2 = DOT(M(post, 1, 2), z, M(post, 1, 0), x, M(post, 1, 1), y, T(post, 1));
    T(target, 2) = DOT(M(post, 2, 2), z, M(post, 2, 0), x, M(post, 2, 1), y, T(post, 2));
    T(target, 0) = x2;
    T(target, 1) = y2;
    MatrixProduct(MAT(target), MAT(target), MAT(post));
}
