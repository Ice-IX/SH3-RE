// UtilsMisc.h - part of the public interface of Utils.dll (see Utils.h).
#ifndef UTILS_UTILSMISC_H
#define UTILS_UTILSMISC_H

#include "UtilsDefs.h"

// ---------------------------------------------------------------------------
// Logging / misc
// ---------------------------------------------------------------------------
UTILS_API void WriteLog(char const *fmt, ...);
UTILS_API void Trace(char const *fmt, ...);
UTILS_API bool InitMiniDumper(char const *);
UTILS_API int GetLanguage(int which);
UTILS_API void SetLanguage(int which, int lang);
UTILS_API char const *const GetLanguageStr(int lang);   // decorated as returning a const pointer (QBD)
UTILS_API char *GetVoiceShortPath();

// Member-level exports: the export table has no implicit member (operator=) of IEngLoader.
// Implemented by sh3.exe (CSceneEngLoader, vtable 0x52d7dc: [0] Load 0x4d7780, [1] LoadQuiet
// 0x4d77c0; the vptr is at +0, i.e. IEngLoader is a polymorphic primary base); Utils.dll calls
// slot 1 (LoadQuiet) from MergeDatFiles (Language.cpp).  The virtuals are pure: Utils.dll
// neither defines nor exports them and nothing constructs a plain IEngLoader.
class IEngLoader
{
public:
    virtual bool Load(char *file) = 0;          // slot 0
    virtual void LoadQuiet(char *file) = 0;     // slot 1

    static UTILS_API void __cdecl SetEngineLoader(IEngLoader *loader);
    static UTILS_API IEngLoader *__cdecl GetEngineLoader();
    static UTILS_API void __cdecl MergeDatFiles(char *);
};

#endif // UTILS_UTILSMISC_H
