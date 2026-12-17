// CPPlayerHull.h -- PlayerHull(): the player boat's ColisionableObject for the Stiebler patch code (CPStieblerCmd,
// CPStieblerSim; each had a copy). Each file includes it where its own copy stood, inside its anonymous
// namespace (a plain function there, as the copies were), after Sim() (CPSimAccess.h) and with
// ColisionableObject declared.
#ifndef COMMUNITYPATCHES_CPPLAYERHULL_H
#define COMMUNITYPATCHES_CPPLAYERHULL_H

// SH3Collisions/ColisionableObject.h: +0xb4 the full hit points, +0xb8 the remaining ones (m_fMaxHitPoints).
// Reached as the patches (and the Fido cave) do: the scene loader's root object, its first controller,
// that controller's +0x4c (SH3Collisions' CPCollisions and CPHsieCrew's U-tanker resupply read the same +0x4c).
// C11: the one offset left here.  The controller is, by the evidence, the player's ShipDamageState
// (SH3Collisions/ShipDamageState.cpp, CShipDamageState::m_pColObject at +0x4c): CInteriorSMProxy::Action
// (EffectManagers 0x10003a90) creates it with sRuntimeClass::Create("ShipDamageState", &sector->controllers)
// on the player sub's first class-9 ancestor (sSector: the world root), which puts it first in that list, and
// EffectManagers' IDamageState view reads the same hull at +0x4c (+0xb4 / +0xb8).  CShipDamageState has no
// header (it is declared in ShipDamageState.cpp, SH3Collisions); with one, this reads
// ((CShipDamageState*)b)->m_pColObject.  Whether nothing else is ever linked in front of it is not settled.
ColisionableObject* PlayerHull()
{
    if (!g_pSim || !Sim()->m_loader)
        return 0;
    sObject* a = Sim()->m_loader->root;
    if (!a)
        return 0;
    sController* b = a->controllers;
    return b ? *(ColisionableObject**)((char*)b + 0x4c) : 0;
}

#endif
