// DamageMessages.cpp - the last game object of SH3Collisions.act (0x100156e0-0x10017207): three
// hierarchy helpers and the network messages' creators (.data 0x10020268-0x1002028b, registered by
// the last nine dynamic initializers) and members.  FITTED: the file name (the image has no
// __FILE__ strings; the object comes after TerrainCollider.obj, so it is not in the alphabetical
// order of the other TUs) and every helper name.
#include "../Kernel/Kernel.h"
#include "../Utils/Utils.h"
#include <math.h>
#include "SH3ColMessages.h"
#include "ColisionableObject.h"
#include "../Stability/Stability.h"
// A controller with a play method in slot 14 (class 0x36BAFC7F, another DLL's).   // FITTED view
struct CPlayCtl : public sController
{
    virtual void Play(int a, int b, int c, int d, float speed, int e) = 0;     // 14
}; class CZonesProps; extern CZonesProps *g_pZonesProps;   // (SH3ZonesProps.cpp; COL-07 below)

// FUNCTION: SH3COLLISIONS 0x100156e0
// Releases the debris parts of a hierarchy: resets the 0xB056FA34 instances, restarts the 0x36BAFC7F
// controllers and moves the objects under parent.
void ReparentChildren(sObject *obj, sObject *parent)        // FITTED name
{
    if (!obj)
        return;
    bool found = false;
    for (sRuntimeInstance *p = (sRuntimeInstance *)obj->_unk_0xa0; p; p = (sRuntimeInstance *)p->next) {
        if (p->IsKindOf(0xB056FA34)) {
            *(float *)((char *)p + 0x80) = 1.0f;
            *(int *)((char *)p + 0x40) = 0;
            found = true;
        }
    }
    for (sController *c = obj->controllers; c; c = (sController *)c->next)
        if (c->IsKindOf(0x36BAFC7F))
            ((CPlayCtl *)c)->Play(0, 0, 0, 1, 1.0f, 0);
    if (found && parent && parent != obj->parent)
        obj->ChangeParent(parent, true);
    for (sObject *child = obj->child; child;) {
        sObject *next = child->sibling;
        ReparentChildren(child, parent);
        child = next;
    }
}

// FUNCTION: SH3COLLISIONS 0x100157b0
// The fraction of the move s1 -> p1 at which the sphere s1 (centre, radius) touches the sphere s2,
// moved to p2 (s2 in the frame tr); 1 if they do not meet.
float SweptSphere(float *s1, float *p1, float *s2, float *p2, float *tr)      // FITTED name
{
    float r = s1[3] + s2[3];
    float v[3], c[3];
    v[0] = p2[0] - p1[0];
    v[1] = p2[1] - p1[1];
    v[2] = p2[2] - p1[2];
    TransformPoint(c, tr, s2);
    // FLOAT_RESTORE.md (2026-11-30): the three differences c - s1 first (an array: the original spills d[2] to
    // its frame as a float before subtracting v[2]), then a = d - v into c; the early returns give the original's
    // block order.  x87 (and masked text) equal to the original.
    float d[3];
    d[0] = c[0] - s1[0];
    d[1] = c[1] - s1[1];
    d[2] = c[2] - s1[2];
    c[0] = d[0] - v[0];
    c[1] = d[1] - v[1];
    c[2] = d[2] - v[2];
    float b = (c[2] * v[2] + c[1] * v[1]) + c[0] * v[0];     // (the original's groupings, also below)
    // P7: the NaN-aware compare forms of the original (the returns are their negations: NaN goes on as there),
    // and the radius sum as a float of its own (r)
    if (b >= 0.0f)
        return 1.0f;
    float cc = (v[2] * v[2] + v[0] * v[0]) + v[1] * v[1] - r * r;
    float aa = (c[2] * c[2] + c[1] * c[1]) + c[0] * c[0];
    if (aa + b <= 0.0f && b + b + aa + cc >= 0.0f)
        return 1.0f;
    float disc = b * b - aa * cc;
    if (disc < 0.0f)
        return 1.0f;
    return (-b - (float)sqrt(disc)) / aa;
}

