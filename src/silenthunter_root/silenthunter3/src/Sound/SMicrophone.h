// SMicrophone.h - the sound listener controller "Receiver" of Sound.act.  Original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sound\SMicrophone.h",
// included relative to the TU (EngAlloc line 47, ReceiverClass::New, must stay).  Class and member
// names are not attested.  re/docs/sound.md.
#ifndef SOUND_SMICROPHONE_H
#define SOUND_SMICROPHONE_H
#include "SSource.h"

#define SMICROPHONE_CLASSID 0xAB65A3F0

class ReceiverClass; extern ReceiverClass g_ReceiverClass;
class SMicrophone : public sController  // a "Receiver" controller: an ear attached to a scene object (camera)
{
public:
    SMicrophone(sRuntimeInstance **list, unsigned int, unsigned int);   // the first one created becomes the primary (owns the listener)
    virtual ~SMicrophone();
    virtual unsigned int GetClassID() { return SMICROPHONE_CLASSID; }
    virtual bool IsKindOf(unsigned int id)
    { return id == SMICROPHONE_CLASSID || id == SOUNDCTL_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass() { return (sRuntimeClass *)&g_ReceiverClass; }
    virtual void Action(float dt);
    virtual void Assign(void *t, bool *a, bool *b) { sController::Assign(t, a, b); m_bHasPos = false; }

    float m_vPos[3];                // +0x40  the target's world position at the last update
    bool  m_bEnabled;               // +0x4C  1; Message 1000 (sound sources only consider enabled microphones)
    bool  m_bSecondary;             // +0x4D  another microphone owns the listener
    Transform3D m_xform;            // +0x50  maps positions near this microphone into the primary one's frame
    CSListener *m_pListener;        // +0x84  primary only
    bool  m_bHasPos;                // +0x88  m_vPos valid (cleared on Assign to a new target)
    sHolderList *m_pHolder;         // +0x8C  link in "list"

    static SMicrophone *primary;    // 0x10032518
    static sAutoList *list;         // 0x1003251c  every microphone
};

class ReceiverClass : public sRuntimeClass
{
public:
    ReceiverClass() : sRuntimeClass("Receiver", 0, (RuntimeCategory)0) {}
    virtual unsigned int GetClassID() { return SMICROPHONE_CLASSID; }
    virtual sRuntimeInstance *New(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
    {




        return new(__FILE__, __LINE__) SMicrophone(list, id0, id1); //@L47
    }
};

#endif // SOUND_SMICROPHONE_H
