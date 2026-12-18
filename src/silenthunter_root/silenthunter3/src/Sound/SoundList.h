// SoundList.h - the "Sound.SoundList" controller (name of the header not attested; the class is
// used by Sound.cpp, which defines the one instance).  re/archive/docs/sound.md.
#ifndef SOUND_SOUNDLIST_H
#define SOUND_SOUNDLIST_H
#include "SoundCommon.h"
#include "../property/property.h"

#define SOUNDLIST_CLASSID 0x4BADDE79

// One sound of the list (0x14 bytes)
struct SoundListEntry
{
    CSSource       *obj;            // +0x00
    int             enabled;        // +0x04  1: takes part in DisableAll/EnableAll
    int             paused;         // +0x08  stopped by DisableAll, to be resumed
    SoundListEntry *prev;           // +0x0C
    SoundListEntry *next;           // +0x10

    SoundListEntry() { obj = 0; enabled = 1; paused = 0; next = 0; prev = 0; }
    ~SoundListEntry() { if (next) delete next; }
};

// Its runtime class: New does not create anything, it returns the one global list
class SoundListClass : public CRuntimeProps
{
public:
    SoundListClass()
    {
        ExportClass("Sound.SoundList", "SoundList Controller", (RuntimeCategory)1000, 0);
    }
    virtual unsigned int GetClassID() { return SOUNDLIST_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDLIST_CLASSID || sAutoList::IsKindOf(id); }
    virtual sRuntimeInstance *New(sRuntimeInstance **list, uintptr_t, uintptr_t);
};
extern SoundListClass g_SoundListClass;

// The list of every CSSource (each registers on creation).  DisableAll pauses the whole game's
// sound at once: the playing sounds of enabled entries are stopped and marked "paused";
// EnableAll restarts them (from the current buffer position).  While disabled, a sound started
// by CSSource::Play/Restart is paused at once.
ENG_HIDES(4264) class SoundList : public sController   // Reset(SoundListEntry *) overloads sController::Reset()
{
public:
    SoundListEntry *m_pHead;        // +0x40
    SoundListEntry *m_pTail;        // +0x44
    int             m_bDisabled;    // +0x48  global pause in effect

    SoundList();
    virtual ~SoundList();
    virtual unsigned int GetClassID() { return SOUNDLIST_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDLIST_CLASSID || sVirtual::IsKindOf(id); }
    virtual intptr_t Message(int, uintptr_t, uintptr_t) { return 0; }
    virtual sRuntimeClass *GetRuntimeClass() { return &g_SoundListClass; }
    virtual void DeleteMe() {}
    virtual SoundListEntry *Add(CSSource *obj, int enabled);   // [14]
    virtual void Remove(SoundListEntry *e);                    // [15]
    virtual void DisableAll();                                 // [16]
    virtual void EnableAll();                                  // [17]
    virtual void Pause(SoundListEntry *e);                     // [18]
    virtual void Resume(SoundListEntry *e);                    // [19]
    ENG_HIDES(4263) virtual void Reset(SoundListEntry *e);     // [20]  (an overload of sController::Reset())
};

extern SoundList g_SoundList;       // Sound.cpp (name not attested)

#endif // SOUND_SOUNDLIST_H
