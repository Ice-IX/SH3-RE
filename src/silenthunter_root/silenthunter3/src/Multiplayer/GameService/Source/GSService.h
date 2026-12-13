// GSService.h - the game-service library's service base (GSService.cpp, 0x10045f20-0x100461e6) and its
// virtual base IGSService, shared by GSService.cpp and the client link service GSLink.cpp (0x100443a0-).
// ours: the header and every name in it.  CGSService (vftable 0x100553e0, IGSService vftable 0x100553d0 in
// it, vbtable 0x100553f8, a vtordisp in front of the virtual base): Configure/Start/Process/Stop check the
// state flags and call the derived class's Do* implementation.
#ifndef GSSERVICE_H
#define GSSERVICE_H

#include "GSTask.h"

#ifndef GSERR_STATE
#define GSERR_STATE     (-1006)
#endif

// The service interface (a virtual base).
class IGSService
{
public:
    IGSService() {}            // FITTED: in-class (an implicit one has no IL position and defers the derived constructors)
    virtual short Configure(void *settings) = 0;
    virtual short Start() = 0;
    virtual short Process() = 0;
    virtual short Stop() = 0;
};

class CGSService : public CGSItemBase, public virtual IGSService
{
public:
    CGSService();
    virtual ~CGSService();
    virtual void Release();
    virtual short DoConfigure(void *settings) = 0;
    virtual short DoStart() = 0;
    virtual short DoProcess() = 0;
    virtual short DoStop() = 0;
    virtual short Configure(void *settings);
    virtual short Start();
    virtual short Process();
    virtual short Stop();
    bool m_bConfigured;     // +0x20
    bool m_bStarted;        // +0x21
};

#endif
