// SdProxyStop.h - the "SoundProxyStop" controller (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3sound\SdProxyStop.h"; Clone's EngAlloc
// is on line 24 and must stay there).
#ifndef SH3SOUND_SDPROXYSTOP_H
#define SH3SOUND_SDPROXYSTOP_H
#include "SdCommon.h"

#define SDPROXYSTOP_CLASSID 0x38C22103

// Stops the identified sound of its object when another object of the same category already
// plays it within 1.5 units (one sound per place and category).
class SdProxyStop : public sRenderController
{
public:
    char         m_szIdent[0x40];   // +0x40  "SoundIdentifier" ("Effect")
    float        m_fTimer;          // +0x80  seconds until the controller deletes itself
    SoundSourceCtl *m_pSound;          // +0x84  the sound found by SoundIdentifier
    bool         m_bInit;           // +0x88
    CListLink   *m_pLink;           // +0x8C  registration in g_pProxyList
    int          m_nCategory;       // +0x90  "Category" (only compared between SoundProxyStop controllers)

    SdProxyStop(sRuntimeInstance **list, unsigned int);
    SdProxyStop(SdProxyStop &other);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) SdProxyStop(*this); }
    virtual __forceinline ~SdProxyStop() { if (m_pLink) delete m_pLink; }   // inlined into ??_G (no standalone copy)
    virtual unsigned int GetClassID() { return SDPROXYSTOP_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SDPROXYSTOP_CLASSID || id == SOUNDCTL_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
};

#endif // SH3SOUND_SDPROXYSTOP_H
