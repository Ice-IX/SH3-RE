// Placeholder.cpp - stands for the extra C++ object of the original link (the Rich header
// counts 3 objects of cl 13.10.3077 C++: property.obj, one CRT object, and this one).
// Whatever it contained left no trace except, possibly, in link's /OPT:ICF sort: see
// re/docs/property.md (residue) and re/docs/link710-icf.md.  An empty TU reproduces the
// Rich header exactly.
//
// FITTED CONTENTS (not recovered source).  Code that /OPT:REF discards still takes part in
// link's /OPT:ICF sort (re/docs/link710-icf.md).  With this object linked after property.obj
// (re/layouts/property.py), two dead code COMDATs with 4 relocations each, the first 94..151
// bytes and the second 152..280 bytes (either order), give the two `??_E` groups the original's
// survivors (CAllocListProp's, CStrProp's) and keep every other group's (property.md, "ICF
// survivors (FITTED)").  No single dead node at either object boundary does it.  All
// relocations are REL32 self calls: a discarded DIR32 would count in .reloc's VirtualSize.
// Only the keys and the order matter: the bodies are arbitrary.  Nothing here is emitted.

// key (4, 116)
int PropPlaceholderA(int n, int m)
{
    if (n <= 1)
        return m;
    int a = PropPlaceholderA(n - 1, m + 3);
    int b = PropPlaceholderA(n - 2, a ^ m);
    int c = PropPlaceholderA(n - 3, a + b);
    int d = PropPlaceholderA(n - 4, b * c);
    return (a - m) * (b + 11) + (c ^ d) * n + (d << 3);
}

// key (4, 228)
int PropPlaceholderB(int n, int m, int k)
{
    if (n <= 1)
        return m + k;
    int a = PropPlaceholderB(n - 1, m * 3 + 7, k ^ 0x55);
    int b = PropPlaceholderB(n - 2, a ^ m, k + a);
    int c = PropPlaceholderB(n - 3, a + b, k - b);
    int d = PropPlaceholderB(n - 4, b * c, k * 5);
    int e = a * b + n * 5 + (a - m) * (b + 11) + (n << 3) - m - 1;
    e ^= (a + 0x1234) * (n | 0x55) + (c - 0x99) * (k & 0x3f);
    e += (b - 0x4321) * (m & 0x77);
    return e - (a ^ b) + (c * d) * 13;
}
