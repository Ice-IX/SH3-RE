// RuntimeSwitch.h - IRuntimeSwitch: switches a runtime class on and off (the second base of the runtime classes of
// the ammunition user data, the zones controller and the sinking effects).  Ours (cleanup C5).
#ifndef SH3COL_RUNTIMESWITCH_H
#define SH3COL_RUNTIMESWITCH_H

struct IRuntimeSwitch
{
    virtual void Enable(bool enable) = 0;
};

#endif
