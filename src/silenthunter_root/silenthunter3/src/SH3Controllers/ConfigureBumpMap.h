// ConfigureBumpMap.h - the "ConfigureBumpMap" user data: bump map parameters for the body, head,
// eyes and helmet of a crew figure.  EngAlloc lines 28 and 36 must stay.  Names not attested.
#ifndef SH3CONTROLLERS_CONFIGUREBUMPMAP_H
#define SH3CONTROLLERS_CONFIGUREBUMPMAP_H
#include "BumpMap.h"

#define CONFIGUREBUMPMAP_CLASSID 0x3EA579E4

class ConfigureBumpMap : public sRuntimeInstance
{
public:
    BumpParams m_Body;              // +0x18
    BumpParams m_Head;              // +0x48
    BumpParams m_Eyes;              // +0x78
    BumpParams m_Helm;              // +0xA8

    ConfigureBumpMap(sRuntimeInstance **list, unsigned int id);
    ConfigureBumpMap(ConfigureBumpMap &other);
    virtual unsigned int GetClassID() { return CONFIGUREBUMPMAP_CLASSID; }
    virtual bool IsKindOf(unsigned int id)
    { return id == CONFIGUREBUMPMAP_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
//
//
//
//
//
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ConfigureBumpMap(*this); }
};
class ConfigureBumpMapClass : public CRuntimeProps
{
public:
    ConfigureBumpMapClass();
    virtual unsigned int GetClassID() { return CONFIGUREBUMPMAP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) ConfigureBumpMap(list, id0); }
};

#endif // SH3CONTROLLERS_CONFIGUREBUMPMAP_H
