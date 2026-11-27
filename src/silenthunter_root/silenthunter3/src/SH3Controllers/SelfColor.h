// SelfColor.h - the "SelfColor" render controller: the first material of its target takes the
// colour of a list entry chosen by a game variable (the "LI_*" interior lights) (original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\SelfColor.h";
// EngAlloc lines 25 (Clone) and 50 (CreateInstance) must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_SELFCOLOR_H
#define SH3CONTROLLERS_SELFCOLOR_H
#include "SH3CtlCommon.h"

#define SELFCOLOR_CLASSID 0xE1EB5228
struct SelfColorEntry;

class SelfColor : public sRenderController
{
public:
    bool  m_bInit;                  // +0x40
    int   m_nVariable;              // +0x44  "Variable"
    int  *m_pVariable;              // +0x48  &s_pVariables[m_nVariable]
    int   m_nColors;                // +0x4C  "ColorsList" count
    SelfColorEntry *m_pColors;      // +0x50  "ColorsList"
    static int *s_pVariables;       static int s_nLive;   // the game's light variables (SetVariables); COL-93: live instances

    SelfColor(sRuntimeInstance **list) : sRenderController(list)
    { m_bInit = false; m_nVariable = 0; m_pVariable = 0; m_nColors = 0; m_pColors = 0; s_nLive++; }
    SelfColor(SelfColor &other);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) SelfColor(*this); }
    virtual ~SelfColor() { void *p = m_pColors; ReleaseVariables(); EngFree(p); }   static void ReleaseVariables();   // COL-93 (SelfColor.cpp)
    virtual unsigned int GetClassID() { return SELFCOLOR_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SELFCOLOR_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void SetVariables(int *vars) { s_pVariables = vars; }
};

// one "Color" list entry (0x18 bytes)
struct SelfColorEntry
{
    int   r, g, b, a;               // +0x00 "Red", "Green", "Blue", "Alpha"
    float strength;                 // +0x10 "Strength"
    unsigned int packed;            // +0x14 RGBA packed by Action
    SelfColorEntry() { r = g = b = a = packed = 0; strength = 0; }
};

class SelfColorClass : public CRuntimeProps
{
public:
    SelfColorClass();
    virtual unsigned int GetClassID() { return SELFCOLOR_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) SelfColor(list); }
};

#endif // SH3CONTROLLERS_SELFCOLOR_H
