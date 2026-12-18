// PageGame.h -- "Page game" (id 0x6b000000): the in-game page, plus the sweep helpers and
// small math helpers that live in the same TU and are used all over the game (sh3.exe).
#pragma once
#include "PagesC_ext.h"
#include "../MPMaster.h"

#include "../MessageFinder.h"   // CMessageFinder: sends its message to each swept object (defined in PageGame.cpp)

// Applies a finder to an object and/or to its child lists (+0x20, +0x24, +0xa0).
class CChildSweeper : public sVirtual {
public:
    sVirtual* m_finder;         // +0x04
    unsigned int m_msg;         // +0x08
    unsigned int m_flags;       // +0x0c  1: recursive, 2: object, 4/8/0x10: child lists
    CChildSweeper(sVirtual* finder, unsigned int msg, unsigned int flags)
        : m_finder(finder), m_msg(msg), m_flags(flags) {}
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
};
sObject* SweepObjects(sObject* root, sVirtual* finder, unsigned int msg, unsigned int flags);

void TransformPoint(float* out, Transform3D* tr, float* v);     // 0x44c080

// (IMultiplayerSession slot 9 GetLocal: MPMaster.h)
intptr_t GetMultiplayerValue(sVirtual* obj);

class CPageGame : public MenuPage {
public:
    CPageGame(MenuItem* parent, const char* name);
    virtual ~CPageGame();                                            // 0x44cc20
    virtual void Draw(void* cam);                                    // 0x44d470
    virtual void SaveScrollOrigin();
    virtual void Refresh();                                          // 0x44c1e0
    virtual void Action(float dt);                                   // 0x44c460
    virtual void ResetAlpha();                                       // 0x44ce80
    void DrawPlayerNames(sCamera* cam);                              // 0x44ca50
    void LoadGame();                                                 // 0x44ccc0

    intptr_t m_cmdPageMgr;      // +0x108  the command panel's page manager (MenuCmd; panel query 0x736dc21a)
    bool m_endCmdSent, m_waitingBarrier, m_barrierSetUp, m_connLostShown; // +0x10c end-of-game command sent (multiplayer), +0x10d waiting at the start barrier, +0x10e barrier set up, +0x10f "connection lost" shown
    intptr_t m_reportFlags;     // +0x110  report flags object (library 0x2ab52f64), fetched once
};
