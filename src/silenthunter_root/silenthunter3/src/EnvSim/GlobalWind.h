// GlobalWind.h - the global wind action controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\GlobalWind.h").
// EngAlloc lines 24 (Clone) and 38 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_GLOBALWIND_H
#define ENVSIM_GLOBALWIND_H
#include "EnvSim.h"

#define GLOBALWIND_CLASSID 0x3EBE6D6B
#define WINDRECEIVER_CLASSID 0xB056FA34     // the controllers that get the wind vector (+0x70)

// Each frame copies the wind vector (SetWind) into the wind receivers among the controllers of
// its object.
class GlobalWind : public sController
{
public:
    GlobalWind(sRuntimeInstance **list) : sController(list) {}
    GlobalWind(GlobalWind &other) : sController(other) {}
    virtual ~GlobalWind() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) GlobalWind(*this); }

    static void SetWind(float heading, float speed);
    static float s_vWind[3];
};

class GlobalWindClass : public sRuntimeClass
{
public:
    GlobalWindClass() : sRuntimeClass("GlobalWind", 0, (RuntimeCategory)1000) {}
    virtual unsigned int GetClassID() { return GLOBALWIND_CLASSID; }
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) GlobalWind(list);
    }
};

#endif
