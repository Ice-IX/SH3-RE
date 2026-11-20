// SaveDate.h -- the date record written next to a career save (".dte"; MapTools.cpp,
// sh3.exe 0x4aa220-0x4aa3d0).  Used by SH3/Pages/PageSaveInGame.cpp.  Needs <stdio.h>.
#pragma once

struct SSaveDate {
    int m_year, m_month, m_day, m_hour, m_minute;
    SSaveDate();                                                // 0x4aa220
    ~SSaveDate();                                               // ICF 0x4c4d80 (empty, out of line)
    bool Read(FILE* f);                                         // 0x4aa240
    bool Write(FILE* f);                                        // 0x4aa2c0
    bool Load(const char* file);                                // 0x4aa340
    bool Save(const char* file);                                // 0x4aa390
};
