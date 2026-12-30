// ModActions.cpp -- the actions of the mod API (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP4): the host's half.
// Here the caller, the arguments and the state are checked, the mods' requests merged (time compression caps, game
// options, key bindings) and the 2D coordinates turned into the game's; the game itself is reached only through
// sh3mod::Game() (ModGame.cpp in sh3.exe, a fake in the host test), so this file needs no game header.
#include "ModInternal.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <string>
#include <vector>

namespace sh3mod
{
int g_keyBindings = 0;
bool g_timeCapActive = false;

namespace
{
const size_t kMaxText = 2048;               // the longest text a mod may hand over (radio, log lines, drawing)

#define ACTION_PROLOGUE()                           \
    int err;                                        \
    ModRecord *mod = Caller(&err);                  \
    if (!mod)                                       \
        return err;

bool Finite(float v) { return _finite(v) != 0; }

bool TextOk(const char *text) { return text && strlen(text) < kMaxText; }

bool HasExtension(const char *path, const char *ext)
{
    size_t n = strlen(path), e = strlen(ext);
    return n > e && !_stricmp(path + n - e, ext);
}

// ------------------------------------------------------------------------------------------- time compression caps
float s_cap[kMaxMods];                      // per mod (ModRecord::index); 0 = none

void UpdateCapFlag()
{
    g_timeCapActive = false;
    for (int i = 0; i < kMaxMods; i++)
        if (s_cap[i] > 0.0f)
            g_timeCapActive = true;
}

// ------------------------------------------------------------------------------------------- drawing
int s_layer = 0;                            // the SH3EV_RENDER layer being raised, 0 outside
float s_layerH = 0.0f;                      // its height: the y flip (mods: y down from the top; the game: y up)
void *s_camera3D = 0;                       // the 3D layers: the scene's camera and fog
bool s_underwater = false;
unsigned s_fogColor = 0;
float s_fogStart = 0.0f, s_fogEnd = 0.0f;

bool Drawing2D() { return s_layer == SH3RL_2D_HUD || s_layer == SH3RL_TOP; }
bool Drawing3D() { return s_layer == SH3RL_3D_WORLD || s_layer == SH3RL_3D_OVERLAY || s_layer == SH3RL_3D_SKY; }

struct Image {
    std::string path;                       // as the mod gave it (compared without case)
    void *game;                             // the game's material
    int width, height;
    float uv[4];                            // where it lies in its texture (the scene's copy; else 0, 0, 1, 1)
    bool part;                              // uv is not the whole texture
};
std::vector<Image> s_images;                // SH3Image = index + 1

// ------------------------------------------------------------------------------------------- key bindings
struct Binding {
    ModRecord *mod;                         // 0 once the mod is gone
    std::string name;
    int key;                                // virtual-key code, 0 = unbound
    unsigned mods;                          // SH3KEY_*
    bool active;                            // bound, and the key is not an earlier mod's
};
std::vector<Binding> s_bindings;            // binding id = index + 1

struct KeyName {
    const char *name;
    int key;
};
const KeyName kKeyNames[] = {
    { "Space", 0x20 }, { "Enter", 0x0D }, { "Return", 0x0D }, { "Tab", 0x09 }, { "Backspace", 0x08 },
    { "Escape", 0x1B }, { "Esc", 0x1B }, { "Pause", 0x13 }, { "Insert", 0x2D }, { "Delete", 0x2E }, { "Home", 0x24 },
    { "End", 0x23 }, { "PageUp", 0x21 }, { "PageDown", 0x22 }, { "Left", 0x25 }, { "Up", 0x26 }, { "Right", 0x27 },
    { "Down", 0x28 }, { "NumpadMultiply", 0x6A }, { "NumpadAdd", 0x6B }, { "NumpadSubtract", 0x6D },
    { "NumpadDecimal", 0x6E }, { "NumpadDivide", 0x6F },
};

// The name of virtual-key code `key` as BindKey reads it (for the log).
void KeyText(int key, unsigned mods, char *out, size_t size)
{
    char k[24];
    if (!key)
        strcpy(k, "(none)");
    else if ((key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z'))
        sprintf(k, "%c", key);
    else if (key >= 0x70 && key <= 0x87)
        sprintf(k, "F%d", key - 0x6F);
    else if (key >= 0x60 && key <= 0x69)
        sprintf(k, "Numpad%d", key - 0x60);
    else {
        sprintf(k, "0x%02X", key);
        for (size_t i = 0; i < sizeof(kKeyNames) / sizeof(kKeyNames[0]); i++)
            if (kKeyNames[i].key == key) {
                strcpy(k, kKeyNames[i].name);
                break;
            }
    }
    _snprintf(out, size - 1, "%s%s%s", (mods & SH3KEY_CTRL) ? "Ctrl+" : "", (mods & SH3KEY_SHIFT) ? "Shift+" : "", k);
    out[size - 1] = 0;
}

// "Ctrl+Shift+F9", "K", "Numpad5", "0x6B"; "" or "none": unbound (key 0).  False when it can't be read.
bool ParseKeys(const char *text, int *key, unsigned *mods)
{
    *key = 0;
    *mods = 0;
    char buf[64];
    if (strlen(text) >= sizeof(buf))
        return false;
    strcpy(buf, text);
    char *p = buf;
    while (*p == ' ')
        p++;
    if (!*p || !_stricmp(p, "none"))
        return true;
    for (;;) {
        char *plus = strchr(p, '+');
        if (plus)
            *plus = 0;
        char *end = p + strlen(p);
        while (end > p && end[-1] == ' ')
            *--end = 0;
        while (*p == ' ')
            p++;
        if (plus) {                         // a modifier
            if (!_stricmp(p, "Ctrl") || !_stricmp(p, "Control"))
                *mods |= SH3KEY_CTRL;
            else if (!_stricmp(p, "Shift"))
                *mods |= SH3KEY_SHIFT;
            else
                return false;
            p = plus + 1;
            continue;
        }
        if (*key)
            return false;
        size_t n = strlen(p);
        int k = 0;
        if (n == 1 && ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')))
            k = (*p >= 'a' && *p <= 'z') ? *p - 32 : *p;
        else if ((p[0] == 'F' || p[0] == 'f') && n >= 2 && n <= 3 && p[1] >= '1' && p[1] <= '9') {
            int f = atoi(p + 1);
            if (f >= 1 && f <= 24)
                k = 0x6F + f;
        } else if (n == 7 && !_strnicmp(p, "Numpad", 6) && p[6] >= '0' && p[6] <= '9')
            k = 0x60 + (p[6] - '0');
        else if (n >= 3 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            unsigned v = 0;
            if (sscanf(p + 2, "%x", &v) == 1 && v > 0 && v < 0xFF)
                k = (int)v;
        } else
            for (size_t i = 0; i < sizeof(kKeyNames) / sizeof(kKeyNames[0]); i++)
                if (!_stricmp(p, kKeyNames[i].name)) {
                    k = kKeyNames[i].key;
                    break;
                }
        if (!k || k == 0x10 || k == 0x11)    // Shift and Ctrl themselves are modifiers
            return false;
        *key = k;
        return true;
    }
}

bool NameOk(const char *name)
{
    size_t n = name ? strlen(name) : 0;
    if (n == 0 || n > 31)
        return false;
    for (size_t i = 0; i < n; i++) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------------- game options
ModRecord *s_optionSetter[6];               // per SH3GameOption: the last mod that set it
int s_optionValue[6];
}
bool g_hydrophoneSet;                       // s_optionSetter[SH3OPT_VOLUME_HYDROPHONE] (FindSensors' hook reads it)
float HydrophoneStartVolume()
{
    return (float)s_optionValue[SH3OPT_VOLUME_HYDROPHONE] * 0.01f;
}
namespace
{
// The values a game option takes (SH3GameOption).
bool OptionValueOk(int option, int value)
{
    if (option == SH3OPT_VOLUME_HYDROPHONE)
        return value >= 80 && value <= 100;
    return value >= 0 && value <= 100;
}

// ------------------------------------------------------------------------------------------- the mods' own logs
FILE *s_logFile[kMaxMods];
} // namespace

// ------------------------------------------------------------------------------------------- the API
int SH3MOD_CALL Api_PostCommand(sh3i32 command, sh3iptr p1, sh3iptr p2, sh3iptr p3)
{
    ACTION_PROLOGUE()
    if ((command & 0xFFFF) == 0)
        return ApiError(mod, "PostCommand", SH3MOD_E_INVALID);
    return Game().PostCommand(command, p1, p2, p3);     // E_REFUSED is an answer: not logged
}

sh3i32 SH3MOD_CALL Api_GetCommandId(const char *name)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod || !name || !name[0])
        return 0;
    return Game().CommandId(name);
}

int SH3MOD_CALL Api_CapTimeCompression(float cap)
{
    ACTION_PROLOGUE()
    if (!Finite(cap) || (cap != 0.0f && cap < 1.0f))
        return ApiError(mod, "CapTimeCompression", SH3MOD_E_INVALID);
    if (g_inMission && g_multiplayer)
        return SH3MOD_E_STATE;
    float &mine = s_cap[mod->index];
    if (mine != cap) {
        char line[80];
        if (cap > 0.0f)
            sprintf(line, "time compression cap %g", cap);
        else
            strcpy(line, "time compression cap removed");
        ModLog(mod, line);
    }
    mine = cap;
    UpdateCapFlag();
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_RadioMessage(const char *from, const char *title, const char *text, sh3u32 flags)
{
    ACTION_PROLOGUE()
    if (!TextOk(text) || !text[0] || (from && !TextOk(from)) || (title && !TextOk(title))
        || (flags & ~(sh3u32)(SH3RADIO_SOUND | SH3RADIO_DEFERRED)))
        return ApiError(mod, "RadioMessage", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (g_radioBusy)                        // (sent while another is delivered: the game's buffers are in use)
        return RadioDefer(from, title, text, (flags & SH3RADIO_SOUND) != 0);
    if ((flags & SH3RADIO_DEFERRED) && !Game().RadioCanReceive())   // (5H H1: kept until the radio hears)
        return RadioDefer(from, title, text, (flags & SH3RADIO_SOUND) != 0);
    return Game().RadioMessage(from, title, text, (flags & SH3RADIO_SOUND) != 0);
}

int SH3MOD_CALL Api_CrewMessage(sh3i32 station, const char *text)
{
    ACTION_PROLOGUE()
    if (station < SH3CREW_NONE || station > SH3CREW_WATCH || !TextOk(text) || !text[0])
        return ApiError(mod, "CrewMessage", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    return Game().CrewMessage(station, text);
}

int SH3MOD_CALL Api_DrawString(float x, float y, const char *text, sh3u32 color, sh3i32 font, sh3i32 align)
{
    ACTION_PROLOGUE()
    if (!Drawing2D())
        return ApiError(mod, "DrawString", SH3MOD_E_STATE);
    if (font == SH3_DEFAULT_FONT)
        font = 7;                           // the map labels' font (MenuUtils.cpp DrawLabel)
    if (!TextOk(text) || !Finite(x) || !Finite(y) || align < SH3TA_LEFT || align > SH3TA_RIGHT || font < 0
        || font >= Game().FontCount())
        return ApiError(mod, "DrawString", SH3MOD_E_INVALID);
    if (text[0] && (color & 0xFF))
        Game().DrawString(x, s_layerH - y, text, color, font, align);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_DrawRect(float x, float y, float w, float h, sh3u32 color)
{
    ACTION_PROLOGUE()
    if (!Drawing2D())
        return ApiError(mod, "DrawRect", SH3MOD_E_STATE);
    if (!Finite(x) || !Finite(y) || !Finite(w) || !Finite(h) || w < 0.0f || h < 0.0f)
        return ApiError(mod, "DrawRect", SH3MOD_E_INVALID);
    if (w > 0.0f && h > 0.0f && (color & 0xFF))
        Game().DrawRect(x, s_layerH - y, w, h, color);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_DrawLine(float x0, float y0, float x1, float y1, sh3u32 color)
{
    ACTION_PROLOGUE()
    if (!Drawing2D())
        return ApiError(mod, "DrawLine", SH3MOD_E_STATE);
    if (!Finite(x0) || !Finite(y0) || !Finite(x1) || !Finite(y1))
        return ApiError(mod, "DrawLine", SH3MOD_E_INVALID);
    if (color & 0xFF)                       // (the game's line colour 0 means "keep the previous one")
        Game().DrawLine(x0, s_layerH - y0, x1, s_layerH - y1, color);
    return SH3MOD_OK;
}

SH3Image SH3MOD_CALL Api_LoadImageFile(const char *path)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return 0;
    if (!s_layer) {                         // (any layer: the 3D quads and sprites take images too)
        ApiError(mod, "LoadImageFile", SH3MOD_E_STATE);
        return 0;
    }
    if (!SafeRelativePath(path) || !HasExtension(path, ".tga")) {
        ApiError(mod, "LoadImageFile", SH3MOD_E_INVALID);
        return 0;
    }
    for (size_t i = 0; i < s_images.size(); i++)
        if (!_stricmp(s_images[i].path.c_str(), path))
            return s_images[i].game ? (SH3Image)(i + 1) : 0;
    Image im;
    im.path = path;
    im.width = im.height = 0;
    im.uv[0] = im.uv[1] = 0.0f;
    im.uv[2] = im.uv[3] = 1.0f;
    im.part = false;
    im.game = Game().LoadImage(path, &im.width, &im.height);
    s_images.push_back(im);                 // (a failed path is remembered too: not retried every frame)
    char line[MAX_PATH + 64];
    if (im.game)
        _snprintf(line, sizeof(line) - 1, "image %s: %dx%d", path, im.width, im.height);
    else
        _snprintf(line, sizeof(line) - 1, "image %s could not be loaded", path);
    line[sizeof(line) - 1] = 0;
    ModLog(mod, line);
    return im.game ? (SH3Image)s_images.size() : 0;
}

int SH3MOD_CALL Api_DrawImage(SH3Image image, float x, float y, float w, float h, sh3u32 color)
{
    ACTION_PROLOGUE()
    if (!Drawing2D())
        return ApiError(mod, "DrawImage", SH3MOD_E_STATE);
    if (image == 0 || image > s_images.size() || !s_images[image - 1].game || !Finite(x) || !Finite(y) || !Finite(w)
        || !Finite(h) || w < 0.0f || h < 0.0f)
        return ApiError(mod, "DrawImage", SH3MOD_E_INVALID);
    const Image &im = s_images[image - 1];
    if (w == 0.0f)
        w = (float)im.width;
    if (h == 0.0f)
        h = (float)im.height;
    if (color & 0xFF)
        Game().DrawImage(im.game, x, s_layerH - y, w, h, color, im.part ? im.uv : 0);
    return SH3MOD_OK;
}

// ---- 3D drawing (step 3)
namespace {
const sh3u32 kDraw3DFlags = SH3D3_FOG | SH3D3_NO_DEPTH_TEST | SH3D3_DEPTH_WRITE | SH3D3_ADDITIVE;

// The checks of a 3D call; then the game draws it.  Points must be finite (an infinity would reach the device).
int Draw3D(ModRecord *mod, const char *what, int kind, double ox, double oy, double oz, const void *items, int count,
           int per, SH3Image image, sh3u32 flags)
{
    if (!Drawing3D())
        return ApiError(mod, what, SH3MOD_E_STATE);
    if (count < 0 || count > SH3_DRAW3D_MAX || count % per || (count && !items) || (flags & ~kDraw3DFlags)
        || !Finite((float)ox) || !Finite((float)oy) || !Finite((float)oz) || (image && (image > s_images.size()
        || !s_images[image - 1].game)))
        return ApiError(mod, what, SH3MOD_E_INVALID);
    for (int i = 0; i < count; i++) {
        const float *p = kind == Draw3DCall::kSprites ? &((const SH3Sprite3D *)items)[i].x
                                                      : &((const SH3Vertex3D *)items)[i].x;
        if (!Finite(p[0]) || !Finite(p[1]) || !Finite(p[2])
            || (kind == Draw3DCall::kSprites && !(((const SH3Sprite3D *)items)[i].size >= 0.0f
                                                 && Finite(((const SH3Sprite3D *)items)[i].size)))
            || (kind == Draw3DCall::kQuads && (!Finite(p[4]) || !Finite(p[5]))))
            return ApiError(mod, what, SH3MOD_E_INVALID);
    }
    if (!count)
        return SH3MOD_OK;
    Draw3DCall c;
    c.kind = kind;
    c.layer = s_layer;
    c.origin[0] = ox;
    c.origin[1] = oy;
    c.origin[2] = oz;
    c.items = items;
    c.count = count;
    c.image = image ? s_images[image - 1].game : 0;
    c.uv = image && s_images[image - 1].part ? s_images[image - 1].uv : 0;
    c.flags = flags;
    c.camera = s_camera3D;
    c.fogColor = s_fogColor;
    c.fogStart = s_fogStart;
    c.fogEnd = s_fogEnd;
    Game().Draw3D(c);
    return SH3MOD_OK;
}
}

int SH3MOD_CALL Api_Draw3DLines(double ox, double oy, double oz, const SH3Vertex3D *v, sh3i32 count, sh3u32 flags)
{
    ACTION_PROLOGUE()
    return Draw3D(mod, "Draw3DLines", Draw3DCall::kLines, ox, oy, oz, v, count, 2, 0, flags);
}

int SH3MOD_CALL Api_Draw3DQuads(double ox, double oy, double oz, const SH3Vertex3D *v, sh3i32 count, SH3Image image,
                                sh3u32 flags)
{
    ACTION_PROLOGUE()
    return Draw3D(mod, "Draw3DQuads", Draw3DCall::kQuads, ox, oy, oz, v, count, 4, image, flags);
}

int SH3MOD_CALL Api_Draw3DSprites(double ox, double oy, double oz, const SH3Sprite3D *s, sh3i32 count, SH3Image image,
                                  sh3u32 flags)
{
    ACTION_PROLOGUE()
    return Draw3D(mod, "Draw3DSprites", Draw3DCall::kSprites, ox, oy, oz, s, count, 1, image, flags);
}

sh3i32 SH3MOD_CALL Api_BindKey(const char *name, const char *defaultKeys)
{
    ACTION_PROLOGUE()
    if (!NameOk(name) || !defaultKeys)
        return ApiError(mod, "BindKey", SH3MOD_E_INVALID);
    for (size_t i = 0; i < s_bindings.size(); i++)
        if (s_bindings[i].mod == mod && s_bindings[i].name == name)
            return ApiError(mod, "BindKey", SH3MOD_E_INVALID);     // bound twice
    Binding b;
    b.mod = mod;
    b.name = name;
    b.active = false;
    if (!ParseKeys(defaultKeys, &b.key, &b.mods))
        return ApiError(mod, "BindKey", SH3MOD_E_INVALID);
    // the user's choice: [ModKeys] <mod id>.<name>= in communitypatches.ini
    char ini[MAX_PATH + 32], keyName[kIdLen + 40], value[64];
    GamePath(ini, sizeof(ini), "communitypatches.ini");
    _snprintf(keyName, sizeof(keyName) - 1, "%s.%s", mod->id, name);
    keyName[sizeof(keyName) - 1] = 0;
    GetPrivateProfileStringA("ModKeys", keyName, "\x01", value, sizeof(value), ini);
    const char *source = "default";
    if (strcmp(value, "\x01") != 0) {
        int k;
        unsigned m;
        if (ParseKeys(value, &k, &m)) {
            b.key = k;
            b.mods = m;
            source = "[ModKeys]";
        } else
            HostLog("[ModKeys] %s=%s: not a key, the mod's default stays", keyName, value);
    }
    char text[48], line[200];
    KeyText(b.key, b.mods, text, sizeof(text));
    const char *owner = 0;
    if (b.key) {
        for (size_t i = 0; i < s_bindings.size(); i++)
            if (s_bindings[i].active && s_bindings[i].key == b.key && s_bindings[i].mods == b.mods)
                owner = s_bindings[i].mod->id;
        b.active = owner == 0;
    }
    if (owner)
        _snprintf(line, sizeof(line) - 1, "key %s = %s (%s): stays with '%s'; rebind it in [ModKeys] %s=", name, text,
                  source, owner, keyName);
    else
        _snprintf(line, sizeof(line) - 1, "key %s = %s (%s)", name, text, source);
    line[sizeof(line) - 1] = 0;
    ModLog(mod, line);
    if (owner)
        StartupWarning("key %s of '%s' (%s) stays with '%s': rebind it in [ModKeys] %s=", name, mod->id, text, owner,
                       keyName);
    s_bindings.push_back(b);
    if (b.active)
        g_keyBindings++;
    return (sh3i32)s_bindings.size();
}

int SH3MOD_CALL Api_PlaySoundFile(const char *path, float volume)
{
    ACTION_PROLOGUE()
    if (!SafeRelativePath(path) || !HasExtension(path, ".wav") || !Finite(volume) || volume < 0.0f || volume > 1.0f)
        return ApiError(mod, "PlaySoundFile", SH3MOD_E_INVALID);
    char full[MAX_PATH * 2];
    GamePath(full, sizeof(full), path);
    if (GetFileAttributesA(full) == INVALID_FILE_ATTRIBUTES)
        return SH3MOD_E_NOTFOUND;
    return Game().PlaySound(full, volume);
}

int SH3MOD_CALL Api_SetGameOption(sh3i32 option, sh3i32 value)
{
    ACTION_PROLOGUE()
    if (option < SH3OPT_VOLUME_MASTER || option > SH3OPT_VOLUME_HYDROPHONE || !OptionValueOk(option, value))
        return ApiError(mod, "SetGameOption", SH3MOD_E_INVALID);
    if (option != SH3OPT_VOLUME_HYDROPHONE && Game().GetVolume(option) < 0)
        return SH3MOD_E_STATE;              // no sound system (yet); (the hydrophone's is kept for the next mission)
    ModRecord *prev = s_optionSetter[option];
    char line[160];
    if (prev && prev != mod && s_optionValue[option] != value) {
        _snprintf(line, sizeof(line) - 1, "game option %d: '%s' sets %d over '%s''s %d", option, mod->id, value, prev->id,
                  s_optionValue[option]);
        line[sizeof(line) - 1] = 0;
        HostLog("%s", line);
    }
    if (prev != mod || s_optionValue[option] != value) {
        sprintf(line, "game option %d = %d", option, value);
        ModLog(mod, line);
    }
    s_optionSetter[option] = mod;
    s_optionValue[option] = value;
    g_hydrophoneSet = s_optionSetter[SH3OPT_VOLUME_HYDROPHONE] != 0;
    Game().SetVolume(option, value);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetGameOption(sh3i32 option, sh3i32 *value)
{
    ACTION_PROLOGUE()
    if (option < SH3OPT_VOLUME_MASTER || option > SH3OPT_VOLUME_HYDROPHONE || !value)
        return ApiError(mod, "GetGameOption", SH3MOD_E_INVALID);
    int v = Game().GetVolume(option);
    if (v < 0)
        return SH3MOD_E_STATE;
    *value = v;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_LogFile(const char *text)
{
    ACTION_PROLOGUE()
    if (!TextOk(text))
        return ApiError(mod, "LogFile", SH3MOD_E_INVALID);
    FILE *&f = s_logFile[mod->index];
    if (!f) {
        char dir[MAX_PATH + kIdLen + 2], path[MAX_PATH + 2 * kIdLen + 8];
        _snprintf(dir, sizeof(dir) - 1, "%s%s", g_exeDir, mod->id);
        dir[sizeof(dir) - 1] = 0;
        CreateDirectoryA(dir, 0);           // (fails harmlessly when it exists)
        _snprintf(path, sizeof(path) - 1, "%s\\%s.log", dir, mod->id);
        path[sizeof(path) - 1] = 0;
        f = fopen(path, "wb");
        if (!f)
            return ApiError(mod, "LogFile", SH3MOD_E_STATE);
    }
    for (const char *p = text; *p; p++)
        fputc(*p == '\r' || *p == '\n' ? ' ' : *p, f);
    fputs("\r\n", f);
    fflush(f);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetLockedTarget(SH3Contact *out)
{
    ACTION_PROLOGUE()
    if (!out || out->size < sizeof(SH3Contact))
        return ApiError(mod, "GetLockedTarget", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    SH3Contact full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    int r = Game().LockedTarget(&full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

// ------------------------------------------------------------------------------------------- the host's side
void ApplyTimeCaps()
{
    if (g_inMission && g_multiplayer)
        return;
    float cap = 0.0f;
    for (int i = 0; i < kMaxMods; i++)
        if (s_cap[i] > 0.0f && (cap == 0.0f || s_cap[i] < cap))
            cap = s_cap[i];
    if (cap > 0.0f)
        Game().CapTimeCompression(cap);
}

void BeginRenderLayer(int layer, int width, int height)
{
    (void)width;
    s_layer = layer;
    s_layerH = (float)height;
}

void BeginRender3D(int layer, void *camera, unsigned fogColor, float fogStart, float fogEnd, bool underwater)
{
    s_layer = layer;
    s_layerH = 0.0f;
    s_camera3D = camera;
    s_underwater = underwater;
    s_fogColor = fogColor;
    s_fogStart = fogStart;
    s_fogEnd = fogEnd;
}

bool InRender3D() { return s_camera3D != 0; }

// ------------------------------------------------------------------------------------------- the optics (5B, B3)
bool g_opticsAsked = false;
bool g_lensChanged = false;
namespace
{
bool s_sceneDrawn = false;                  // DrawMuseum ran since the last poll
bool s_viewKnown = false;                   // s_last holds this mission's last poll
SH3Optics s_last;
int s_lastScene = 0;
int s_lensMode = 0, s_lensGameMode = 0;     // drawn in the last frame; the game's before the filter
float s_lensAmount = 0.0f, s_lensGameAmount = 0.0f;
float s_mastDelta[3];                       // each mast's last change of its fraction (moving: not 0)
}

void SceneLens(int *mode, float *amount, bool underwater, bool hasTexture)
{
    s_sceneDrawn = true;
    g_lensChanged = false;
    if (g_filterCount[SH3F_GAME_LENS_EFFECT]) {
        SH3LensEffect v = { *mode, *amount }, game = v;
        SH3CtxLensEffect ctx = { sizeof(ctx), Game().CameraType(), underwater ? 1 : 0 };
        FilterValue(SH3F_GAME_LENS_EFFECT, &ctx, &v, sizeof(v));
        if (memcmp(&v, &game, sizeof(v)) && v.effect >= SH3LE_NONE && v.effect <= SH3LE_GLARE && _finite(v.amount)) {
            s_lensGameMode = *mode;
            s_lensGameAmount = *amount;
            *mode = v.effect;
            *amount = v.amount < 0.0f ? 0.0f : v.amount > 1.0f ? 1.0f : v.amount;
            g_lensChanged = true;
        }
    }
    bool drawn = *mode != 0 && *amount > 0.0f && hasTexture;   // (DrawMuseum's own test)
    s_lensMode = drawn ? *mode : SH3LE_NONE;
    s_lensAmount = drawn ? *amount : 0.0f;
}

void SceneLensEnd(int *mode, float *amount, bool hasTexture)
{
    g_lensChanged = false;
    // what the game's own frame would have left: DrawMuseum clears the mode of a post effect it drew
    *mode = s_lensGameAmount > 0.0f && s_lensGameMode && hasTexture ? 0 : s_lensGameMode;
    *amount = s_lensGameAmount;
}

// The sun (SH3F_SUN_VISIBILITY)
bool g_sunHidden = false, g_sunHaloScaled = false;
namespace
{
bool *s_sunVisible = 0;
float s_sunHalo = 1.0f;                     // this frame's halo factor
float *s_haloIntensity = 0, s_haloGame = 0.0f;
}

void SceneSun(bool *visible, bool underwater)
{
    g_sunHidden = false;
    SH3SunVisibility v = { 1, 1.0f }, game = v;
    SH3CtxSunVisibility ctx = { sizeof(ctx), Game().CameraType(), 1.0f, underwater ? 1 : 0 };
    SH3Optics o;
    memset(&o, 0, sizeof(o));
    o.size = sizeof(o);
    if (Game().Optics(&o) == SH3MOD_OK)
        ctx.zoom = o.zoom;
    FilterValue(SH3F_SUN_VISIBILITY, &ctx, &v, sizeof(v));
    s_sunHalo = 1.0f;
    if (!memcmp(&v, &game, sizeof(v)) || !_finite(v.halo))
        return;
    s_sunHalo = v.halo < 0.0f ? 0.0f : v.halo > 1.0f ? 1.0f : v.halo;
    if (!v.disc && *visible) {
        *visible = false;
        s_sunVisible = visible;
        g_sunHidden = true;
    }
}

void SceneSunEnd()
{
    g_sunHidden = false;
    if (s_sunVisible)
        *s_sunVisible = true;
    s_sunVisible = 0;
}

void SunHaloScale(float *intensity)
{
    if (s_sunHalo == 1.0f)
        return;
    s_haloIntensity = intensity;
    s_haloGame = *intensity;
    *intensity *= s_sunHalo;
    g_sunHaloScaled = true;
}

void SeaTileScale(float *x, float *z, float cameraUpY, bool underwater)
{
    SH3SeaTileScale v = { *x, *z }, game = v;
    SH3CtxSeaTileScale ctx = { sizeof(ctx), underwater ? 1 : 0, cameraUpY };
    FilterValue(SH3F_SEA_TILE_SCALE, &ctx, &v, sizeof(v));
    if (!memcmp(&v, &game, sizeof(v)) || !_finite(v.x) || !_finite(v.z) || !(v.x > 0.0f) || !(v.z > 0.0f))
        return;
    *x = v.x;
    *z = v.z;
}

void SunHaloBack()
{
    g_sunHaloScaled = false;
    if (s_haloIntensity)
        *s_haloIntensity = s_haloGame;
    s_haloIntensity = 0;
}

void OpticsMissionEnd()
{
    s_viewKnown = false;
    s_sceneDrawn = false;
    s_lensMode = 0;
    s_lensAmount = 0.0f;
    s_mastDelta[0] = s_mastDelta[1] = s_mastDelta[2] = 0.0f;
}

static bool MastPresent(const SH3Optics &o, int i) { return o.mastRaised[i] >= 0.0f; }   // (the boat has it)

void OpticsFrame()
{
    int scene = s_sceneDrawn ? 1 : 0;
    s_sceneDrawn = false;
    if (!g_inMission)
        return;
    SH3Optics o;
    memset(&o, 0, sizeof(o));
    o.size = sizeof(o);
    if (Game().Optics(&o) != SH3MOD_OK)
        return;
    if (!s_viewKnown) {                     // the first poll of a mission: the starting point, no event
        s_last = o;
        s_lastScene = scene;
        s_viewKnown = true;
        return;
    }
    if (o.camera != s_last.camera || scene != s_lastScene) {
        SH3EvViewChanged ev = { sizeof(ev), s_last.camera, o.camera, s_lastScene, scene };
        Raise(SH3EV_VIEW_CHANGED, &ev);
    }
    if (g_eventHandlers[SH3EV_MAST_MOVED]) {
        for (int i = 0; i < 3; i++) {
            if (!MastPresent(o, i) || !MastPresent(s_last, i))
                continue;
            // moving: the fraction changed since the last poll; a start or a stop compares with the poll before
            float d = o.mastRaised[i] - s_last.mastRaised[i];
            int changes[2], n = 0;
            if (d != 0.0f && s_mastDelta[i] == 0.0f)
                changes[n++] = SH3MC_START;
            else if (d == 0.0f && s_mastDelta[i] != 0.0f)
                changes[n++] = SH3MC_STOP;
            s_mastDelta[i] = d;
            if ((o.mastHead[i] > 0.0f) != (s_last.mastHead[i] > 0.0f))
                changes[n++] = o.mastHead[i] > 0.0f ? SH3MC_HEAD_UP : SH3MC_HEAD_DOWN;
            for (int k = 0; k < n; k++) {
                SH3EvMastMoved ev = { sizeof(ev), i, changes[k], o.mastRaised[i], o.mastHead[i] };
                Raise(SH3EV_MAST_MOVED, &ev);
            }
        }
    }
    s_last = o;
    s_lastScene = scene;
}

// ------------------------------------------------------------------------------------------- the scene's picture (5C C2)
int g_sceneAsked = 0;
namespace
{
bool s_sceneAsk[kMaxMods];                  // per mod: it asks
SH3Image s_sceneImage = 0;                  // the copy's entry in s_images (its path "<scene>": no file has it)
bool s_sceneCopied = false;                 // a copy was made this frame
}

void SceneCopy(void *camera)
{
    void *img = 0;
    int w = 0, h = 0;
    float uv[4];
    s_sceneCopied = false;
    if (!camera || !Game().CopyScene(camera, &img, &w, &h, uv) || !img)
        return;
    if (!s_sceneImage) {
        Image im;
        im.path = "<scene>";
        s_images.push_back(im);
        s_sceneImage = (SH3Image)s_images.size();
    }
    Image &im = s_images[s_sceneImage - 1];
    im.game = img;
    im.width = w;
    im.height = h;
    for (int i = 0; i < 4; i++)
        im.uv[i] = uv[i];
    im.part = uv[0] != 0.0f || uv[1] != 0.0f || uv[2] != 1.0f || uv[3] != 1.0f;
    s_sceneCopied = true;
}

void SceneFrame() { s_sceneCopied = false; }

int SH3MOD_CALL Api_RequestSceneTexture(sh3i32 on)
{
    ACTION_PROLOGUE()
    bool want = on != 0;
    if (s_sceneAsk[mod->index] != want) {
        s_sceneAsk[mod->index] = want;
        g_sceneAsked += want ? 1 : -1;
        ModLog(mod, want ? "asks for the scene's picture" : "no longer asks for the scene's picture");
    }
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetSceneTexture(SH3SceneTexture *out)
{
    ACTION_PROLOGUE()
    if (!out || out->size < sizeof(SH3SceneTexture))
        return ApiError(mod, "GetSceneTexture", SH3MOD_E_INVALID);
    if (s_layer != SH3RL_3D_OVERLAY && s_layer != SH3RL_TOP)
        return ApiError(mod, "GetSceneTexture", SH3MOD_E_STATE);
    if (!s_sceneCopied)
        return SH3MOD_E_NOTFOUND;
    const Image &im = s_images[s_sceneImage - 1];
    out->image = s_sceneImage;
    out->width = im.width;
    out->height = im.height;
    out->u0 = im.uv[0];
    out->v0 = im.uv[1];
    out->u1 = im.uv[2];
    out->v1 = im.uv[3];
    return SH3MOD_OK;
}

// ------------------------------------------------------------------------------------------- mod shaders (5C C3)
namespace
{
struct Shader {
    ModRecord *mod;                         // 0: destroyed (the handle no longer resolves)
    void *game;                             // ShaderCreate's
    int state;                              // ShaderCheck's last answer (1: not assembled yet)
    std::vector<float> vs, ps;              // the mod's constants: vs from register 16, ps from 0 (4 floats each)
};
std::vector<Shader> s_shaders;              // SH3Shader = index + 1

// "vs_2_0", "vs.1.1", "ps_3_0" after blanks and ; or // comments: the kind's letter ('v' / 'p') and major version
// (-1: not a shader text of that kind)
int ShaderVersion(const char *t, char kind)
{
    for (;;) {
        while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n')
            t++;
        if (*t == ';' || (t[0] == '/' && t[1] == '/')) {
            while (*t && *t != '\n')
                t++;
            continue;
        }
        break;
    }
    if (t[0] != kind || t[1] != 's' || (t[2] != '_' && t[2] != '.') || t[3] < '1' || t[3] > '3')
        return -1;
    return t[3] - '0';
}

void ShaderLog(ModRecord *mod, const char *fmt, ...)
{
    char text[640];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(text, sizeof(text) - 1, fmt, a);
    va_end(a);
    text[sizeof(text) - 1] = 0;
    ModLog(mod, text);
}

Shader *FindShader(ModRecord *mod, SH3Shader h)
{
    if (!h || h > s_shaders.size() || s_shaders[h - 1].mod != mod)
        return 0;
    return &s_shaders[h - 1];
}
}

int SH3MOD_CALL Api_CreateShader(const char *vertexAsm, const char *pixelAsm, SH3Shader *out)
{
    ACTION_PROLOGUE()
    if (!out || (!vertexAsm && !pixelAsm))
        return ApiError(mod, "CreateShader", SH3MOD_E_INVALID);
    *out = 0;
    int v = vertexAsm ? ShaderVersion(vertexAsm, 'v') : 0, p = pixelAsm ? ShaderVersion(pixelAsm, 'p') : 0;
    if (v < 0 || p < 0 || (vertexAsm && strlen(vertexAsm) > SH3_SHADER_TEXT_MAX)
        || (pixelAsm && strlen(pixelAsm) > SH3_SHADER_TEXT_MAX) || ((v == 3 || p == 3) && v != p)) {
        ShaderLog(mod, "CreateShader: %s", v < 0 || p < 0 ? "not a vs / ps text" : v == 3 || p == 3
               ? "vs_3_0 and ps_3_0 go together" : "a text above SH3_SHADER_TEXT_MAX");
        return ApiError(mod, "CreateShader", SH3MOD_E_INVALID);
    }
    int mine = 0;
    for (size_t i = 0; i < s_shaders.size(); i++)
        if (s_shaders[i].mod == mod)
            mine++;
    if (mine >= SH3_SHADERS_MAX) {
        ShaderLog(mod, "CreateShader: refused, the mod has %d shaders", mine);
        return SH3MOD_E_REFUSED;
    }
    Shader s;
    s.mod = mod;
    s.game = Game().ShaderCreate(vertexAsm, pixelAsm);
    if (!s.game)
        return ApiError(mod, "CreateShader", SH3MOD_E_UNSUPPORTED);
    char text[512];
    text[0] = 0;
    s.state = Game().ShaderCheck(s.game, text, sizeof(text));
    if (s.state < 0) {
        ShaderLog(mod, "CreateShader: %s%s", s.state == SH3MOD_E_INVALID ? "the assembler: " : "the card refused it",
               s.state == SH3MOD_E_INVALID ? text : "");
        int r = s.state;
        Game().ShaderDestroy(s.game);
        return ApiError(mod, "CreateShader", r);
    }
    size_t slot = 0;
    while (slot < s_shaders.size() && (s_shaders[slot].mod || s_shaders[slot].game))
        slot++;
    if (slot == s_shaders.size())
        s_shaders.push_back(s);
    else
        s_shaders[slot] = s;
    *out = (SH3Shader)(slot + 1);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_DestroyShader(SH3Shader shader)
{
    ACTION_PROLOGUE()
    Shader *s = FindShader(mod, shader);
    if (!s)
        return ApiError(mod, "DestroyShader", SH3MOD_E_NOTFOUND);
    Game().ShaderDestroy(s->game);
    s->mod = 0;
    s->game = 0;
    std::vector<float>().swap(s->vs);
    std::vector<float>().swap(s->ps);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_SetShaderConstants(SH3Shader shader, sh3i32 stage, sh3i32 first, sh3i32 count,
                                       const float *values)
{
    ACTION_PROLOGUE()
    Shader *s = FindShader(mod, shader);
    if (!s)
        return ApiError(mod, "SetShaderConstants", SH3MOD_E_NOTFOUND);
    int base = stage == SH3SH_VERTEX ? SH3_SHADER_MOD_CONSTANT : 0, end = stage == SH3SH_VERTEX ? 256 : 224;
    if ((stage != SH3SH_VERTEX && stage != SH3SH_PIXEL) || first < base || count < 0 || count > end - first
        || (count && !values))
        return ApiError(mod, "SetShaderConstants", SH3MOD_E_INVALID);
    for (int i = 0; i < count * 4; i++)
        if (!Finite(values[i]))
            return ApiError(mod, "SetShaderConstants", SH3MOD_E_INVALID);
    std::vector<float> &c = stage == SH3SH_VERTEX ? s->vs : s->ps;
    size_t need = (size_t)(first - base + count) * 4;
    if (c.size() < need)
        c.resize(need, 0.0f);
    for (int i = 0; i < count * 4; i++)
        c[(first - base) * 4 + i] = values[i];
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_DrawShaded(const SH3ShadedDraw *d)
{
    ACTION_PROLOGUE()
    if (!d || d->size < sizeof(SH3ShadedDraw))
        return ApiError(mod, "DrawShaded", SH3MOD_E_INVALID);
    if (!Drawing3D())
        return ApiError(mod, "DrawShaded", SH3MOD_E_STATE);
    Shader *s = FindShader(mod, d->shader);
    if (!s)
        return ApiError(mod, "DrawShaded", SH3MOD_E_NOTFOUND);
    const sh3u32 flags = SH3D3_NO_DEPTH_TEST | SH3D3_DEPTH_WRITE | SH3D3_ADDITIVE;
    if (d->count < 0 || d->count > SH3_DRAW3D_MAX || d->count % 3 || (d->count && !d->vertices) || (d->flags & ~flags)
        || !Finite((float)d->originX) || !Finite((float)d->originY) || !Finite((float)d->originZ))
        return ApiError(mod, "DrawShaded", SH3MOD_E_INVALID);
    for (int i = 0; i < 4; i++)
        if (d->images[i] && (d->images[i] > s_images.size() || !s_images[d->images[i] - 1].game))
            return ApiError(mod, "DrawShaded", SH3MOD_E_INVALID);
    for (int i = 0; i < d->count; i++) {
        const SH3Vertex3D &v = d->vertices[i];
        if (!Finite(v.x) || !Finite(v.y) || !Finite(v.z) || !Finite(v.u) || !Finite(v.v))
            return ApiError(mod, "DrawShaded", SH3MOD_E_INVALID);
    }
    if (s->state == 1) {                    // (created before the 3D engine started)
        char text[512];
        text[0] = 0;
        s->state = Game().ShaderCheck(s->game, text, sizeof(text));
        if (s->state < 0)
            ShaderLog(mod, "DrawShaded: shader %u: %s%s", d->shader, s->state == SH3MOD_E_INVALID ? "the assembler: "
                   : "the card refused it", s->state == SH3MOD_E_INVALID ? text : "");
    }
    if (s->state != SH3MOD_OK)
        return s->state == 1 ? SH3MOD_E_STATE : s->state;
    if (!d->count)
        return SH3MOD_OK;
    Draw3DCall c;
    c.kind = Draw3DCall::kTriangles;
    c.layer = s_layer;
    c.origin[0] = d->originX;
    c.origin[1] = d->originY;
    c.origin[2] = d->originZ;
    c.items = d->vertices;
    c.count = d->count;
    const Image *im = d->images[0] ? &s_images[d->images[0] - 1] : 0;
    c.image = im ? im->game : 0;
    c.uv = im && im->part ? im->uv : 0;
    for (int i = 0; i < 3; i++) {
        im = d->images[i + 1] ? &s_images[d->images[i + 1] - 1] : 0;
        c.images[i] = im ? im->game : 0;
        c.uvs[i] = im && im->part ? im->uv : 0;
    }
    c.flags = d->flags;
    c.camera = s_camera3D;
    c.fogColor = s_fogColor;
    c.fogStart = s_fogStart;
    c.fogEnd = s_fogEnd;
    c.shader = s->game;
    c.vsConst = s->vs.empty() ? 0 : &s->vs[0];
    c.vsCount = (int)(s->vs.size() / 4);
    c.psConst = s->ps.empty() ? 0 : &s->ps[0];
    c.psCount = (int)(s->ps.size() / 4);
    c.underwater = s_underwater;
    Game().Draw3D(c);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetOptics(SH3Optics *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3Optics))
        return ApiError(mod, "GetOptics", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    g_opticsAsked = true;
    sh3u32 size = out->size;
    memset(out, 0, sizeof(SH3Optics));
    out->size = size;
    int r = Game().Optics(out);
    if (r != SH3MOD_OK)
        return r;
    out->scene = s_viewKnown ? s_lastScene : 1;
    out->lensEffect = s_lensMode;
    out->lensAmount = s_lensAmount;
    return SH3MOD_OK;
}

// ------------------------------------------------------------------------------------------- the sky's visibility (5C C4)
int g_skyQueries = 0;
namespace
{
struct SkyQuery {
    ModRecord *mod;                         // 0: free
    sh3u32 slot;
    void *q[2];                             // the card's queries: the disc's pixels on the screen, those not hidden
    float bearing, elevation, radius;       // as last asked
    bool asked;                             // asked since the last measurement started
    bool issued;                            // waiting for the card
    bool answered;
    float value;                            // the last answer: 0..1, -1 off the screen
};
std::vector<SkyQuery> s_skyQueries;

void FreeSkyQuery(SkyQuery &s)
{
    for (int k = 0; k < 2; k++)
        if (s.q[k])
            Game().QueryDestroy(s.q[k]);
    memset(&s, 0, sizeof(s));
    g_skyQueries--;
}
}

void SkyQueryPoll()
{
    for (size_t i = 0; i < s_skyQueries.size(); i++) {
        SkyQuery &s = s_skyQueries[i];
        if (!s.mod || !s.issued)
            continue;
        int total = Game().QueryResult(s.q[0]), visible = Game().QueryResult(s.q[1]);
        if (total < 0 || visible < 0)
            continue;
        s.issued = false;
        s.answered = true;
        s.value = total > 0 ? (visible >= total ? 1.0f : (float)visible / (float)total) : -1.0f;
    }
}

void SkyQueryIssue(void *camera)
{
    if (!camera)
        return;
    for (size_t i = 0; i < s_skyQueries.size(); i++) {
        SkyQuery &s = s_skyQueries[i];
        if (!s.mod || !s.asked || s.issued)
            continue;
        Game().SkyQuery(camera, s.q[0], s.q[1], s.bearing, s.elevation, s.radius);
        s.asked = false;
        s.issued = true;
    }
}

int SH3MOD_CALL Api_QuerySkyVisibility(sh3u32 slot, float bearing, float elevation, float radius, float *visible)
{
    ACTION_PROLOGUE()
    if (visible)
        *visible = -1.0f;
    if (!visible || slot >= SH3_SKY_QUERIES_MAX || !Finite(bearing) || !Finite(elevation) || elevation < -90.0f
        || elevation > 90.0f || !(radius > 0.0f) || radius > 10.0f)
        return ApiError(mod, "QuerySkyVisibility", SH3MOD_E_INVALID);
    if (!s_layer)
        return ApiError(mod, "QuerySkyVisibility", SH3MOD_E_STATE);
    SkyQuery *s = 0;
    size_t freeSlot = s_skyQueries.size();
    for (size_t i = 0; i < s_skyQueries.size() && !s; i++) {
        if (s_skyQueries[i].mod == mod && s_skyQueries[i].slot == slot)
            s = &s_skyQueries[i];
        else if (!s_skyQueries[i].mod && freeSlot == s_skyQueries.size())
            freeSlot = i;
    }
    if (!s) {
        SkyQuery n;
        memset(&n, 0, sizeof(n));
        n.q[0] = Game().QueryCreate();
        n.q[1] = n.q[0] ? Game().QueryCreate() : 0;
        if (!n.q[1]) {
            if (n.q[0])
                Game().QueryDestroy(n.q[0]);
            return ApiError(mod, "QuerySkyVisibility", SH3MOD_E_UNSUPPORTED);
        }
        n.mod = mod;
        n.slot = slot;
        if (freeSlot == s_skyQueries.size())
            s_skyQueries.push_back(n);
        else
            s_skyQueries[freeSlot] = n;
        s = &s_skyQueries[freeSlot];
        g_skyQueries++;
    }
    s->bearing = bearing;
    s->elevation = elevation;
    s->radius = radius;
    s->asked = true;
    if (!s->answered)
        return SH3MOD_E_NOTFOUND;
    *visible = s->value;
    return SH3MOD_OK;
}

void EndRenderLayer()
{
    s_layer = 0;
    s_camera3D = 0;
}

void PollKeys()
{
    if (!Game().KeyboardFree())
        return;
    unsigned now = ((Game().KeyState(0x11) & 1) ? SH3KEY_CTRL : 0) | ((Game().KeyState(0x10) & 1) ? SH3KEY_SHIFT : 0);
    // a handler may bind more keys (the vector grows): by index, over the bindings that existed before
    size_t n = s_bindings.size();
    for (size_t i = 0; i < n; i++) {
        if (!s_bindings[i].active || s_bindings[i].mods != now)
            continue;
        if ((Game().KeyState(s_bindings[i].key) & 3) != 1)      // down now, up the frame before
            continue;
        std::string name = s_bindings[i].name;
        SH3EvKey ev = { sizeof(SH3EvKey), (sh3i32)(i + 1), name.c_str(), s_bindings[i].key, s_bindings[i].mods };
        RaiseTo(s_bindings[i].mod, SH3EV_KEY, &ev);
    }
}

void ReleaseActionsOf(ModRecord *mod)
{
    s_cap[mod->index] = 0.0f;
    UpdateCapFlag();
    for (size_t i = 0; i < s_bindings.size(); i++)
        if (s_bindings[i].mod == mod) {
            if (s_bindings[i].active)
                g_keyBindings--;
            s_bindings[i].active = false;
            s_bindings[i].mod = 0;
        }
    for (int o = 0; o < 6; o++)
        if (s_optionSetter[o] == mod)
            s_optionSetter[o] = 0;
    g_hydrophoneSet = s_optionSetter[SH3OPT_VOLUME_HYDROPHONE] != 0;   // (the gain stays as it is now)
    if (s_sceneAsk[mod->index]) {
        s_sceneAsk[mod->index] = false;
        g_sceneAsked--;
    }
    for (size_t i = 0; i < s_shaders.size(); i++)
        if (s_shaders[i].mod == mod) {
            Game().ShaderDestroy(s_shaders[i].game);
            s_shaders[i].mod = 0;
            s_shaders[i].game = 0;
            std::vector<float>().swap(s_shaders[i].vs);
            std::vector<float>().swap(s_shaders[i].ps);
        }
    for (size_t i = 0; i < s_skyQueries.size(); i++)
        if (s_skyQueries[i].mod == mod)
            FreeSkyQuery(s_skyQueries[i]);
    if (s_logFile[mod->index]) {
        fclose(s_logFile[mod->index]);
        s_logFile[mod->index] = 0;
    }
}

void ShutdownActions()
{
    for (int i = 0; i < kMaxMods; i++) {
        s_cap[i] = 0.0f;
        if (s_logFile[i]) {
            fclose(s_logFile[i]);
            s_logFile[i] = 0;
        }
    }
    g_timeCapActive = false;
    s_bindings.clear();
    g_keyBindings = 0;
    for (int o = 0; o < 6; o++)
        s_optionSetter[o] = 0;
    g_hydrophoneSet = false;
    s_images.clear();                       // (the game's materials stay with the engine until it closes)
    s_sceneImage = 0;
    s_sceneCopied = false;
    for (size_t i = 0; i < s_shaders.size(); i++)
        if (s_shaders[i].game)
            Game().ShaderDestroy(s_shaders[i].game);
    s_shaders.clear();
    for (size_t i = 0; i < s_skyQueries.size(); i++)
        if (s_skyQueries[i].mod)
            FreeSkyQuery(s_skyQueries[i]);
    s_skyQueries.clear();
    g_skyQueries = 0;
    g_sceneAsked = 0;
    for (int i = 0; i < kMaxMods; i++)
        s_sceneAsk[i] = false;
    s_layer = 0;
}
}

// ---- step 8 WP6: the boat's state, the menu strings, the crew orders
namespace sh3mod
{
int SH3MOD_CALL Api_GetBoatState(SH3BoatState *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3BoatState))
        return ApiError(mod, "GetBoatState", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    SH3BoatState v;
    memset(&v, 0, sizeof(v));
    if (!Game().BoatState(&v))
        return SH3MOD_E_NOTFOUND;
    v.size = out->size;
    memcpy(out, &v, sizeof(v));
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetMenuString(sh3i32 id, char *buffer, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!buffer || !size)
        return ApiError(mod, "GetMenuString", SH3MOD_E_INVALID);
    const char *s = Game().MenuString(id);
    if (!s)
        return SH3MOD_E_NOTFOUND;
    size_t n = strlen(s);
    if (n + 1 > size)
        return SH3MOD_E_INVALID;
    memcpy(buffer, s, n + 1);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_QueueCrewOrder(sh3i32 command, sh3iptr p1, sh3iptr p2, sh3iptr p3, sh3u32 flags)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (command <= 0 || (flags & ~(sh3u32)SH3CO_HEAD))
        return ApiError(mod, "QueueCrewOrder", SH3MOD_E_INVALID);
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "QueueCrewOrder", SH3MOD_E_PRESENTATION);
    return Game().CrewOrder(command, p1, p2, p3, (flags & SH3CO_HEAD) != 0) ? SH3MOD_OK : SH3MOD_E_REFUSED;
}
}

// ---- step 8 WP7: a texture's pixels, the environment colour tables
namespace sh3mod
{
int SH3MOD_CALL Api_UpdateTexture(const char *name, const sh3u32 *argb, sh3i32 width, sh3i32 height)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!name || !argb || width <= 0 || height <= 0)
        return ApiError(mod, "UpdateTexture", SH3MOD_E_INVALID);
    return Game().WriteTexture(name, argb, width, height);
}

int SH3MOD_CALL Api_GetEnvColorTable(sh3i32 weatherType, SH3EnvColorSet *sets, sh3i32 max, sh3i32 *count)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (weatherType < 0 || !count || max < 0 || (max && !sets))
        return ApiError(mod, "GetEnvColorTable", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    int n = 0;
    int r = Game().EnvColorTable(weatherType, sets, max, &n, false);
    *count = n;
    return r;
}

int SH3MOD_CALL Api_SetEnvColorTable(sh3i32 weatherType, const SH3EnvColorSet *sets, sh3i32 count)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (weatherType < 0 || !sets || count <= 0)
        return ApiError(mod, "SetEnvColorTable", SH3MOD_E_INVALID);
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "SetEnvColorTable", SH3MOD_E_PRESENTATION);
    int n = 0;
    int r = Game().EnvColorTable(weatherType, (SH3EnvColorSet *)sets, count, &n, true);
    return r == SH3MOD_E_INVALID ? ApiError(mod, "SetEnvColorTable", r) : r;
}
}
