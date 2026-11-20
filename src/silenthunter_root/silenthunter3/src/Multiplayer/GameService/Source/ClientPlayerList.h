// ClientPlayerList.h - the client's list of the session's players (game-service library; FITTED: the
// header and every name in it).  The list's virtual accessors are defined in the class: they are emitted
// after the constructor, before the out-of-line members of ClientPlayerList.cpp (0x10040670-0x10040730).
#ifndef CLIENTPLAYERLIST_H
#define CLIENTPLAYERLIST_H

#include "GameService.h"
#include "GSTask.h"

// The library's player list base (GSPlayerList.cpp, 0x10041590-0x100417e0, vftable 0x10054d50).  m_n1C is
// the capacity, m_n20 the number of players.
class CGSPlayerList : public CGSTask
{
public:
    CGSPlayerList();
    virtual ~CGSPlayerList();
    virtual bool Init(int count);
    virtual bool Shutdown();
    virtual void Purge();
    virtual bool Create(int count) = 0;
    virtual bool Destroy() = 0;
    virtual ClientPlayer *Set(int i, ClientPlayer *from) = 0;
    virtual bool Clear(int i) = 0;
    virtual ClientPlayer *Get(int i) = 0;
    virtual ClientPlayer *GetAt(int i) = 0;
    virtual void Move(int to, int from) = 0;
    ClientPlayer *Add(ClientPlayer *p);
    bool Remove(int i);
    int IndexOf(int id);
    ClientPlayer *GetChecked(int i);
    bool RemoveById(int id);
    ClientPlayer *Find(int id);
};

class ClientPlayerList : public CGSPlayerList
{
public:
    ClientPlayer *m_pPlayers;   // +0x28

    ClientPlayerList();
    virtual ~ClientPlayerList();
    virtual bool Create(int count);
    virtual bool Destroy();
    virtual ClientPlayer *Set(int i, ClientPlayer *from)
    {
        if (!m_pPlayers)
            return 0;
        m_pPlayers[i].Copy(from);
        return &m_pPlayers[i];
    }
    virtual bool Clear(int i)
    {
        if (!m_pPlayers)
            return false;
        m_pPlayers[i].Reset();
        return true;
    }
    virtual ClientPlayer *Get(int i)
    {
        if (!m_pPlayers)
            return 0;
        return &m_pPlayers[i];
    }
    virtual ClientPlayer *GetAt(int i)
    {
        if (!m_pPlayers)
            return 0;
        return &m_pPlayers[i];
    }
    virtual void Move(int to, int from)
    {
        if (m_pPlayers) {
            m_pPlayers[to].Copy(&m_pPlayers[from]);
            m_pPlayers[from].Reset();
        }
    }
    ClientPlayer *Find(int id);
    ClientPlayer *GetChecked(int i);
    ClientPlayer *AddNext();
};

#endif
