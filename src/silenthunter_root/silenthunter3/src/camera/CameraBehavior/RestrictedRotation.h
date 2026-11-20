// RestrictedRotation.h - rotates its object (azimuth, elevation) inside limits, driven by the
// camera keys or towards a target (original name and directory: __FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\camera\camerabehavior\RestrictedRotation.h"; EngAlloc lines
// 24 and 46 must stay).
#ifndef CAMERABEHAVIOR_RESTRICTEDROTATION_H
#define CAMERABEHAVIOR_RESTRICTEDROTATION_H
#include "CBCommon.h"

#define RESTRICTEDROTATION_CLASSID 0x3A7FF888

class CRestrictedRotation : public sController
{
public:
    CRestrictedRotation(sRuntimeInstance **list, sObject *owner = 0);
    CRestrictedRotation(CRestrictedRotation &other); virtual ~CRestrictedRotation() {}
    virtual unsigned int GetClassID() { return RESTRICTEDROTATION_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == RESTRICTEDROTATION_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    void Init();
    void SetFromTarget();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CRestrictedRotation(*this); }

    bool         m_bInit;           // +0x40
    sAutoPointer m_Target;          // +0x44  message 0xCE48E026 (if Targetable)
    float        m_fAzMin, m_fAzMax;            // +0x70  "Azimunth" Min/Max [deg] (-180, 180)
    float        m_fAz, m_fAzSpeed, m_fAzInput; // +0x78
    float        m_fElMin, m_fElMax;            // +0x84  "Elevation" Min/Max [deg] (-10, 70)
    float        m_fEl, m_fElSpeed, m_fElInput; // +0x8C
    bool         m_bTargetable;     // +0x98  "Targetable"
    bool         m_bTight;          // +0x99  "Tight"
};

class CRuntimeRestrictedRotation : public CRuntimeProps
{
public:
    CRuntimeRestrictedRotation();
    virtual unsigned int GetClassID() { return RESTRICTEDROTATION_CLASSID; }
    // The runtime class "RestrictedRotation" (category 1000); properties and behaviour are
    // described in RestrictedRotation.cpp.  0xCE48E025 answers the current azimuth (float,
    // radians); 0xCE48E02B centres the view.
    // (These lines keep CreateInstance's EngAlloc on its original line, 46.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CRestrictedRotation(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_RESTRICTEDROTATION_H
