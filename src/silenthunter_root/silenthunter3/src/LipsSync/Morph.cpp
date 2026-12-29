// Morph.cpp - CMorph, a private clone of one of the face's morph controllers (LipsSync.act, last
// object, 0x10003b8a-0x10003d1b; name not attested).  The FacialExpression and LipsSync
// controllers keep one CMorph per morph set; the first one is played, Attach() gives it the
// targets of another set.
#include "LipsSync.h"

// Clones ctl (0: an empty CMorph); m_nNeutral is the number of real targets (the neutral one,
// when the controller has it, is the last).
// FUNCTION: LIPSSYNC 0x10003b8a
CMorph::CMorph(sRuntimeInstance *ctl, bool owned)
{
    m_bOwned = owned;
    m_nNeutral = 0;
    m_pTimes = 0;
    m_pValues = 0;
    m_pSaved = 0;
    m_pCtl = ctl ? (sFloatArrayController *)ctl->Clone() : 0;
    m_nNeutral = ctl ? (m_pCtl->flags ? m_pCtl->frameInfo[3] - 1 : m_pCtl->frameInfo[3]) : 0;
    m_nKeys = m_nNeutral;
}

// FUNCTION: LIPSSYNC 0x10003bd8
void CMorph::SetTime(int key, float t)
{
    if (m_pCtl)
        m_pCtl->keyTimes[key] = t;
}

// FUNCTION: LIPSSYNC 0x10003bf0
void CMorph::SetValue(int key, short v)
{
    if (m_pCtl)
        ((short *)m_pCtl->keyValues)[key] = v;
}

// FUNCTION: LIPSSYNC 0x10003c0a
void *CMorph::GetTargets()
{
    if (!m_pCtl)
        return 0;
    return m_pSaved ? m_pSaved : (void *)m_pCtl->frameInfo[0];
}

// FUNCTION: LIPSSYNC 0x10003c20
void CMorph::FreeKeys()
{
    if (m_pTimes) {
        delete[] m_pTimes;
        m_pTimes = 0;
    }
    if (m_pValues) {
        delete[] m_pValues;
        m_pValues = 0;
    }
}

// FUNCTION: LIPSSYNC 0x10003c4b
void CMorph::Attach(CMorph *set)
{
    if (set && m_pCtl) {
        if (!m_pSaved)
            m_pSaved = (void *)m_pCtl->frameInfo[0];
        m_pCtl->frameInfo[0] = (intptr_t)set->GetTargets();
    }
}

// FUNCTION: LIPSSYNC 0x10003c74
void CMorph::Release()
{
    FreeKeys();
    if (m_pCtl) {
        if (m_pSaved)
            m_pCtl->frameInfo[0] = (intptr_t)m_pSaved;
        if (m_bOwned)
            m_pCtl->DeleteMe();
    }
}

// Gives the clone `keys` new, uninitialised keys (filled with SetTime/SetValue).  A clone that
// shares its source's keys (m_pSource) gets its own arrays, which this CMorph then owns.
// FUNCTION: LIPSSYNC 0x10003c9d
void CMorph::Resize(int keys)
{
    if (m_pCtl) {
        m_nKeys = keys;
        FreeKeys();
        if (!m_pCtl->source) {
            delete[] (short *)m_pCtl->keyValues;
            delete[] m_pCtl->keyTimes;
        }
        m_pCtl->keyValues = (float *)new short[keys];
        m_pCtl->keyCount = keys;
        m_pCtl->keyTimes = new float[keys];
        if (m_pCtl->source) {
            m_pValues = (short *)m_pCtl->keyValues;
            m_pTimes = m_pCtl->keyTimes;
        }
    }
}
