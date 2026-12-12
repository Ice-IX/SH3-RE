// VisualDamageManager.cpp - EnvSim.act, 0x10013c20-0x10013e9c (no __FILE__ of its own; the header
// is attested).  The runtime class is a plain sRuntimeClass (dynamic initializer 0x10014790, atexit
// 0x100149a0); its ??_G is folded (ICF) with GlobalWind's.  The listener base (SH3Collisions' IExplosive,
// vftable 0x100199c4): the manager registers with the collision manager's hit listener registry
// (SH3ColManager, MSG_GET_COLMGR; as CGameInfo does in sh3.exe) and hands every hit to the VisualDamage
// controllers of the hit object and of its first child.
#include "VisualDamageManager.h"

VisualDamageManagerClass g_VisualDamageManagerClass;

// FUNCTION: ENVSIM 0x10013c20
unsigned int VisualDamageManager::GetClassID() { return VISUALDAMAGEMANAGER_CLASSID; }

// FUNCTION: ENVSIM 0x10013c30
bool VisualDamageManager::IsKindOf(unsigned int classID) { return classID == VISUALDAMAGEMANAGER_CLASSID || sController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10013c60
sRuntimeClass *VisualDamageManager::GetRuntimeClass() { return &g_VisualDamageManagerClass; }

// FUNCTION: ENVSIM 0x10013c70
bool VisualDamageManager::OnHit(SRayHit *ev)
{
    // the hit's source is the projectile; its parent holds the ammunition data
    sObject *src = ((sObject *)ev->m_pSource)->parent;
    if (!src)
        return true;
    sAmmoDamageInfo *em = (sAmmoDamageInfo *)src->HFindByID(0, AMMODAMAGEINFO_CLASSID, 3, 0);
    if (!em)
        return true;
    float level = em->m_fEF;
    if (level == 0.0f)
        return true;
    VisualDamage *vd = (VisualDamage *)ev->m_pObject->HFindByID(0, VISUALDAMAGE_CLASSID, 3, 0);
    if (vd)
        vd->OnHit(ev, level);
    if (ev->m_pObject->child) {
        vd = (VisualDamage *)ev->m_pObject->child->HFindByID(0, VISUALDAMAGE_CLASSID, 3, 2);
        if (vd)
            vd->OnHit(ev, level);
    }
    return true;
}

// FUNCTION: ENVSIM 0x10013d80
VisualDamageManager::VisualDamageManager(sRuntimeInstance **list, sRefTarget *owner) : sController(list)
{
    m_pOwner = owner;
    if (owner) {
        sRuntimeInstance *src = owner->subObjects->FindByID(0, COLMANAGER_CLASSID, 0);
        if (src) {
            IHitListeners *s = (IHitListeners *)src->Message(MSG_GET_COLMGR, 0, 0);
            if (s)
                s->Register(this);
        }
    }
}

// FUNCTION: ENVSIM 0x10013df0
VisualDamageManager::~VisualDamageManager()
{
    if (m_pOwner) {
        sRuntimeInstance *src = m_pOwner->subObjects->FindByID(0, COLMANAGER_CLASSID, 0);
        if (src) {
            IHitListeners *s = (IHitListeners *)src->Message(MSG_GET_COLMGR, 0, 0);
            if (s)
                s->Unregister(this);
        }
    }
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10013d00
// [thunk] ??_EVisualDamageManager (IExplosive vftable)
// FUNCTION: ENVSIM 0x10013d10
// ??_GIExplosive
// FUNCTION: ENVSIM 0x10013d30
// VisualDamageManager::Clone
// FUNCTION: ENVSIM 0x10013e50
// VisualDamageManagerClass::CreateInstance
// FUNCTION: ENVSIM 0x10013e80
// ??_GVisualDamageManager
// FUNCTION: ENVSIM 0x10013c10
// IExplosive::OnHit (ICF with OnCollision; placed at the end of VisualDamage.cpp)
