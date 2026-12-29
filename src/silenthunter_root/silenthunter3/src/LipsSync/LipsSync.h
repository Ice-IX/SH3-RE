// LipsSync.h - declarations shared by the LipsSync.act translation units (name not attested: the
// image has no __FILE__ strings).  The plugin animates a character's face: EyeBall (eye
// orientation towards a target), FacialExpression (expression morph sets + eye blinking) and
// LipsSync (mouth morph keys per phrase, LipsSyncMng holds the phrase key files).  The morph
// targets are controllers of the face geometry (class 24, Kernel's sFloatArrayController: its key
// values are morph target indices (short), frameInfo[0] is the current target data (vertex sets),
// frameInfo[3] the target count, and nonzero flags mean the last target is the neutral one) found
// by name through FindMorphCtl.
#ifndef LIPSSYNC_LIPSSYNC_H
#define LIPSSYNC_LIPSSYNC_H

#include "../Kernel/Kernel.h"
#include "../property/property.h"

// A private clone of a morph controller with its own keys (Morph.cpp).
class CMorph
{
public:
    bool      m_bOwned;         // +0x00 the clone is deleted with this object
    sFloatArrayController *m_pCtl;  // +0x04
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