// FUNCTION: SH3COLLISIONS 0x10015910
// The bounding box tops of a hierarchy are all below the water plane (world y 0).
bool IsSubmerged(sObject *obj, unsigned int flags)      // FITTED name
{
    float y[4] = { obj->world.m[1][0], obj->world.m[1][1], obj->world.m[1][2], obj->world.t[1] };   // world y = y . (p, 1)
    sGeometry *g;
    if (obj->visible && (g = obj->geometry) != 0 && g->faceIndices) {
        float *top = &g->bboxMax[1], *x = &g->bboxMin[0];
        for (int i = 0; i < 2; i++, x += 3) {
            float *z = &g->bboxMin[2];
            for (int j = 0; j < 2; j++, z += 3)
                if ((*z * y[2] + *x * y[0]) + *top * y[1] + y[3] > 0.0f)     // P7: the original's grouping
                    return false;
        }
    }
    if (obj->sibling && (flags & 2) && !IsSubmerged(obj->sibling, flags))
        return false;
    if (obj->child && (flags & 1) && !IsSubmerged(obj->child, flags | 2))
        return false;
    return true;
}

TColCreator<CDamageMessage, 0x4A> CDamageMessage::s_creator;
TColCreator<CDamageObjMessage, 0x4B> CDamageObjMessage::s_creator;
TColCreator<CDamageObjMessage2, 0x4C> CDamageObjMessage2::s_creator;
TColCreator<CShipDiedMessage, 0x4D> CShipDiedMessage::s_creator;
TColCreator<CObjectDestroyedMessage, 0x4E> CObjectDestroyedMessage::s_creator;
TColCreator<CShipBrakeMessage, 0x4F> CShipBrakeMessage::s_creator;
TColCreator<CAmmoDamageMessage, 0x50> CAmmoDamageMessage::s_creator;
TColCreator<CExplosionMessage, 0x52> CExplosionMessage::s_creator;
TColCreator<CSaveDamageMessage, 0x53> CSaveDamageMessage::s_creator;

// Views of DamageEffects.cpp's classes (only the members used here).   // FITTED
struct SZoneStateV
{
    void *_vfptr;
    char  _pad04[0x14 - 0x04];
    float m_fLevel;                 // +0x14
    int   m_nType;                  // +0x18
    float m_fFlood;                 // +0x1C
    float m_fWater;                 // +0x20
    char  _pad24[0x54 - 0x24];
    float m_fWaterDelta;            // +0x54
    float m_fWaterTimer;            // +0x58
    float m_fDelta;                 // +0x5C
    float m_fTimer;                 // +0x60
    int   m_nNextType;              // +0x64
};
struct SZonesV : public sRefTarget
{
    char  _pad28[0x38 - 0x28];      // P7: sRefTarget ends at +0x28 (the CZonesCtrl's IRuntimeSwitch vptr sits
    SZoneStateV *m_pStates;         // +0x38  there): with _pad2C this read +0x34, the wrong member (a real bug)
    virtual int GetZoneCount() = 0; // 11
};
struct SDamageEffectsV : public sController
{
    char  _pad40[0x78 - 0x40];
    bool  m_bStarted;               // +0x78
    char  _pad79[0x94 - 0x79];
    SZonesV *m_pZones;              // +0x94
    char  _pad98[0xAC - 0x98];
    int   m_nState;                 // +0xAC
};

// FUNCTION: SH3COLLISIONS 0x10015ea0
// The zone states (level and flood bytes) of the owner DamageEffects.
void CDamageMessage::Serialize(CMsgStream *s_)
{
    CColMsgStream *s = (CColMsgStream *)s_;
    STAB_DO(unsigned char n0 = m_nStates; s->SerializeByte(&m_nStates); if (m_pStates && !s->writing && m_nStates > n0) { unsigned char nr = m_nStates; unsigned char junk; m_nStates = n0; for (unsigned char k = 0; k < nr; k++) { if (k < n0) { s->SerializeByteInline(&m_pStates[k * 3]); s->SerializeByteInline(&m_pStates[k * 3 + 2]); } else { s->SerializeByteInline(&junk); s->SerializeByteInline(&junk); } } return; }) STAB_ORIG(s->SerializeByte(&m_nStates))   // COL-06: a larger remote count is read past the local buffer: the surplus goes to a scratch byte
    if (!m_pStates)
        SetStates(m_nStates);
    unsigned char i = 0;
    if (m_nStates) {
        do {
            s->SerializeByteInline(&m_pStates[i * 3]);
            s->SerializeByteInline(&m_pStates[i * 3 + 2]);
            i++;
        } while (i < m_nStates);
    }
}

