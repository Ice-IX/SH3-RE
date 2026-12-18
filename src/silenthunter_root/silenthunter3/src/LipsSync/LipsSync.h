// LipsSync.h - declarations shared by the LipsSync.act translation units (name not attested: the
// image has no __FILE__ strings).  The plugin animates a character's face: EyeBall (eye
// orientation towards a target), FacialExpression (expression morph sets + eye blinking) and
// LipsSync (mouth morph keys per phrase, LipsSyncMng holds the phrase key files).  The morph
// targets are controllers of the face geometry (class 24, a key controller with short values)
// found by name through FindMorphCtl.
#ifndef LIPSSYNC_LIPSSYNC_H
#define LIPSSYNC_LIPSSYNC_H

#include "../Kernel/Kernel.h"
#include "../property/property.h"

// The engine's morph controller (class 24, Kernel's sFloatArrayController): a key controller (sKeyController's fields,
// +0x40 to +0x5B) whose key values are morph target indices (short); +0x5C is its frameInfo[4] (X3: intptr_t slots, so
// the members from +0x5C are pointer-sized here too; layout/run_views.py checks the view against Kernel.h on x86 / x64).
struct MorphCtl : public sController
{
    void  *m_pSource;           // +0x40  controller whose keys this clone shares, else 0
    float  m_fTime;             // +0x44  current time
    int    m_nLastKey;          // +0x48
    int    m_nKeys;             // +0x4C
    float *m_pTimes;            // +0x50
    short *m_pValues;           // +0x54
    unsigned char m_nFlags;     // +0x58  nonzero: the last target is the neutral one
    char   _pad_0x59[3];
    void  *m_pTargets;          // +0x5C  current target data (vertex sets)   (frameInfo[0])
    intptr_t m_unused_60;       // +0x60  (the engine's mask pointer; not used here)
    intptr_t m_unused_64;       // +0x64  (the engine's width; not used here)
    intptr_t m_nTargets;        // +0x68  (frameInfo[3])
};

// A private clone of a morph controller with its own keys (Morph.cpp).
class CMorph
{
public:
    bool      m_bOwned;         // +0x00 the clone is deleted with this object
    MorphCtl *m_pCtl;           // +0x04
    int       m_nKeys;          // +0x08
    int       m_nNeutral;       // +0x0C index of the neutral target
    float    *m_pTimes;         // +0x10 keys allocated here (the clone shares its source's)
    short    *m_pValues;        // +0x14
    void     *m_pSaved;         // +0x18 targets replaced by Attach

    CMorph(sRuntimeInstance *ctl, bool owned);
    void Release();             // restores and releases the clone (then delete)
    void SetTime(int key, float t);
    void SetValue(int key, short v);
    void *GetTargets();
    void FreeKeys();
    void Attach(CMorph *set);
    void Resize(int keys);
};

// The morph controller named <name> whose target set matches the "<set>" part of obj's name.
sRuntimeInstance *FindMorphCtl(char *name, sObject *obj);

#endif // LIPSSYNC_LIPSSYNC_H
