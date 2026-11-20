// MisSelection.cpp -- selection of a contact and of one of its "selection points"
// (aim points on the target model), used by the attack/TDC views.  sh3.exe; line numbers matter up to the __LINE__ user at 164.
#include "MisSelection.h"

sAutoList* g_SelPoints;          // 0x5547d0
sAutoList* g_FullSelNodes;       // 0x5547d4 (all selection points of the contacts)
SelNode* g_pAimPoint;            // 0x5547d8
float g_LocalAimPoint[3];           // 0x5547dc
sUnitContact* g_pHighlighted;    // 0x5547e8
sUnitContact* g_pSourceContact;     // 0x5547ec
sUnitContact* g_pAimedContact;     // 0x5547f0
SGunContact* g_pDeckTarget;   // 0x5547f4 (GunTargets.h; the contacts are sUnitContacts here)
SGunContact* g_pAAGunTarget;     // 0x5547f8
int g_nFireParam;          // 0x5547fc
int g_nSelFlakParam;          // 0x554800
int g_nSelPart = -1;            // 0x53d0c8

// FUNCTION: SH3 0x004b8520
SelEntry::SelEntry(SelObject* obj, sAutoList** list)
    : sRuntimeInstance(obj ? (sRuntimeInstance**)((char*)obj + 0x20) : 0), m_node(list)
{
    m_node.m_pOwner = this;
}

// FUNCTION: SH3 0x004b8580
SelEntry::~SelEntry()
{
    if (g_pAimPoint == &m_node) {
        for (g_pAimPoint = (SelNode*)g_SelPoints; g_pAimPoint; g_pAimPoint = (SelNode*)g_pAimPoint->next) {
            if (g_pAimPoint != &m_node && g_pAimPoint->m_pPoint &&
                g_pAimPoint->m_pPoint->GetInfo()->m_id == g_nSelPart)
                break;
        }
    }
    Remove();
    m_node.Remove();
}

// FUNCTION: SH3 0x004b8600
SelTarget::SelTarget() : sRefTarget(0)
{
    m_pObject = 0;
}

// Inlined into ??_GSelTarget (0x4b8bb0); the out-of-line copy is dropped by the linker.  FITTED place (emission
// order): defined before Selection_OnTargetDeleted it is an end-phase function, so ??_GSelTarget comes after GetWorldPos.
void Selection_OnTargetDeleted(SelTarget* t);
SelTarget::~SelTarget() { Selection_OnTargetDeleted(this); }

// FUNCTION: SH3 0x004b8620
SelObject* GetSelectedTargetObject()
{
    if (g_pAimedContact && g_pAimedContact->m_pHolder && g_pAimedContact->m_pHolder->m_pTarget)
        return g_pAimedContact->m_pHolder->m_pTarget->m_pObject;
    return 0;
}

