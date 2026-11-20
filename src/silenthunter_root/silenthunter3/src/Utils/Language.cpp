// Language.cpp - text/speech/lip-sync language selection and the engine loader hook
// (Utils.dll 0x10002c40-0x10002ec5).
#include <stdlib.h>
#include <io.h>
#include <direct.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "UtilsMisc.h"
#include "UtilsInterfaces.h"

// sh3.exe's CSceneEngLoader (scene.h): [0] Load [1] LoadQuiet.
struct IEngLoaderCallbacks
{
    virtual bool Load(char *file) = 0;
    virtual void LoadQuiet(char *file) = 0;
};

// Language codes 0..2 (GetLanguageStr; out-of-range codes give "en").
static char const s_szLanguage[3][4] = { "en", "de", "fr" };
static bool s_bLanguageReload = true;      // forces the first SetLanguage(1, ..) to load
static char *s_szDatPatterns[] = { "*.dat" };

// Three independent language slots (GetLanguage/SetLanguage `which`); sh3.exe (Game.cpp) sets
// them from main.cfg [SETTINGS]: 0 TextsLanguage, 1 VoicesLanguage (reloads voices and
// lip-sync data here), 2 KeybLanguage.
static int s_nLanguage0;
static int s_nLanguage1;
static int s_nLanguage2;
static IEngLoader *s_pEngLoader;           // sh3.exe's scene loader (SetEngineLoader)
static char s_szVoicePath[0x104];          // data/cfg/Localization.cfg [Speech] <code>
static char s_szLipsPath[0x104];           // data/cfg/Localization.cfg [LipsSync] <code>

// FUNCTION: UTILS 0x10002c40
char const *const GetLanguageStr(int lang)
{
    if (lang < 0 || lang >= 3)
        lang = 0;
    return s_szLanguage[lang];
}

// Loads every *.dat scene file of `dir` into the running scene through the engine loader's
// LoadQuiet (changes into the directory for the scan and back).
// FUNCTION: UTILS 0x10002c60
void IEngLoader::MergeDatFiles(char *dir)
{
    if (!s_pEngLoader)
        return;
    char cwd[MAX_PATH];
    _getcwd(cwd, MAX_PATH);
    if (chdir(dir))
        return;
    // A goto back to a label in front of the while keeps the one-trip loop top-tested and
    // rolled (codegen-recipes.md item 6); every for/while/continue form is unrolled.
    unsigned int i = 0;
top:
    while (i < sizeof(s_szDatPatterns) / sizeof(s_szDatPatterns[0]))
    {
        _finddata_t fd;
        long h = _findfirst(s_szDatPatterns[i], &fd);
        if (h != -1)
        {
            do
                ((IEngLoaderCallbacks *)s_pEngLoader)->LoadQuiet(fd.name);
            while (!_findnext(h, &fd));
            _findclose(h);
        }
        i++;
        goto top;
    }
    chdir(cwd);
}

// FUNCTION: UTILS 0x10002d20
int GetLanguage(int which)
{
    switch (which)
    {
    case 0: return s_nLanguage0;
    case 1: return s_nLanguage1;
    case 2: return s_nLanguage2;
    }
    return 0;
}

// Slot 1 (speech): when the language changes (or on the first call), and once both the
// engine loader and the runtime object 0x365a358c (presumably the speech manager) exist,
// reads the voice and lip-sync folders for the language code from Localization.cfg,
// sends message 0xe0b3da34 to that object and merges the lip-sync folder's .dat files.
// FUNCTION: UTILS 0x10002d50
void SetLanguage(int which, int lang)
{
    switch (which)
    {
    case 0:
        s_nLanguage0 = lang;
        break;
    case 1:
        if (s_nLanguage1 != lang || s_bLanguageReload)
        {
            sRuntimeInstance *speech;
            s_nLanguage1 = lang;
            speech = sRuntimeInstance::globallist->FindByID(0, 0x365a358c, 0);
            if (s_pEngLoader && speech)
            {
                s_bLanguageReload = false;
                CIniFile ini("data/cfg/Localization.cfg", false);
                char key[20];
                itoa(lang, key, 10);
                ini.GetPrivateProfileString("Speech", key, "0", s_szVoicePath, 0x104);
                ini.GetPrivateProfileString("LipsSync", key, "0", s_szLipsPath, 0x104);
                speech->Message(0xe0b3da34, 0, 0);
                IEngLoader::MergeDatFiles(s_szLipsPath);
            }
        }
        break;
    case 2:
        if (s_nLanguage2 != lang || s_bLanguageReload)
            s_nLanguage2 = lang;
        break;
    }
}

// FUNCTION: UTILS 0x10002ea0
char *GetVoiceShortPath()
{
    return s_szVoicePath;
}

// FUNCTION: UTILS 0x10002eb0
void IEngLoader::SetEngineLoader(IEngLoader *loader)
{
    s_pEngLoader = loader;
}

// FUNCTION: UTILS 0x10002ec0
IEngLoader *IEngLoader::GetEngineLoader()
{
    return s_pEngLoader;
}

// Holder of an object's local variable set: a sub-object (class ID 0x1ea5ab94) that answers
// message 0x6179b7b4 with its IVariables.
struct CLocalVars : public sRuntimeInstance
{
    IVariables *m_pVars;    // +0x18

    CLocalVars(sRuntimeInstance **list) : sRuntimeInstance(list)
    {
        m_pVars = 0;
        m_pVars = NewVarSet();
    }
    virtual ~CLocalVars()
    {
        if (m_pVars)
            m_pVars->Release();
    }
    // FUNCTION: UTILS 0x10002ed0
    virtual unsigned int GetClassID() { return 0x1ea5ab94; }
    // FUNCTION: UTILS 0x10002ee0
    virtual bool IsKindOf(unsigned int classID)
    {
        return classID == 0x1ea5ab94 || sRuntimeInstance::IsKindOf(classID);
    }
    // FUNCTION: UTILS 0x10002f10
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        if (msg == 0x6179b7b4)
            return (int)m_pVars;
        return 0;
    }
};

// FUNCTION: UTILS 0x10002f30
// ??_GCLocalVars@@UAEPAXI@Z

// The variable set attached to an object, created on first use as a CLocalVars sub-object.
// FUNCTION: UTILS 0x10002f70
IVariables *GetLocalVarsFrom(sRefTarget *obj)
{
    if (!obj)
        return 0;
    sRuntimeInstance *lv = obj->subObjects->FindByID(0, 0x1ea5ab94, 0);
    if (!lv)
    {
        lv = new CLocalVars(&obj->subObjects);
        if (!lv)
            return 0;
    }
    return (IVariables *)lv->Message(0x6179b7b4, 0, 0);
}
