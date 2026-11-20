// SoundList.cpp - "Sound.SoundList": the list of the playing sounds, paused and resumed as a
// whole (Sound.act, __FILE__ .\SoundList.cpp; EngAlloc lines 66 and 71 must stay).
// re/docs/sound.md.
#include "SoundList.h"

// FUNCTION: SOUND 0x10006950
sRuntimeInstance *SoundListClass::New(sRuntimeInstance **, unsigned int, unsigned int)
{
    return &g_SoundList;
}

SoundListClass g_SoundListClass;

// FUNCTION: SOUND 0x10006960
SoundList::SoundList() : sController(0)
{
    m_pHead = 0;
    m_pTail = 0;
    m_bDisabled = 0;
}
// (the comment-only lines below are layout padding: they keep the EngAlloc lines of Add on
// their original line numbers)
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
// Appends a sound (enabled: takes part in the global pause)
// FUNCTION: SOUND 0x100069f0
SoundListEntry *SoundList::Add(CSSource *obj, int enabled)
{
    if (!m_pHead) {
        m_pTail = m_pHead = new(__FILE__, __LINE__) SoundListEntry;
    } else {
        //
        //
        //
        m_pTail->next = new(__FILE__, __LINE__) SoundListEntry;
        m_pTail->next->prev = m_pTail;
        m_pTail = m_pTail->next;
    }
    m_pTail->obj = obj;
    m_pTail->enabled = enabled;
    m_pTail->paused = 0;
    return m_pTail;
}

// FUNCTION: SOUND 0x10006aa0
void SoundList::DisableAll()
{
    SoundListEntry *e = m_pHead;
    m_bDisabled = 1;
    for (; e; e = e->next)
        Pause(e);
}

// FUNCTION: SOUND 0x10006ad0
void SoundList::EnableAll()
{
    SoundListEntry *e = m_pHead;
    m_bDisabled = 0;
    for (; e; e = e->next)
        Resume(e);
}

// FUNCTION: SOUND 0x10006b00
void SoundList::Pause(SoundListEntry *e)
{
    if (e && e->enabled && e->obj->IsPlaying()) {
        e->obj->Stop();
        e->paused = 1;
    }
}

// FUNCTION: SOUND 0x10006b30
void SoundList::Resume(SoundListEntry *e)
{
    if (e && e->enabled && e->paused) {
        if (!m_bDisabled)
            e->obj->Play(e->obj->m_bLoop);
        e->paused = 0;
    }
}

// FUNCTION: SOUND 0x10006b70
void SoundList::Reset(SoundListEntry *e)
{
    if (e)
        e->paused = 0;
}

// FUNCTION: SOUND 0x10006bc0
SoundList::~SoundList()
{
    if (m_pHead)
        delete m_pHead;
}

// FUNCTION: SOUND 0x10006c00
void SoundList::Remove(SoundListEntry *e)
{
    if (e) {
        if (e->prev)
            e->prev->next = e->next;
        else
            m_pHead = m_pHead->next;
        if (e->next)
            e->next->prev = e->prev;
        else
            m_pTail = m_pTail->prev;
        e->next = 0;
        delete e;
    }
}

// Header (SoundList.h) and compiler-generated functions:
// FUNCTION: SOUND 0x10006920
// SoundListClass::IsKindOf
// FUNCTION: SOUND 0x10006990
// SoundList::GetClassID (folded with SoundListClass::GetClassID)
// FUNCTION: SOUND 0x100069a0
// SoundList::IsKindOf
// FUNCTION: SOUND 0x100069d0
// SoundList::Message
// FUNCTION: SOUND 0x100069e0
// SoundList::GetRuntimeClass
// FUNCTION: SOUND 0x10006b90
// SoundListEntry::`scalar deleting destructor'
// FUNCTION: SOUND 0x10006c60
// SoundList::`scalar deleting destructor'
// FUNCTION: SOUND 0x1001dec0
//   dynamic initializer ($E1)