// FUNCTION: SH3COLLISIONS 0x10015f90
void CDamageObjMessage2::Serialize(CMsgStream *s)
{
    ((CColMsgStream *)s)->SerializeShort((unsigned short *)&m_To);
}

// FUNCTION: SH3COLLISIONS 0x10015fa0
void CShipDiedMessage::Serialize(CMsgStream *s)
{
    ((CColMsgStream *)s)->SerializeShort((unsigned short *)&m_To);
    ((CColMsgStream *)s)->SerializeInt(m_nShip);
}

// FUNCTION: SH3COLLISIONS 0x10015fe0
void CExplosionMessage::Serialize(CMsgStream *s)
{
    ((CColMsgStream *)s)->SerializeShort((unsigned short *)&m_To);
    ((CColMsgStream *)s)->SerializeByte(&m_nType);
}

// FUNCTION: SH3COLLISIONS 0x10016010
void SerializeDamagePos(CColMsgStream *s, SDamagePos *p)
{
    s->SerializeIntInline(p->a);
    s->SerializeIntInline(p->b);
    s->SerializeIntInline(p->c);
}

// FUNCTION: SH3COLLISIONS 0x100161e0
// The saved damage of a DamageEffects: its state and the zone states, from m_pData (the next zone)
// on, as many as fit; a full message asks for another one (flag 0x800).
void CSaveDamageMessage::Serialize(CMsgStream *s_)
{
    CColMsgStream *s = (CColMsgStream *)s_;
    s->SerializeShort((unsigned short *)&m_To);
    s->SerializeByte(&m_To.machine);
    IBaseObject *o = MsgNet::GetDefaultIDManager()->FindObject(m_To);
    if (!o)
        return;
    SDamageEffectsV *de = (SDamageEffectsV *)((char *)o - 0x40);
    if (!de)
        return;
    STAB_RET(!de->m_bStarted && (!de->target || !((sObject *)de->target)->subObjects || !((sObject *)de->target)->subObjects->FindByID(0, 0x1D477B17, 0) || !g_pZonesProps)) if (!de->m_bStarted) {   // COL-07: Action(0) would delete de (then m_bStarted is read from the freed block)
        de->Action(0);
        if (!de->m_bStarted)
            return;
    }
    int *cur = (int *)&m_pData;
    s->SerializeInt(*cur);
    int start = *cur;
    if (!start) {
        s->SerializeInt(de->m_nState);
        int n = de->m_pZones->GetZoneCount();
        s->SerializeInt(n);
    }
    unsigned int mark = s->pos;
    int count = de->m_pZones->GetZoneCount() - *cur;
    s->SerializeInt(count);
    int i = 0;
    if (count > 0) {
        do {
            STAB_DO(if (start < 0 || *cur >= de->m_pZones->GetZoneCount()) { int junk = 0; for (int j = 0; j < 9; j++) s->SerializeIntInline(junk); i++; (*cur)++; if (s->error) break; continue; }) SZoneStateV *z = &de->m_pZones->m_pStates[*cur];
            s->SerializeIntInline(*(int *)&z->m_fLevel);
            s->SerializeIntInline(*(int *)&z->m_fWater);
            s->SerializeIntInline(*(int *)&z->m_fDelta);
            s->SerializeIntInline(*(int *)&z->m_fWaterDelta);
            s->SerializeIntInline(*(int *)&z->m_fTimer);
            s->SerializeIntInline(*(int *)&z->m_fWaterTimer);
            s->SerializeIntInline(*(int *)&z->m_fFlood);
            s->SerializeIntInline(z->m_nType);
            s->SerializeIntInline(z->m_nNextType);
            i++;
            (*cur)++;
            if (s->writing) {
                if (s->error) {
                    *cur = start;
                    return;
                }
                if (s->size - s->pos < 0xD0) {
                    SetFlags(0x800);
                    break;
                }
            }
        } while (i < count);
    }
    if (s->writing) {
        unsigned int pos = s->pos;
        s->pos = mark;
        s->WriteInt(i);
        s->pos = pos;
    }
}

