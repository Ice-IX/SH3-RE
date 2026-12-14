// Placeholder.cpp - stands for the extra C++ object of the original link (the Rich header
// counts 3 objects of cl 13.10.3077 C++: property.obj, one CRT object, and this one).
// Its name and contents are unknown.  The code below is not recovered source: it is
// unreferenced and nothing here is emitted.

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
