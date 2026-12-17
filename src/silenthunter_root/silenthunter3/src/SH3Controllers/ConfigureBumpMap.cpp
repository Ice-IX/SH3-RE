// ConfigureBumpMap.cpp - "ConfigureBumpMap" (SH3Controllers.act).
#include "ConfigureBumpMap.h"

// FUNCTION: SH3CONTROLLERS 0x10005190
ConfigureBumpMapClass::ConfigureBumpMapClass()
{
    ExportClass("ConfigureBumpMap", "ConfigureBumpMap User Data.", (RuntimeCategory)1002,
// User data (category 1002) holding four complete BumpMap parameter sets, one each for the body,
// head, eyes and helmet of a crew figure; each group has the BumpMap properties (BumpMap.cpp,
// BumpParamsProps: light direction, ambient/parallel colours and scales, specular, back light,
// Inverse, UTangent) with the BumpMap defaults.  This TU only stores them; which code reads
// the four sets (presumably when the crew models' BumpMap controllers are set up) is not part
// of this plugin and not known here.
        new(__FILE__, __LINE__) CGroupProp("Body", "Bump map parameters for body", 0, BumpParamsProps((int)offsetof(ConfigureBumpMap, m_Body)),
        new(__FILE__, __LINE__) CGroupProp("Head", "Bump map parameters for head", 0, BumpParamsProps((int)offsetof(ConfigureBumpMap, m_Head)),
        new(__FILE__, __LINE__) CGroupProp("Eyes", "Bump map parameters for eyes", 0, BumpParamsProps((int)offsetof(ConfigureBumpMap, m_Eyes)),
        new(__FILE__, __LINE__) CGroupProp("Helm", "Bump map parameters for helmet", 0, BumpParamsProps((int)offsetof(ConfigureBumpMap, m_Helm)), 0)))));
}
ENG_ASSERT_OFFSET(ConfigureBumpMap, m_Body, 0x18);
ENG_ASSERT_OFFSET(ConfigureBumpMap, m_Head, 0x48);
ENG_ASSERT_OFFSET(ConfigureBumpMap, m_Eyes, 0x78);
ENG_ASSERT_OFFSET(ConfigureBumpMap, m_Helm, 0xa8);
ConfigureBumpMapClass g_ConfigureBumpMapClass;

// FUNCTION: SH3CONTROLLERS 0x100052e0
sRuntimeClass *ConfigureBumpMap::GetRuntimeClass() { return &g_ConfigureBumpMapClass; }

// FUNCTION: SH3CONTROLLERS 0x100052f0
ConfigureBumpMap::ConfigureBumpMap(ConfigureBumpMap &other) : sRuntimeInstance(other)
{
    m_Body = other.m_Body;
    m_Head = other.m_Head;
    m_Eyes = other.m_Eyes;
    m_Helm = other.m_Helm;
}

// the defaults are those of a BumpMap controller
// FUNCTION: SH3CONTROLLERS 0x100053e0
ConfigureBumpMap::ConfigureBumpMap(sRuntimeInstance **list, unsigned int) : sRuntimeInstance(list)
{
    BumpMap def(0, 0);
    m_Helm = def.m_Params;
    m_Eyes = def.m_Params;
    m_Head = def.m_Params;
    m_Body = def.m_Params;
}

// Header (ConfigureBumpMap.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10005350
// ConfigureBumpMap::GetClassID (folded with ConfigureBumpMapClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10005360
// ConfigureBumpMap::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10005390
// CGroupProp::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100053b0
// ConfigureBumpMap::Clone
// FUNCTION: SH3CONTROLLERS 0x10005460
// ConfigureBumpMap::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10005480
// ConfigureBumpMapClass::CreateInstance
