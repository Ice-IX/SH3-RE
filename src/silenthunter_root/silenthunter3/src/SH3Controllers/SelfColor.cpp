// SelfColor.cpp - "SelfColor" (SH3Controllers.act).
#include "SelfColor.h"
#include "../Stability/Stability.h"

int *SelfColor::s_pVariables;
int SelfColor::s_nLive;
// COL-93 (B, FixIndicatorLamps): the original clears the shared table whenever any lamp is destroyed, so a lamp
// created afterwards (an interior part rebuilt during a mission) never binds.  The fix clears it only when the
// last lamp goes (the end of the mission's interior, as before), and BeforeRender clamps the value to the list.
STAB_SWITCH(FixIndicatorLamps, 1)
void SelfColor::ReleaseVariables()
{
    s_nLive--;
    if (!STAB_FIX(FixIndicatorLamps) || s_nLive <= 0)
        s_pVariables = 0;
}

// FUNCTION: SH3CONTROLLERS 0x1000e9a0
SelfColorClass::SelfColorClass()
{
    ExportClass("SelfColor", "SelfColor Render Controller.", (RuntimeCategory)1001,
// "SelfColor": an indicator lamp of the interior (tube ready lights, battery, recharge...).
// Properties:
//   Variable    which game light variable drives it (LI_TUBE1 .. LI_AUTO_TGT, below)
//   ColorsList  one Color entry per value of the variable: Red, Green, Blue, Alpha (0..255)
//               and Strength (the material's self-illumination)
// The game hands the table of light variables to SetVariables (shared by all instances; it
// is cleared again when any SelfColor is destroyed).  The first Action packs the colours to
// RGBA, gives the object a private copy of its first material if that is shared, and binds
// the variable; from then on BeforeRender sets material colour (+0x40) and strength (+0x4C)
// from the entry selected by the variable's current value (no range check: the list must
// have an entry for every value the game uses).
        new(__FILE__, __LINE__) CCopyProp("Variable", "enum {LI_TUBE1=0, LI_TUBE2, LI_TUBE3, LI_TUBE4, LI_TUBE5, LI_TUBE6, LI_FaT_OR_LuT, LI_RECHARGE_PORT, LI_RECHARGE_STARB, LI_LOW_BATTERY_FORE, LI_LOW_BATTERY_AFT, LI_AUTO_TGT}", "Variable", (void *)offsetof(SelfColor, m_nVariable), 4,
        new(__FILE__, __LINE__) CListProp("ColorsList", "Colors list", (void *)offsetof(SelfColor, m_pColors), (void *)offsetof(SelfColor, m_nColors), sizeof(SelfColorEntry),
        new(__FILE__, __LINE__) CGroupProp("Color", "", (void *)0,
        new(__FILE__, __LINE__) CCopyProp("Red", "int", "Red", (void *)offsetof(SelfColorEntry, r), 4,
        new(__FILE__, __LINE__) CCopyProp("Green", "int", "Green", (void *)offsetof(SelfColorEntry, g), 4,
        new(__FILE__, __LINE__) CCopyProp("Blue", "int", "Blue", (void *)offsetof(SelfColorEntry, b), 4,
        new(__FILE__, __LINE__) CCopyProp("Alpha", "int", "Alpha", (void *)offsetof(SelfColorEntry, a), 4,
        new(__FILE__, __LINE__) CCopyProp("Strength", "float", "Strength", (void *)offsetof(SelfColorEntry, strength), 4, 0))))), 0), 0)));
}
ENG_ASSERT_SIZE(SelfColorEntry, 0x18);
ENG_ASSERT_OFFSET(SelfColorEntry, r, 0x0);
ENG_ASSERT_OFFSET(SelfColorEntry, g, 0x4);
ENG_ASSERT_OFFSET(SelfColorEntry, b, 0x8);
ENG_ASSERT_OFFSET(SelfColorEntry, a, 0xc);
ENG_ASSERT_OFFSET(SelfColorEntry, strength, 0x10);
ENG_ASSERT_OFFSET(SelfColor, m_nVariable, 0x44);
ENG_ASSERT_OFFSET(SelfColor, m_pColors, 0x50);
ENG_ASSERT_OFFSET(SelfColor, m_nColors, 0x4c);
SelfColorClass g_SelfColorClass;
// FUNCTION: SH3CONTROLLERS 0x1000ec50
sRuntimeClass *SelfColor::GetRuntimeClass() { return &g_SelfColorClass; }
// FUNCTION: SH3CONTROLLERS 0x1000ec60
bool SelfColor::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (b && m_bInit && m_pVariable && m_nColors) { sMaterial *mat = ((sObject *)target)->geometry->materials[0];
        int v = *m_pVariable;
        if (STAB_FIX(FixIndicatorLamps))   // COL-93: a value without a colour entry takes the nearest entry
            v = v < 0 ? 0 : v >= m_nColors ? m_nColors - 1 : v;
        mat->selfColor = m_pColors[v].packed; mat->_unk_0x4c = m_pColors[v].strength; }
    return true;
}
// FUNCTION: SH3CONTROLLERS 0x1000ecc0
void SelfColor::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (m_bInit || !obj || !obj->geometry || !obj->geometry->materials || !obj->geometry->materials[0] || !s_pVariables) return;
    for (int i = 0; i < m_nColors; i++) { SelfColorEntry &c = m_pColors[i];
        c.packed = ((c.r << 8 | c.g & 0xFF) << 8 | c.b & 0xFF) << 8 | c.a & 0xFF; }
    if (obj->geometry->materials[0]->refcount > 1) obj->geometry->ReplaceMaterial(0, (sMaterial *)obj->geometry->materials[0]->Clone());
    int *var = &s_pVariables[m_nVariable]; m_bInit = true; m_pVariable = var;
}
// FUNCTION: SH3CONTROLLERS 0x1000edf0
SelfColor::SelfColor(SelfColor &other) : sRenderController(other)
{
    m_bInit = false; m_pVariable = 0; m_nVariable = other.m_nVariable; m_nColors = other.m_nColors; s_nLive++;   // COL-93
    if (!m_nColors)
        m_pColors = 0;
    else {
        m_pColors = new(__FILE__, __LINE__) SelfColorEntry[m_nColors];
        memcpy(m_pColors, other.m_pColors, m_nColors * sizeof(SelfColorEntry)); }
}

// Header (SelfColor.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000ec00
// SelfColor::GetClassID (folded with SelfColorClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000ec10
// SelfColor::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000ec40
// SelfColor::SetVariables
// FUNCTION: SH3CONTROLLERS 0x1000eda0
// SelfColorClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000ee90
// SelfColor::Clone
// FUNCTION: SH3CONTROLLERS 0x1000eec0
// SelfColor::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000e980
// SelfColorEntry::SelfColorEntry
