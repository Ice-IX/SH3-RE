// Label.cpp - "Label" (SH3Controllers.act, __FILE__ .\Label.cpp; EngAlloc lines 26, 47, 85 and
// 101 must stay).  The label file is opened by the first instance and closed by the last.
#include "Label.h"
#include "../Utils/UtilsMisc.h"
#include "../Stability/Stability.h"
// .data 0x1001f144 (name not attested)
char *g_pszLabelCfg = "Data/Cfg/Label.cfg";

// FITTED: gives the label file its local vtable copy (or CIniFile had an inline ctor)
class LabelIniFile : public CIniFile
{ public: LabelIniFile(char const *file, bool crypted) : CIniFile(file, crypted) {} };

CIniFile    *g_pLabelIni = 0;       // 0x1001f528
int          g_nLabelRefs = 0;      // 0x1001f52c
LabelEntry  *g_pLabels = 0;         // 0x1001f530  labels read so far
bool         g_bLabelCheck = 0;     // 0x1001f534  "-SETTINGS-" "Check"

// FUNCTION: SH3CONTROLLERS 0x1000a290
LabelClass::LabelClass()
{
    ExportClass("Label", "Label Action Controller.", (RuntimeCategory)1000,
// "Label": a named recipe of controllers.  Property "Label" names a section of
// Data/Cfg/Label.cfg; AddNo / Add0.. list runtime classes to create on the object, CheckNo /
// Check0.. classes that must already be there (a warning is traced otherwise).
// See OpenCfg / FindLabel / Action below.
        new(__FILE__, __LINE__) CStrProp("Label", "Object's label", (void *)offsetof(Label, m_szLabel), 0x20, 0));
}
ENG_ASSERT_OFFSET(Label, m_szLabel, 0x40);
LabelClass g_LabelClass;

// FUNCTION: SH3CONTROLLERS 0x1000a300
void Label::OpenCfg()
{
    if (g_nLabelRefs++ == 0)
    {
        // The first Label instance opens Data/Cfg/Label.cfg (plain text, not encrypted) and
        // reads "-SETTINGS-" / "Check" (yes/no; stored in g_bLabelCheck, not read by the code
        // of this file); the last one closes it and frees the label cache.
        //
        // How a label is applied (Action, once): the section is read once into a cached
        // LabelEntry; each "Add" class is instantiated into the object list that matches its
        // runtime category (1000 controllers, 1001 render controllers, 1002 user data; see
        // GetCategoryList), with the Label's own id0 as creation id, and controllers are
        // assigned to the object, reset and run once.  The Label then parks itself in the
        // object's sub-object list.
        //
        // (Padding: the EngAlloc calls stay on lines 26, 47, 85 and 101.)
        g_pLabelIni = new(__FILE__, __LINE__) LabelIniFile(g_pszLabelCfg, false);
        if (g_pLabelIni)
            g_bLabelCheck = g_pLabelIni->GetPrivateProfileYesNo("-SETTINGS-", "Check", false);
        else
            g_bLabelCheck = false;
    }
}
// FUNCTION: SH3CONTROLLERS 0x1000a3c0
Label::Label(Label &other) : sController(other)
{
    OpenCfg();
    m_nID = other.m_nID;
    strcpy(m_szLabel, other.m_szLabel);
}
// FUNCTION: SH3CONTROLLERS 0x1000a410
Label::~Label()
{
    if (--g_nLabelRefs == 0)
    {
        delete g_pLabelIni;
        g_pLabelIni = 0;
        while (g_pLabels)
            delete g_pLabels;
    }
}
// FUNCTION: SH3CONTROLLERS 0x1000a460
sRuntimeClass *Label::GetRuntimeClass() { return &g_LabelClass; }
// FUNCTION: SH3CONTROLLERS 0x1000a470
LabelEntry *Label::FindLabel(char *name)
{
    LabelEntry *found;
    sRuntimeClass *rc;
    if (g_pLabels && (found = (LabelEntry *)g_pLabels->FindByName(name)) != 0)
        return found;
    // Not cached yet: build the entry from the section.  The keys are "AddNo" (count) and
    // "Add0", "Add1", ...; likewise "CheckNo" / "Check<i>".  Values are runtime class names;
    // unknown names are skipped.  Note that the section read is m_szLabel, not `name`.
    //
    LabelEntry *e = new(__FILE__, __LINE__) LabelEntry((sRuntimeInstance **)&g_pLabels);
    if (!e) return 0; STAB_DO(e->name = new(__FILE__, __LINE__) char[strlen(m_szLabel) + 1]; strcpy(e->name, m_szLabel))   // COL-81: named by the section, so FindByName finds the cached entry (the only caller passes m_szLabel)
    char key[32] = "";
    char value[128] = "";
    char types[2][16] = {"Add", "Check"};
    for (unsigned int j = 0; j < 2; j++)
    {
        int len = strlen(types[j]);
        strcpy(key, types[j]);
        strcpy(key + len, "No");
        int n = g_pLabelIni->GetPrivateProfileInt(m_szLabel, key, 0);
        for (int i = 0; i < n; i++) {
            itoa(i, key + len, 10);
            g_pLabelIni->GetPrivateProfileString(m_szLabel, key, "", value, 128);
            if (value[0] && (rc = sRuntimeClass::GetRuntimeClass(value)) != 0)
//
                new(__FILE__, __LINE__) LabelItem(&e->subObjects, j, rc);
        }
    }
    return e;
}

