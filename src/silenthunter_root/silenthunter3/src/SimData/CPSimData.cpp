// CPSimData.cpp -- community-patch features of SimData.dll (the interface: ../CommunityPatches/CPInterface.h,
// docs/community-patches/NATIVE_DLLS.md).  Functional build only (SIMDATA_CP, re/tools/dll_recipes.py).
//
// [GWX] IniParserFix (the fixes of 1.4b's ini parser, FileManager/CPFileManager.cpp): 1.4b keeps the spaces and tabs
// around an ini value, so a name that is looked up later fails when its file pads it ("LinkName=Rocket_rack1 " in
// OneAlex's AFB_Beaufighter.eqp, "Class=BBRevenge " in a GWX multiplayer mission).  SIMDATA_INI_NAME (SimData.h)
// trims the StrDup copy of such a name: CEquipment / CSensorCfg NodeName and LinkName (Equipment.cpp), the Class of
// a unit (OrdnanceUnit.cpp) and of a random unit (RandomUnits.cpp).
//
// SimData.dll is a static import of the exe, loaded before the exe's start-up has read communitypatches.ini, so the
// interface is looked up at each use (CPFindInterface asks the export again while it returns NULL).
#include <string.h>
#include "../CommunityPatches/CPInterface.h"

static int CPSd_IniParserFix()
{
    const CPInterface *cp = CPFindInterface();
    return cp && cp->options->iniParserFix;
}

static inline bool CPSd_Blank(char c) { return c == ' ' || c == '\t'; }

// Switch on: s without leading / trailing spaces and tabs, in place (s is a StrDup copy).  Off or NULL: s unchanged.
char *CPSd_IniName(char *s)
{
    if (!s || !CPSd_IniParserFix())
        return s;
    char *b = s;
    while (CPSd_Blank(*b))
        b++;
    int n = (int)strlen(b);
    while (n > 0 && CPSd_Blank(b[n - 1]))
        n--;
    memmove(s, b, n);
    s[n] = 0;
    return s;
}
