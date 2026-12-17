// GSTask.h - the game-service library's item base and task class (the header and every name are ours).
// CGSItemBase is GSItem.h's (ctor 0x10041af0, destructor 0x10041b20, vftable 0x10054d88);
// CGSTask is GSService.cpp's (ctor 0x10045f20, vftable 0x100553bc).
#ifndef GSTASK_H
#define GSTASK_H

#include "GSItem.h"         // CGSItemBase (GSItem.cpp)

class CGSTask : public CGSItemBase
{
public:
    CGSTask();
    virtual ~CGSTask();
    virtual void Release();
    virtual bool Init(int count) = 0;
    virtual bool Shutdown() = 0;
    virtual void Purge() = 0;
    int m_nCapacity; // the player list's capacity (CGSPlayerList)
    int m_nCount;   // the number of players
    int m_unused_24;
};

#endif
