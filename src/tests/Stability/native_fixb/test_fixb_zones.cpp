// test_fixb_zones.cpp -- FixZonesForceMultiplier (A3-COL-02): CZonesPropsData::CZonesPropsData (SH3Collisions
// 0x100115c0, SH3Collisions\SH3ZonesProps.cpp) on a made-up Data\Zones.cfg with <cargo>ForceMultiplyer keys.
//
// 1.4b (Enabled=0, and the switch off): the key is formatted with the cargo's float factor for %s
// (0x10011ca9 fld [eax+esi+0x14] / fstp qword / push "%sForceMultiplyer"); the low dword of (double)2.0 / 1.0 is 0,
// which msvcr71 prints as "(null)", so every cargo reads "(null)ForceMultiplyer" (our source spells that key out).
// The made-up file has that key too: 1.4b takes its value for Ammo, Fuel and Custom alike.  The switch on: each
// cargo reads "<name>ForceMultiplyer" (docs/stability/GAMEPLAY_FIXES.md FixZonesForceMultiplier).
#include "fixb_native.h"
#include "../../../silenthunter_root/silenthunter3/src/Kernel/Kernel.h"
#include "../../../silenthunter_root/silenthunter3/src/SH3Collisions/SH3ZonesProps.h"
#include "../../../silenthunter_root/silenthunter3/src/SH3Collisions/AmmoDamageInfo.h"

// AmmoDamageInfo.cpp's statics (the reader sets them from [Global Params]; that TU is not linked)
float sAmmoDamageInfo::s_fVariation = 0.2f;
float sAmmoDamageInfo::s_fArmorFactor = 4.0f;

// a DLL's Stability.h asks the exe for these (GetProcAddress of the main module): this test program is that exe
extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void) { return EnvInt("FIXB_ENABLED", 0); }
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    (void)name; (void)def;
    return EnvInt("FIXB_SWITCH", 0);
}

void GetFileCallback(sVirtual **cb, unsigned int *param)     // FileManager.cpp's progress callback (none)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static void Child(int enabled, int sw)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    CreateDirectoryA("Data", NULL);
    WriteText("Data\\Zones.cfg",
              "[Zones List]\r\n0=Hull\r\nDefault=0\r\n"
              "[Hull]\r\nMultiplier=1\r\nHitPoints=100\r\nCargoType=Ammo\r\n"
              "[Global Params]\r\nCargoExplosionRange=50\r\n"
              "AmmoForceMultiplyer=4.0\r\nFuelForceMultiplyer=0.5\r\nCustomForceMultiplyer=3.0\r\n"
              "(null)ForceMultiplyer=7.0\r\n");
    CZonesPropsData *d = new CZonesPropsData(0, 0);
    CZonesProps *p = d->m_pProps;
    CHECK(p && p->m_nTypes == 1 && p->m_nCargo == 4, "one zone type and the four cargo types read");
    if (!p || p->m_nCargo != 4)
        return;
    float a = p->m_pCargo[1].m_fFactor, f = p->m_pCargo[2].m_fFactor, c = p->m_pCargo[3].m_fFactor;
    printf("       factors: Ammo %g, Fuel %g, Custom %g\n", a, f, c);
    if (enabled && sw)
        CHECK(a == 4.0f && f == 0.5f && c == 3.0f,
              "the switch on: AmmoForceMultiplyer 4, FuelForceMultiplyer 0.5, CustomForceMultiplyer 3 read");
    else
        CHECK(a == 7.0f && f == 7.0f && c == 7.0f,
              "1.4b: every cargo reads the key \"(null)ForceMultiplyer\" (7 here; no real Zones.cfg has it)");
}