// FUNCTION: SH3 0x004b8650
void Selection_OnContactRemoved(sUnitContact* c)
{
    if (g_pSourceContact == c)
        g_pSourceContact = 0;
    if (g_pAimedContact == c)
        g_pAimedContact = 0;
    if ((sUnitContact*)g_pDeckTarget == c) {
        g_pDeckTarget = 0;
        SendCommand(0xff, 0, 0, 0);
    }
    if ((sUnitContact*)g_pAAGunTarget == c) {
        g_pAAGunTarget = 0;
        SendCommand(0x10a, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x004b86c0
void Selection_OnTargetDeleted(SelTarget* t)
{
    if (g_pSourceContact && g_pSourceContact->m_pHolder && g_pSourceContact->m_pHolder->m_pTarget == t)
        g_pSourceContact = 0;
    if (g_pAimedContact && g_pAimedContact->m_pHolder && g_pAimedContact->m_pHolder->m_pTarget == t)
        g_pAimedContact = 0;
    if (g_pDeckTarget && ((sUnitContact*)g_pDeckTarget)->m_pHolder && ((sUnitContact*)g_pDeckTarget)->m_pHolder->m_pTarget == t) {
        g_pDeckTarget = 0;
        SendCommand(0xff, 0, 0, 0);
    }
    if (g_pAAGunTarget && ((sUnitContact*)g_pAAGunTarget)->m_pHolder && ((sUnitContact*)g_pAAGunTarget)->m_pHolder->m_pTarget == t) {
        g_pAAGunTarget = 0;
        SendCommand(0x10a, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x004b8770
CMisSelection::CMisSelection(char* view, int a)
{
    m_pView = view;
    m_00 = a;
    g_pSourceContact = g_pAimedContact = (sUnitContact*)(g_pDeckTarget = g_pAAGunTarget = 0);
}

// FUNCTION: SH3 0x004b87a0
void CMisSelection::Destroy()   // the destructor in effect (was the free Selection_Reset): ~CSubTargeting calls it with the selection in ecx and frees it; no member is read. A member named as MisTargeting declares it (a real `~CMisSelection` moves ~CSubTargeting in MisTargeting's emission order)
{
    g_pHighlighted = 0;
    g_pSourceContact = 0;
    g_pAimedContact = 0;
    g_pDeckTarget = 0;
    g_pAAGunTarget = 0;
    g_nSelFlakParam = 0;
    g_nFireParam = 0;
}

// ---------------------------------------------------------------------------
// Selection points of a 3d object
// ---------------------------------------------------------------------------







































// FUNCTION: SH3 0x004b87d0
int Selection_AddPoints(sAutoList** list, SelPointSet* set, SelObject* obj, bool onlySelectable)
{
    if (!set || !obj)
        return 0;
    int count = 0;
    for (int i = 0; i < set->GetPointCount(); i++) {
        SelPoint* pt = &set->m_points[i];
        if (onlySelectable && !pt->GetInfo()->m_bSelectable)
            continue;
        SelEntry* e = new (EngAlloc(sizeof(SelEntry), __FILE__, __LINE__)) SelEntry(obj, list);
        e->m_node.m_pPoint = pt;
        e->m_node.m_pObject = obj;
        count++;
    }
    return count;
}

// FUNCTION: SH3 0x004b8880
int CMisSelection::GetPart()
{
    return g_nSelPart;
}

// FITTED order (emission order): Selection_Set and SelectPart are defined before the functions they call.
void Selection_AddObjectTree(sAutoList** list, SelObject* obj, bool onlySelectable);
// FITTED (emission order): scene-node accessors defined at the end of the file (later IL), which makes
// AddObjectTree, Update and GetWorldPos end-phase functions as in sh3.exe.
inline SelPointSet* SelPointSetOf(SelObject* obj);
inline float* SelWorldMatrix(SelObject* obj);

// Set one of the selection slots: kind 1 the source contact of the TDC (its selection points
// are collected; refused while a contact is aimed at), 2 the aimed contact (also becomes the
// source; 0 releases it), 3 the deck gun target, 4 the AA gun target (with their parameters).
// FUNCTION: SH3 0x004b8bf0
void Selection_Set(sUnitContact* c, int kind, int param)
{
    switch (kind) {
    case 1:
        if (g_SelPoints && g_pSourceContact == c)
            return;
        if (g_pAimedContact)
            return;
        while (g_SelPoints) {
            if (((SelNode*)g_SelPoints)->m_pOwner)
                delete ((SelNode*)g_SelPoints)->m_pOwner;
        }
        g_nSelPart = -1;
        if (c && c->m_pHolder && g_pContactsMgr->SelectContact((SContactUnit*)c->m_pUnit)) {
            Selection_AddObjectTree(&g_SelPoints, c->m_pHolder->m_pTarget->m_pObject, true);
            g_pSourceContact = c;
            return;
        }
        g_pSourceContact = 0;
        g_pAimPoint = 0;
        g_pContactsMgr->SelectContact(0);
        return;
    case 2:
        if (g_pAimedContact == c)
            return;
        if (c) {
            g_pAimedContact = 0;
            Selection_Set(c, 1, 0);
            g_nSelPart = -1;
            g_pAimPoint = 0;
        }
        g_pAimedContact = c;
        return;
    case 3:
        g_pDeckTarget = (SGunContact*)c;
        g_nFireParam = param;
        return;
    case 4:
        g_pAAGunTarget = (SGunContact*)c;
        g_nSelFlakParam = param;
        return;
    }
}

// FUNCTION: SH3 0x004b8d40
void CMisSelection::SelectPart(int part, float a, float b)
{
    g_nSelPart = part;
    Update(a, b);
}

// FUNCTION: SH3 0x004b88d0
void Selection_AddObjectTree(sAutoList** list, SelObject* obj, bool onlySelectable)
{
    if (!obj)
        return;
    Selection_AddPoints(list,
        SelPointSetOf(obj),
        obj, onlySelectable);
    for (SelObject* child = *(SelObject**)((char*)obj + 0x30); child;
         child = *(SelObject**)((char*)child + 0x34))
        Selection_AddObjectTree(list, child, onlySelectable);
}

// Pick the aim point: of the selection points with the selected part id, the one closest to
// the viewer becomes g_pAimPoint and its position in the target's model space is kept in
// g_LocalAimPoint (so it moves with the target).  Without a part the aim point is the target's
// origin, or (a, b) * 0.1 when the target's displayed class is not its real class.
// FUNCTION: SH3 0x004b8920
// (pos + off through a double local, see below)
void CMisSelection::Update(float a, float b)
{
    if (!g_pAimedContact)
        g_nSelPart = -1;
    if (g_nSelPart == -1 || (g_pSourceContact && g_pSourceContact->m_114 != g_pSourceContact->m_118)) {
        g_pAimPoint = 0;
        if (g_nSelPart != -1) {
            if (a != 0.0f || b != 0.0f) {
                g_LocalAimPoint[0] = 0.0f;
                g_LocalAimPoint[1] = b * 0.1f;
                g_LocalAimPoint[2] = a * 0.1f;
            }
            return;
        }
    } else {
        float* myPos = (float*)(*(char**)(m_pView + 0x2c) + 0x90);
        float best = 3.4028235e38f;
        for (SelNode* n = (SelNode*)g_SelPoints; n; n = (SelNode*)n->next) {
            if (n->m_pPoint && n->m_pPoint->GetInfo()->m_id == g_nSelPart) {
                float* pos = n->m_pObject->m_pos;
                float* off = n->m_pPoint->m_pShape->GetOffset();
                float p[3];
                { double t = pos[0]; p[0] = t + off[0]; }   // FITTED (hA2): a double copy of pos[k] is
                { double t = pos[1]; p[1] = t + off[1]; }   // loaded first (cl commutes the float sum otherwise)
                { double t = pos[2]; p[2] = t + off[2]; }
                p[0] -= myPos[0];
                p[1] -= myPos[1];
                p[2] -= myPos[2];
                float d = p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
                if (best > d) {
                    best = d;
                    g_pAimPoint = n;
                }
            }
        }
        if (g_pAimPoint && g_pAimPoint->m_pObject && g_pAimPoint->m_pPoint) {
            TransformPoint(g_LocalAimPoint, (Transform3D*)((char*)g_pAimPoint->m_pObject + 0x6c),
                           g_pAimPoint->m_pPoint->m_pShape->GetOffset());
            VectorInverseTransform(g_LocalAimPoint,
                *(Transform3D*)SelWorldMatrix(g_pSourceContact->m_pHolder->m_pTarget->m_pObject),
                g_LocalAimPoint);
            return;
        }
    }
    g_LocalAimPoint[2] = 0.0f;
    g_LocalAimPoint[1] = 0.0f;
    g_LocalAimPoint[0] = 0.0f;
}

// World (map) position of the aim point: render units are 1/10 of map units, hence the * 10.
// FUNCTION: SH3 0x004b8b10
// (x and z: org[k] through a double local, as in 0x4b8920)
bool Selection_GetWorldPos(CEarthCoords* out)
{
    if (g_nSelPart == -1 || !g_pSourceContact || !g_pSourceContact->m_pHolder ||
        !g_pSourceContact->m_pHolder->m_pTarget)
        return false;
    float v[3];
    TransformPoint(v, (Transform3D*)SelWorldMatrix(g_pSourceContact->m_pHolder->m_pTarget->m_pObject), g_LocalAimPoint);
    float* org = (float*)(g_pSim->m_pWorld->m_pCamera + 0x5c);
    { double o = org[0]; out->m_dX = (v[0] + o) * 10.0; }
    out->m_fY = (v[1] + org[1]) * 10.0f;   // FITTED (hA2): x and z add a double copy of org[k] (loaded first)
    { double o = org[2]; out->m_dZ = (v[2] + o) * 10.0; }
    out->NormalizeCoords();
    return true;
}

// FUNCTION: SH3 0x004b8bb0
//   SelTarget::`scalar deleting destructor' (~SelTarget, defined after the ctor, inlined)

// Compiler-generated scalar deleting destructors (emitted with the vtables):
// FUNCTION: SH3 0x004b8890
//   SelNode::`scalar deleting destructor'
// FUNCTION: SH3 0x004b88b0
//   SelEntry::`scalar deleting destructor'

// The scene-node accessors used above (FITTED, emission order; see their declarations).
inline SelPointSet* SelPointSetOf(SelObject* obj)
{
    return (SelPointSet*)(*(sRuntimeInstance**)((char*)obj + 0x20))->FindByID(0, 0x1d477b17, 0);
}

inline float* SelWorldMatrix(SelObject* obj)
{
    return (float*)((char*)obj + 0x6c);
}