// FUNCTION: SH3COLLISIONS 0x10016860
void CDamageObjMessage::Serialize(CMsgStream *s)
{
    ((CColMsgStream *)s)->SerializeShort((unsigned short *)&m_To);
    ((CColMsgStream *)s)->SerializeInt(m_nObject);
    SerializeDamagePos((CColMsgStream *)s, &m_Pos);
}

// FUNCTION: SH3COLLISIONS 0x100168c0
void CObjectDestroyedMessage::Serialize(CMsgStream *s)
{
    ((CColMsgStream *)s)->SerializeShort((unsigned short *)&m_To);
    ((CColMsgStream *)s)->SerializeInt(*(int *)&m_TimePosted);
}

// FUNCTION: SH3COLLISIONS 0x10016900
void CShipBrakeMessage::Serialize(CMsgStream *s)
{
    ((CColMsgStream *)s)->SerializeShort((unsigned short *)&m_To);
    SerializeDamagePos((CColMsgStream *)s, &m_Pos);
}

// FUNCTION: SH3COLLISIONS 0x10016930
void CAmmoDamageMessage::Serialize(CMsgStream *s_)
{
    CColMsgStream *s = (CColMsgStream *)s_;
    s->SerializeShort((unsigned short *)&m_To);
    s->SerializeByte(&m_To.machine);
    s->SerializeShort((unsigned short *)&m_nShooter);
    s->SerializeInt(*(int *)&m_nSeed);
    SerializeDamagePos(s, (SDamagePos *)m_vPos);
    s->SerializeShort((unsigned short *)&m_nAttacker);
}

