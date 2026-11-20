// Placeholder3.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/envsim_src.py); see Placeholder1.cpp.  The discarded callers of the MessageNet.dll (3 of
// the 10 of the fit: its other exports are class members) and FileManager.dll (1) phantoms.

struct sObject;

namespace MsgNet {
class IBaseObject;
class IMessenger;
template <class T> class TIDManager;
__declspec(dllimport) TIDManager<IBaseObject> *__cdecl ChangeDefaultIDManager(TIDManager<IBaseObject> *);
__declspec(dllimport) IMessenger *__cdecl ChangeDefaultMessenger(IMessenger *);
__declspec(dllimport) unsigned short __cdecl GetMessageDest(unsigned short);
}
__declspec(dllimport) void __cdecl ConvertToLocalPath(char *);

void EnvPhantomMessageNet()
{
    MsgNet::ChangeDefaultIDManager(0);
    MsgNet::ChangeDefaultMessenger(0);
    MsgNet::GetMessageDest(0);
}

void EnvPhantomFileManager(char *path)
{
    ConvertToLocalPath(path);
}
