// MipMapBias.h - sets the mipmap bias of its target (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\MipMapBias.h"; EngAlloc
// lines 26 (Clone) and 35 (CreateInstance) must stay).  Class names not attested.
#ifndef SH3CONTROLLERS_MIPMAPBIAS_H
#define SH3CONTROLLERS_MIPMAPBIAS_H
#include "SH3CtlCommon.h"

#define MIPMAPBIAS_CLASSID 0x3720E640

class MipMapBias : public sController
{
public:
    float m_fBias;                  // +0x40  "Bias"

    MipMapBias(sRuntimeInstance **list) : sController(list) { m_fBias = 0; }
    MipMapBias(MipMapBias &other) : sController(other) { m_fBias = other.m_fBias; }
    virtual ~MipMapBias() {}
    virtual unsigned int GetClassID() { return MIPMAPBIAS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MIPMAPBIAS_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    //
    //
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) MipMapBias(*this); }
};

class MipMapBiasClass : public CRuntimeProps
{
public:
    MipMapBiasClass();
    virtual unsigned int GetClassID() { return MIPMAPBIAS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) MipMapBias(list); }
};

#endif // SH3CONTROLLERS_MIPMAPBIAS_H
