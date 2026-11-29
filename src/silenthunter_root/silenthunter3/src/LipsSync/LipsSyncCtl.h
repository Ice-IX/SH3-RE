// LipsSyncCtl.h - the LipsSync controller and LipsSyncMng (LipsSync.act; names reconstructed).
// LipsSyncMng (one instance, "LipsSyncMng" class) holds the mouth key files of the phrases
// (Load: "<name>\0" followed by {float time, int target} pairs).  LipsSync plays a queued
// phrase's keys on the first of its morph sets (MorphSetNames, one morph controller of the face
// per name; ChangeSet gives it the targets of another set) and starts the object's "Speech"
// controller.
#ifndef LIPSSYNC_LIPSSYNCCTL_H
#define LIPSSYNC_LIPSSYNCCTL_H

#include <map>
#include <list>
#include <string>
#include "LipsSync.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define LIPSSYNC_CLASSID        0x7BE57436
#define LIPSSYNC_INTERFACE      0x41456409  // Message(LIPSSYNC_INTERFACE) -> ILipsSync *
#define LIPSSYNCMNG_CLASSID     0x365A358C
#define LIPSSYNCMNG_ID0         0x187B5BAA
#define LIPSSYNCMNG_ID1         0x17A064B3
#define LIPSSYNCMNG_CLEAR       0xE0B3DA34  // Message: forget all phrases
#define SPEECH_ID1              0x2FF57816  // the object's "Speech" controller
#define VOICE_ID1               0x78D85A4C  // the unit's voice (Message(VOICE_GETVARIANT))
#define VOICE_GETVARIANT        0xE79A8174

// The interface StateMachineCtl.act's actions use (PlayPhrase, IsTalking, LipsChangeSet,
// StopLips).
class ILipsSync
{
public:
    virtual void StopTalking() = 0;
    virtual bool Say(char *phrase) = 0;
    virtual bool IsTalking() = 0;
    virtual bool ChangeSet(char *name) = 0;
};

// The object's "Speech" controller (another plugin): slot 14 plays a phrase.
class CSpeechCtl : public sController
{
public:
    virtual void Speak(char *phrase) = 0;
};

// One "Phrases" entry (CListProp element, 0x2C bytes).
struct SPhraseKey
{
    int  m_nKey;                    // +0x00 "Key"
    char m_szPhrase[0x28];          // +0x04 "PhraseName"
};

// The "LipsSync" action controller of a face object.  Phrases come in through ILipsSync::Say
// (queued, at most 50), are played one after the other on the first morph set, and each one
// also starts the audio of the same name on the object's "Speech" controller.  The "Phrases"
// key list (key code -> phrase) is loaded and copied but not used by this DLL's code.

class LipsSync : public sController, public ILipsSync
{
public:
    LipsSync(sRuntimeInstance **list, sObject *owner);
    LipsSync(LipsSync &other);
    virtual ~LipsSync();
    virtual unsigned int GetClassID() { return LIPSSYNC_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == LIPSSYNC_CLASSID || sController::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual bool Play(char *phrase);                        // 14
    virtual void StopTalking();
    virtual bool Say(char *phrase);
    virtual bool IsTalking();
    virtual bool ChangeSet(char *name);
    int GetVoiceVariant();
    void Init();
    __forceinline void FreeSetNames()
    {
        if (m_ppSetNames) {
            for (int i = 0; i < m_nSetNames; i++)
                if (m_ppSetNames[i])
                    delete m_ppSetNames[i];
            delete m_ppSetNames;
        }
    }

    std::list<std::string> m_Queue; SH3_STL_PAD // +0x44  phrases to say
    int          m_nVariant;        // +0x50  voice variant (-1: not known yet)
    SPhraseKey  *m_pPhrases;        // +0x54  "Phrases"
    int          m_nPhrases;        // +0x58
    char       **m_ppSetNames;      // +0x5C  "MorphSetNames"
    int          m_nSetNames;       // +0x60
    bool         m_bInit;           // +0x64
    CSpeechCtl  *m_pSpeech;         // +0x68
    CMorph     **m_ppMorphs;        // +0x6C  one per set name
    MorphCtl    *m_pCurrent;        // +0x70  the played controller (the first set's clone)
    int          m_nNeutral;        // +0x74
    bool         m_bFinished;       // +0x78  the played phrase ran to its end
};

class LipsSyncClass : public CRuntimeProps
{
public:
    LipsSyncClass();
    virtual unsigned int GetClassID() { return LIPSSYNC_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1);
};

// The runtime class's properties (defined here: a precompiled-header inline, see StdAfx.h).
inline LipsSyncClass::LipsSyncClass()
{
    ExportClass("LipsSync", "LipsSync Action Controller.", (RuntimeCategory)1000,
        new CListProp("Phrases", "Define mouth keys (right click -> add new entry)",
                      &((LipsSync *)0)->m_pPhrases, &((LipsSync *)0)->m_nPhrases, sizeof(SPhraseKey),
            new CGroupProp("", "", 0,
                new CCopyProp("Key", "input", "Key code", &((SPhraseKey *)0)->m_nKey, 4,
                new CStrProp("PhraseName", "Name of the phrase to play", ((SPhraseKey *)0)->m_szPhrase, sizeof(((SPhraseKey *)0)->m_szPhrase), 0)), 0),
        new CListProp("MorphSetNames", "Define the morph set names (right click -> add new entry)",
                      &((LipsSync *)0)->m_ppSetNames, &((LipsSync *)0)->m_nSetNames, 4,
            new CAllocStrProp("SetName", "Name of the morph set", 0, 0), 0)));
}

#endif // LIPSSYNC_LIPSSYNCCTL_H
