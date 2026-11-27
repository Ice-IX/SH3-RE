// LipsSync.cpp - LipsSync.act, third object (0x10002286-0x10003b89; name not attested): the
// LipsSync controller (LipsSyncCtl.h) and LipsSyncMng (LipsSyncMng.h), with the std::list/std::map
// instances.  Compiled with the precompiled header (/YuStdAfx.h, layouts/lipssync.py); the engine
// operators are defined here, after it (StdAfx.h).
#include "StdAfx.h"
#include <string.h>
#include <stdlib.h>
#include "../Kernel/EngOperators.h"
#include "LipsSyncMng.h"
#include "../Stability/Stability.h"
static LipsSyncMng *g_pLipsSyncMng;
static LipsSyncClass g_LipsSyncClass;
static LipsSyncMngClass g_LipsSyncMngClass;

// FUNCTION: LIPSSYNC 0x10002286
sRuntimeClass *LipsSync::GetRuntimeClass()
{
    return &g_LipsSyncClass;
}

// FUNCTION: LIPSSYNC 0x1000228c
bool LipsSync::IsTalking()
{
    return m_pCurrent && m_pCurrent->running;
}

// The voice variant of the unit (the object's grandparent): the prefix of the phrase files.
// FUNCTION: LIPSSYNC 0x100022a0
int LipsSync::GetVoiceVariant()
{
    sObject *o = (sObject *)target;
    for (int i = 2; i; i--) {
        o = o->parent;
        if (!o)
            return -1;
    }
    int variant = -1;
    sRuntimeInstance *voice = o->subObjects->FindByID(0, VOICE_ID1, 0);
    if (voice)
        variant = voice->Message(VOICE_GETVARIANT, 0, 0);
    return variant;
}

// Loads the phrase's mouth keys (from LipsSyncMng) into the played clone and restarts it; the
// first key starts from the neutral target when the set has one; target numbers outside the set
// fall back to target 0.  Starts the audio through the "Speech" controller unless the phrase is
// "sil" (silence).
// FUNCTION: LIPSSYNC 0x100022e4
bool LipsSync::Play(char *phrase)
{
    m_bFinished = false;
    SMouthKey *keys;
    int n = g_pLipsSyncMng->GetPhrase(phrase, &keys);
    if (!n)
        return false;
    STAB_DO(if (!m_ppMorphs || !m_ppMorphs[0]) { if (m_pSpeech && strcmp(phrase, "sil")) m_pSpeech->Speak(phrase); return true; }) m_ppMorphs[0]->Resize(n);     // KRN-50: set 0 was dropped (< 2 neutral targets): the voice without the lips
    for (int i = 0; i < n; i++) {
        if (i == 0)
            m_ppMorphs[0]->SetValue(0, m_ppMorphs[0]->m_nNeutral < m_ppMorphs[0]->m_pCtl->m_nTargets ? m_ppMorphs[0]->m_pCtl->m_nTargets - 1 : ((keys[0].m_nTarget > 0 && keys[0].m_nTarget <= m_ppMorphs[0]->m_nNeutral) ? keys[0].m_nTarget - 1 : 0));
        else
            m_ppMorphs[0]->SetValue(i, (keys[i].m_nTarget > 0 && keys[i].m_nTarget <= m_ppMorphs[0]->m_nNeutral) ? keys[i].m_nTarget - 1 : 0);
        m_ppMorphs[0]->SetTime(i, keys[i].m_fTime);
    }
    m_ppMorphs[0]->m_pCtl->Reset();
    if (m_pSpeech && strcmp(phrase, "sil"))
        m_pSpeech->Speak(phrase);
    return true;
}

// ILipsSync::ChangeSet: switch the mouth shapes to the named set (e.g. another mood) and queue
// a silence so that the face settles on the new set.
// FUNCTION: LIPSSYNC 0x100023e6
bool LipsSync::ChangeSet(char *name)
{
    if (!name)
        return false;
    int i;
    for (i = 0; i < m_nSetNames; i++)
        if (m_ppSetNames[i] && !strcmp(m_ppSetNames[i], name))
            break;
    if (i < m_nSetNames) {
        CMorph *m = m_ppMorphs[0];
        if (m) {
            m->Attach(m_ppMorphs[i]);
            Say("sil");
            return true;
        }
    }
    return false;
}

