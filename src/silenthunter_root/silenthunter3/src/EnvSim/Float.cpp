// Float.cpp - the floating action controller (EnvSim.act, __FILE__ .\Float.cpp,
// 0x10003630-0x10003ae6; VectorTransform 0x10003630 comes from EnvSim.h).
// EngAlloc lines 27 and 28 are attested: keep them in place.
#include "Float.h"
#include <math.h>
// "Float": glues an object to the animated sea surface (e.g. a buoy or a floating effect): each
// tick its height is the water height at its x/z (the game's wave field, game root +0x2A8) plus
// FloatingHeight, it is kept upright (Y up, heading preserved), and a vertical move is turned into
// a forward/back slide by tan(90 - ShipFrontAngle) so a sloped bow rides over the waves.
// (The '//' lines keep the EngAlloc __LINE__ values in place.)
//
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: ENVSIM 0x10003690
FloatClass::FloatClass()
{
    ExportClass("Float", "Keps the Y axis up and Y on the water surface", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("FloatingHeight", "float", "The object float at this height above water", (void *)offsetof(Float, m_fFloatingHeight), 4,
        new(__FILE__, __LINE__) CCopyProp("ShipFrontAngle", "float", "The angle between the ship front and the horizontal plane (in degrees)", (void *)offsetof(Float, m_fShipFrontAngle), 4, 0)));
}
ENG_ASSERT_OFFSET(Float, m_fFloatingHeight, 0x44);
ENG_ASSERT_OFFSET(Float, m_fShipFrontAngle, 0x48);
FloatClass g_FloatClass;

// FUNCTION: ENVSIM 0x10003740
Float::Float(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    if (owner && owner->GetClassID() == GAMEROOT_CLASSID)
        m_pWater = (FloatWater *)((char *)owner + 0x2A8);
    else
        m_pWater = 0;
    m_fFloatingHeight = 0;
    m_fShipFrontAngle = 90.0f;
    m_bInit = false;
}

// FUNCTION: ENVSIM 0x100037a0
unsigned int Float::GetClassID() { return FLOAT_CLASSID; }

// FUNCTION: ENVSIM 0x100037b0
bool Float::IsKindOf(unsigned int classID) { return classID == FLOAT_CLASSID || sController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x100037e0
sRuntimeClass *Float::GetRuntimeClass() { return &g_FloatClass; }

// FUNCTION: ENVSIM 0x100037f0
void Float::Action(float dt)
{
    if (!m_pWater)
        return;
    sObject *obj = (sObject *)target;
    if (!m_bInit) {
        obj->_unk_0xb1 |= 4;
        m_bInit = true;
    }
    if (obj->parent->world.flag || obj->local.flag) {
        obj->world.flag = true;
        obj->local.flag = false;
        VectorTransform(obj->world.t, obj->parent->world, obj->local.t);
        MatrixProduct(obj->world.m, obj->local.m, obj->parent->world.m);
    }
    float oldY = obj->world.t[1];
    obj->world.t[1] = m_pWater->GetHeight(obj->world.t[0], obj->world.t[2]) + m_fFloatingHeight;
    float d = (obj->world.t[1] - oldY) * (float)tan((90.0f - m_fShipFrontAngle) * 0.017453292f);
    Transform3D &w = obj->world;
    float ofs[3];
    ofs[0] = w.m[0][0] * 0.0f + w.m[0][1] * 0.0f + w.m[0][2] * d;
    ofs[1] = 0;
    ofs[2] = w.m[2][0] * 0.0f + w.m[2][1] * 0.0f + w.m[2][2] * d;
    w.t[0] += ofs[0];
    w.t[1] += ofs[1];
    w.t[2] += ofs[2];
    float up[3] = { 0, 1.0f, 0 };
    float fwd[3];
    w.GetColumn(fwd, 2);
    GetMatrix(w.m, up, fwd, (GetMatrixMode)3);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10003630
// VectorTransform (EnvSim.h)
// FUNCTION: ENVSIM 0x10003a40
// Float::Clone
// FUNCTION: ENVSIM 0x10003a90
// FloatClass::CreateInstance
// FUNCTION: ENVSIM 0x10003ac0
// ??_GFloat
