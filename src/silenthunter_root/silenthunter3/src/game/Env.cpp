// Env.cpp (name guessed) - sea environment types (Env.cfg) and terrain types
// (Terrain.cfg / TerrainTypes.raw).  Code 0x50ada0-0x50b65f (sh3.exe piece A).
// TU_MAP: possibly two TUs (CTerrainTypes from 0x50afd0); kept together here.
// Loads the global sea-type configuration (Env.cfg, read once through a static CIniFile) and the
// terrain-type map + texture definitions (Terrain.cfg, TerrainTypes.raw); see Env.h.
// ORDINAL PIN (not original source; listed in TU_MAP.md; re/docs/codegen-recipes.md item 11).  cl 13.10 breaks some register/scheduling
// ties by the creation ordinal (mod 64) of the string literals a function uses; a literal gets
// its ordinal where the TU first mentions it.  Mentioning the literals of
// CTerrainTypes::CTerrainTypes (0x50b2b0) here, before any #include, makes its reload order
// (after EngFree in the inlined TVector::push_back) independent of header edits.  The inline
// function is never called, so nothing is emitted.  The 12 typedef names only set the ordinal
// (8..17 names reproduce the original; do not add or remove declarations above the pin).
typedef int EnvPin0, EnvPin1, EnvPin2, EnvPin3, EnvPin4, EnvPin5, EnvPin6, EnvPin7, EnvPin8, EnvPin9, EnvPin10, EnvPin11;
inline void EnvLiteralPin(const char **p)
{
    p[0] = "Data/Terrain/Terrain.cfg";
    p[1] = "Terrain";
    p[2] = "TerrTypesNo";
    p[3] = "TypeImageDimX";
    p[4] = "TypeImageDimY";
    p[5] = "DefaultTerrType";
    p[6] = "TexTilesPerKM";
    p[7] = "DetailTextureTileFactor";
    p[8] = "MaxHeightForTex01";
    p[9] = "MinGradientValue";
    p[10] = "MaxGradientValue";
    p[11] = "TransparencyStart";
    p[12] = "TransparencyEnd";
    p[13] = "IDX %d";
    p[14] = "IdxConversion";
    p[15] = "TerrainTypeDef%02d";
    p[16] = "Data/Terrain/TerrainTypes.raw";
}

#include <stdio.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "Env.h"
#include "../SimData/SimData.h"
#include "TerUtils.h"
#include "Terrain.h"
// terrain transparency range, defined in Terrain.cpp (.data 0x541d04 / 0x541d08)
extern float g_transparencyStart;
extern float g_transparencyEnd;
#include "../Stability/Stability.h"
// FUNCTION: SH3 0x0051bb60
// (dynamic initializer of s_envCfg, .text$yc)
// FUNCTION: SH3 0x0051ced0
// (its atexit destructor, .text$yd)
static const char s_szEnvCfg[] = "Data/Env/Env.cfg"; static CIniFile s_envCfg((char *)s_szEnvCfg);  // 0x630688; the file name is a named constant: sh3.exe has it at 0x531ac0, the head of the object's .rdata (plain data), not behind the functions' literals where the initializer's own literal would lie (fableL7)

// FUNCTION: SH3 0x0050ada0
CSeaEnv::CSeaEnv()
{
    m_seaTypesNo = s_envCfg.GetPrivateProfileInt("Environment", "SeaTypesNo", 1);
    m_dimX = s_envCfg.GetPrivateProfileInt("Environment", "SeaTypeImageDimX", 4320);
    m_dimY = s_envCfg.GetPrivateProfileInt("Environment", "SeaTypeImageDimY", 2160);
    m_landIdx = s_envCfg.GetPrivateProfileInt("Environment", "LandIDX", 255);
    m_defaultSeaType = s_envCfg.GetPrivateProfileInt("Environment", "DefaultSeaType", 0);
}

// Empty out-of-line destructor (called by the scene TU; ICF-folded with 0x4c4d80, not annotated here). Needed: the original calls it. (The ctor 0x50b2b0's reload-order tie is pinned at the top of the file.)
CSeaEnv::~CSeaEnv()
{
}

// FUNCTION: SH3 0x0050ae30
char *CSeaEnv::GetEnvColors(unsigned char seaType)
{
    sprintf(m_path, "%s", "Data/Env/EnvColors00.dat");
    if (s_envCfg.SectionExists("EnvColors"))
    {
        char key[128];
        sprintf(key, "%s%02d", "SeaType", seaType);
        char *file = s_envCfg.GetPrivateProfileStringPtr("EnvColors", key, 0);
        if (file)
        {
            strcpy(m_path, "Data/Env/");
            strcat(m_path, file);
        }
    }
    return m_path;
}

// FUNCTION: SH3 0x0050af00
char *CSeaEnv::GetSkyColors(unsigned char seaType)
{
    sprintf(m_path, "%s", "Data/Env/SkyColors00.dat");
    if (s_envCfg.SectionExists("SkyColors"))
    {
        char key[128];
        sprintf(key, "%s%02d", "SeaType", seaType);
        char *file = s_envCfg.GetPrivateProfileStringPtr("SkyColors", key, 0);
        if (file)
        {
            strcpy(m_path, "Data/Env/");
            strcat(m_path, file);
        }
    }
    return m_path;
}

// FUNCTION: SH3 0x0050afd0
CTerrainType::~CTerrainType()
{
    for (int i = 0; i < 4; i++)
        if (m_tex[i])
            delete[] m_tex[i];
    if (m_forest)
        delete[] m_forest;
}

