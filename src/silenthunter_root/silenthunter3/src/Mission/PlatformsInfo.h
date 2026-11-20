// PlatformsInfo.h -- per-platform display data (silhouette icon) for the recognition manual
// and the contact display.
#ifndef PLATFORMSINFO_H
#define PLATFORMSINFO_H

#include "MissionBase.h"

class CPlatform;
class CPlatformsLibrary;

// Material of a silhouette icon (sh3.exe vtable 0x526640; its destructor lives elsewhere).
struct sIconMaterial : public sMaterial {
    sIconMaterial(sTexture* tex) : sMaterial((unsigned int)-2, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0) {}
    // implicit destructor: `??_GsIconMaterial' has ??_GsMaterial's body and folds into it (0x4933c0, vtable 0x526640 slot 0)
};

// View of the platform lists of SimData's CPlatformsLibrary.
struct SPlatformLists {
    char _a[0x48];
    CPlatform** m_ppShips;          // +48
    int m_nShips;                   // +4c
    char _b[0x58 - 0x50];
    CPlatform** m_ppSubs;           // +58
    int m_nSubs;                    // +5c
    char _c[0x68 - 0x60];
    CPlatform** m_ppAircraft;       // +68
    int m_nAircraft;                // +6c
    char _d[0x78 - 0x70];
    CPlatform** m_ppLand;           // +78
    int m_nLand;                    // +7c
};

struct SPlatformData {              // the bits of SimData's CPlatform used here
    char _a[8];
    char* m_szClass;                // +08
    char _b[4];
    char* m_szIcon;                 // +10
};

struct SPlatformInfo {
    SPlatformData* m_pPlatform;     // +0
    sIconMaterial* m_pIcon;         // +4
    sVirtual* m_pExtra;             // +8

    SPlatformInfo(SPlatformData* platform);
    ~SPlatformInfo()
    {
        if (m_pIcon)
            delete m_pIcon;
        if (m_pExtra)
            delete m_pExtra;
    }
    static void operator delete(void* p) { EngFree(p); }
};

class CPlatformsInfo {
public:
    SPlatformLists* m_pLibrary;     // +0
    SPlatformInfo** m_ppInfo;       // +4
    int m_nInfo;                    // +8

    CPlatformsInfo(SPlatformLists* library);
    ~CPlatformsInfo();
    SPlatformInfo* Find(const char* cls);
};

#endif // PLATFORMSINFO_H
