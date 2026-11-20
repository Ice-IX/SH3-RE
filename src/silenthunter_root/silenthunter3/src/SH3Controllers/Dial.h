// Dial.h - the "Dial" controller: a cockpit dial (needle or slider) bound to a game value and
// draggable with the mouse (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\Dial.h"; EngAlloc lines 55 (Clone) and 69 (CreateInstance) must stay).
// Class and member names not attested except the property names.
#ifndef SH3CONTROLLERS_DIAL_H
#define SH3CONTROLLERS_DIAL_H
#include "SH3CtlCommon.h"
#include "DialCore.h"

#define DIAL_CLASSID     0x6479FAF4
#define MSG_DIAL_MOUSE   0xF763DFB7     // Message: b = DialMouse *

extern float *g_pDialValues;   // the game's value table (SetValues); Message(MSG_DIAL_MOUSE) argument a:
struct DialMouse
{
    float x, y;                     // +0x00  0..1
    bool  drag;                     // +0x08
    int   cmd;                      // +0x0C  out
    float value;                    // +0x10  out
};

class Dial : public sController
{
public:
    int   m_nType;                  // +0x40  "Type" (index into the game's value table)
    float m_DispMin, m_DispMax;     // +0x44  "DispVal"
    float m_RealMin, m_RealMax;     // +0x4C  "RealVal"
    int   m_nDisplay;               // +0x54  "Display": 0 circular, 1 linear
    float m_fLog;                   // +0x58  "LogFactor"
    char  m_Command[0x40];          // +0x5C  "Command"
    bool  m_bCmdOnDrag;             // +0x9C  "CmdOnDrag"
    bool  m_bRelDrag;               // +0x9D  "RelativeDrag"
    CDial m_Dial;                   // +0xA0
    float m_Rot[3][3];              // +0xE8  the object's initial rotation
    bool  m_bInit;                  // +0x10C

    Dial(sRuntimeInstance **list, unsigned int id);
    Dial(Dial &other);
    __forceinline virtual ~Dial() { g_pDialValues = 0; }   // FITTED __forceinline
    virtual unsigned int GetClassID() { return DIAL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == DIAL_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void SetValues(float *values, int (*getID)(const char *name));   // 14
    bool Setup();
// Setup (first Action, once the game has called SetValues) saves the object's rotation and
// initialises m_Dial from the properties; each Action then shows the current value.  Message
// converts a mouse position into a value and the command to send (DialMouse::cmd / value);
// it answers 1 when a command is to be sent.  The value table pointer is shared by all dials
// (g_pDialValues) and is cleared when any Dial is destroyed.
//
// (These comment lines keep Clone's EngAlloc on its original line, 55.)
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) Dial(*this); }
};

class DialClass : public CRuntimeProps
{
public:
    DialClass();
    virtual unsigned int GetClassID() { return DIAL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
//
//
//
//
//
    { return new(__FILE__, __LINE__) Dial(list, id); }
};

#endif // SH3CONTROLLERS_DIAL_H
