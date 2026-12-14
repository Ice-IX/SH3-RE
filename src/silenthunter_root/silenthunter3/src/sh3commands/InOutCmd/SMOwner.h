// SMOwner.h -- the owner of a running state machine (the first argument of SME::CAction::Execute) as the
// scripted actions see it: the order actions (AI_SM_Actions.cpp) and the sound actions (Menu/SoundSM.cpp).
// The owner is the running SME::IStateMachine (StateMachine.h): slots named after it (vf00: its destructor; the
// arguments are left out), GetGraph its GetClass, GetUnit its GetUserData.  Needs StateMachine.h (SME::CGraphElem) and Kernel.h first.
#ifndef SH3COMMANDS_SMOWNER_H
#define SH3COMMANDS_SMOWNER_H

class CSMOwner
{
public:
    virtual void vf00(); virtual void DeleteMe(); virtual void SetName(); virtual void GetName();
    virtual void Start(); virtual void Stop(); virtual void Reset(); virtual void Update();
    virtual void GetStateIndex(); virtual void GetNextStateIndex(); virtual void GetState(); virtual void GetNextState();
    virtual SME::CGraphElem *GetGraph();        // +0x30
    virtual void SetUserData();
    virtual sRefTarget *GetUnit();              // +0x38 the crew member / unit object
};

#endif