// FUNCTION: LIPSSYNC 0x10002449
int LipsSync::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != LIPSSYNC_INTERFACE)
        return 0;
    return (int)(ILipsSync *)this;
}

// FUNCTION: LIPSSYNC 0x10002465
CPhrase::CPhrase(int keys)
{
    if (keys > 0) {
        m_pKeys = new SMouthKey[keys];
        m_nKeys = keys;
    } else {
        m_nKeys = 0;
        m_pKeys = 0;
    }
}

// FUNCTION: LIPSSYNC 0x10002494
CPhrase::~CPhrase()
{
    if (m_pKeys)
        delete[] m_pKeys;
}

// FUNCTION: LIPSSYNC 0x100024a4
sRuntimeClass *LipsSyncMng::GetRuntimeClass()
{
    return &g_LipsSyncMngClass;
}

// FUNCTION: LIPSSYNC 0x100024aa
LipsSyncMngClass::LipsSyncMngClass() : sRuntimeClass("LipsSyncMng", 0, (RuntimeCategory)0)
{
}

// FUNCTION: LIPSSYNC 0x100024c6
//   LipsSyncMngClass::GetClassID (in-class; LipsSyncMng::GetClassID folded into it)

// FUNCTION: LIPSSYNC 0x10002788
int LipsSync::Load(char *data, int size)
{
    FreeSetNames();
    m_ppSetNames = 0;
    m_nSetNames = 0;
    return sController::Load(data, size);
}

// FUNCTION: LIPSSYNC 0x1000305b
int LipsSyncMng::GetPhrase(char *name, SMouthKey **keys)
{
    std::map<std::string, CPhrase *>::iterator it;
    it = m_Phrases.find(name);
    if (it != m_Phrases.end()) {
        CPhrase *p = it->second;
        *keys = p->m_pKeys;
        return p->m_nKeys;
    }
    *keys = 0;
    return 0;
}

// defaults: four mouth sets, one per mood (morph data block names, see FindMorphCtl)
// FUNCTION: LIPSSYNC 0x10003255
void LipsSync::Init()
{
    m_nNeutral = 0;
    m_nSetNames = 4;
    m_ppSetNames = new char *[4];
    m_ppSetNames[0] = new char[strlen("SpeechNormal") + 1];
    strcpy(m_ppSetNames[0], "SpeechNormal");
    m_ppSetNames[1] = new char[strlen("SpeechHappy") + 1];
    strcpy(m_ppSetNames[1], "SpeechHappy");
    m_ppSetNames[2] = new char[strlen("SpeechAngry") + 1];
    strcpy(m_ppSetNames[2], "SpeechAngry");
    m_ppSetNames[3] = new char[strlen("SpeechScared") + 1];
    strcpy(m_ppSetNames[3], "SpeechScared");
    m_pCurrent = 0;
    m_ppMorphs = 0;
    m_Queue.clear();
}

// Queues "<variant>\<phrase>" (or "sil", the silence).
// FUNCTION: LIPSSYNC 0x10003318
bool LipsSync::Say(char *phrase)
{
    static char s_szPhrase[256];
    if (g_pLipsSyncMng && m_pCurrent && phrase) {
        if (strcmp(phrase, "sil")) {
            if (m_nVariant < 0)
                m_nVariant = GetVoiceVariant();
            if (m_nVariant > 100 || m_nVariant < 0)
                m_nVariant = 1;
            char num[30];
            itoa(m_nVariant, num, 10);
            strcpy(s_szPhrase, num);
            strcat(s_szPhrase, "\\");
            strcat(s_szPhrase, phrase);
        } else
            strcpy(s_szPhrase, phrase);
        if (m_Queue.size() <= 50) {
            std::string s(s_szPhrase);
            m_Queue.push_back(s);
            return true;
        }
    }
    return false;
}

// FUNCTION: LIPSSYNC 0x100033f2
void LipsSync::StopTalking()
{
    m_bInit = false;
    m_Queue.clear();
}

