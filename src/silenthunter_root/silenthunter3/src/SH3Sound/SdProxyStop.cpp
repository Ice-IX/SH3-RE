unsigned int IcfFitSdProxyStop() { return 2000; }  // FITTED: dead 6-byte ICF node (re/docs/sh3sound.md "ss4 pass").  // SdProxyStop.cpp - "SoundProxyStop" (SH3Sound.act, __FILE__ .\SdProxyStop.cpp; EngAlloc lines
// 16, 23-24 and 100 must stay).
#include "SdProxyStop.h"

sAutoList *g_pProxyList;            // the controllers that played their sound during the last 0.2 s

class SoundProxyStopClass : public CRuntimeProps
{
public:
    SoundProxyStopClass();
    virtual unsigned int GetClassID() { return SDPROXYSTOP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1);
};
//@@PAD 16
// FUNCTION: SH3SOUND 0x10005350
sRuntimeInstance *SoundProxyStopClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) SdProxyStop(list, id0); }
// FUNCTION: SH3SOUND 0x10005150
SoundProxyStopClass::SoundProxyStopClass()
{
    ExportClass("SoundProxyStop", "SoundProxyStop Render Controller.", (RuntimeCategory)1001,
//@@PAD 23
//
        new(__FILE__, __LINE__) CStrProp("SoundIdentifier", "Sound identifier to control", (void *)0x40, 0x40,
        new(__FILE__, __LINE__) CCopyProp("Category", "int", "Category", (void *)0x90, 4, NULL)));
}
SoundProxyStopClass g_SoundProxyStopClass;
// (the controller is short-lived: it removes itself 0.2 s after registering, or at once after stopping its sound)
// FUNCTION: SH3SOUND 0x10005310
sRuntimeClass *SdProxyStop::GetRuntimeClass() { return &g_SoundProxyStopClass; }

// FUNCTION: SH3SOUND 0x10005200
SdProxyStop::SdProxyStop(sRuntimeInstance **list, unsigned int) : sRenderController(list)
{
    strcpy(m_szIdent, "Effect");
    m_fTimer = 0; m_nCategory = 0; m_pSound = 0; m_pLink = 0; m_bInit = false;
}

// FUNCTION: SH3SOUND 0x100052a0
SdProxyStop::SdProxyStop(SdProxyStop &other) : sRenderController(other)
{
    strcpy(m_szIdent, other.m_szIdent);
    m_fTimer = other.m_fTimer; m_nCategory = other.m_nCategory; m_pSound = 0; m_pLink = 0; m_bInit = false;
}

// FUNCTION: SH3SOUND 0x100053d0
void SdProxyStop::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!m_bInit) {
        m_pSound = FindSound(obj, m_szIdent);
        m_bInit = true;
        return;
    }
    if (m_fTimer > 0.0f && (m_fTimer -= dt) < 0.0f)
        DeleteMe();
}
// First render: a controller of the same category within 1.5 world units already registered -> stop the own sound; else register for 0.2 s
// FUNCTION: SH3SOUND 0x10005440
bool SdProxyStop::BeforeRender(sCamera *, Transform3D *, bool)
{
    SoundSource *snd = m_pSound;
    if (!snd || m_pLink)
        return true;
    {
        sObject *obj = (sObject *)target;
        for (sAutoList *l = g_pProxyList; l; l = l->next) {
            SdProxyStop *o = (SdProxyStop *)((CListLink *)l)->m_pOwner;
            if (m_nCategory == o->m_nCategory) {
                float *p = ((sObject *)o->target)->world.t;
                float dx = p[0] - obj->world.t[0], dy = p[1] - obj->world.t[1], dz = p[2] - obj->world.t[2];
                if (dx * dx + dy * dy + dz * dz < 2.25f) {
                    snd->Play(0, 0);
                    m_fTimer = 0.001f;
                    return true;
                }
            }
        }
//@@PAD 100
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
        m_pLink = new(__FILE__, __LINE__) CListLink(&g_pProxyList, this);
        m_fTimer = 0.2f;
    }
    return true;
}

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: SH3SOUND 0x10005260
//   SdProxyStop::GetClassID
// FUNCTION: SH3SOUND 0x10005270
//   SdProxyStop::IsKindOf
// FUNCTION: SH3SOUND 0x10005320
//   SdProxyStop::Clone (SdProxyStop.h line 24)
// FUNCTION: SH3SOUND 0x10005390
//   SdProxyStop scalar deleting destructor
