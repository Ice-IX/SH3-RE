// Placeholder2.cpp - not recovered source: unreferenced functions that call SimData.dll and CRT
// exports (never called; the linker discards them).  See Placeholder1.cpp.
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

struct _SYSTEMTIME;
class CTypeID;
enum EUnitType { EUNITTYPE_0 };

__declspec(dllimport) void __cdecl AddMinutesToDateAndTime(long, long, long, long *, long *);
__declspec(dllimport) char *__cdecl FormatDateTime(int, int, int, int, int);
__declspec(dllimport) char *__cdecl FormatDateTime(long, long);
__declspec(dllimport) char *__cdecl FormatDateTimeDDMMYY(int, int, int, int, int);
__declspec(dllimport) char *__cdecl FormatDateTimeDDMMYY(long, long);
__declspec(dllimport) char *__cdecl FormatTime(int, int);
__declspec(dllimport) char *__cdecl FormatTime(long);
__declspec(dllimport) int __cdecl GetDayOfWeek(int, int, int);
__declspec(dllimport) void __cdecl GetDateTimeFromSystemTime(_SYSTEMTIME *, long *, long *);
__declspec(dllimport) bool __cdecl FilterByDate(CTypeID *, long, long);
__declspec(dllimport) char *__cdecl GetClassCatName(EUnitType);

void EnvPhantomSimData(long *a, long *b)
{
    AddMinutesToDateAndTime(0, 0, 0, a, b);
    FormatDateTime(0, 0, 0, 0, 0);
    FormatDateTime(0L, 0L);
    FormatDateTimeDDMMYY(0, 0, 0, 0, 0);
    FormatDateTimeDDMMYY(0L, 0L);
    FormatTime(0, 0);
    FormatTime(0L);
    GetDayOfWeek(0, 0, 0);
    GetDateTimeFromSystemTime(0, a, b);
    FilterByDate(0, 0, 0);
    GetClassCatName(EUNITTYPE_0);
}

int EnvPhantomCrt(char *s, char *t, void *p)
{
    int n = rand();
    srand(n);
    n += atoi(s);
    n += (int)atof(s);
    strncpy(s, t, 4);
    n += strstr(s, t) != 0;
    n += strchr(s, 'a') != 0;
    n += strrchr(s, 'a') != 0;
    n += _stricmp(s, t);
    n += _strnicmp(s, t, 4);
    n += sscanf(s, "%d", &n);
    qsort(p, 0, 4, 0);
    FILE *f = fopen(s, t);
    n += (int)fread(p, 1, 1, f);
    n += (int)fwrite(p, 1, 1, f);
    n += fprintf(f, s);
    fclose(f);
    _itoa(n, s, 10);
    n += toupper(n);
    return n;
}