// First run: clone the morph controllers of the MorphSetNames sets (as FacialExpression does),
// then find or create the object's "Speech" controller.  Later frames: when the played clone has
// stopped, the next queued phrase is played; a phrase that ran to its end (m_bFinished) is reset
// and evaluated at its last key time so that the face rests on the last mouth shape (the meaning
// of the clone's +0x38 flag pointer is not known).
// FUNCTION: LIPSSYNC 0x100033fe
void LipsSync::Action(float dt)
{
    if (!m_bInit) {
        sObject *obj = (sObject *)target;
        if (!obj || !obj->IsKindOf(8))
            return;
        sGeometry *geom = ((sObject *)target)->geometry;
        if (!geom)
            return;
        if (!m_pCurrent) {
            if (!m_ppMorphs) {
                m_ppMorphs = new CMorph *[m_nSetNames];
                memset(m_ppMorphs, 0, m_nSetNames * sizeof(CMorph *));
            }
            for (int i = 0; i < m_nSetNames; i++) {
                if (!m_ppSetNames[i])
                    continue;
                sRuntimeInstance *ctl = FindMorphCtl(m_ppSetNames[i], obj);
                if (!ctl || !ctl->IsKindOf(24))
                    continue;
                m_ppMorphs[i] = new CMorph(ctl, i != 0);
                MorphCtl *c = m_ppMorphs[i]->m_pCtl;
                if (!c)
                    continue;
                if (i == 0) {
                    m_nNeutral = m_ppMorphs[i]->m_nNeutral;
                    c->Assign(geom->vertices, (bool *)&geom->_unk_0xa4, 0);
                    c->Link((sAutoList **)&geom->controllers);
                    m_pCurrent = c;
                }
                c->Stop();
                c->self = 0;
                if (m_nNeutral < 2 || m_nNeutral != m_ppMorphs[i]->m_nNeutral) {
                    CMorph *m = m_ppMorphs[i];
                    if (m) {
                        m->Release();
                        delete m;
                    }
                    m_ppMorphs[i] = 0;
                }
            }
            if (!m_pCurrent)
                return;
        }
        sObject *o = (sObject *)target;
        sRuntimeInstance **ctls = (sRuntimeInstance **)&o->controllers;
        if (*ctls) {
            m_pSpeech = (CSpeechCtl *)(*ctls)->FindByID(0, SPEECH_ID1, 0);
            if (!m_pSpeech) {
                m_pSpeech = (CSpeechCtl *)sRuntimeClass::Create("Speech", ctls, 0, 0);
                if (m_pSpeech) {
                    m_pSpeech->Assign(o, 0, 0);
                    m_pSpeech->Reset();
                }
            }
        }
        m_bInit = true;
    } else if (m_pCurrent) {
        bool running = m_pCurrent->running;
        if (!running && m_Queue.size()) {
            Play((char *)m_Queue.front().c_str());
            m_Queue.pop_front();
            return;
        }
        if (running && m_pCurrent->_unk_0x38 && !*(bool *)m_pCurrent->_unk_0x38)
            m_bFinished = true;
        if (!m_pCurrent->running && m_pCurrent->_unk_0x38 && *(bool *)m_pCurrent->_unk_0x38 && m_bFinished
            && m_pCurrent->m_nKeys > 0) {
            int done = m_pCurrent->_unk_0x38;
            m_pCurrent->_unk_0x38 = 0;
            m_pCurrent->Reset();
            m_pCurrent->Action(m_pCurrent->m_pTimes[m_pCurrent->m_nKeys - 1]);
            m_pCurrent->_unk_0x38 = done;
            m_bFinished = false;
        }
    }
}

// One phrase file: "<name>\0" then 8-byte keys {float time (seconds), u16 target + 1, 2 unused
// bytes}.  A name already loaded is ignored (returns 0); otherwise returns the key count.
// FUNCTION: LIPSSYNC 0x10003679
int LipsSyncMng::Load(char *data, int size)
{
    int len = strlen(data) + 1;
    char *p = data + len;
    int n = (size - len) / 8;
    CPhrase *phrase = new CPhrase(n);
    std::pair<std::map<std::string, CPhrase *>::iterator, bool> r =
        m_Phrases.insert(std::map<std::string, CPhrase *>::value_type(data, phrase));
    if (!r.second) {
        delete phrase;
        return 0;
    }
    for (int i = 0; i < n; i++) {
        phrase->m_pKeys[i].m_fTime = *(float *)p;
        p += 4;
        phrase->m_pKeys[i].m_nTarget = *(unsigned short *)p;
        p += 4;
    }
    return n;
}

