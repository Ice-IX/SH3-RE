// SMOwner.h -- the owner of a running state machine (the first argument of SME::CAction::Execute) as the
// scripted actions see it: the order actions (AI_SM_Actions.cpp) and the sound actions (Menu/SoundSM.cpp).
// Only the two virtuals they call are known.  Needs StateMachine.h (SME::CGraphElem) and Kernel.h first.
#ifndef SH3COMMANDS_SMOWNER_H
#define SH3COMMANDS_SMOWNER_H

class CSMOwner
{
public:
    virtual void vf00(); virtual void vf01(); virtual void vf02(); virtual void vf03();
    virtual void vf04(); virtual void vf05(); virtual void vf06(); virtual void vf07();
    virtual void vf08(); virtual void vf09(); virtual void vf10(); virtual void vf11();
    virtual SME::CGraphElem *GetGraph();        // +0x30
    virtual void vf13();
    virtual sRefTarget *GetUnit();              // +0x38 the crew member / unit object
};

#endif
