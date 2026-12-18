// PageObsPeriscope.cpp -- the "Page obs periscope" menu page (id 0x2b000000).
// TU name reconstructed; code 0x475510-0x475580, .rdata 0x5243d8-0x524488 (vtables only).
// The implicit destructor's ??_G is ICF-folded into PageUZO.cpp's (0x475850).
// Part of sh3.exe.  As PageAttackPeriscope.cpp, for the observation periscope: mode 1 and the
// commands 0x70 CMD_Stop_obs_periscope, 0x6d CMD_Rise_whole_obs_periscope, 0x6f
// CMD_Lower_whole_obs_periscope.
#include "PeriscopePage.h"

class CPageObsPeriscope : public CPeriscopePage {
public:
    CPageObsPeriscope(MenuItem* parent, const char* name);
};

// FUNCTION: SH3 0x00475510
CPageObsPeriscope::CPageObsPeriscope(MenuItem* parent, const char* name)
    : CPeriscopePage(parent, name, 0x2b000000)
{
    m_keys->m_mode = 1;
    m_keys->m_keys[0] = 0x70;
    m_keys->m_keys[1] = 0x6d;
    m_keys->m_keys[2] = 0x6f;
}
ENG_X64(MenuItem* CPageObsPeriscope_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageObsPeriscope(parent, name); })   // D11: the x64 factory (MenuPages.h)
