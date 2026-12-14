// Placeholder3.cpp - stands for an object of the original link that left no trace in Utils.dll
// except its Rich header entry.  The Rich header counts 19 C++ objects (96/3077): 13 TUs with
// code, 3 CRT objects, StdAfx.obj, RuntimeCtl.obj and this one.  Its name and contents are
// unknown: nothing of it survived /OPT:REF.  The code below is not recovered source: it is
// unreferenced and nothing here is emitted.

void WriteLog(const char *fmt, ...);     // Log.cpp

void UtPlaceholderA(int a, int b, int c)
{
    WriteLog(0, (a + b) * c + 100);
}
