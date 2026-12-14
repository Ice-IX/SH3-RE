// Placeholder3.cpp - not recovered source: unreferenced functions that call MessageNet.dll and
// FileManager.dll exports (never called; the linker discards them).  See Placeholder1.cpp.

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
