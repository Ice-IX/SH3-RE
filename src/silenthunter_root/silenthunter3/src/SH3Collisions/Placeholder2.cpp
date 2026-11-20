// Placeholder2.cpp - FITTED (not recovered source), for the from-source link only: the dead
// callers of the 23 MessageNet.dll phantom imports (see Placeholder1.cpp).  The callees are
// exports SH3Collisions.act does not import; they are not evidence.
#include "../Kernel/Kernel.h"
#include "../MessageNet/IMessageNet.h"

namespace MsgNet
{
__declspec(dllimport) unsigned short __cdecl GetMessageDest(unsigned short);
__declspec(dllimport) IMessenger *__cdecl ChangeDefaultMessenger(IMessenger *);
__declspec(dllimport) TIDManager<IBaseObject> *__cdecl ChangeDefaultIDManager(TIDManager<IBaseObject> *);
}

using namespace MsgNet;

void ColPhantomMessageNet(IMessage *msg, CMessage *cmsg, ISaveLoad *sl, IObjectCreator *cr, IBaseObject *obj,
                          IMessenger *m)    // FITTED
{
    SIDNet id;
    msg->IMessage::Get_DispatchRate();
    msg->IMessage::Get_From();
    msg->IMessage::Get_TimePosted();
    msg->IMessage::Get_TimeToDispatch();
    msg->IMessage::Get_To();
    msg->IMessage::Get_ToMacID();
    msg->IMessage::Set_DispatchRate(0);
    msg->IMessage::Set_From(id);
    msg->IMessage::Set_TimePosted(0);
    msg->IMessage::Set_TimeToDispatch(0);
    msg->IMessage::Set_To(id);
    msg->IMessage::Set_ToMacID(0);
    sl->ISaveLoad::ConfigObject(0);
    cr->IObjectCreator::GetName();
    IObjectCreator::GetCreator(0);
    cmsg->CMessage::GetID();
    IMessenger::CreateMessenger();
    msg->IMessage::~IMessage();
    obj->IBaseObject::~IBaseObject();
    m->IMessenger::~IMessenger();
    GetMessageDest(0);
    ChangeDefaultMessenger(0);
    ChangeDefaultIDManager(0);
}
