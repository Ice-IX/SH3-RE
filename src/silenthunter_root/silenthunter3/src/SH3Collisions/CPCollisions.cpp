// CPCollisions.cpp -- community-patch features of SH3Collisions.act (docs/community-patches/N4.md; the
// interface: ../CommunityPatches/CPInterface.h, docs/community-patches/NATIVE_DLLS.md).
//
// hsie.collision_damage (H.sie's "Collision Damages Fix", GWX's SH3Collisions.act cave 0x10018050 in
// sAmmoDamageInfo::GetDamage): the effective force of the hull hit of a ship-ship collision on the player's
// boat is multiplied by [HSie] CollisionDamageFactor before GetDamage's falloff and armor test.
//
// GWX recognises that call by the stack: [esp+0x1c0] == 0x004d741f (SH3ColManager::Action entered from
// CGameSim::Action's m_colManager->Action) selects the frame chain SH3ColManager::Action -> listener call ->
// SH3CollisionEffects::OnCollision -> ColisionableObject::HitDamage (its hull GetDamage call, the only call
// site at that depth), and edi (HitDamage's `this`) must be the player's ColisionableObject, reached as
// g_pSim +0xc4 (m_loader) +0x2240 (World()) +0x24 (first controller) +0x4c.  Natively the same events are
// selected on the path itself, without a return address:
//   * OnCollision passes its SH3CollisionEffects as HitDamage's second argument (`zones`, which HitDamage
//     never reads; 0 with the feature off, and 0 from every other type-3 caller: OnImpact);
//   * HitDamage, for type 3 with that argument, calls CPCol_HullBegin before its hull GetDamage call and
//     clears g_cpColScaled after it;
//   * GetDamage multiplies m_fEF by the factor when `this` is g_cpColScaled.
// The player test uses the SH3CollisionEffects' object (m_pObject, +0x1c): the owner the collision manager
// was created with, i.e. the CGameSim (game/scene.cpp: Create("SH3ColManager", &subObjects, this); the
// manager's ctor creates SH3CollisionEffects with the same owner).  That CGameSim is g_pSim
// (CMisUnitsConfig's ctor stores the CGameSim it is given, created by the same CGameSim ctor), so the chain
// below reads the same pointers GWX's cave reads.
#include "../Kernel/Kernel.h"
#include "../CommunityPatches/CPInterface.h"
#include "SH3CollisionEffects.h"   // SH3CollisionEffects::m_pObject
#include "../Sim/SimScene.h"        // CGameSim, CSceneLoader
#include "ShipDamageState.h"         // CShipDamageState::m_pColObject

// &options->collisionDamageFactor when the exe provides the interface and the factor is not the vanilla
// 1.0, else 0 (the feature is off and every hooked function takes the original's path).  Set once when the
// plugin loads (the .act plugins load after the exe's start-up has read communitypatches.ini).
static const float *CPCol_Init()
{
    const CPInterface *cp = CPFindInterface();
    if (cp && cp->options->collisionDamageFactor != 1.0f)
        return &cp->options->collisionDamageFactor;
    return 0;
}
const float *g_cpColFactor = CPCol_Init();

// The sAmmoDamageInfo whose GetDamage scales its effective force (HitDamage's hull call only), else 0.
void *g_cpColScaled = 0;

// source: OnCollision's SH3CollisionEffects (HitDamage's second argument); col: the damaged
// ColisionableObject; ammo: the collision's sAmmoDamageInfo.  Arms the scaling when col is the player's.
void CPCol_HullBegin(void *source, void *col, void *ammo)
{
    CGameSim *sim = (CGameSim *)*((SH3CollisionEffects *)source)->m_pObject.ref;   // (sAutoPointer::Get)
    CSceneLoader *l = sim ? sim->m_loader : 0;
    sObject *w = l ? l->World() : 0;
    CShipDamageState *c = w ? (CShipDamageState *)w->controllers : 0;   // the world's first controller
    // Its + 0x4C is the player's ColisionableObject (GWX's cave reads the same pointer): the controller is the
    // CShipDamageState that EffectManagers creates at the head of the controller list of the player submarine's
    // first sSector ancestor, the world here (ShipDamageState.h; read unchecked, as the cave does).
    char *p = c ? (char *)c->m_pColObject : 0;
    if (p && p == col)
        g_cpColScaled = ammo;
}
