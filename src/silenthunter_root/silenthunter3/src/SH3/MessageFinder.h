// MessageFinder.h -- PageGame.cpp's sweep callback CMessageFinder (vtable 0x52122c, ctor 0x44bf30), also used by
// Mission/MisUnits.cpp's ShowUnitObject (0x4b9e90: the disabled form), the gun / binocular pages, the unit picker
// and SubCmd.  Needs sVirtual (Kernel.h) first.
#pragma once

// (sh3.exe.)  A visitor for the engine's object-tree sweeps: for every object visited it sends
// the stored message (msg, p1, p2) to that object; with m_enabled false the replies are
// ignored (returns 0, so the sweep never stops early).  Used to broadcast one message to all
// objects of a model tree, e.g. PageGame's multiplayer setting sent to the bridge objects.
class CMessageFinder : public sVirtual {
public:
    int m_msg;                  // +0x04
    unsigned int m_p1;          // +0x08
    unsigned int m_p2;          // +0x0c
    bool m_enabled;             // +0x10
    CMessageFinder(int msg, unsigned int p1, unsigned int p2);   // 0x44bf30 (PageGame.cpp, inline there)
    CMessageFinder(int msg, unsigned int p1, unsigned int p2, bool enabled)
    {
        m_msg = msg;
        m_p1 = p1;
        m_p2 = p2;
        m_enabled = enabled;
    }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};
#ifdef MESSAGEFINDER_INLINE_CTOR   // the TUs where sh3.exe inlines it (PagesF_ext.h's pages); the others call 0x44bf30
inline CMessageFinder::CMessageFinder(int msg, unsigned int p1, unsigned int p2)
{
    m_msg = msg;
    m_p1 = p1;
    m_p2 = p2;
    m_enabled = true;
}
#endif
