// UtilsInterfaces.h - part of the public interface of Utils.dll (see Utils.h).
#ifndef UTILS_UTILSINTERFACES_H
#define UTILS_UTILSINTERFACES_H

#include "UtilsDefs.h"

// ---------------------------------------------------------------------------
// Interfaces implemented inside Utils.dll.  None of their virtuals is exported:
// slot names are ours (from the implementations), argument counts come from the
// implementation's `ret N` (see ENGINE_HEADERS.md).
// ---------------------------------------------------------------------------

// Receives the time-stop / time-resume notifications of the time compression manager.
class ITimeComprListener
{
public:
    virtual void OnTimeStop() = 0;      // compression went to 0
    virtual void OnTimeResume() = 0;    // compression left 0
};

// Time compression manager (static instance, TimeCompr.cpp).  vtable: [0] ~ [1..13]
// Return types other than float are void except IsLimited; sh3.exe ignores them.  The slots
// sh3.exe calls keep their int arguments.
class ITimeComprManager
{
public:
    virtual ~ITimeComprManager() {}
    virtual void Init() = 0;                             // registers the object ID
    virtual void Release() = 0;                          // releases the object ID
    virtual char const *GetComprName(int index) = 0;     // ini key of entry `index` (0..14)
    virtual void SetCompr(int index, float value) = 0;   // compression limit of entry `index`
    virtual float GetCompr(int index) = 0;
    virtual void DoCommand(int cmd, float value) = 0;         // command: 0 stop, 1 real time, 16 double, 17 halve, 18 clamp; sh3.exe Game.cpp
    virtual void SetTimeCompr(int mode, float factor) = 0;   // slot 7; sh3.exe MisEvTrigObj (1, 1.0f), MisContacts (5/10/11/12, 1.0f): drops time compression on events
    virtual int IsLimited() = 0;                         // compression below the current limit
    virtual void SetFrameTime(int t) = 0;                        // sets the frame time (float bits; sh3.exe Game.cpp passes *(int *)&dt)
    virtual float GetFrameTime() = 0;                    // slot 10; sh3.exe SubCmd reads the result as a float (fstp)
    virtual void EndFrame() = 0;                             // per frame: notifies the listeners of a stop/resume
    virtual void AddListener(intptr_t listener) = 0;             // adds an ITimeComprListener * (sh3.exe: IGamePause)
    virtual void RemoveListener(intptr_t listener) = 0;             // removes it
};
UTILS_API ITimeComprManager *GetTimeComprManager();
UTILS_API float GetTimeCompr(E_TimeCompr which);

// Variable set: named floats (VarSet.cpp, a std::map<std::string, float>).
// Only SetFloat is called by sh3.exe; the other names are placeholders.
class IVariables
{
public:
    virtual void Release() = 0;                                  // deletes the set
    virtual void SetFloat(char const *name, float value) = 0;    // sh3.exe SM_Mission 0x4c9e75 ("ContactBearing")
    virtual float GetFloat(char const *name) = 0;                // 0 if not set
    virtual bool IsEqual(char const *name, float value) = 0;
    virtual bool Test(char const *name, float lo, float hi) = 0; // lo <= v && v >= hi (sic, VarSet.cpp)
    virtual bool Remove(char const *name) = 0;
};
UTILS_API IVariables *GetDefaultSet();
UTILS_API IVariables *NewVarSet();
UTILS_API IVariables *GetLocalVarsFrom(sRefTarget *obj);

// Object library: sRefTargets by id (ObjectLibrary.cpp).  No virtual destructor.
// vtable: [0] Get [1] Add [2] Remove.  Not used by sh3.exe; the names are placeholders.
class IObjectLibrary
{
public:
    virtual sRefTarget *Get(unsigned int id) = 0;
    // false if `id` is taken (then `obj` is DeleteMe()'d when deleteIfTaken is set)
    virtual bool Add(unsigned int id, sRefTarget *obj, bool deleteIfTaken) = 0;
    virtual bool Remove(unsigned int id) = 0;        // deletes the object
};
UTILS_API IObjectLibrary *GetLibrary(unsigned int id);
UTILS_API bool CreateLibrary(unsigned int id);
UTILS_API bool DeleteLibrary(unsigned int id);

// Initialisation callbacks.  sh3.exe derives from IInit (non-virtual dtor).
// vtable: [0] pure [1] (ret 0) [2] (no-op, ret 0)
class IInit
{
public:
    // Return types are bool per sh3.exe's MisConsole object (0x52c5d4: Init returns al,
    // slot 1 is `xor al,al; ret`).  Only ~IInit is exported (member-level export: no
    // vftable or implicit member of the class is in the export table).
    virtual bool Init() = 0;
    virtual bool Deinit() { return false; }
    virtual void OnRelease() {}
    UTILS_API ~IInit();
};

// Manager of IInit objects (InitManager.cpp: a multimap id -> object).  Non-virtual dtor.
class IManagerInit
{
public:
    // ret 12; sh3.exe 0x51b600 (MisConsole).  `tries`: how often Init() may fail.
    virtual bool Register(IInit *obj, unsigned int id, int tries) = 0;
    virtual bool InitGroup(unsigned int id) = 0;    // Init() every object registered under id until all succeeded
    virtual bool DeinitGroup(unsigned int id) = 0;    // Deinit() the initialised objects under id
    virtual void Clear(bool release) = 0;       // clear (calling OnRelease() on every object first)
    UTILS_API ~IManagerInit();
    static UTILS_API IManagerInit *__cdecl GetInitManager();
};

// Engine loader callback interface (implemented by sh3.exe): IEngLoader, see UtilsMisc.h.

#endif // UTILS_UTILSINTERFACES_H