// the instance list of an object that a runtime class of category cat lives in
// FUNCTION: SH3CONTROLLERS 0x1000a6a0
sRuntimeInstance **GetCategoryList(sObject *obj, int cat)
{
    switch (cat)
    {
    case 1000:
        return (sRuntimeInstance **)((char *)obj + 0x24);
    case 1001:
        return obj->IsKindOf(8) ? (sRuntimeInstance **)((char *)obj + 0xA0) : (sRuntimeInstance **)((char *)obj + 0x24);
    case 1002:
        return (sRuntimeInstance **)((char *)obj + 0x20);
    }
    return 0;
}

// FUNCTION: SH3CONTROLLERS 0x1000a6f0
void Label::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (obj && g_pLabelIni && m_szLabel[0])
    {
        LabelEntry *e = FindLabel(m_szLabel);
        if (e)
        {
            for (LabelItem *it = (LabelItem *)e->subObjects; it; it = (LabelItem *)it->next)
            {
                sRuntimeClass *rc = (sRuntimeClass *)it->ID[1];
                switch (it->ID[0])
                {
                case 0:
                {
                    sRuntimeInstance **list = GetCategoryList(obj, rc->category);
                    if (list)
                    {
                        sRuntimeInstance *inst = rc->CreateInstance(list, m_nID, 0);
                        if (inst && inst->IsKindOf(0x11))
                        {
                            ((sController *)inst)->Assign(target, 0, 0);
                            ((sController *)inst)->Reset();
                            ((sController *)inst)->Action(dt);
                        }
                    }
                    break;
                }
                case 1:
                {
                    sRuntimeInstance **list = GetCategoryList(obj, rc->category);
                    if (list && !(*list)->FindByID(0, rc->GetClassID(), 2))
                        Trace("LBL. Warning: Label [%s] Controller/UsrData [%s] not found on object [%s]",
                              m_szLabel, rc->name, ((sRefTarget *)obj)->name ? ((sRefTarget *)obj)->name : "(null)");
                    break;
                }
                }
            }
        }
    }
    Remove();
    if (obj)
        Link((sAutoList **)((char *)obj + 0x20));
    else
        DeleteMe();
}

// Header (Label.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000a380
// Label::GetClassID (folded with LabelClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000a390
// Label::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000a830
// Label::Clone
// FUNCTION: SH3CONTROLLERS 0x1000a860
// LabelClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000a8b0
// LabelIniFile::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000a8d0
// Label::`scalar deleting destructor'
