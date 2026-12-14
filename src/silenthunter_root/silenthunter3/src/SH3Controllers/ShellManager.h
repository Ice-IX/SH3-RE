// ShellManager.h - "ShellUserData" (the gun position a shell manager links to) and its exported
// configurator TConfiguratorCtl<CShellUserData, ...> (name attested by __FILE__).  Only the user
// data and the configurator are reconstructed; the header's other contents are not
// known.
#ifndef SH3CONTROLLERS_SHELLMANAGER_H
#define SH3CONTROLLERS_SHELLMANAGER_H
#include "SH3CtlCommon.h"

#define SHELLUSERDATA_CLASSID     0x7AA4BBEE
#define SHELLUSERDATA_CFG_CLASSID 0x02AAF9D3

class CShellUserData : public sController
{
public:
    int m_nGunPos;                  // +0x40  "GunPos"

    CShellUserData(sRuntimeInstance **list) : sController(list) {}
    CShellUserData(CShellUserData &other) : sController(other) { m_nGunPos = other.m_nGunPos; }
    virtual ~CShellUserData() {}
    virtual unsigned int GetClassID() { return SHELLUSERDATA_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SHELLUSERDATA_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
// m_nGunPos: Gun_None = -1, Gun_DeckGun, Gun_PortGun, Gun_StarbGun,
// Gun_MainFlak, Gun_MainFlak1, Gun_MainFlak2 (ShellManager.cpp).  It is not initialised by
// the (list) constructor; the property load sets it.
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CShellUserData(*this); }
};

class CRuntimeShellUserData : public CRuntimeProps
{
public:
    CRuntimeShellUserData();
    virtual unsigned int GetClassID() { return SHELLUSERDATA_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) CShellUserData(list); }
};

#endif // SH3CONTROLLERS_SHELLMANAGER_H
