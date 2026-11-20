// Label.h - the "Label" controller (Data/Cfg/Label.cfg: section = label, AddNo/Add<i> and
// CheckNo/Check<i>).  EngAlloc lines 25 and 46 must stay.  Names not attested.
#ifndef SH3CONTROLLERS_LABEL_H
#define SH3CONTROLLERS_LABEL_H
#include "SH3CtlCommon.h"
#include "../FileManager/FileManager.h"

#define LABEL_CLASSID     0x3B2A5AE3
#define LABEL_BASECLASSID 0x334CE3DB    // also answered by IsKindOf (no other user found)

struct LabelEntry;

// On its first Action, adds to its target the controllers and user data listed for its label,
// checks the "Check" ones, then moves itself to the target's sub-objects.
class Label : public sController
{
public:
    char         m_szLabel[32];     // +0x40  "Label"
    unsigned int m_nID;             // +0x60  CreateInstance's id0

    Label(sRuntimeInstance **list, unsigned int id) : sController(list)
    { OpenCfg(); m_nID = id; m_szLabel[0] = 0; }
    Label(Label &other);
    virtual ~Label();
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Label(*this); }
    virtual unsigned int GetClassID() { return LABEL_CLASSID; }
    virtual bool IsKindOf(unsigned int id)
    { return id == LABEL_CLASSID || id == LABEL_BASECLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);

    void OpenCfg();
    LabelEntry *FindLabel(char *name);
};

class LabelClass : public CRuntimeProps
{
public:
    LabelClass();
    virtual unsigned int GetClassID() { return LABEL_CLASSID; }
// The runtime class "Label" (category 1000): one property, "Label" (up to 31 characters), the
// section name in Data/Cfg/Label.cfg.  The id0 given here is passed on to every controller the
// label creates.
// (These comment lines keep CreateInstance's EngAlloc on its original line, 46.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) Label(list, id0); }
};

// one cached label: its sub-object list holds a LabelItem per "AddN"/"CheckN" entry
struct LabelEntry : public sRefTarget
{
    LabelEntry(sRuntimeInstance **list) : sRefTarget(list) {}
};

// ID[0] = 0 (Add) or 1 (Check), ID[1] = the sRuntimeClass
struct LabelItem : public sRuntimeInstance
{
    LabelItem(sRuntimeInstance **list, unsigned int type, sRuntimeClass *rc) : sRuntimeInstance(list)
    { ID[0] = type; ID[1] = (unsigned int)rc; }
};

#endif // SH3CONTROLLERS_LABEL_H
