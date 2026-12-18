// PageAttackPeriscope.cpp -- the "Page attack periscope" menu page (id 0x26000000).
// TU name reconstructed; code 0x4754a0-0x475510, .rdata 0x524328-0x5243d8 (vtables only).
// The implicit destructor's ??_G is ICF-folded into PageUZO.cpp's (0x475850).
// Part of sh3.exe.  All behaviour is in CPeriscopePage (Menu/PeriscopePage.cpp); this page only
// picks mode 0 (attack periscope) and the three commands of its up / down handle: release
// 0x6b CMD_Stop_periscope, upper half 0x68 CMD_Rise_whole_periscope, lower half 0x6a
// CMD_Lower_whole_periscope.
#include "PeriscopePage.h"

class CPageAttackPeriscope : public CPeriscopePage {
public:
    CPageAttackPeriscope(MenuItem* parent, const char* name);
};

// FUNCTION: SH3 0x004754a0
CPageAttackPeriscope::CPageAttackPeriscope(MenuItem* parent, const char* name)
    : CPeriscopePage(parent, name, 0x26000000)
{
    m_keys->m_mode = 0;
    m_keys->m_keys[0] = 0x6b;
    m_keys->m_keys[1] = 0x68;
    m_keys->m_keys[2] = 0x6a;
}
ENG_X64(MenuItem* CPageAttackPeriscope_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageAttackPeriscope(parent, name); })   // D11: the x64 factory (MenuPages.h)