// FUNCTION: LIPSSYNC 0x100037c5
LipsSync::LipsSync(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_nVariant = -1;
    m_pPhrases = 0;
    m_bInit = false;
    m_pSpeech = 0;
    m_bFinished = false;
    Init();
}

// FUNCTION: LIPSSYNC 0x1000380d
//   LipsSync::GetClassID (in-class; LipsSyncClass::GetClassID folded into it)
// FUNCTION: LIPSSYNC 0x10003813
//   LipsSync::IsKindOf (in-class)

// FUNCTION: LIPSSYNC 0x10003835
LipsSync::LipsSync(LipsSync &other) : sController(other)
{
    m_nVariant = -1;
    m_bFinished = false;
    m_nNeutral = 0;
    m_pCurrent = 0;
    m_ppMorphs = 0;
    m_pSpeech = 0;
    m_bInit = false;
    m_nPhrases = other.m_nPhrases;
    m_pPhrases = new SPhraseKey[m_nPhrases];
    int i;
    for (i = 0; i < m_nPhrases; i++)
        m_pPhrases[i] = other.m_pPhrases[i];
    m_nSetNames = other.m_nSetNames;
    m_ppSetNames = new char *[m_nSetNames];
    for (i = 0; i < m_nSetNames; i++) {
        char *s = other.m_ppSetNames[i];
        m_ppSetNames[i] = new char[strlen(s) + 1];
        strcpy(m_ppSetNames[i], s);
    }
}

// FUNCTION: LIPSSYNC 0x10003928
LipsSync::~LipsSync()
{
    FreeSetNames();
    delete m_pPhrases;
    if (m_ppMorphs) {
        for (int i = 0; i < m_nSetNames; i++)
            if (CMorph *m = m_ppMorphs[i]) {
                m->Release();
                delete m;
            }
        delete m_ppMorphs;
    }
}

// FUNCTION: LIPSSYNC 0x100039b0
void LipsSyncMng::Clear()
{
    for (std::map<std::string, CPhrase *>::iterator it = m_Phrases.begin(); it != m_Phrases.end(); ++it)
        delete it->second;
    m_Phrases.clear();
}

// FUNCTION: LIPSSYNC 0x100039f6
int LipsSyncMng::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == LIPSSYNCMNG_CLEAR) {
        Clear();
        return 1;
    }
    return 0;
}

// FUNCTION: LIPSSYNC 0x10003a3b
sRuntimeInstance *LipsSync::Clone()
{
    return new LipsSync(*this);
}

// FUNCTION: LIPSSYNC 0x10003a5f
sRuntimeInstance *LipsSyncClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
{
    return new LipsSync(list, (sObject *)id0);
}

// FUNCTION: LIPSSYNC 0x10003aa5
LipsSyncMng::~LipsSyncMng()
{
    Clear();
    g_pLipsSyncMng = 0;
}

// FUNCTION: LIPSSYNC 0x10003acb
//   LipsSyncMng::IsKindOf (in-class)

// FUNCTION: LIPSSYNC 0x10003aed
LipsSyncMng::LipsSyncMng() : sRuntimeInstance(&sRuntimeInstance::globallist)
{
    ID[0] = LIPSSYNCMNG_ID0;
    ID[1] = LIPSSYNCMNG_ID1;
}

// The one instance (found again by its ID).
// FUNCTION: LIPSSYNC 0x10003b39
sRuntimeInstance *LipsSyncMngClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
{
    if (!sRuntimeInstance::globallist || !sRuntimeInstance::globallist->FindByID(LIPSSYNCMNG_ID0, LIPSSYNCMNG_ID1, 0))
        g_pLipsSyncMng = new LipsSyncMng;
    return g_pLipsSyncMng;
}

