// CPTychoGame.cpp -- the parts of the Tycho options that need the running game's menu strings (kept out of
// CPTycho.cpp so the Tycho unit test links without the game).  Credit: Tycho (Sh3 Patch v3).
#ifdef CP_ENABLED
#include "CPTycho.h"
#include "CPHsieRadio.h"                    // cp::radio::MenuStringExists (g_MenuStrings.GetString != 0)

namespace cp
{
namespace tycho
{
int StringId(int id, int vanilla)
{
    if (id == vanilla)
        return id;
    return StringIdOf(id, radio::MenuStringExists(id), vanilla);
}
} // namespace tycho
} // namespace cp
#endif
