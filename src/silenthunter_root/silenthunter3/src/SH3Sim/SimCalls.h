// SimCalls.h - two calls SH3Sim makes through a vftable slot with its own declaration (ours, cleanup C5; FITTED).
// CSimSea: the game's sea, CGameSim::m_water (a CWaterObject, game/WaterObject.h): slot 17 the water height at
// (x, z).  Called through the member, CWaterObject::GetHeight would bind directly to sh3.exe's function (the
// object's type is known); the original calls slot 17 through the vftable.
// CSimIDFind: MessageNet's IIDManager::FindObject (slot 21) with the ID passed as one dword (SIDNet's copy
// constructor is an import SH3Sim does not use).
#ifndef SH3SIM_SIMCALLS_H
#define SH3SIM_SIMCALLS_H

class CSimSea
{
public:
    virtual void S00() = 0; virtual void S01() = 0; virtual void S02() = 0; virtual void S03() = 0;
    virtual void S04() = 0; virtual void S05() = 0; virtual void S06() = 0; virtual void S07() = 0;
    virtual void S08() = 0; virtual void S09() = 0; virtual void S10() = 0; virtual void S11() = 0;
    virtual void S12() = 0; virtual void S13() = 0; virtual void S14() = 0; virtual void S15() = 0;
    virtual void S16() = 0;
    virtual float Height(float x, float z) = 0;                            // 17
};

struct CSimIDFind
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19();
    virtual void v20();
    virtual IBaseObject *FindObject(SSimID id);                            // 21
};

#endif
