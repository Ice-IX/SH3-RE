// GSTask.h - the game-service library's item base and task class (FITTED: the header and every name).
// CGSItemBase is GameServer.cpp's CGSItem (ctor 0x10041af0, destructor 0x10041b20, vftable 0x10054d88);
// CGSTask is GSService.cpp's (ctor 0x10045f20, vftable 0x100553bc).
#ifndef GSTASK_H
#define GSTASK_H

// The library's item base (FITTED view; the calls bind by address).
class CGSItemBase
{
public:
    CGSItemBase();                              // 0x10041af0
    virtual ~CGSItemBase();                     // 0x10041b20
    virtual void Reset();                       // 0x100085e0 (empty)
    void SetName(const char *name);             // 0x10041b60 (GSItem.cpp)
    int  m_n4;
    int  m_n8;
    char m_Name[0x10];
};

class CGSTask : public CGSItemBase
{
public:
    CGSTask();
    virtual ~CGSTask();
    virtual void Reset();
    virtual bool Init(int count) = 0;
    virtual bool Shutdown() = 0;
    virtual void Purge() = 0;
    int m_n1C;
    int m_n20;
    int m_n24;
};

#endif
