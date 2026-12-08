// FollowParent.cpp - "FollowParent" (SH3Controllers.act, __FILE__ .\FollowParent.cpp; EngAlloc
// lines 23-25 must stay).
#include "FollowParent.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x10008e60
FollowParentClass::FollowParentClass()
{
    ExportClass("FollowParent", "FollowParent Action Controller.", (RuntimeCategory)1000,
// "FollowParent": lets an object follow only some components of its parent's motion, e.g. a
// camera or an instrument that moves with the boat but does not roll with it.
//   Translation  X/Y/Z: follow the parent's global translation on that axis
//   Rotation     X/Y/Z: follow the parent's global rotation about that axis
//   Default      the parent position (x, y, z) and rotation (rotX, rotY, rotZ in degrees)
//                used instead for the components that are not followed
// The controller computes the object's world transform itself whenever the parent or the
// object moved: the followed components come from the parent's world transform, the others
// from the fixed Default transform (Euler angles; the axis order depends on which axes are
// followed, s_Modes).  Flag bit 2 at +0xB1 of the object is set at start (presumably "world
// transform set by a controller"; not verified).
//
// (The comment lines here pad the EngAlloc calls to their original lines 23-25.)
//
        new(__FILE__, __LINE__) CCopyProp("Translation", "struct {bool X; bool Y; bool Z;}", "Follow parent's global translation", (void *)offsetof(FollowParent, m_bTranslation), 3,
        new(__FILE__, __LINE__) CCopyProp("Rotation", "struct {bool X; bool Y; bool Z;}", "Follow parent's global rotation", (void *)offsetof(FollowParent, m_bRotation), 3,
        new(__FILE__, __LINE__) CCopyProp("Default", "struct{float X; float Y; float Z; float rotX; float rotY; float rotZ;}", "Parent's position and rotation for not following components", (void *)offsetof(FollowParent, m_fDefault), 0x18, 0))));
}
ENG_ASSERT_OFFSET(FollowParent, m_bTranslation, 0x40);
ENG_ASSERT_OFFSET(FollowParent, m_bRotation, 0x43);
ENG_ASSERT_OFFSET(FollowParent, m_fDefault, 0x48);
FollowParentClass g_FollowParentClass;

// FUNCTION: SH3CONTROLLERS 0x10008f50
FollowParent::FollowParent(sRuntimeInstance **list, sObject *obj) : sController(list)
{
    memset(m_bTranslation, 1, 6);
    memset(m_fDefault, 0, sizeof(m_fDefault));
    m_bInit = false;
}

// FUNCTION: SH3CONTROLLERS 0x10008fe0
FollowParent::FollowParent(FollowParent &o) : sController(o)
{
    memcpy(m_bTranslation, o.m_bTranslation, 6);
    memcpy(m_fDefault, o.m_fDefault, sizeof(m_fDefault));
    m_bInit = false;
}

// FUNCTION: SH3CONTROLLERS 0x10009050
sRuntimeClass *FollowParent::GetRuntimeClass() { return &g_FollowParentClass; }

static AxisMode s_Modes[7] = { (AxisMode)0, (AxisMode)5, (AxisMode)2, (AxisMode)5, (AxisMode)4, (AxisMode)1, (AxisMode)0 };

// FUNCTION: SH3CONTROLLERS 0x10009100
void FollowParent::Action(float dt)
{
    float rz, ry, rx, v[3];
    sObject *obj = (sObject *)target;
    if (!m_bInit) {
        if (obj->parent) {
            FLD(unsigned char, obj, 0xB1) |= 4;
            int i;
            float *t = m_Default.t;     // FITTED (keeps the load/store order)
            for (i = 0; i < 3; i++)
                t[i] = m_fDefault[i];
            // COL-88: with the fixes on the radians go to m_fRad and the Default property keeps its degrees, so
            // a clone of a running FollowParent (its copy constructor clears m_bInit) converts them only once
            float *rad = STAB_SEL(m_fRad, m_fDefault + 3);
            for (i = 3; i < 6; i++)
                rad[i - 3] = m_fDefault[i] * 0.017453292f;
            m_Default.SetRotation(rad[0], rad[1], rad[2], (AxisMode)0);
            m_bInit = true;
            m_nTransMask = (m_bTranslation[0] & 1) | (m_bTranslation[1] & 1) << 1 | (m_bTranslation[2] & 1) << 2;
            m_nRotMask = (m_bRotation[0] & 1) | (m_bRotation[1] & 1) << 1 | (m_bRotation[2] & 1) << 2;
        }
    } else if (STAB_SEL(obj->parent && (obj->parent->world.flag || obj->local.flag), obj->parent->world.flag || obj->local.flag)) {
        TransformPoint(obj->world.t, &obj->parent->world, obj->local.t);
        obj->world.flag = true;
        obj->local.flag = false;
        if (obj->parent->world.flag) {
            int mask = m_nTransMask;
            if (mask < 7) {
                if (mask == 0)
                    TransformPoint(obj->world.t, &m_Default, obj->local.t);
                else {
                    TransformPoint(v, &m_Default, obj->local.t);
                    if (!(mask & 1))
                        obj->world.t[0] = v[0];
                    if (!(m_nTransMask & 2))
                        obj->world.t[1] = v[1];
                    if (!(m_nTransMask & 4))
                        obj->world.t[2] = v[2];
                }
            }
            mask = m_nRotMask;
            if (mask < 7) {
                if (mask == 0) {
                    MatrixProduct(obj->world.m, obj->local.m, m_Default.m);
                    return;
                }
                obj->parent->world.ToRadAngles(v, s_Modes[mask]);
                float *rad = STAB_SEL(m_fRad, m_fDefault + 3);     // COL-88
                rz = (m_nRotMask & 4) ? v[2] : rad[2];
                ry = (m_nRotMask & 2) ? v[1] : rad[1];
                rx = (m_nRotMask & 1) ? v[0] : rad[0];
                obj->world.SetRotation(rx, ry, rz, s_Modes[m_nRotMask]);
                MatrixProduct(obj->world.m, obj->local.m, obj->world.m);
            }
        }
    }
}

// Header (FollowParent.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10008fa0
// FollowParent::GetClassID (folded with FollowParentClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10008fb0
// FollowParent::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10009060
// FollowParent::Clone
// FUNCTION: SH3CONTROLLERS 0x10009090
// FollowParentClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x100090d0
// FollowParent::`scalar deleting destructor'
