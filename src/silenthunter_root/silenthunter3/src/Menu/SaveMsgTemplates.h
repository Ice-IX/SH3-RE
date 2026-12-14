// SaveMsgTemplates.h -- the message layers of the save messages (SaveMsgs.cpp) and the list-model messages
// (ListModelCtl_ext.h): TSaveMsg gives a CMessage its type id and a net id released on destruction; TSaveNetMsg
// adds the IMessage interface and the destination.  Needs IMessageNet.h and its names (CMessage, SIDNet,
// CMsgStream, IMessage, GetDefaultIDManager, GetDefaultMessenger) in scope.  Include it where the templates
// were: their position decides the emission order (SaveMsgs.cpp, codegen-recipes item 108).
#ifndef MENU_SAVEMSGTEMPLATES_H
#define MENU_SAVEMSGTEMPLATES_H

template <unsigned short ID>
class TSaveMsg : public CMessage {
public:
    SIDNet m_netID;                              // +24
    TSaveMsg(bool owned) : CMessage(owned) {}
    static void operator delete(void* p) { EngFree(p); } static void operator delete(void *p, char const *, int) { EngFree(p); }  // FITTED: empty late inline (emission order, codegen-recipes item 108)
    virtual ~TSaveMsg()
    {
        if (!m_netID.IsNil())
            GetDefaultIDManager()->ReleaseID(m_netID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet& GetID() { return m_netID; }
    virtual void Serialize(CMsgStream* s) = 0;
};

template <class BASE, unsigned int DEST>
class TSaveNetMsg : public BASE {
public:
    TSaveNetMsg(bool owned) : BASE(owned) {}
    virtual ~TSaveNetMsg()
    {
        if (this->m_bStatic && (this->m_Flags & 0x84))
            GetDefaultMessenger()->CancelMessage(this);
    }
    virtual void* GetInterface(unsigned int iid, unsigned short cls)
    {
        if (iid == 0xef92d140 && cls == 0)
            return static_cast<IMessage*>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return DEST; }
};

#endif
