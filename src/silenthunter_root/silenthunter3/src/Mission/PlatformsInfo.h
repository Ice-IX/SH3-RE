// PlatformsInfo.h -- per-platform display data (silhouette icon) for the recognition manual
// and the contact display.
#ifndef PLATFORMSINFO_H
#define PLATFORMSINFO_H

#include "MissionBase.h"
#include "../SimData/SimData.h"

class CPlatform;
class CPlatformsLibrary;

// Material of a silhouette icon (sh3.exe vtable 0x526640; its destructor lives elsewhere).
struct sIconMaterial : public sMaterial {
    sIconMaterial(sTexture* tex) : sMaterial((unsigned int)-2, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0) {}
    // implicit destructor: `??_GsIconMaterial' has ??_GsMaterial's body and folds into it (0x4933c0, vtable 0x526640 slot 0)
};

// View of the platform lists of SimData's CPlatformsLibrary.

struct SPlatformInfo {
    CPlatform* m_pPlatform;         // +0 SimData
    sIconMaterial* m_pIcon;         // +4
    sVirtual* m_pExtra;             // +8

    SPlatformInfo(CPlatform* platform);
    ~SPlatformInfo()
    {
        if (m_pIcon)
            delete m_pIcon;
        if (m_pExtra)
            delete m_pExtra;
    }
    static void operator delete(void* p) { EngFree(p); } static void operator delete(void *p, char const *, int) { EngFree(p); }
};

class CPlatformsInfo {
public:
    CSimData* m_pLibrary;           // +0
    SPlatformInfo** m_ppInfo;       // +4
    int m_nInfo;                    // +8

    CPlatformsInfo(CSimData* library);
    ~CPlatformsInfo();
    SPlatformInfo* Find(const char* cls);
};

#endif // PLATFORMSINFO_H