// Template and in-class members (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10015a10
// FUNCTION: SH3COLLISIONS 0x10015a20
// FUNCTION: SH3COLLISIONS 0x10015a30
// FUNCTION: SH3COLLISIONS 0x10015a40
// FUNCTION: SH3COLLISIONS 0x10015a50
// FUNCTION: SH3COLLISIONS 0x10015a60
// FUNCTION: SH3COLLISIONS 0x10015a70
// FUNCTION: SH3COLLISIONS 0x10015a80
// FUNCTION: SH3COLLISIONS 0x10015a90
// FUNCTION: SH3COLLISIONS 0x10015aa0
// FUNCTION: SH3COLLISIONS 0x10015ab0
// FUNCTION: SH3COLLISIONS 0x10015ac0
// FUNCTION: SH3COLLISIONS 0x10015ad0
// FUNCTION: SH3COLLISIONS 0x10015ae0
// FUNCTION: SH3COLLISIONS 0x10015af0
// FUNCTION: SH3COLLISIONS 0x10015b00
// FUNCTION: SH3COLLISIONS 0x10015b10
// FUNCTION: SH3COLLISIONS 0x10015b20
// TColCreator::GetCreator / GetName pairs
// FUNCTION: SH3COLLISIONS 0x10015b30
// FUNCTION: SH3COLLISIONS 0x10015b40
// FUNCTION: SH3COLLISIONS 0x10015b50
// GetType / GetObjectType (0x4D, 0x4E, 0x53)
// FUNCTION: SH3COLLISIONS 0x10015b60
// TColCreator::vf03
// FUNCTION: SH3COLLISIONS 0x10015b70
// FUNCTION: SH3COLLISIONS 0x10015bb0
// FUNCTION: SH3COLLISIONS 0x10015bf0
// FUNCTION: SH3COLLISIONS 0x10015c30
// FUNCTION: SH3COLLISIONS 0x10015c70
// FUNCTION: SH3COLLISIONS 0x10015cb0
// FUNCTION: SH3COLLISIONS 0x10015cf0
// FUNCTION: SH3COLLISIONS 0x10015d30
// FUNCTION: SH3COLLISIONS 0x10015d70
// ??_GTColCreator (0x4A-0x53)
// FUNCTION: SH3COLLISIONS 0x10015db0
// CColMsgStream::SerializeByte
// FUNCTION: SH3COLLISIONS 0x10015e20
// CColMsgStream::SerializeShort
// FUNCTION: SH3COLLISIONS 0x100169a0
// FUNCTION: SH3COLLISIONS 0x100169c0
// FUNCTION: SH3COLLISIONS 0x10016ae0
// FUNCTION: SH3COLLISIONS 0x10016bd0
// FUNCTION: SH3COLLISIONS 0x10016bf0
// FUNCTION: SH3COLLISIONS 0x10016c10
// FUNCTION: SH3COLLISIONS 0x10016d30
// FUNCTION: SH3COLLISIONS 0x10016e10
// FUNCTION: SH3COLLISIONS 0x10016ef0
// TColCreator::CreateObject
// FUNCTION: SH3COLLISIONS 0x100169e0
// FUNCTION: SH3COLLISIONS 0x10016b00
// FUNCTION: SH3COLLISIONS 0x10016c30
// FUNCTION: SH3COLLISIONS 0x10016d50
// FUNCTION: SH3COLLISIONS 0x10016e30
// message constructors
// FUNCTION: SH3COLLISIONS 0x10016a30
// GetRole
// FUNCTION: SH3COLLISIONS 0x10016a40
// GetPhysicalDest (7)
// FUNCTION: SH3COLLISIONS 0x10016a50
// FUNCTION: SH3COLLISIONS 0x10016b40
// FUNCTION: SH3COLLISIONS 0x10016cb0
// FUNCTION: SH3COLLISIONS 0x10016d90
// FUNCTION: SH3COLLISIONS 0x10016e70
// GetObjectType
// FUNCTION: SH3COLLISIONS 0x10016a60
// FUNCTION: SH3COLLISIONS 0x10016b50
// FUNCTION: SH3COLLISIONS 0x10016cc0
// FUNCTION: SH3COLLISIONS 0x10016da0
// FUNCTION: SH3COLLISIONS 0x10016e80
// ??_GTColMessage
// FUNCTION: SH3COLLISIONS 0x10016a80
// FUNCTION: SH3COLLISIONS 0x10016b70
// FUNCTION: SH3COLLISIONS 0x10016ce0
// FUNCTION: SH3COLLISIONS 0x10016dc0
// FUNCTION: SH3COLLISIONS 0x10016ea0
// ~TColMessage
// FUNCTION: SH3COLLISIONS 0x10016ac0
// FUNCTION: SH3COLLISIONS 0x10016ad0
// FUNCTION: SH3COLLISIONS 0x10016bb0
// FUNCTION: SH3COLLISIONS 0x10016bc0
// FUNCTION: SH3COLLISIONS 0x10016d20
// FUNCTION: SH3COLLISIONS 0x10016e00
// FUNCTION: SH3COLLISIONS 0x10016ee0
// FUNCTION: SH3COLLISIONS 0x100170a0
// FUNCTION: SH3COLLISIONS 0x10017140
// FUNCTION: SH3COLLISIONS 0x10017200
// ??_E adjustor thunks (IMessage)
// FUNCTION: SH3COLLISIONS 0x10016c80
// GetInterface
// FUNCTION: SH3COLLISIONS 0x10016f10
// FUNCTION: SH3COLLISIONS 0x10016fa0
// FUNCTION: SH3COLLISIONS 0x100170b0
// FUNCTION: SH3COLLISIONS 0x10017150
// FUNCTION: SH3COLLISIONS 0x10017170
// ??_G of the messages
// FUNCTION: SH3COLLISIONS 0x10016f30
// FUNCTION: SH3COLLISIONS 0x10016fc0
// FUNCTION: SH3COLLISIONS 0x10017030
// FUNCTION: SH3COLLISIONS 0x100170d0
// FUNCTION: SH3COLLISIONS 0x10017190
// message destructors
