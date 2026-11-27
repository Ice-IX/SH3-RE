// Unit test for the date/time, PseudoRandom and formatting helpers reconstructed in
// SimData/SimData.cpp (SimData.dll 0x10013840-0x100142f6).  Only Win32 (kernel32) and the CRT
// are really called; engine imports are merely referenced and bound to fake_unused by
// run_tests.py.
#include <windows.h>
#include <string.h>

extern "C" void *fake_unused = 0;

unsigned int PseudoRandom(char *seed, unsigned int range);
int GetDayOfWeek(int year, int month, int day);
void GetDateTimeFromSystemTime(_SYSTEMTIME *st, long *date, long *time);
char *FormatDateTime(int year, int month, int day, int hour, int minute);
char *FormatDateTime(long date, long time);
char *FormatDateTimeDDMMYY(int year, int month, int day, int hour, int minute);
char *FormatDateTimeDDMMYY(long date, long time);
char *FormatTime(int hour, int minute);
char *FormatTime(long time);
void AddMinutesToDateAndTime(long date, long time, long minutes, long *outDate, long *outTime);
void SubstractMinutesFromDateAndTime(long date, long time, long minutes, long *outDate, long *outTime);
long MinutesBetweenDates(long date1, long time1, long date2, long time2);
void MinutesFromStartToSystemTime(_SYSTEMTIME *st, long startDate, long startTime, long minutes);

int test_simdata_utils()
{
    int fails = 0;
    // PseudoRandom: 0 for empty input, deterministic, always < range.
    if (PseudoRandom(0, 10) != 0 || PseudoRandom("x", 0) != 0) fails++;
    if (PseudoRandom("Type VIIC", 7) != PseudoRandom("Type VIIC", 7)) fails++;
    for (unsigned int r = 1; r < 50; r++)
        if (PseudoRandom("U-47", r) >= r) fails++;
    // "ab" = 97+98 = 195; 195 - (int)(10*-0.71f) = 195 + 7 = 202; 202 % 10 = 2
    if (PseudoRandom("ab", 10) != 2) fails++;

    // 1939-09-01 was a Friday (5).
    if (GetDayOfWeek(1939, 9, 1) != 5) fails++;

    SYSTEMTIME st = { 1943, 5, 0, 24, 13, 7, 0, 0 };
    long d, t;
    GetDateTimeFromSystemTime(&st, &d, &t);
    if (d != 19430524 || t != 1307) fails++;

    if (strcmp(FormatDateTime(1943, 5, 24, 9, 5), "1943/05/24 09:05")) fails++;
    if (strcmp(FormatDateTime(19430524L, 905L), "1943/05/24 09:05")) fails++;
    if (strcmp(FormatDateTimeDDMMYY(1943, 5, 24, 9, 5), "24/05/1943 09:05")) fails++;
    if (strcmp(FormatDateTimeDDMMYY(19430524L, 905L), "24/05/1943 09:05")) fails++;
    if (strcmp(FormatTime(23, 59), "23:59") || strcmp(FormatTime(2359L), "23:59")) fails++;

    // Date arithmetic across a month and a year boundary.
    AddMinutesToDateAndTime(19391231, 2330, 90, &d, &t);
    if (d != 19400101 || t != 100) fails++;
    SubstractMinutesFromDateAndTime(19400101, 100, 90, &d, &t);
    if (d != 19391231 || t != 2330) fails++;
    if (MinutesBetweenDates(19390901, 0, 19390902, 30) != 24 * 60 + 30) fails++;
    // Reversed order: SimData.dll 0x10013e90 divides the FILETIME difference signed (its helper 0x100195d0 is
    // the CRT's __alldiv: it tests and negates the operands' signs), so the result is -1470.  (This test once
    // expected the unsigned result of an earlier reconstruction; the original's code settles it.)
    if (MinutesBetweenDates(19390902, 30, 19390901, 0) != -(24L * 60 + 30)) fails++;
    MinutesFromStartToSystemTime(&st, 19440228, 2300, 120);   // leap year
    if (st.wYear != 1944 || st.wMonth != 2 || st.wDay != 29 || st.wHour != 1 || st.wMinute != 0 ||
        st.wSecond != 0)
        fails++;
    return fails;
}
