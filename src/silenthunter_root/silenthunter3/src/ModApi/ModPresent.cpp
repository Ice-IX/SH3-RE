// ModPresent.cpp -- mod UI controls and props (docs/modernization/MOD_API_STEP7_WORKPLAN.md WP1).  Host side: which
// mod registered which menu item id, the routing of their clicks (SH3EV_UI, to that mod only), the props' handles
// and owners.  The game's side: MenuButton::Action and the check box raise the clicks (ModHooks.h's SH3MOD_UI_*),
// the adapter sets a control's look and makes, moves and removes the props.  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include <string.h>
#include <vector>

namespace sh3mod
{
int g_uiControls = 0;

namespace
{
const size_t kMaxUiControls = 1024;
const size_t kMaxProps = 1024;
const size_t kMaxModel = 63;
const size_t kMaxUiText = 255;

struct UiReg {
    unsigned control;
    ModRecord *mod;
};
std::vector<UiReg> s_ui;

struct Prop {
    SH3Prop id;
    ModRecord *mod;
    void *obj;                              // the game's object
};
std::vector<Prop> s_props;
SH3Prop s_nextProp = 1;

int FindUi(unsigned control)
{
    for (size_t i = 0; i < s_ui.size(); i++)
        if (s_ui[i].control == control)
            return (int)i;
    return -1;
}

int FindProp(SH3Prop id, ModRecord *mod)
{
    for (size_t i = 0; i < s_props.size(); i++)
        if (s_props[i].id == id && s_props[i].mod == mod)
            return (int)i;
    return -1;
}

bool Finite(float v) { return v == v && v - v == 0.0f; }

bool ValidPlacement(const float *offset, float heading)
{
    return offset && Finite(offset[0]) && Finite(offset[1]) && Finite(offset[2]) && Finite(heading) &&
           offset[0] > -1.0e4f && offset[0] < 1.0e4f && offset[1] > -1.0e4f && offset[1] < 1.0e4f &&
           offset[2] > -1.0e4f && offset[2] < 1.0e4f;
}

void RemoveAllProps(ModRecord *mod)         // mod 0: every prop
{
    for (size_t i = s_props.size(); i > 0; i--) {
        if (mod && s_props[i - 1].mod != mod)
            continue;
        Game().RemoveProp(s_props[i - 1].obj);
        s_props.erase(s_props.begin() + (i - 1));
    }
}
} // namespace

// ------------------------------------------------------------------------------------------- UI controls
int SH3MOD_CALL Api_RegisterUiControl(sh3u32 control)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!control)
        return ApiError(mod, "RegisterUiControl", SH3MOD_E_INVALID);
    int i = FindUi(control);
    if (i >= 0) {
        if (s_ui[i].mod == mod)
            return SH3MOD_OK;
        HostLog("UI control %08x: '%s' has it; '%s' refused", control, s_ui[i].mod->id, mod->id);
        ReportNote("UI control %08x: '%s' refused, '%s' has it", control, mod->id, s_ui[i].mod->id);
        return SH3MOD_E_REFUSED;
    }
    if (s_ui.size() >= kMaxUiControls)
        return ApiError(mod, "RegisterUiControl", SH3MOD_E_INVALID);
    UiReg r = { control, mod };
    s_ui.push_back(r);
    g_uiControls = (int)s_ui.size();
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_SetUiControl(sh3u32 control, sh3u32 flags, const char *text)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (flags & ~(sh3u32)(SH3UIF_HIDDEN | SH3UIF_DISABLED | SH3UIF_CHECKED | SH3UIF_TEXT_ONLY) ||
        (text && strlen(text) > kMaxUiText))
        return ApiError(mod, "SetUiControl", SH3MOD_E_INVALID);
    int i = FindUi(control);
    if (i < 0 || s_ui[i].mod != mod)
        return ApiError(mod, "SetUiControl", SH3MOD_E_REFUSED);
    return Game().UiControl(control, flags, text);
}

void UiEvent(unsigned control, int action, int value)
{
    int i = FindUi(control);
    if (i < 0)
        return;
    SH3EvUi ev = { sizeof(SH3EvUi), control, action, value };
    RaiseTo(s_ui[i].mod, SH3EV_UI, &ev);
}

// ------------------------------------------------------------------------------------------- props
SH3Prop SH3MOD_CALL Api_SpawnProp(const char *model, SH3Unit unit, const float *offset, float heading)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!model || !model[0] || strlen(model) > kMaxModel || unit == SH3_NO_UNIT || !ValidPlacement(offset, heading))
        return ApiError(mod, "SpawnProp", SH3MOD_E_INVALID);
    if (s_props.size() >= kMaxProps)
        return ApiError(mod, "SpawnProp", SH3MOD_E_INVALID);
    err = SH3MOD_E_NOTFOUND;
    void *obj = Game().SpawnProp(model, unit, offset, heading, &err);
    if (!obj)
        return err;
    Prop p = { s_nextProp, mod, obj };
    s_nextProp = s_nextProp >= 0x7ffffff0 ? 1 : s_nextProp + 1;
    s_props.push_back(p);
    return p.id;
}

int SH3MOD_CALL Api_MoveProp(SH3Prop prop, const float *offset, float heading)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!ValidPlacement(offset, heading))
        return ApiError(mod, "MoveProp", SH3MOD_E_INVALID);
    int i = FindProp(prop, mod);
    if (i < 0)
        return SH3MOD_E_NOTFOUND;
    return Game().MoveProp(s_props[i].obj, offset, heading);
}

int SH3MOD_CALL Api_RemoveProp(SH3Prop prop)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    int i = FindProp(prop, mod);
    if (i < 0)
        return SH3MOD_E_NOTFOUND;
    Game().RemoveProp(s_props[i].obj);
    s_props.erase(s_props.begin() + i);
    return SH3MOD_OK;
}

void PresentMissionEnd() { RemoveAllProps(0); }

void ReleasePresentOf(ModRecord *mod)
{
    RemoveAllProps(mod);
    for (size_t i = s_ui.size(); i > 0; i--)
        if (s_ui[i - 1].mod == mod)
            s_ui.erase(s_ui.begin() + (i - 1));
    g_uiControls = (int)s_ui.size();
}

void ShutdownPresent()
{
    s_props.clear();                        // (the mission has ended: the game removed them with its scene)
    s_ui.clear();
    g_uiControls = 0;
}
} // namespace sh3mod
