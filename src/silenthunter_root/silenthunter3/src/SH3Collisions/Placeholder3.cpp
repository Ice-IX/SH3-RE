// Placeholder3.cpp - FITTED (not recovered source), for the from-source link only: the dead
// callers of the 13 Utils.dll and the 5 property.dll phantom imports (see Placeholder1.cpp).  The
// callees are exports SH3Collisions.act does not import; they are not evidence.
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include "../Utils/GameplaySettings.h"
#include "../Utils/UtilsInterfaces.h"

void ColPhantomUtils(sObject *obj, float (&v)[3], float &r)    // FITTED
{
    utl::ComputeBoundingSphere(obj, v, r);
    CreateLibrary(0);
    DeleteLibrary(0);
    GetDefaultSet();
    GetGameplaySettings();
    GetLanguage(0);
    GetLanguageStr(0);
    GetLibrary(0);
    GetLocalVarsFrom(0);
    GetTimeCompr((E_TimeCompr)0);
    GetTimeComprManager();
    GetVoiceShortPath();
    InitMiniDumper(0);
}

void ColPhantomProperty(CProperty *p, CArrayProp *a)    // FITTED
{
    p->CProperty::GetType();
    CRuntimeProps::FindProperty(0, 0, 0);
    a->CArrayProp::GetElemAddr(0, 0, 0);
    p->Load(0, 0, 0, 0);
    a->CArrayProp::LoadValue(0, 0, 0, 0);
}
