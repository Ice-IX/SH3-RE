// VisibleUnderWater.cpp - "VisibleUnderWater" (SH3Controllers.act, __FILE__ .\VisibleUnderWater.cpp;
// EngAlloc line 23 must stay).
#include "VisibleUnderWater.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x10011f80
VisibleUnderWaterClass::VisibleUnderWaterClass()
{
    ExportClass("VisibleUnderWater", "VisibleUnderWater Action Controller. Place it before other render controllers to stop them above water",
        (RuntimeCategory)1001,
// "VisibleUnderWater": a switch for the render controllers that follow it on the same object.
// Property "Under": YES = the object is drawn only while the camera is under water, NO =
// only while it is above water.  The owner (creation id) tells the state through Message(10)
// (non-zero: under water).  When the object should not be seen from the main camera,
// BeforeRender cuts the controller list after itself (keeping the rest in g_pStoppedRender)
// and returns false, so neither the object nor the following controllers render; AfterRender
// relinks them.  Other cameras (reflections, impostors) are not affected.
//
//
//
//
//
// (The comment lines here pad the EngAlloc call to its original line, 23.)
        new(__FILE__, __LINE__) CCopyProp("Under", "bool", "YES for visible only under water and NO for visible only above water", (void *)offsetof(VisibleUnderWater, m_bUnder), 1, 0));
}
ENG_ASSERT_OFFSET(VisibleUnderWater, m_bUnder, 0x40);
VisibleUnderWaterClass g_VisibleUnderWaterClass;

sAutoList *g_pStoppedRender;       // the render controllers BeforeRender cut off (name not attested; FITTED: a global, not a static)

// FUNCTION: SH3CONTROLLERS 0x100120d0
sRuntimeClass *VisibleUnderWater::GetRuntimeClass() { return &g_VisibleUnderWaterClass; }

// FUNCTION: SH3CONTROLLERS 0x100120e0
bool VisibleUnderWater::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (cam != sCamera::camlist)
        return true;
    if (STAB_SEL(m_pOwner ? m_pOwner->Message(10, 0, 0) : 0, m_pOwner->Message(10, 0, 0)) ^ !m_bUnder)
        return true;
    g_pStoppedRender = next;
    next = 0;
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10012130
void VisibleUnderWater::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (g_pStoppedRender)
        next = g_pStoppedRender;
    g_pStoppedRender = 0;
}

// Header (VisibleUnderWater.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10011ff0
// VisibleUnderWater::GetClassID (folded with VisibleUnderWaterClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10012000
// VisibleUnderWaterClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10012050
// VisibleUnderWater::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10012080
// VisibleUnderWater::Clone
// FUNCTION: SH3CONTROLLERS 0x10012150
// VisibleUnderWater::`scalar deleting destructor'
