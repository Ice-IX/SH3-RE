// InteriorLight.cpp - "InteriorLight" and "InsertLight" (SH3Controllers.act, __FILE__
// .\InteriorLight.cpp; EngAlloc lines 22-23 must stay).
#include "InteriorLight.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x10009e20
InteriorLightClass::InteriorLightClass()
{
    ExportClass("InteriorLight", "InteriorLight Action Controller.", (RuntimeCategory)1005,
// "InteriorLight" (category 1005: sits on a light of the submarine interior): the light takes
// "DayLightColor" (default 0xA0A0A0FF, white) while the sun is above the horizon and
// "NightLightColor" (default 0xFF0000FF, red: the night lighting of the boat) when the sun's
// height is below 0.  It only reacts in some states of the environment object passed at
// creation (its fields +0x0C == 4 or +0x10 == 1; their meaning is not known) and only when the
// day/night state changes.
// "InsertLight" (no properties): moves its controller into the controller list of the nearest
// ancestor of kind 9 (the interior sector), so the light is applied to the whole sector, and
// bumps sCamera::dLightState (the engine's light-list change counter) whenever it moves; it
// goes back when the light loses its parent and deletes itself when the light is gone.
//
//
// (The comment lines here pad the EngAlloc calls to their original lines 22-23.)
        new(__FILE__, __LINE__) CCopyProp("DayLightColor", "color", "Day light color", (void *)offsetof(InteriorLight, m_nColor), 4,
        new(__FILE__, __LINE__) CCopyProp("NightLightColor", "color", "Night light color", (void *)0x48, 4, 0)));
}
ENG_ASSERT_OFFSET(InteriorLight, m_nColor, 0x44);
InteriorLightClass g_InteriorLightClass;
InsertLightClass g_InsertLight;

// FUNCTION: SH3CONTROLLERS 0x10009f10
sRuntimeClass *InteriorLight::GetRuntimeClass() { return &g_InteriorLightClass; }

// FUNCTION: SH3CONTROLLERS 0x10009f20
void InteriorLight::Action(float dt)
{
    IntLightEnv *e = m_pEnv; STAB_RET(!e)   // COL-79: no environment (id0 = 0)
    if ((e->mode == 4 || e->mode2 == 1) && e->sun) {
        if (m_cNight != (e->sun->world.t[1] < 0.0f)) {
            m_cNight = e->sun->world.t[1] < 0.0f;
            sObject *light = (sObject *)target;
            ColorToVector(m_nColor[m_cNight], *(float (*)[3])((char *)light + 0xB4), true);   // sLight color
            FLD(bool, light, 0xE0) = true;                                     // sLight dirty
        }
    }
}

// FUNCTION: SH3CONTROLLERS 0x10009ff0
sRuntimeClass *InsertLight::GetRuntimeClass() { return &g_InsertLight; }

// FUNCTION: SH3CONTROLLERS 0x1000a000
void InsertLight::Action(float dt)
{
    if (!m_bInserted) {
        sCamera::dLightState++;
        Remove();
        sObject *o = (sObject *)target;
        while (o->parent && !o->IsKindOf(9))
            o = o->parent;
        Link((sAutoList **)&o->controllers);
        m_Target.Assign((sRefTarget *)target, &target, 0, 0);
        m_bInserted = true;
    }
    if (!target) {
        DeleteMe();
        return;
    }
    if (!((sObject *)target)->parent) {
        sCamera::dLightState++;
        Remove();
        Link((sAutoList **)&((sObject *)target)->subObjects);
        m_bInserted = false;
    }
}

// Header (InteriorLight.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10009ed0
// InteriorLight::GetClassID (folded with InteriorLightClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10009ee0
// InteriorLight::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10009fb0
// InsertLight::GetClassID (folded with InsertLightClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10009fc0
// InsertLight::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000a0b0
// InteriorLight::Clone
// FUNCTION: SH3CONTROLLERS 0x1000a100
// InteriorLightClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000a160
// InsertLight::Clone
// FUNCTION: SH3CONTROLLERS 0x1000a1b0
// InsertLightClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000a200
// InsertLightClass::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000a220
// InteriorLight::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000a250
// InsertLight::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10014330
//   dynamic initializer ($E4)