// In-class and compiler-generated members:
// FUNCTION: LIPSSYNC 0x100025d2
//   LipsSyncClass::LipsSyncClass (LipsSyncCtl.h)
// FUNCTION: LIPSSYNC 0x100024cc
//   LipsSyncMngClass::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x1000274c
//   CGroupProp::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x1000276a
//   CStrProp::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x10003a88
//   LipsSync::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x10003b1c
//   LipsSyncMng::`scalar deleting destructor'
//
// std::list<std::string> (m_Queue), std::map<std::string, CPhrase *> (m_Phrases) and the std
// exceptions they throw (<list>, <xtree>, <stdexcept>):
// FUNCTION: LIPSSYNC 0x100024ea
//   list _Node::_Node(next, prev, value)
// FUNCTION: LIPSSYNC 0x1000250d
//   pair<const string, CPhrase *>::pair(const pair &)
// FUNCTION: LIPSSYNC 0x10002529
//   logic_error::logic_error(const string &)
// FUNCTION: LIPSSYNC 0x1000254b
//   logic_error::~logic_error
// FUNCTION: LIPSSYNC 0x10002566
//   logic_error::what
// FUNCTION: LIPSSYNC 0x1000256f
//   logic_error::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x1000258c
//   length_error::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x100025af
//   out_of_range::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x100027d7
//   _Tree::_Lbound
// FUNCTION: LIPSSYNC 0x1000280d
//   _Tree::_Lrotate
// FUNCTION: LIPSSYNC 0x1000284f
//   _Tree::_Rrotate
// FUNCTION: LIPSSYNC 0x10002893
//   _Tree::const_iterator::_Inc
// FUNCTION: LIPSSYNC 0x100028c9
//   _Tree::const_iterator::_Dec
// FUNCTION: LIPSSYNC 0x10002908
//   _Tree_nod::_Node::_Node(left, parent, right, value, color)
// FUNCTION: LIPSSYNC 0x1000293b
//   list _Node::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x1000295c
//   _Tree_nod::_Node::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x1000297d
//   list::_Buynode(next, prev, value)
// FUNCTION: LIPSSYNC 0x100029e9
//   list::_Incsize
// FUNCTION: LIPSSYNC 0x10002a3a
//   logic_error::logic_error(const logic_error &)
// FUNCTION: LIPSSYNC 0x10002a63
//   length_error::~length_error
// FUNCTION: LIPSSYNC 0x10002a6e
//   length_error::length_error(const length_error &)
// FUNCTION: LIPSSYNC 0x10002a86
//   _Tree::_Buynode(left, parent, right, value, color)
// FUNCTION: LIPSSYNC 0x10002af8
//   _Tree::find
// FUNCTION: LIPSSYNC 0x10002b3c
//   list::_Insert
// FUNCTION: LIPSSYNC 0x10002b6b
//   list::_Buynode()
// FUNCTION: LIPSSYNC 0x10002bdc
//   _Tree::_Insert
// FUNCTION: LIPSSYNC 0x10002d2f
//   _Tree::erase(iterator)
// FUNCTION: LIPSSYNC 0x10002faa
//   out_of_range::~out_of_range
// FUNCTION: LIPSSYNC 0x10002fb5
//   out_of_range::out_of_range(const out_of_range &)
// FUNCTION: LIPSSYNC 0x10002fcd
//   _Tree::_Buynode()
// FUNCTION: LIPSSYNC 0x100030ae
//   list::list()
// FUNCTION: LIPSSYNC 0x100030c1
//   list::erase(iterator)
// FUNCTION: LIPSSYNC 0x10003100
//   list::clear
// FUNCTION: LIPSSYNC 0x10003139
//   _Tree::insert(const value_type &)
// FUNCTION: LIPSSYNC 0x100031dc
//   list::_Tidy
// FUNCTION: LIPSSYNC 0x100031f4
//   _Tree::_Erase
// FUNCTION: LIPSSYNC 0x10003230
//   _Tree::_Init
// FUNCTION: LIPSSYNC 0x1000374c
//   _Tree::clear
// FUNCTION: LIPSSYNC 0x10003772
//   _Tree::erase(first, last)
// FUNCTION: LIPSSYNC 0x10003a0f
//   _Tree::_Tidy
