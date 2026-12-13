// CPPlayerHull.h -- PlayerHull(): the player boat's ColisionableObject for the Stiebler patch code (CPStieblerCmd,
// CPStieblerSim; each had a copy). Each file includes it where its own copy stood, inside its anonymous
// namespace (a plain function there, as the copies were), after Sim() (CPSimAccess.h) and with
// ColisionableObject declared.
#ifndef COMMUNITYPATCHES_CPPLAYERHULL_H
#define COMMUNITYPATCHES_CPPLAYERHULL_H

// SH3Collisions/ColisionableObject.h: +0xb4 the full hit points, +0xb8 the remaining ones (m_fMaxHitPoints).
// Reached as the patches (and the Fido cave) do: the scene loader's root object, its first controller,
// that controller's +0x4c (the controller's class is not identified; SH3Collisions' CPCollisions reads the
// same +0x4c).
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
