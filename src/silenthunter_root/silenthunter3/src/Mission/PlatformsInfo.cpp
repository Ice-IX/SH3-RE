// PlatformsInfo.cpp -- silhouette icons of all platforms of the SimData library.
#include "PlatformsInfo.h"
#include "../Stability/Stability.h"
// new(__FILE__, __LINE__) is Kernel.h's inline operator new -> EngAlloc(size, file, line).
//
//
//

// FUNCTION: SH3 0x004b5200 (sprintf reads the member m_pPlatform, not the parameter: puts file[0]=0 before xor eax)
SPlatformInfo::SPlatformInfo(SPlatformData* platform)
{
    m_pPlatform = platform;
    char file[256] = "";
    STAB_DO(if (m_pPlatform->m_szIcon && strlen(m_pPlatform->m_szIcon) > sizeof file - 9) { m_pIcon = 0; m_pExtra = 0; return; }) sprintf(file, "%s_shp.tga", m_pPlatform->m_szIcon);   // MIS-25: an icon name that does not fit: no icon
    sTexture* tex = LoadTgaTexture(file, 0x29, 0xb, 0);
    m_pIcon = tex ? (sIconMaterial*)new(__FILE__, __LINE__) sMaterial((unsigned int)-2, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0) : 0;   // a plain sMaterial: sh3.exe stores the client vftable ??_SsMaterial 0x526640 that PageLoading.obj defines first; the derived sIconMaterial gave this object a vftable of its own (44 bytes of .rdata sh3.exe does not have, fableL7).  The cast only keeps PlatformsInfo.h's member type (Game.h includes that header).
    m_pExtra = 0;
}

// FUNCTION: SH3 0x004b52b0
SPlatformInfo* CPlatformsInfo::Find(const char* cls)
{
    for (int i = 0; i < m_nInfo; i++) {
        if (!strcmp(m_ppInfo[i]->m_pPlatform->m_szClass, cls))
            return m_ppInfo[i];
    }
    return 0;
}

// The four platform categories are listed one after another.
//
//
//
// FUNCTION: SH3 0x004b5320 -- parC3: the four counts read into named locals first (sh3.exe loads 7c then 6c; the one-expression sum loads 6c first in every order).
CPlatformsInfo::CPlatformsInfo(SPlatformLists* library)
{
    m_pLibrary = library;
    int nShips = library->m_nShips, nSubs = library->m_nSubs, nAircraft = library->m_nAircraft, nLand = library->m_nLand;  m_nInfo = nShips + nSubs + nAircraft + nLand;
    m_ppInfo = new(__FILE__, __LINE__) SPlatformInfo*[m_nInfo];   // operator new[]'s size parameter: `this` in ebx (sh3.exe 0x4b5327)
    int n = 0, i;
    for (i = 0; i < library->m_nShips; i++) m_ppInfo[n++] = new(__FILE__, __LINE__) SPlatformInfo((SPlatformData*)library->m_ppShips[i]);
    for (i = 0; i < library->m_nSubs; i++) m_ppInfo[n++] = new(__FILE__, __LINE__) SPlatformInfo((SPlatformData*)library->m_ppSubs[i]);
    for (i = 0; i < library->m_nAircraft; i++) m_ppInfo[n++] = new(__FILE__, __LINE__) SPlatformInfo((SPlatformData*)library->m_ppAircraft[i]);
    for (i = 0; i < library->m_nLand; i++) m_ppInfo[n++] = new(__FILE__, __LINE__) SPlatformInfo((SPlatformData*)library->m_ppLand[i]);
}

// FUNCTION: SH3 0x004b5470
CPlatformsInfo::~CPlatformsInfo()
{
    for (int i = 0; i < m_nInfo; i++) {
        if (m_ppInfo[i])
            delete m_ppInfo[i];
    }
    EngFree(m_ppInfo);
}
