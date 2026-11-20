// InteriorLight.h - "InteriorLight" (day/night colour of a submarine interior light) and
// "InsertLight" (moves a light into the controllers of its sector) (original name and directory:
// __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\InteriorLight.h";
// EngAlloc lines 28, 37, 62 and 71 must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_INTERIORLIGHT_H
#define SH3CONTROLLERS_INTERIORLIGHT_H
#include "SH3CtlCommon.h"

#define INTERIORLIGHT_CLASSID 0x37B8B33C
#define INSERTLIGHT_CLASSID   0x3AF52641

// The environment state the light follows (passed as the instance's id0; FITTED layout)
struct IntLightEnv { char _pad0[0xC]; int mode; int mode2; char _pad14[0x80C - 0x14]; sObject *sun; };

class InteriorLight : public sController
{
public:
    IntLightEnv  *m_pEnv;           // +0x40
    unsigned int  m_nColor[2];      // +0x44  "DayLightColor", "NightLightColor"
    unsigned char m_cNight;         // +0x4C  0xFF = not set yet

    InteriorLight(sRuntimeInstance **list, IntLightEnv *env) : sController(list) { m_pEnv = env; m_nColor[0] = 0xA0A0A0FF; m_nColor[1] = 0xFF0000FF; m_cNight = 0xFF; }
    __forceinline InteriorLight(InteriorLight &o) : sController(o) { m_pEnv = o.m_pEnv; m_nColor[0] = o.m_nColor[0]; m_nColor[1] = o.m_nColor[1]; m_cNight = 0xFF; }   // FITTED __forceinline
    virtual ~InteriorLight() {}
    virtual unsigned int GetClassID() { return INTERIORLIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == INTERIORLIGHT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) InteriorLight(*this); }
    virtual void Action(float dt);
};

class InteriorLightClass : public CRuntimeProps
{
public:
    InteriorLightClass();
    virtual unsigned int GetClassID() { return INTERIORLIGHT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) InteriorLight(list, (IntLightEnv *)id0); }
};

class InsertLight : public sController
{
public:
    bool         m_bInserted;       // +0x40
    sAutoPointer m_Target;          // +0x44

    InsertLight(sRuntimeInstance **list) : sController(list) { m_bInserted = false; }
    InsertLight(InsertLight &o) : sController(o) { m_bInserted = false; }
    virtual __forceinline ~InsertLight()   // FITTED __forceinline
    {
        if (m_bInserted)
            sCamera::dLightState++;
    }
    virtual unsigned int GetClassID() { return INSERTLIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == INSERTLIGHT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    // InsertLight moves itself between the light's sub-objects and the controller list of the
    // light's sector (InteriorLight.cpp); m_Target clears `target` when the light is deleted.
    // The destructor bumps sCamera::dLightState once more if it was still inserted.
    //
    // (These comment lines keep Clone's EngAlloc on its original line, 62.)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) InsertLight(*this); }
};

class InsertLightClass : public sRuntimeClass
{
public:
    InsertLightClass() : sRuntimeClass("InsertLight", 0, (RuntimeCategory)1000) {}
    virtual unsigned int GetClassID() { return INSERTLIGHT_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) InsertLight(list); }
};

#endif // SH3CONTROLLERS_INTERIORLIGHT_H