// FUNCTION: SH3 0x0050b020 (the original issues the first fmul 0.001 before the m_dimX load into edi, sh3.exe 0x50b059: the per-degree counts are float locals, fableB2)
unsigned char CTerrainTypes::GetType(int x, int z)
{
    float fz = (float)(10800000 - z), ky = (float)(m_dimY / 180);      // cells per degree as a float first: its copy is one more
    int row = (int)((float)(ky * 0.001) * fz * (-1.0 / 120.0));   // integer-unit node, which lets the fmul pass the m_dimX load
    int w = m_dimX;
    float fx = (float)(x + 21600000), kx = (float)(w / 360);
    int col = (int)((float)(kx * 0.001) * fx * (1.0 / 120.0));
    STAB_RETV((unsigned)(col - row * w) >= (unsigned)(m_dimX * m_dimY), m_idx[(unsigned char)m_default]) return m_idx[m_map[col - row * w]]; // SIM-224: a cell outside the raster: the default type
}

// FUNCTION: SH3 0x0050b0d0
void CTerrainType::Load(CIniFile *ini, char *section)
{
    m_type = ini->GetPrivateProfileInt(section, "TerrainType", 0);
    m_startDate = ini->GetPrivateProfileInt(section, "StartDate", 0x41);
    m_endDate = ini->GetPrivateProfileInt(section, "EndDate", 0x4CF);
    m_forest = StrDup(ini->GetPrivateProfileStringPtr(section, "ForestName", 0));
    m_tex[0] = StrDup(ini->GetPrivateProfileStringPtr(section, "Tex01", 0));
    m_tex[1] = StrDup(ini->GetPrivateProfileStringPtr(section, "Tex02", 0));
    m_tex[2] = StrDup(ini->GetPrivateProfileStringPtr(section, "Tex03", 0));
    m_tex[3] = StrDup(ini->GetPrivateProfileStringPtr(section, "Tex04", 0));
}

// FUNCTION: SH3 0x0050b1b0
CTerrainTypes::~CTerrainTypes()
{
    for (int i = 0; i < m_types.size(); i++)
    {
        CTerrainType *t = m_types[i];
        if (t)
            delete t;
    }
    m_types.clear();
    if (m_map)
        delete[] m_map;
}

// Pick the texture set for a sector: exact type within its date range, else the default type
// regardless of date.
// FUNCTION: SH3 0x0050b240
CTerrainType *CTerrainTypes::Find(int date, char type)
{
    int n = m_types.size();
    int i;
    for (i = 0; i < n; i++)
    {
        CTerrainType *t = m_types[i];
        if (t->m_type == type && t->m_startDate <= date && t->m_endDate >= date)
            return t;
    }
    for (i = 0; i < n; i++)
    {
        CTerrainType *t = m_types[i];
        if (t->m_type == m_default)
            return t;
    }
    return STAB_SEL(n > 0 ? m_types[0] : 0, 0);   // SIM-205: no type and no default type: the first type (Build dereferences the result)
}

// Read Terrain.cfg: global settings (also the terrain transparency range kept in Terrain.cpp),
// the 256-entry IdxConversion table, the TerrainTypeDef01.. sections until one is missing, and
// the type raster (filled with the default type when TerrainTypes.raw cannot be loaded).
// FUNCTION: SH3 0x0050b2b0
CTerrainTypes::CTerrainTypes()
{
    CIniFile ini("Data/Terrain/Terrain.cfg", false);
    char section[256];
    m_typesNo = ini.GetPrivateProfileInt("Terrain", "TerrTypesNo", 1);
    m_dimX = ini.GetPrivateProfileInt("Terrain", "TypeImageDimX", 2160);
    m_dimY = ini.GetPrivateProfileInt("Terrain", "TypeImageDimY", 1080);
    m_default = ini.GetPrivateProfileInt("Terrain", "DefaultTerrType", 0);
    m_texTilesPerKM = ini.GetPrivateProfileInt("Terrain", "TexTilesPerKM", 5);
    m_detailTileFactor = ini.GetPrivateProfileInt("Terrain", "DetailTextureTileFactor", 25);
    m_maxHeightForTex01 = ini.GetPrivateProfileFloat("Terrain", "MaxHeightForTex01", 5.0f);
    m_minGradient = ini.GetPrivateProfileFloat("Terrain", "MinGradientValue", 0.4f);
    m_maxGradient = ini.GetPrivateProfileFloat("Terrain", "MaxGradientValue", 0.6f);
    g_transparencyStart = ini.GetPrivateProfileFloat("Terrain", "TransparencyStart", 0.7f);
    g_transparencyEnd = ini.GetPrivateProfileFloat("Terrain", "TransparencyEnd", 0.9f);
    int i;
    for (i = 0; i < 256; i++)
        m_idx[i] = m_default;
    for (i = 0; i < 256; i++)
    {
        sprintf(section, "IDX %d", i);
        m_idx[i] = ini.GetPrivateProfileInt("IdxConversion", section, (unsigned char)m_default);
    }
    sprintf(section, "TerrainTypeDef%02d", 1);
    if (ini.SectionExists(section))
    {
        int n = 1;
        do
        {
            CTerrainType *t = new CTerrainType;
            t->Load(&ini, section);
            m_types.push_back(t);
            n++;
            sprintf(section, "TerrainTypeDef%02d", n);
        } while (ini.SectionExists(section));
    }
    m_map = 0;
    m_map = (unsigned char *)LoadFilePart("Data/Terrain/TerrainTypes.raw", 0); STAB_DO(if (m_map && StabFileSize("Data/Terrain/TerrainTypes.raw") < m_dimX * m_dimY) { delete[] m_map; m_map = 0; })   // SIM-224: a raster smaller than its dimensions: the default fill below
    if (!m_map)
    {
        m_map = new unsigned char[m_dimX * m_dimY];
        memset(m_map, (unsigned char)m_default, m_dimX * m_dimY);
    }
}
