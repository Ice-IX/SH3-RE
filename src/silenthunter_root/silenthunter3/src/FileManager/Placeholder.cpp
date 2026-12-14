// Placeholder.cpp - stands for an object of the original link that left no trace in
// FileManager.dll except its Rich header entry (14 objects of cl 13.10.3077 C++: the ten TUs
// of this directory, three CRT objects, and one more, possibly a StdAfx.obj).  Its name and
// contents are unknown.  The code below is not recovered source: it is unreferenced and
// nothing here is emitted.

int FmPlaceholderA(int n)
{
    if (n <= 1)
        return 1;
    return n * FmPlaceholderA(n - 1);
}

void FmPlaceholderB()
{
}

extern "C" __declspec(selectany) void *const FmPlaceholderTable[5] = {
    (void *)FmPlaceholderA, (void *)FmPlaceholderB, (void *)FmPlaceholderA,
    (void *)FmPlaceholderB, (void *)FmPlaceholderA
};
