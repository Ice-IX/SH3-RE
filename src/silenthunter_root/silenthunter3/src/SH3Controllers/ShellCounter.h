// ShellCounter.h - the "ShellCounter" action controller (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\ShellCounter.h", included
// relative to the TU; EngAlloc lines 22 (Clone) and 31 (CreateInstance) must stay).  It counts, in
// the game root's statistics, the shells its object (a shell) fired by the player's unit hits.
// Member names, the class name ShellCounterClass and the statistics offsets' meaning are FITTED.
#ifndef SH3CONTROLLERS_SHELLCOUNTER_H
#define SH3CONTROLLERS_SHELLCOUNTER_H
#include "SH3CtlCommon.h"

#define SHELLCOUNTER_CLASSID 0x3A214D0D
class ShellCounter : public sController
{
public:
    void *m_pRoot;                  // +0x40  the game root (id0 of the creation)
    void *m_pUnit;                  // +0x44  the unit that fired the shell
    int   m_nUnitId;                // +0x48
    ShellCounter(sRuntimeInstance **list, void *root) : sController(list) { m_pRoot = root; m_pUnit = 0; m_nUnitId = 0; }
    ShellCounter(ShellCounter &o) : sController(o) { m_pRoot = o.m_pRoot; m_pUnit = o.m_pUnit; m_nUnitId = o.m_nUnitId; }
    virtual ~ShellCounter();
    virtual unsigned int GetClassID() { return SHELLCOUNTER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SHELLCOUNTER_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ShellCounter(*this); }
    virtual sRuntimeClass *GetRuntimeClass(); virtual void Action(float dt);
};
class ShellCounterClass : public CRuntimeProps
{
public:
    ShellCounterClass() { ExportClass("ShellCounter", "ShellCounter Action Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return SHELLCOUNTER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) ShellCounter(list, (void *)id0); }
};

#endif // SH3CONTROLLERS_SHELLCOUNTER_H
