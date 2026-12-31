// test_host.cpp -- the ModApi host test program (run_tests.py builds it with the host's own sources and runs it on
// a prepared game folder).  Prints "FAIL ..." lines and returns non-zero on failure; run_tests.py then checks
// SH3Mods.log.
//   test_host GAME                  the sample mods of testmod.c (WP1-WP6)
//   test_host GAME --samples        a scripted session with src/mods/samples' two mods (WP7)
//   test_host GAME --crash          a mod that crashes in a callback: the crash note (WP1, tested in WP7)
//   test_host OUT --hook-table      the host's tables, one line each, for MOD_API_HOOKS.md (WP7)
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <limits>
#include <string>
#include "ModHooks.h"     // (compiled with SH3MOD_ENABLED, as in the VS2022 sh3.exe)

#include "ModInternal.h"    // sh3mod::GameAdapter: the fake game below
#include "ModFilterHooks.h" // SH3MOD_WEATHER_* (step 3)
extern "C" const SH3ModHostLink *__cdecl SH3Mod_GetHost();   // (ModHost.cpp: the DLLs' route, 5E E2's AI state)
#include "ModTunableTable.h"    // the game's tunables, for the hook table

// ---- a fake game for the queries (WP3): three units (the player, a group leader and its follower), one contact
namespace
{
SH3Unit kUnits[3] = { 0x10001, 0x10002, 0x10003 };
SH3Unit s_sunk = SH3_NO_UNIT;               // step 7: a unit booked as sunk (UnitsFrame ends its controls)
SH3Unit s_leader = 0x10002;                 // the group's leader (GroupSetLeader)
int FakeTime(SH3Time *o) { o->year = 1939; o->month = 9; o->day = 3; o->hour = 12; o->minute = 30; o->second = 5;
                           o->missionSeconds = 4500.0; o->timeCompression = 8.0f; o->paused = 0; o->windowActive = 1;
                           return SH3MOD_OK; }
SH3Unit FakePlayer() { return kUnits[0]; }
SH3Unit FakeFirst() { return kUnits[0]; }
SH3Unit FakeNext(SH3Unit u) { for (int i = 0; i < 2; i++) if (kUnits[i] == u) return kUnits[i + 1]; return SH3_NO_UNIT; }
int FakeUnit(SH3Unit u, SH3UnitInfo *o)
{
    int i;
    if (u == 0x10055) {                                 // 5F: the leader of a spawned group (FakeSpawnGroup)
        o->unit = u;
        o->type = 101;
        o->side = 1;
        o->flags = SH3UF_GROUP_LEADER;
        strcpy(o->className, "C2Cargo");
        strcpy(o->name, "spawned0");
        o->x = -580000.0;
        o->z = 6010000.0;
        o->lon = o->x / 120000.0;
        o->lat = o->z / 120000.0;
        o->heading = 200.0f;
        o->speed = 7.0f;
        o->groupLeader = u;
        return SH3MOD_OK;
    }
    for (i = 0; i < 3 && kUnits[i] != u; i++) {}
    if (i == 3)
        return SH3MOD_E_NOTFOUND;
    o->unit = u;
    o->type = i == 0 ? 200 : 2;                         // (a submarine, a warship)
    o->side = i == 0 ? 2 : 1;
    o->flags = SH3UF_SPAWNED | (i == 0 ? SH3UF_PLAYER | SH3UF_SUBMARINE : 0) | (u == s_leader ? SH3UF_GROUP_LEADER : 0) |
               (u == s_sunk ? SH3UF_SUNK : 0);
    strcpy(o->className, i == 0 ? "SSTypeVIIB" : "NKSClemson");
    sprintf(o->name, "unit%d", i);
    o->x = -600000.0 + i * 1000.0;
    o->z = 6000000.0;
    o->lon = o->x / 120000.0;
    o->lat = o->z / 120000.0;
    o->heading = 90.0f;
    o->speed = 5.0f;
    o->groupLeader = i == 0 ? SH3_NO_UNIT : s_leader;
    return SH3MOD_OK;
}
int FakeContact(int index, SH3Contact *o)
{
    if (index > 0)
        return SH3MOD_E_NOTFOUND;
    o->unit = kUnits[2]; o->kind = SH3CK_GROUP_MEMBER; o->side = 1; o->sensorFlags = 4;
    o->heading = -1000.0f; o->speed = 12.0f; o->age = 30.0f;
    return SH3MOD_OK;
}
int FakeEnvironment(SH3Environment *o)
{
    o->lightLevel = 0.125f; o->sunAltitude = -12.0f; o->moonAltitude = 30.0f; o->moonPhase = 0.5f;
    o->moonIllumination = 1.0f;
    o->sunAzimuth = 270.0f; o->moonAzimuth = 90.0f;     // (0.5, step 5B)
    o->moonDirection[0] = 0.866f; o->moonDirection[1] = 0.5f;
    o->cloudsFrom = 2; o->cloudTransition = -0.5f;    // (0.13)
    return SH3MOD_OK;
}
int FakeCamera(SH3CameraState *o) { o->y = 15.0f; o->viewportWidth = 1920; o->viewportHeight = 1080; return SH3MOD_OK; }
int FakeGrid(double lon, double lat, char *b, sh3u32 n) { (void)lat; if (lon < -10.0) return SH3MOD_E_NOTFOUND; strcpy(b, "AN45"); (void)n; return SH3MOD_OK; }
const char *FakeUser() { return "C:\\SH3User\\"; }
const char *FakeProfile() { return "C:\\SH3User\\data\\cfg\\Profile\\"; }

// ---- the actions (WP4): each writes a "fake ..." line into SH3Mods.log, which run_tests.py checks
int FakePost(int cmd, sh3iptr p1, sh3iptr p2, sh3iptr p3)
{
    sh3mod::HostLog("fake post %d %d %d %d", cmd, (int)p1, (int)p2, (int)p3);
    return cmd == 42 ? SH3MOD_OK : SH3MOD_E_REFUSED;
}
int FakeCommandId(const char *name) { return !strcmp(name, "Periscope camera") ? 42 : 0; }
static float s_fakeCap = -1.0f;
void FakeCap(float cap) { s_fakeCap = cap; sh3mod::HostLog("fake cap %g", cap); }
static int s_radioMessages = 0;             // (5H H1: the deferred ones delivered)
int FakeRadio(const char *from, const char *title, const char *text, bool sound)
{
    s_radioMessages++;
    sh3mod::HostLog("fake radio from %s title %s text %s sound %d", from ? from : "-", title ? title : "-", text, sound);
    return SH3MOD_OK;
}
int FakeCrew(int station, const char *text)
{
    if (station == SH3CREW_SONAR)
        return SH3MOD_E_NOTFOUND;           // nobody at the sonar
    sh3mod::HostLog("fake crew %d %s", station, text);
    return SH3MOD_OK;
}
int FakeFonts() { return 10; }
void FakeString(float x, float y, const char *t, sh3u32 c, int font, int align)
{
    sh3mod::HostLog("fake text %.0f %.0f %s %08x font %d align %d", x, y, t, c, font, align);
}
void FakeRect(float x, float y, float w, float h, sh3u32 c) { sh3mod::HostLog("fake rect %.0f %.0f %.0f %.0f %08x", x, y, w, h, c); }
void FakeLine(float x0, float y0, float x1, float y1, sh3u32 c)
{
    sh3mod::HostLog("fake line %.0f %.0f %.0f %.0f %08x", x0, y0, x1, y1, c);
}
int s_imageLoads = 0;
static int s_dropsImg;                      // 5C C5: graphics_sample's drop map
void *FakeLoadImage(const char *path, int *w, int *h)
{
    s_imageLoads++;
    if (!strcmp(path, "graphics_sample/drops.tga")) {
        *w = *h = 256;
        return &s_dropsImg;
    }
    if (strcmp(path, "good/pic.tga"))
        return 0;
    *w = 64;
    *h = 32;
    return (void *)&s_imageLoads;
}
static int s_sceneImg;                      // 5C C2: the fake scene copy's material
void FakeImage(void *img, float x, float y, float w, float h, sh3u32 c, const float *uv)
{
    if (uv)
        sh3mod::HostLog("fake image %d %.0f %.0f %.0f %.0f %08x uv %.3f %.3f %.3f %.3f",
                        img == (void *)&s_imageLoads ? 1 : img == (void *)&s_sceneImg ? 2 : 0, x, y, w, h, c, uv[0],
                        uv[1], uv[2], uv[3]);
    else
        sh3mod::HostLog("fake image %d %.0f %.0f %.0f %.0f %08x", img == (void *)&s_imageLoads, x, y, w, h, c);
}
// 5C C3: shaders: "bad" in a text is an assembly error, "card" one the card refuses, "late" is assembled at the
// second check (the engine started after the mod's init)
struct FakeShader { std::string vs, ps; int checks; };
static int s_shaderObjects;
void *FakeShaderCreate(const char *vs, const char *ps)
{
    FakeShader *s = new FakeShader;
    s->vs = vs ? vs : "";
    s->ps = ps ? ps : "";
    s->checks = 0;
    s_shaderObjects++;
    sh3mod::HostLog("fake shader create vs %d ps %d (%d)", vs != 0, ps != 0, s_shaderObjects);
    return s;
}
int FakeShaderCheck(void *shader, char *err, int n)
{
    FakeShader *s = (FakeShader *)shader;
    std::string all = s->vs + s->ps;
    if (all.find("bad") != std::string::npos) {
        _snprintf(err, n - 1, "(3): error X5: bad");
        err[n - 1] = 0;
        return SH3MOD_E_INVALID;
    }
    if (all.find("card") != std::string::npos)
        return SH3MOD_E_UNSUPPORTED;
    if (all.find("late") != std::string::npos && s->checks++ == 0)
        return 1;
    return SH3MOD_OK;
}
void FakeShaderDestroy(void *shader)
{
    delete (FakeShader *)shader;
    s_shaderObjects--;
    sh3mod::HostLog("fake shader destroy (%d)", s_shaderObjects);
}
// 5C C4: occlusion queries: the first poll after a measurement is unanswered; a disc above the horizon has 400
// pixels on the screen and 100 not hidden, one below it none on the screen
struct FakeQuery { int pixels, polls; };
static int s_queryObjects;
void *FakeQueryCreate()
{
    FakeQuery *q = new FakeQuery;
    q->pixels = 0;
    q->polls = 1;
    s_queryObjects++;
    return q;
}
void FakeQueryDestroy(void *q)
{
    delete (FakeQuery *)q;
    s_queryObjects--;
    sh3mod::HostLog("fake query destroy (%d)", s_queryObjects);
}
int FakeQueryResult(void *query)
{
    FakeQuery *q = (FakeQuery *)query;
    return q->polls++ == 0 ? -1 : q->pixels;
}
void FakeSkyQuery(void *camera, void *total, void *visible, float bearing, float elevation, float radius)
{
    FakeQuery *t = (FakeQuery *)total, *v = (FakeQuery *)visible;
    t->pixels = elevation >= 0.0f ? 400 : 0;
    v->pixels = elevation >= 0.0f ? 100 : 0;
    t->polls = v->polls = 0;
    sh3mod::HostLog("fake sky query camera %d bearing %.0f elevation %.0f radius %.1f", camera != 0, bearing,
                    elevation, radius);
}
// 5C C2: the scene's copy: the viewport's size, a power-of-two texture (2048 x 1024)
bool FakeCopyScene(void *camera, void **image, int *width, int *height, float uv[4])
{
    const int *vp = (const int *)camera;    // (the test cameras: left, top, right, bottom)
    *image = &s_sceneImg;
    *width = vp[2] - vp[0];
    *height = vp[3] - vp[1];
    uv[0] = 0.0f;
    uv[1] = (1024.0f - *height) / 1024.0f;
    uv[2] = *width / 2048.0f;
    uv[3] = 1.0f;
    sh3mod::HostLog("fake scene copy %dx%d", *width, *height);
    return true;
}
void FakeDraw3D(const sh3mod::Draw3DCall &c)
{
    if (c.kind == sh3mod::Draw3DCall::kTriangles) {     // 5C C3: DrawShaded
        const SH3Vertex3D *v = (const SH3Vertex3D *)c.items;
        sh3mod::HostLog("fake shaded layer %d count %d origin %.0f %.0f %.0f last %.0f %.0f %.0f images %d %d %d %d "
                        "flags %u vs %d ps %d first %.1f underwater %d", c.layer, c.count, c.origin[0], c.origin[1],
                        c.origin[2], v[c.count - 1].x, v[c.count - 1].y, v[c.count - 1].z,
                        c.image == (void *)&s_imageLoads ? 1 : c.image == (void *)&s_sceneImg ? 2 : 0, c.images[0] != 0, c.images[1] != 0, c.images[2] != 0,
                        c.flags, c.vsCount, c.psCount, c.vsCount ? c.vsConst[0] : -1.0f, c.underwater);
        return;
    }
    const float *p = c.kind == sh3mod::Draw3DCall::kSprites ? &((const SH3Sprite3D *)c.items)[c.count - 1].x
                                                             : &((const SH3Vertex3D *)c.items)[c.count - 1].x;
    sh3mod::HostLog("fake draw3d kind %d layer %d count %d origin %.0f %.0f %.0f last %.0f %.0f %.0f image %d flags %u "
                    "camera %d fog %08x %.0f %.0f", c.kind, c.layer, c.count, c.origin[0], c.origin[1], c.origin[2],
                    p[0], p[1], p[2], c.image == (void *)&s_imageLoads, c.flags, c.camera != 0, c.fogColor,
                    c.fogStart, c.fogEnd);
}
// step 7: units 1 and 2 are AI ships in one group (the player's boat is not controllable)
int FakeControlCheck(SH3Unit u)
{
    if (u == kUnits[0])
        return SH3MOD_E_UNSUPPORTED;
    if ((u != kUnits[1] && u != kUnits[2]) || u == s_sunk)
        return SH3MOD_E_NOTFOUND;
    return SH3MOD_OK;
}
int FakeSetLeader(SH3Unit u, SH3Unit *previous)       // unit 2 is in the 3D scene: the simulation changes it
{
    if (u != kUnits[1] && u != kUnits[2])
        return SH3MOD_E_INVALID;
    *previous = s_leader;
    sh3mod::HostLog("fake leader %08x (was %08x)%s", u, *previous, u == kUnits[2] ? " by the simulation" : "");
    if (u == kUnits[2])
        return SH3MOD_DEFAULT;
    s_leader = u;
    return SH3MOD_OK;
}
int FakeDetails(SH3Unit u, SH3UnitDetails *o)
{
    if (u != kUnits[1] && u != kUnits[2])
        return SH3MOD_E_NOTFOUND;
    o->category = u == kUnits[1] ? SH3CAT_WARSHIP : SH3CAT_MERCHANT;
    o->guns = u == kUnits[1] ? 4 : 1;
    o->groupSize = 2;
    o->hitPoints = 1200.0f;
    o->damage = 0.25f;
    o->flooding = 0.0f;
    o->tonnage = u == kUnits[1] ? 0.0f : 5000.0f;
    o->maxSpeed = 11.0f;
    return SH3MOD_OK;
}
SH3Unit FakeMember(SH3Unit u, int index)
{
    if (u != kUnits[1] && u != kUnits[2])
        return SH3_NO_UNIT;
    if (index == 0)
        return s_leader;
    if (index == 1)
        return s_leader == kUnits[1] ? kUnits[2] : kUnits[1];
    return SH3_NO_UNIT;
}
int FakeUiControl(unsigned control, unsigned flags, const char *text)
{
    if (control != 0x5f000002u)
        return SH3MOD_E_NOTFOUND;
    sh3mod::HostLog("fake ui %08x flags %u text '%s'", control, flags, text ? text : "(unchanged)");
    return SH3MOD_OK;
}
int s_props = 0;                            // props alive in the fake game
void *FakeSpawnProp(const char *model, SH3Unit u, const float *off, float heading, int *err)
{
    if (strcmp(model, "lifeboat") || FakeControlCheck(u) != SH3MOD_OK) {
        *err = SH3MOD_E_NOTFOUND;
        return 0;
    }
    s_props++;
    sh3mod::HostLog("fake prop %s on %08x at %.0f %.0f %.0f heading %.0f", model, u, off[0], off[1], off[2], heading);
    return &s_props;
}
int FakeMoveProp(void *p, const float *off, float heading)
{
    sh3mod::HostLog("fake prop move %d %.0f %.0f %.0f heading %.0f", p == &s_props, off[0], off[1], off[2], heading);
    return SH3MOD_OK;
}
void FakeRemoveProp(void *p)
{
    s_props--;
    sh3mod::HostLog("fake prop removed %d", p == &s_props);
}
unsigned FakeRandomState() { return 0x2468ace0u; }     // step 5A: GetRandom's seed
char s_careerFolder[MAX_PATH];              // step 5A A4: the career's folder (main sets it; "" = no career)
int FakeCareer(SH3CareerInfo *o)
{
    if (!s_careerFolder[0])
        return SH3MOD_E_STATE;
    strcpy(o->captain, "Test Kapitan");
    strcpy(o->boat, "U-48");
    strcpy(o->boatClass, "Type VIIB");
    o->boatNumber = 48;
    o->boatType = 1;
    o->flotilla = 0x387;
    strcpy(o->flotillaName, "7. Flottille");
    o->base = 751;
    strcpy(o->baseName, "Kiel");
    o->rank = 11;
    o->renown = 1234.5f;
    o->patrol = 3;
    strcpy(o->folder, s_careerFolder);
    return SH3MOD_OK;
}
// step 5A A5: the AI.  Unit 1 (an escort) holds one contact, the player's boat; unit 2 has no commander
// 5D D1: the player's boat (unit 0) has a lookout (slot 0) and a hydrophone (slot 3); AI unit 1 a sonar; unit 2 no
// commander
int FakeSensor(SH3Unit u, int i, SH3SensorInfo *o)
{
    if (u == kUnits[2])
        return SH3MOD_E_UNSUPPORTED;
    if (u == kUnits[0] && (i == 0 || i == 1)) {
        o->kind = i ? SH3SK_HYDROPHONE : SH3SK_VISUAL;
        o->player = 1;
        o->slot = i ? 3 : 0;
        o->on = o->available = 1;
        o->maxRange = i ? 6000.0f : 8000.0f;
        o->efficiency = 0.75f;
        return SH3MOD_OK;
    }
    if (u == kUnits[1] && i == 0) {
        o->kind = SH3SK_SONAR;
        o->slot = 3;
        o->on = o->available = 1;
        o->maxRange = 1500.0f;
        o->maxBearing = 180.0f;
        return SH3MOD_OK;
    }
    return SH3MOD_E_NOTFOUND;
}
// 5D D1: SH3F_CONTACT_REPORT's contacts: s_fakeContact is unit 1's, flags 3
static int s_fakeContact;
SH3Unit FakeContactUnitOf(const void *c) { return c == &s_fakeContact ? kUnits[1] : SH3_NO_UNIT; }
sh3u32 FakeContactFlags(const void *c) { return c == &s_fakeContact ? 3u : 0u; }
// 5D D3: unit 1 is an air base with two squadrons, unit 2 a ship without aircraft; the strikes made are counted
static int s_airMade;
static sh3u32 s_airSeed;
// 5E E3 part 3: unit 2 has 4 damage zones, unit 1 none; SetZone and Sink are recorded
static float s_zoneSet[4];
static int s_sinks;
int FakeZone(SH3Unit u, int index, SH3ZoneInfo *o)
{
    if (u == kUnits[1])
        return SH3MOD_E_UNSUPPORTED;
    if (u != kUnits[2] || index >= 4)
        return SH3MOD_E_NOTFOUND;
    o->count = 4;
    o->type = 5;
    o->category = 1;
    o->level = 0.5f;
    o->water = 0.25f;
    o->flood = 0.125f * index;
    o->hitPoints = 100;
    o->flags = SH3ZF_DESTRUCTIBLE;
    strcpy(o->typeName, "Bulkhead");
    strcpy(o->compartment, "Propulsion");
    return SH3MOD_OK;
}
int FakeSetZone(SH3Unit u, int index, float level, float water, float flood)
{
    if (u == kUnits[1])
        return SH3MOD_E_UNSUPPORTED;
    if (u != kUnits[2] || index >= 4)
        return SH3MOD_E_NOTFOUND;
    s_zoneSet[0] = (float)index;
    s_zoneSet[1] = level;
    s_zoneSet[2] = water;
    s_zoneSet[3] = flood;
    return SH3MOD_OK;
}
// 5F F2: the campaign's units.  The roster knows "British" with the classes "C2Cargo" and "Flower" and the types 1..13
// and 100..104 (none of type 0 in service); the name "Taken" is in use.  Unit 1 is the player's boat; units 2 and 3 are
// a group of 3; a spawned group's leader is 0x10055 (3 units for RemoveGroup and SetRoute).
static int s_spawnMade, s_removed, s_routeN = -1;
static sh3u32 s_routeFlags;
static char s_spawnName[64];
static int s_campActions, s_campActionOk, s_campActionState;
int FakeSpawnGroup(const SH3SpawnGroup *g, bool create, SH3Unit *leader, int *units)
{
    if (strcmp(g->country, "British") != 0 || strcmp(g->name, "Taken") == 0)
        return SH3MOD_E_INVALID;
    for (int i = 0; i < g->unitCount; i++) {
        const char *c = g->units[i].className;
        int t = g->units[i].type;
        if (c ? strcmp(c, "C2Cargo") != 0 && strcmp(c, "Flower") != 0 : t < 1 || (t > 13 && (t < 100 || t > 104)))
            return SH3MOD_E_INVALID;
    }
    *units = g->unitCount;
    if (create) {
        s_spawnMade++;
        strncpy(s_spawnName, g->name, sizeof(s_spawnName) - 1);
        *leader = 0x10055;
    }
    return SH3MOD_OK;
}
int FakeRemoveGroup(SH3Unit u, bool apply, int *units)
{
    if (u == kUnits[0])
        return SH3MOD_E_INVALID;
    if (u != kUnits[1] && u != kUnits[2] && u != 0x10055)
        return SH3MOD_E_NOTFOUND;
    *units = 3;
    s_removed += apply;
    return SH3MOD_OK;
}
int FakeSetRoute(SH3Unit u, const SH3RoutePoint *p, int count, sh3u32 flags, bool apply, int *units)
{
    if (u == kUnits[0])
        return SH3MOD_E_INVALID;
    if (u != kUnits[1] && u != kUnits[2] && u != 0x10055)
        return SH3MOD_E_NOTFOUND;
    *units = 3;
    if (apply) {
        s_routeN = count && p[count - 1].speed == 6.0f ? count : -2;
        s_routeFlags = flags;
    }
    return SH3MOD_OK;
}
int FakeRandomGroup(int index, SH3RandomGroupInfo *o)
{
    if (index >= 2)
        return SH3MOD_E_NOTFOUND;
    memset(o, 0, sizeof(*o));
    o->size = sizeof(*o);
    o->index = index;
    o->count = 2;
    strcpy(o->name, index ? "Patrol" : "Convoy HX");
    o->spawnChance = 30;
    return SH3MOD_OK;
}
// 5G G1 part 2: the crew (record 20 a diesel man; officers' posts 0..12)
static float s_crewSet[3] = { -9.0f, -9.0f, -9.0f }, s_oxygen = -9.0f;
static int s_crewMoved = -1;
int FakeCrewMember(int i, SH3CrewMemberInfo *o)
{
    if (i != 20)
        return SH3MOD_E_NOTFOUND;
    o->member = i;
    o->category = SH3CC_DIESEL;
    o->grade = 1;
    o->hitPoints = 6.0f;
    o->fullHitPoints = 8.0f;
    o->morale = 0.5f;
    o->qualifications = 1u << 3;
    strcpy(o->name, "Hans Lange");
    return SH3MOD_OK;
}
int FakeCrewCompartment(int c, SH3CrewCompartmentInfo *o)
{
    o->category = c;
    o->level = 0.66f;
    o->members = 4;
    o->capacity = 6;
    o->officer = c == SH3CC_DIESEL ? 5 : -1;
    return SH3MOD_OK;
}
int FakeCrewItem(int k, SH3CrewItemInfo *o)
{
    o->item = k;
    o->category = SH3CC_DIESEL;
    o->damage = 0.25f;
    o->fitted = 1;
    strcpy(o->name, "MainPump");
    return SH3MOD_OK;
}
int FakeCrewState(int i, float fatigue, float morale)
{
    if (i != 20)
        return SH3MOD_E_NOTFOUND;
    s_crewSet[0] = fatigue;
    s_crewSet[1] = morale;
    return SH3MOD_OK;
}
int FakeCrewHealth(int i, float hp)
{
    if (i != 20)
        return SH3MOD_E_NOTFOUND;
    s_crewSet[2] = hp;
    return SH3MOD_OK;
}
int FakeCrewOxygen(float used)
{
    s_oxygen = used;
    return SH3MOD_OK;
}
int FakeCareerArea(char *out, int size)
{
    if (size < 5)
        return SH3MOD_E_STATE;
    strcpy(out, "BF12");
    return SH3MOD_OK;
}
static float s_careerRenown = 0.0f;
static int s_captainMedal = -1, s_flotilla = -1;
static char s_patrolGrid[12] = "";
int FakeCareerPatrol(int patrol, SH3CareerPatrol *out)
{
    if (patrol != 1)
        return SH3MOD_E_NOTFOUND;
    out->patrol = 1;
    strcpy(out->area, "BF12");
    out->ships = 2;
    out->renown = 77.0f;
    return SH3MOD_OK;
}
int FakeSunkShip(int patrol, int index, SH3SunkShip *out)
{
    if (patrol != 1 || index != 0)
        return SH3MOD_E_NOTFOUND;
    strcpy(out->name, "Athenia");
    strcpy(out->shipClass, "Liner");
    out->tonnage = 13581.0f;
    return SH3MOD_OK;
}
int FakeDestroyedUnit(int index, SH3DestroyedUnit *out)
{
    if (index != 0)
        return SH3MOD_E_NOTFOUND;
    strcpy(out->name, "Tanker");
    out->type = 101;
    return SH3MOD_OK;
}
int FakeCareerRenown(float renown)
{
    s_careerRenown = renown;
    return SH3MOD_OK;
}
int FakeCaptainMedal(int slot, bool awarded)
{
    s_captainMedal = slot * 10 + (awarded ? 1 : 0);
    return SH3MOD_OK;
}
int FakePatrolGrid(const char *area)
{
    strcpy(s_patrolGrid, area);
    return SH3MOD_OK;
}
int FakeFlotilla(int flotilla)
{
    if (flotilla != 0x387)
        return SH3MOD_E_NOTFOUND;
    s_flotilla = flotilla;
    return SH3MOD_OK;
}
static bool s_radioHears = true;
static unsigned s_radioReported = 0;
bool FakeRadioCanReceive() { return s_radioHears; }
int FakeRadioState(SH3RadioState *out)
{
    out->canReceive = s_radioHears ? 1 : 0;
    out->patrolReports = 1;
    out->patrolAnswer = 2;
    out->logEntries = 1;
    return SH3MOD_OK;
}
int FakeRadioLog(int index, SH3RadioLogEntry *out)
{
    if (index != 0)
        return SH3MOD_E_NOTFOUND;
    out->date = 19390903;
    out->time = 1230;
    strcpy(out->title, "12:30 Radio message");
    strcpy(out->text, "From BdU: war with England");
    return SH3MOD_OK;
}
static float s_tcCapped = -1.0f;            // (5H H2: the last CapTimeCompression of the fake game)
bool FakeTcState(SH3TimeCompression *out)
{
    out->compression = 256.0f;
    out->current = 256.0f;
    out->limit = 1024.0f;
    out->maximum = 1024.0f;
    for (int i = 0; i < 15; i++)
        out->causes[i] = 1024.0f;
    out->causes[SH3TCC_REAL_TIME] = 1.0f;
    out->causes[SH3TCC_ENEMY_DETECTED] = 8.0f;
    return true;
}
bool FakeTcFrameState(SH3TcFrame *out)
{
    out->compression = 256.0f;
    out->limit = 1024.0f;
    out->maximum = 1024.0f;
    return true;
}
bool FakeSituation(sh3i32 *situation, sh3i32 *deep)     // (5I I1: hunted, at depth)
{
    *situation = 23;
    *deep = 1;
    return true;
}
void FakeSceneOrigin(float o[3])            // (5I I2: the floating origin at 1000 m east, 2000 m north)
{
    o[0] = 100.0f;
    o[1] = 0.0f;
    o[2] = 200.0f;
}
bool FakeBoatState(SH3BoatState *v)         // (step 8 WP6: a boat at 20 m over 85 m of water)
{
    v->keelDepth = 20.0f;
    v->seaFloorDepth = 85.0f;
    v->gaugeDepth = 19.5f;
    v->periscopeDepth = 11.0f;
    v->crashDepth = 70.0f;
    return true;
}
const char *FakeMenuString(int id) { return id == 4409 ? "We're in shallow waters, sir!" : 0; }
static int s_fakeOrder[3];
bool FakeCrewOrder(int command, sh3iptr p1, sh3iptr, sh3iptr, bool head)
{
    s_fakeOrder[0] = command;
    s_fakeOrder[1] = (int)p1;
    s_fakeOrder[2] = head ? 1 : 0;
    return head || command != 13;
}
static sh3u32 s_fakeTex[4];                // (step 8 WP7: a 2 x 2 texture, three weather types of two sets)
int FakeWriteTexture(const char *name, const sh3u32 *argb, int w, int h)
{
    if (strcmp(name, "tex/Sky_atl1.tga"))
        return SH3MOD_E_NOTFOUND;
    if (w != 2 || h != 2)
        return SH3MOD_E_INVALID;
    memcpy(s_fakeTex, argb, sizeof(s_fakeTex));
    return SH3MOD_OK;
}
// (requiresOff) the game's switches as CommunityPatches::ForceOff sees them: two on (one set in the test ini, one
// by its default), one off, one a number, one of [General]; anything else is not in the table
static bool s_fakeFoggy = true, s_fakeDefaultOn = true;
int FakeForceSwitchOff(const char *section, const char *key)
{
    if (!_stricmp(section, "Stiebler") && !_stricmp(key, "FoggyStorms")) {
        bool was = s_fakeFoggy;
        s_fakeFoggy = false;
        return was ? 1 : 0;
    }
    if (!_stricmp(section, "Stiebler") && !_stricmp(key, "DefaultOn")) {
        bool was = s_fakeDefaultOn;
        s_fakeDefaultOn = false;
        return was ? 1 : 0;
    }
    if (!_stricmp(section, "HSie") && !_stricmp(key, "AlreadyOff"))
        return 0;
    if (!_stricmp(section, "Stiebler") && !_stricmp(key, "MinWind"))
        return -2;
    if (!_stricmp(section, "General"))
        return -3;
    if (!_stricmp(section, "HSie") && !_stricmp(key, "NightVisionInExe"))
        return -4;
    return -1;
}
static SH3EnvColorSet s_fakeEnv[3][2];
int FakeEnvColorTable(int w, SH3EnvColorSet *sets, int max, int *count, bool write)
{
    if (w > 2)
        return SH3MOD_E_NOTFOUND;
    *count = 2;
    if (write) {
        if (max != 2)
            return SH3MOD_E_INVALID;
        memcpy(s_fakeEnv[w], sets, sizeof(s_fakeEnv[w]));
    } else if (max > 0)
        memcpy(sets, s_fakeEnv[w], (max < 2 ? max : 2) * sizeof(SH3EnvColorSet));
    return SH3MOD_OK;
}
bool FakeEventView(SH3EventView *v, float rotation[9], float position[3])   // (a ship sinking, in the corner)
{
    v->active = 1;
    v->event = SH3CE_SHIP_SINK;
    strcpy(v->name, "Ship Sink");
    v->timeLeft = 6.0f;
    v->shown = 1;
    for (int i = 0; i < 9; i++)
        rotation[i] = i % 4 ? 0.0f : 1.0f;
    position[0] = 1.0f;
    position[1] = 0.5f;
    position[2] = -2.0f;
    return true;
}
int FakeRadioReport(SH3Unit unit)
{
    if (unit == 0x10002u)
        return SH3MOD_E_REFUSED;
    s_radioReported = unit;
    return SH3MOD_OK;
}
int FakeCrewMove(int i, int c)
{
    if (c == SH3CC_DAMAGE_CONTROL)
        return SH3MOD_E_REFUSED;
    s_crewMoved = i * 100 + c;
    return SH3MOD_OK;
}
static void SH3MOD_CALL OnCampaignAction(void *, const void *p)
{
    const SH3EvCampaignAction *e = (const SH3EvCampaignAction *)p;
    s_campActions++;
    s_campActionOk += e->result == SH3MOD_OK && e->size == sizeof(*e);
    s_campActionState += e->result == SH3MOD_E_STATE;
}
int FakeSink(SH3Unit u)
{
    if (u == kUnits[1])
        return SH3MOD_E_UNSUPPORTED;
    if (u != kUnits[2])
        return SH3MOD_E_NOTFOUND;
    return s_sinks++ ? SH3MOD_DEFAULT : SH3MOD_OK;
}
int FakeAirStrike(SH3Unit base, int squadron, int planes, SH3Unit target, sh3u32 seed, bool create, float *distance)
{
    (void)planes;
    bool known = false;
    for (int i = 0; i < 3; i++)
        known = known || base == kUnits[i];
    if (!known || (target != kUnits[0] && target != kUnits[2]))
        return SH3MOD_E_NOTFOUND;
    if (base != kUnits[1])
        return SH3MOD_E_UNSUPPORTED;
    if (squadron > 1)
        return SH3MOD_E_INVALID;
    *distance = 5000.0f;
    if (create) {
        s_airMade++;
        s_airSeed = seed;
    }
    return SH3MOD_OK;
}
int FakeAIContact(SH3Unit u, int i, SH3AIContact *o)
{
    if (u == kUnits[2])
        return SH3MOD_E_UNSUPPORTED;
    if (u != kUnits[1] || i > 0)
        return SH3MOD_E_NOTFOUND;
    o->target = kUnits[0];
    o->flags = SH3AIC_HYDROPHONE | SH3AIC_NEW;
    o->level = 2;
    o->rate[SH3AIS_HYDROPHONE] = 0.75f;
    o->x = -597000.0;
    o->z = 6001000.0;
    o->y = -40.0f;
    o->range = 1800.0f;
    return SH3MOD_OK;
}
// step 5B B4: a sea 1.5 m high everywhere (2 m bilinear), with a period of 300 m (330 m while drawing: zoomed)
int FakeSeaHeight(double x, double z, bool bilinear, bool drawing, float *h)
{
    (void)x; (void)z; (void)drawing;
    *h = bilinear ? 2.0f : 1.5f;
    return SH3MOD_OK;
}
// step 5B B3: the optics, from these (the test moves them between frames)
int s_fakeCamera = SH3CAM_PERISCOPE;
float s_fakeMast = 0.0f, s_fakeHead = -3.0f;
int FakeCameraType() { return s_fakeCamera; }
int FakeOptics(SH3Optics *o)
{
    o->camera = s_fakeCamera;
    o->zoom = s_fakeCamera == SH3CAM_PERISCOPE ? 6.0f : 1.0f;
    o->eyeAboveWater = s_fakeHead + 0.5f;
    o->mastRaised[0] = s_fakeMast;
    o->mastHead[0] = s_fakeHead;
    o->mastRaised[1] = 0.0f;
    o->mastHead[1] = -5.0f;
    o->mastRaised[2] = -1.0f;               // no snorkel
    return SH3MOD_OK;
}
// 5C C1: the sky layer's frame: a 1280 x 720 viewport, the dome 9 km away; camera s_skyRefl is the reflection's,
// dome s_noDome has no geometry
static int s_skyRefl, s_noDome;
bool FakeSkyBegin(void *camera, void *dome, const void *transform, sh3mod::SkyLayerInfo *out)
{
    (void)transform;
    if (dome == &s_noDome)
        return false;
    out->width = 1280;
    out->height = 720;
    out->reflection = camera == &s_skyRefl;
    out->radius = 9000.0f;
    return true;
}
void FakeSkyEnd() { sh3mod::HostLog("fake sky end"); }
int FakeSeaPatch(SH3SeaPatch *o, bool drawing)
{
    o->originX = -600000.0;
    o->originZ = 6000000.0;
    o->periodX = o->periodZ = drawing ? 330.0f : 300.0f;
    for (int i = 0; i < SH3_SEA_GRID * SH3_SEA_GRID; i++)
        o->heights[i] = (float)(i % 7) * 0.25f;
    return SH3MOD_OK;
}
int FakeAIState(SH3Unit u, SH3AIState *o)
{
    if (u == kUnits[2])
        return SH3MOD_E_UNSUPPORTED;
    if (u != kUnits[1])
        return SH3MOD_E_NOTFOUND;
    o->kind = SH3AIK_ESCORT;
    o->skill = 0.6f;
    o->contacts = 1;
    o->target = kUnits[0];
    o->order = SH3AIO_SEARCH;
    o->orders = 2;
    o->groupKind = 3;
    o->groupLeader = 1;
    o->groupTime = 1200.0f;
    o->depthCharges = 30;
    return SH3MOD_OK;
}
int s_keys[256];                            // the test's keyboard: bit 0 down now, bit 1 down the frame before
bool s_keyboardFree = true;
int FakeKey(int vk) { return vk > 0 && vk < 256 ? s_keys[vk] : 0; }
bool FakeKeyboardFree() { return s_keyboardFree; }
int FakeSound(const char *path, float v)
{
    const char *name = strrchr(path, '\\');
    sh3mod::HostLog("fake sound %s %.2f", name ? name + 1 : path, v);
    return SH3MOD_OK;
}
int s_volume[6] = { 0, 100, 80, 70, 60, 90 };
int FakeGetVolume(int o) { return o >= 1 && o <= 5 ? s_volume[o] : -1; }
void FakeSetVolume(int o, int v) { s_volume[o] = v; sh3mod::HostLog("fake volume %d %d", o, v); }
int FakeLocked(SH3Contact *o) { o->unit = kUnits[1]; o->kind = SH3CK_GROUP_MEMBER; o->speed = 9.0f; return SH3MOD_OK; }
void FakeMessage(const char *text) { sh3mod::HostLog("fake message %s", text); }
void FakeStartupMessage(const char *text)
{
    // one log line per line of the box (the host's log lines stop at 700 characters): the first as "fake startup
    // message", the others (not the empty ones) as "fake startup line"
    std::string t = text;
    bool first = true;
    for (size_t s = 0; s <= t.size();) {
        size_t e = t.find('\n', s);
        if (e == std::string::npos)
            e = t.size();
        std::string line = t.substr(s, e - s);
        if (first)
            sh3mod::HostLog("fake startup message %s", line.c_str());
        else if (!line.empty())
            sh3mod::HostLog("fake startup line %s", line.c_str());
        first = false;
        s = e + 1;
    }
}
// the game's tunables (WP6): index 0..3, as SH3MOD_TUNABLE reads them
const sh3mod::TunableDef kTunables[] = {
    { "Test.Radius", sh3mod::kTunableFloat, 34000.0, 1000.0, 100000.0, false, "a spawn radius" },
    { "Test.Count", sh3mod::kTunableInt, 5.0, 0.0, 10.0, false, "a count" },
    { "Test.Volume", sh3mod::kTunableFloat, 1.0, 0.0, 2.0, true, "a presentation level" },
    { "Test.Player", sh3mod::kTunableFloat, 10.0, 0.0, 100.0, false, "set in [ModTunables]" },
};
const sh3mod::TunableDef *FakeTunables(int *count)
{
    *count = (int)(sizeof(kTunables) / sizeof(kTunables[0]));
    return kTunables;
}

bool Exists(const char *folder, const char *file)
{
    char p[MAX_PATH];
    sprintf(p, "%s\\%s", folder, file);
    return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}

const sh3mod::GameAdapter s_fake = { FakeTime, FakePlayer, FakeFirst, FakeNext, FakeUnit, FakeContact, FakeCamera,
                                     FakeGrid, FakeUser, FakeProfile,
                                     FakePost, FakeCommandId, FakeCap, FakeRadio, FakeCrew, FakeFonts, FakeString,
                                     FakeRect, FakeLine, FakeLoadImage, FakeImage, FakeKey, FakeKeyboardFree, FakeSound,
                                     FakeGetVolume, FakeSetVolume, FakeLocked, FakeMessage,
                                     FakeStartupMessage, FakeTunables, FakeEnvironment, FakeDraw3D,
                                     FakeControlCheck, FakeSetLeader, FakeDetails, FakeMember, FakeUiControl,
                                     FakeSpawnProp, FakeMoveProp, FakeRemoveProp, FakeRandomState, FakeCareer,
                                     FakeAIContact, FakeAIState, FakeSeaHeight, FakeSeaPatch,
                                     FakeCameraType, FakeOptics, FakeSkyBegin, FakeSkyEnd,
                                     FakeCopyScene, FakeShaderCreate, FakeShaderCheck, FakeShaderDestroy,
                                     FakeQueryCreate, FakeQueryDestroy, FakeQueryResult, FakeSkyQuery, FakeSensor,
                                     FakeContactUnitOf, FakeContactFlags, FakeAirStrike, FakeZone, FakeSetZone,
                                     FakeSink, FakeSpawnGroup, FakeRemoveGroup, FakeSetRoute, FakeRandomGroup,
                                     FakeCrewMember, FakeCrewCompartment, FakeCrewItem, FakeCrewState,
                                     FakeCrewHealth, FakeCrewOxygen, FakeCrewMove, FakeCareerArea,
                                     FakeCareerPatrol, FakeSunkShip, FakeDestroyedUnit, FakeCareerRenown,
                                     FakeCaptainMedal, FakePatrolGrid, FakeFlotilla, FakeRadioCanReceive,
                                     FakeRadioState, FakeRadioLog, FakeRadioReport, FakeTcState,
                                     FakeTcFrameState, FakeSituation, FakeSceneOrigin, FakeEventView,
                                     FakeBoatState, FakeMenuString, FakeCrewOrder, FakeWriteTexture,
                                     FakeEnvColorTable, FakeForceSwitchOff };
}
const sh3mod::GameAdapter &sh3mod::Game() { return s_fake; }

// step 5A: a loaded mod's record; its GetRandom, as the mod would call it
static sh3mod::ModRecord *ModById(const char *mod)
{
    for (int i = 0; i < sh3mod::g_modCount; i++)
        if (!strcmp(sh3mod::g_mods[i].id, mod))
            return &sh3mod::g_mods[i];
    return 0;
}
static sh3u32 Rand(const char *mod, sh3u32 stream)
{
    sh3mod::ModRecord *m = ModById(mod);
    if (!m)
        return 0;
    sh3mod::CurrentScope scope(m);
    return sh3mod::g_api.GetRandom(stream);
}
static int s_ammo[2];                       // step 5A: two rounds (only their addresses count)
// step 5A A4: a mod's career data calls, as the mod would make them
static int CareerPut(const char *mod, const char *key, const char *text)
{
    sh3mod::ModRecord *m = ModById(mod);
    if (!m)
        return -100;
    sh3mod::CurrentScope scope(m);
    return sh3mod::g_api.PutCareerData(key, text, text ? (sh3u32)strlen(text) : 0);
}
static int CareerGet(const char *mod, const char *key, std::string *text)
{
    text->clear();
    sh3mod::ModRecord *m = ModById(mod);
    if (!m)
        return -100;
    sh3mod::CurrentScope scope(m);
    char buf[64];
    sh3u32 n = 0;
    int rc = sh3mod::g_api.GetCareerData(key, buf, sizeof(buf), &n);
    if (rc == SH3MOD_OK)
        text->assign(buf, n);
    return rc;
}
static bool CareerFile() { return Exists(s_careerFolder, "Careers.sh3mods"); }
static sh3u32 s_rand[3];

static int s_evaluated = 0;
static int Touch(int v) { s_evaluated++; return v; }    // counts the evaluation of a hook macro's arguments

static int s_failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); s_failures++; } } while (0)

typedef int (SH3MOD_CALL *TestFn)(void);

static TestFn Find(const char *dll, const char *fn)
{
    HMODULE h = GetModuleHandleA(dll);
    return h ? (TestFn)GetProcAddress(h, fn) : 0;
}

// ---- step 2 WP1: filterhook.dll (hooks with SH3MOD_DLL, through the export SH3Mod_GetHost) and filterhook_off.dll
// (the same source without the API: every hook is the plain value)
typedef int (*HookFilteringFn)(int);
typedef float (*HookF32Fn)(int, float);
typedef double (*HookF64Fn)(int, double);
typedef int (*HookI32Fn)(int, int);
typedef void (*HookValueFn)(int, void *, unsigned);
typedef int (*HookRaiseFn)();
typedef int (*HookOwnedFn)(int);
typedef int (*HookOverrideFn)(int, int, const void *, void *);
typedef int (*HookEnvInitFn)(int);
typedef int (*HookUnitControlFn)(sh3u32, float *, double *);     // step 7 (looked up apart: optional in LoadHookDll)
typedef void (*HookUnitDoneFn)(sh3u32, sh3u32);
typedef int (*HookShellImpactFn)(sh3u32, sh3u32);
typedef int (*HookOverrideAtFn)(int, const SH3ModOverrideMatch *);   // step 5A
typedef sh3u32 (*HookRoundFn)(const void *, int, sh3u32);
typedef void (*HookRoundGoneFn)(const void *);
struct HookDll7 {
    HookUnitControlFn control;
    HookUnitDoneFn done;
    HookShellImpactFn impact;
    HookOverrideAtFn overrideAt;
    HookRoundFn round;
    HookRoundGoneFn roundGone;
};
static HookDll7 s_hook7, s_hook7Off;
struct HookDll {
    HookFilteringFn filtering;
    HookF32Fn f32;
    HookF64Fn f64;
    HookI32Fn i32;
    HookValueFn value;
    HookRaiseFn raise;
    HookOwnedFn owned;                      // step 3: the override roles
    HookOverrideFn override_;
    HookEnvInitFn envInit;
};
static HookDll s_hook, s_hookOff;

static bool LoadHookDll(const char *dir, const char *name, HookDll &d)
{
    char path[MAX_PATH];
    _snprintf(path, sizeof(path) - 1, "%s\\%s", dir, name);
    path[sizeof(path) - 1] = 0;
    HMODULE h = LoadLibraryA(path);
    if (!h)
        return false;
    d.filtering = (HookFilteringFn)GetProcAddress(h, "Hook_Filtering");
    d.f32 = (HookF32Fn)GetProcAddress(h, "Hook_F32");
    d.f64 = (HookF64Fn)GetProcAddress(h, "Hook_F64");
    d.i32 = (HookI32Fn)GetProcAddress(h, "Hook_I32");
    d.value = (HookValueFn)GetProcAddress(h, "Hook_Value");
    d.raise = (HookRaiseFn)GetProcAddress(h, "Hook_RaiseFrame");
    d.owned = (HookOwnedFn)GetProcAddress(h, "Hook_Owned");
    d.override_ = (HookOverrideFn)GetProcAddress(h, "Hook_Override");
    d.envInit = (HookEnvInitFn)GetProcAddress(h, "Hook_RaiseEnvInit");
    return d.filtering && d.f32 && d.f64 && d.i32 && d.value && d.raise && d.owned && d.override_ && d.envInit;
}

static void LoadHookDlls(const char *dir)
{
    CHECK(LoadHookDll(dir, "filterhook.dll", s_hook), "filterhook.dll did not load");
    CHECK(LoadHookDll(dir, "filterhook_off.dll", s_hookOff), "filterhook_off.dll did not load");
    const char *names[2] = { "filterhook.dll", "filterhook_off.dll" };
    HookDll7 *d7[2] = { &s_hook7, &s_hook7Off };
    for (int i = 0; i < 2; i++) {
        HMODULE h = GetModuleHandleA(names[i]);
        d7[i]->control = (HookUnitControlFn)GetProcAddress(h, "Hook_UnitControl");
        d7[i]->done = (HookUnitDoneFn)GetProcAddress(h, "Hook_UnitDone");
        d7[i]->impact = (HookShellImpactFn)GetProcAddress(h, "Hook_RaiseShellImpact");
        d7[i]->overrideAt = (HookOverrideAtFn)GetProcAddress(h, "Hook_OverrideAt");
        d7[i]->round = (HookRoundFn)GetProcAddress(h, "Hook_Round");
        d7[i]->roundGone = (HookRoundGoneFn)GetProcAddress(h, "Hook_RoundGone");
        CHECK(d7[i]->control && d7[i]->done && d7[i]->impact && d7[i]->overrideAt && d7[i]->round && d7[i]->roundGone, "%s: the step 7 / 5A hooks are missing",
              names[i]);
    }
}

// step 7: the unit controls as the simulation reads them (filterhook.dll's route); filterhook_off never has any
static int UnitFlags(SH3Unit u, float *throttle = 0, double *orderX = 0)
{
    float t = 0.0f;
    double x = 0.0;
    int f = s_hook7.control(u, &t, &x);
    float t2 = 0.0f;
    double x2 = 0.0;
    CHECK(s_hook7Off.control(u, &t2, &x2) == -1, "filterhook_off: a unit control");
    if (throttle)
        *throttle = t;
    if (orderX)
        *orderX = x;
    return f;
}

// Bit patterns a pass-through must keep: zeros, a denormal, ordinary values, the largest float, infinities, a quiet
// NaN.  (Not a signalling NaN: on x86 a float is returned in the x87 register, and loading one there quiets it, at
// this test's own call boundary, the plain filterhook_off.dll as well.)
static const unsigned kF32Bits[] = { 0x00000000u, 0x80000000u, 0x00000001u, 0x3f800000u, 0xbf4ccccdu, 0x3dcccccdu,
                                     0x461c4000u, 0x7f7fffffu, 0x7f800000u, 0xff800000u, 0x7fc00000u };
static float F32(unsigned bits) { float f; memcpy(&f, &bits, 4); return f; }
static unsigned Bits(float f) { unsigned b; memcpy(&b, &f, 4); return b; }

static void CheckPlainOne(const HookDll &d, const char *which, const char *when)
{
    for (int id = 1; id < SH3F_COUNT_; id++) {
        CHECK(!d.filtering(id), "%s %s: filter %d asked", which, when, id);
        for (size_t i = 0; i < sizeof(kF32Bits) / sizeof(kF32Bits[0]); i++)
            CHECK(Bits(d.f32(id, F32(kF32Bits[i]))) == kF32Bits[i], "%s %s: filter %d changed %08x", which, when, id,
                  kF32Bits[i]);
        CHECK(d.f64(id, 1234.5678) == 1234.5678 && d.i32(id, -77) == -77, "%s %s: filter %d changed a number", which,
              when, id);
    }
    char text[16] = "abc";
    d.value(SH3F_REPORT_TEXT, text, sizeof(text));
    CHECK(!strcmp(text, "abc"), "%s %s: the report text changed", which, when);
    CHECK(d.raise() == 0, "%s %s: a frame listener", which, when);
    SH3WeatherCtx ctx;
    SH3WeatherState s;
    memset(&ctx, 0, sizeof(ctx));
    memset(&s, 0, sizeof(s));
    ctx.size = sizeof(ctx);
    s.size = sizeof(s);
    for (int role = 1; role <= SH3OV_CAMERA_DIRECTOR; role++)
        CHECK(!d.owned(role), "%s %s: role %d owned", which, when, role);
    CHECK(d.override_(SH3OV_WEATHER, SH3MOD_WEATHER_INIT, &ctx, &s) == SH3MOD_DEFAULT && !s.mask,
          "%s %s: the weather provider answered", which, when);
    CHECK(d.envInit(0) == 0, "%s %s: an ENV_INIT listener", which, when);
}

// Step 3: zeta's weather provider through the DLL route, as EnvSim asks it (SEnvMgr::Animate)
// step 5B B3: what the optics events and the lens filter saw
int s_views = 0, s_viewFrom = 0, s_viewTo = 0, s_viewScene = 0;
int s_mastEvents[5];
void SH3MOD_CALL OnViewChanged(void *, const void *p)
{
    const SH3EvViewChanged *e = (const SH3EvViewChanged *)p;
    s_views++;
    s_viewFrom = e->previousCamera;
    s_viewTo = e->camera;
    s_viewScene = e->scene;
}
void SH3MOD_CALL OnMastMoved(void *, const void *p)
{
    const SH3EvMastMoved *e = (const SH3EvMastMoved *)p;
    if (e->mast == SH3MAST_ATTACK_PERISCOPE && e->change > 0 && e->change < 5)
        s_mastEvents[e->change]++;
}
int SH3MOD_CALL SunFilter(void *, const SH3FilterArgs *a)     // step 5B B5: no sun in the periscope, a third of the glare
{
    const SH3CtxSunVisibility *c = (const SH3CtxSunVisibility *)a->context;
    SH3SunVisibility *v = (SH3SunVisibility *)a->value;
    if (c->camera != SH3CAM_PERISCOPE || c->zoom != 6.0f)
        return SH3MOD_DEFAULT;
    v->disc = 0;
    v->halo = 0.25f;
    return SH3MOD_OK;
}
int SH3MOD_CALL LensFilter(void *, const SH3FilterArgs *a)
{
    const SH3CtxLensEffect *c = (const SH3CtxLensEffect *)a->context;
    SH3LensEffect *v = (SH3LensEffect *)a->value;
    if (c->camera != SH3CAM_PERISCOPE)
        return SH3MOD_DEFAULT;
    v->effect = SH3LE_BLUR;                 // the periscope: blur at half, whatever the game had
    v->amount = 0.5f;
    return SH3MOD_OK;
}

static void CheckWeatherHooks()
{
    CHECK(s_hook.owned(SH3OV_WEATHER) && s_hook.owned(SH3OV_UNIT_AI) && !s_hook.owned(SH3OV_SENSOR),
          "filterhook: owned roles");
    SH3WeatherCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.size = sizeof(ctx);
    ctx.game.fog = 1;
    ctx.game.windSpeed = 5.0f;
    ctx.game.windHeading = 90.0f;
    ctx.date = 19390903;
    SH3WeatherState s;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    s.weather = ctx.game;
    s.mask = SH3WS_WAVES;                   // (the host clears the mask before the callback)
    int r = s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_INIT, &ctx, &s);
    CHECK(r == SH3MOD_OK && s.mask == (SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_REPORT) && s.weather.clouds == 2
              && s.weather.precipitation == 1 && s.weather.fog == 1 && s.weather.windSpeed == 5.0f,
          "weather Init: %d mask %x clouds %d rain %d fog %d", r, s.mask, s.weather.clouds, s.weather.precipitation,
          s.weather.fog);
    float air = 0, water = 0, pressure = 0;
    CHECK(sh3mod::WeatherReport(&air, &water, &pressure) && air == 12.5f && water == 9.0f && pressure == 995.0f,
          "weather report %g %g %g", air, water, pressure);
    ctx.gameDt = 0.5f;
    ctx.gameStep = 1;
    s.mask = 0;
    r = s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_UPDATE, &ctx, &s);
    CHECK(r == SH3MOD_OK && s.mask == SH3WS_WIND && s.weather.windSpeed == 12.0f && s.weather.windHeading == 270.0f
              && s.weather.clouds == 2, "weather Update 1: %d mask %x wind %g %g", r, s.mask, s.weather.windSpeed,
          s.weather.windHeading);
    SH3WeatherState p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    r = s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_PENDING, 0, &p);
    CHECK(r == SH3MOD_OK && p.mask == SH3WS_FOG && p.weather.fog == 2, "SetWeather's state: %d mask %x fog %d", r,
          p.mask, p.weather.fog);
    CHECK(s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_PENDING, 0, &p) == SH3MOD_DEFAULT, "SetWeather's state twice");
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5B: fog in rain and the rain's intensity through SetWeather;
        sh3mod::CurrentScope scope(z);              // a 0.2 struct; the flags go with their fields
        SH3WeatherState a;
        memset(&a, 0, sizeof(a));
        a.size = sizeof(a);
        a.mask = SH3WS_PRECIPITATION | SH3WS_PRECIP_INTENSITY | SH3WS_FOG | SH3WS_FOG_IN_RAIN;
        a.weather.precipitation = 1;
        a.precipIntensity = 0.3f;
        a.weather.fog = 0;
        SH3WeatherState b = a;                      // as a mod built for 0.4 passes it: its intensity is not there
        b.size = (sh3u32)offsetof(SH3WeatherState, precipIntensity);
        b.mask = SH3WS_FOG | SH3WS_PRECIP_INTENSITY;
        b.weather.fog = 2;
        b.precipIntensity = 0.9f;
        CHECK(sh3mod::g_api.SetWeather(&a) == SH3MOD_OK && sh3mod::g_api.SetWeather(&b) == SH3MOD_OK, "SetWeather 0.5 / 0.2");
        memset(&p, 0, sizeof(p));
        p.size = sizeof(p);
        r = s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_PENDING, 0, &p);
        CHECK(r == SH3MOD_OK && p.mask == (SH3WS_PRECIPITATION | SH3WS_PRECIP_INTENSITY | SH3WS_FOG) && p.weather.fog == 2
                  && p.precipIntensity == 0.3f && p.weather.precipitation == 1,
              "SetWeather merged: %d mask %x fog %d intensity %g", r, p.mask, p.weather.fog, p.precipIntensity);
        b.size = sizeof(b);                         // a level without an intensity ends it; a fog with the flag sets it
        b.mask = SH3WS_PRECIPITATION;
        a.mask = SH3WS_FOG | SH3WS_FOG_IN_RAIN;
        CHECK(sh3mod::g_api.SetWeather(&a) == SH3MOD_OK && sh3mod::g_api.SetWeather(&b) == SH3MOD_OK, "SetWeather again");
        memset(&p, 0, sizeof(p));
        p.size = sizeof(p);
        r = s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_PENDING, 0, &p);
        CHECK(r == SH3MOD_OK && p.mask == (SH3WS_FOG | SH3WS_FOG_IN_RAIN | SH3WS_PRECIPITATION) && p.weather.fog == 0,
              "SetWeather merged again: %d mask %x fog %d", r, p.mask, p.weather.fog);
    }
    SH3WeatherState before = s;
    r = s_hook.override_(SH3OV_WEATHER, SH3MOD_WEATHER_UPDATE, &ctx, &s);
    CHECK(r == SH3MOD_DEFAULT && !memcmp(&before, &s, sizeof(s)), "weather Update 2 (DEFAULT) changed the state");
    CHECK(s_hook.envInit(0) == 1, "filterhook: no ENV_INIT listener");
    {   // SH3EV_DEVICE_LOST through the DLL route (Kernel's PresentFrame)
        typedef void (*HookLostFn)(void);
        HookLostFn lost = (HookLostFn)GetProcAddress(GetModuleHandleA("filterhook.dll"), "Hook_DeviceLost");
        CHECK(lost != 0, "filterhook: no Hook_DeviceLost");
        if (lost)
            lost();
    }
    CHECK(!s_hookOff.owned(SH3OV_WEATHER) && s_hookOff.override_(SH3OV_WEATHER, SH3MOD_WEATHER_UPDATE, &ctx, &s)
              == SH3MOD_DEFAULT && s_hookOff.envInit(0) == 0, "filterhook_off: a role hook reached the host");
}

static void CheckDllHooksPlain(const char *when)
{
    CheckPlainOne(s_hook, "filterhook", when);
    CheckPlainOne(s_hookOff, "filterhook_off", when);
}

// With the mods in a mission: the DLL route gives what the host gives the exe's own hooks; the pass-throughs keep
// every bit; filterhook_off still gives the plain value.
static void CheckDllHooks(float light, float dive, const char *report)
{
    CHECK(s_hook.filtering(SH3F_AMBIENT_LIGHT) && !s_hook.filtering(SH3F_SENSOR_RANGE), "filterhook: filter test");
    CHECK(s_hook.f32(SH3F_AMBIENT_LIGHT, 0.8f) == light && s_hook.f32(SH3F_CRASH_DIVE_DEPTH, 120.0f) == dive,
          "filterhook: light %g dive %g", s_hook.f32(SH3F_AMBIENT_LIGHT, 0.8f), s_hook.f32(SH3F_CRASH_DIVE_DEPTH, 120.0f));
    char text[64] = "Report";
    s_hook.value(SH3F_REPORT_TEXT, text, sizeof(text));
    CHECK(!strcmp(text, report), "filterhook: report '%s'", text);
    SH3PrecipRender rain = { 1, 0x11111111u, 0x22222222u, 1.0f };     // step 3: good's look of the rain
    s_hook.value(SH3F_PRECIP_RENDER, &rain, sizeof(rain));
    CHECK(rain.draw == 1 && rain.headColor == 0x0000ffffu && rain.tailColor == 0x22222222u && rain.lengthFactor == 2.0f,
          "filterhook: rain %d %08x %08x %g", rain.draw, rain.headColor, rain.tailColor, rain.lengthFactor);
    CHECK(s_hook.filtering(SH3F_CREW_FOG_DISTANCE_SEA) && s_hook.filtering(SH3F_CREW_FOG_DISTANCE_OBJECT),
          "filterhook: the pass-through filters are not asked");
    for (size_t i = 0; i < sizeof(kF32Bits) / sizeof(kF32Bits[0]); i++) {
        CHECK(Bits(s_hook.f32(SH3F_CREW_FOG_DISTANCE_SEA, F32(kF32Bits[i]))) == kF32Bits[i],
              "pass-through factor 1 changed %08x", kF32Bits[i]);
        CHECK(Bits(s_hook.f32(SH3F_CREW_FOG_DISTANCE_OBJECT, F32(kF32Bits[i]))) == kF32Bits[i],
              "pass-through SH3MOD_DEFAULT changed %08x", kF32Bits[i]);
    }
    CHECK(s_hook.raise() == 1, "filterhook: no frame listener");    // good and zeta count it (Test_Frames)
    CheckPlainOne(s_hookOff, "filterhook_off", "in a mission");
}

// ---- WP7: the two sample mods through a session: start, frames, the HUD layer, keys, a command, steps, a save and its
// load, shutdown.  run_tests.py checks their log lines (and that no API error was logged).
static void Press(int a, int b, int c)             // keys down for one frame, then up
{
    s_keys[a] = s_keys[b] = s_keys[c] = 1;
    SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
    s_keys[a] = s_keys[b] = s_keys[c] = 2;
    SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
    memset(s_keys, 0, sizeof(s_keys));
}

// step 5D D1: a sensor model for the host's sensor role checks: passed checks flip the game's answer and double its
// rate (a rate that is not a number once: the game's rate stays); rejected ones detect at rate 0.5
static int s_sensorChecks, s_sensorReleased, s_sensorNaN;
static int SH3MOD_CALL TestSensorCheck(void *user, const SH3SensorCheck *c, SH3SensorResult *r)
{
    (void)user;
    s_sensorChecks++;
    if (c->gate == SH3SG_REJECTED) {
        r->detected = 1;
        r->rate = 0.5f;
        return SH3MOD_OK;
    }
    r->detected = !c->gameDetected;
    r->rate = s_sensorNaN ? std::numeric_limits<float>::quiet_NaN() : c->gameRate * 2.0f;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestSensorRelease(void *user) { (void)user; s_sensorReleased++; }
// 5D D2 part 2: a guidance provider: Launch sets 7 m, Steer turns 10 degrees right (the speed not a number), Fuse
// turns the game's answer round; DEFAULT for a round without an owner
static int s_guideCalls, s_guideReleased;
static int SH3MOD_CALL TestLaunch(void *, const SH3GuidanceState *s, SH3GuidanceOrder *o)
{
    s_guideCalls++;
    if (s->owner == SH3_NO_UNIT)
        return SH3MOD_DEFAULT;
    o->depth = 7.0f;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestSteer(void *, const SH3GuidanceState *s, SH3GuidanceOrder *o)
{
    s_guideCalls++;
    volatile float zero = 0.0f;
    o->course = s->heading + 10.0f;
    o->speed = zero / zero;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestFuse(void *, const SH3GuidanceFuse *f, sh3i32 *detonate)
{
    s_guideCalls++;
    *detonate = f->cause == SH3FC_MAGNETIC ? 5 : !*detonate;      // (5: any non-zero is 1)
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestGuideRelease(void *) { s_guideReleased++; }
// 5D D3: an air strike provider: Session runs every step, Pair makes a strike of 3 from the first squadron in range
static int s_airCalls, s_airReleased;
static int SH3MOD_CALL TestAirSession(void *, const SH3AirSession *s, sh3i32 *run)
{
    s_airCalls++;
    *run = s->fog <= 3;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestAirPair(void *, const SH3AirPair *p, SH3AirDecision *d)
{
    s_airCalls++;
    if (p->gameStrike)
        return SH3MOD_DEFAULT;
    d->strike = 7;                                  // (any non-zero is 1)
    d->squadron = -1;
    d->planes = 3;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestAirRelease(void *) { s_airReleased++; }
// 5E E1: a unit AI provider: Think counted; Decide (TARGET, RETIRE and ESCORT_TASK asked): no target, retire at once
// (7: any non-zero is 1), the search task for kUnits[0]'s contact, task 9 (not one: the game's) for another
static int s_thinks, s_decides, s_aiReleased;
static void SH3MOD_CALL TestThink(void *, const SH3AIThink *t) { s_thinks += t->contacts; }
static int SH3MOD_CALL TestDecide(void *, const SH3AIDecide *d, SH3AIChoice *c)
{
    s_decides++;
    if (d->decision == SH3AD_TARGET)
        c->target = SH3_NO_UNIT;
    else if (d->decision == SH3AD_ESCORT_TASK)
        c->choice = d->gameTarget == kUnits[0] ? SH3AT_SEARCH : 9;
    else
        c->choice = 7;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestAIRelease(void *) { s_aiReleased++; }
// 5E E3: a damage provider: a hit takes half the hull's hit points and doubles the zones' (a collision: -1, refused);
// no ship sinks on its hull (7: any non-zero is 1 only for kind 1); a zone floods by 0.25 more (2.0: capped at 1)
static int s_dmgCalls, s_dmgReleased;
static int SH3MOD_CALL TestDmgHit(void *, const SH3DamageHit *h, SH3DamageOutcome *o)
{
    s_dmgCalls++;
    o->hullHitPoints = h->kind == SH3DK_HIT ? h->amount * 0.5f : -1.0f;
    o->zoneFactor = 2.0f;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestDmgSink(void *, const SH3DamageSink *s, sh3i32 *sinks)
{
    s_dmgCalls++;
    *sinks = s->kind == SH3DK_HIT ? 7 : 0;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestDmgFlood(void *, const SH3ZoneFlood *z, float *flood)
{
    s_dmgCalls++;
    *flood = z->zone == 3 ? 2.0f : *flood + 0.25f;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestDmgRelease(void *) { s_dmgReleased++; }
// 5F F1: the campaign role (zeta): a career's window 30 / 60 days, a missing layer for a career save (refused), the
// game's for the rest; spawns by a roll under 50; releases kept
static int s_campInits, s_campSteps, s_campReleased;
static int SH3MOD_CALL TestCampLoad(void *, const SH3CampaignLoad *c, SH3CampaignLayers *l)
{
    if (c->mode == SH3GM_CAREER) {
        l->daysBefore = 30;
        l->daysAfter = 60;
        return SH3MOD_OK;
    }
    if (c->mode == SH3GM_CAREER_SAVE) {
        strcpy(l->layer, "data\\Campaigns\\NotThere.mis");
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static void SH3MOD_CALL TestCampInit(void *, const SH3CampaignInit *c) { s_campInits += c->units; }
static void SH3MOD_CALL TestCampEvolve(void *, const SH3CampaignStep *c) { s_campSteps += c->dateChanged ? 10 : 1; }
static int SH3MOD_CALL TestCampSpawn(void *, const SH3CampaignSpawn *c, sh3i32 *spawns)
{
    *spawns = c->roll < 50 && !strcmp(c->group, "Convoy");
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestCampMaterialize(void *, const SH3CampaignMaterialize *c, sh3i32 *now)
{
    if (c->what != SH3CM_RELEASE)
        return SH3MOD_DEFAULT;
    *now = 0;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestCampRelease(void *) { s_campReleased++; }
// step 5G G1: the crew role: diesel crews at full level and 0.9, an electric level out of range (refused); one more hit
// on the first member, none on the last, 9 hits in the flak (refused); items repaired at twice the strength, a pump
// strength out of range (refused); healing at 0.5
static int s_crewTicks, s_crewReleased;
static void SH3MOD_CALL TestCrewTick(void *, const SH3CrewTick *t) { s_crewTicks += t->size == sizeof(*t) ? 1 : 100; }
static int SH3MOD_CALL TestCrewEfficiency(void *, const SH3CrewEfficiency *e, SH3CrewSkill *s)
{
    if (e->category == SH3CC_DIESEL) {
        s->level = 1.0f;
        s->strength = 0.9f;
        return SH3MOD_OK;
    }
    if (e->category == SH3CC_ELECTRIC) {
        s->level = 2.0f;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestCrewCasualties(void *, const SH3CrewCasualties *c, sh3i32 *hits)
{
    if (c->category == SH3CC_FLAK) {
        hits[0] = 9;
        return SH3MOD_OK;
    }
    if (c->category == SH3CC_BRIDGE)        // (one member's count, the rest left at -1: out of range)
        hits[0] = 1;
    if (c->category != SH3CC_DIESEL)        // (the electric motors: all left at -1, the game's share)
        return SH3MOD_OK;
    for (int i = 0; i < c->count; i++)
        hits[i] = hits[i] == -1 ? i : 7;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestCrewRepair(void *, const SH3CrewRepair *r, float *s)
{
    if (r->kind == SH3RK_ITEM) {
        *s *= 2.0f;
        return SH3MOD_OK;
    }
    if (r->kind == SH3RK_FLOODING) {
        *s = 5.0f;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestCrewHeal(void *, const SH3CrewHeal *, float *gain)
{
    *gain = 0.5f;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestCrewRelease(void *) { s_crewReleased++; }
// step 5G G2: the career role (patrol 1 answers in range, patrol 2 out of range, others DEFAULT)
static int s_careerReleased = 0;
static int SH3MOD_CALL TestCareerPatrolResult(void *, const SH3CareerPatrol *p, SH3CareerAwards *a)
{
    if (p->patrol == 1) {
        a->renown = 500.0f;
        a->crewMedals[0] = p->crewMedalsMax[0];
        a->promotions = 1;
        return SH3MOD_OK;
    }
    if (p->patrol == 2) {
        a->crewMedals[0] = p->crewMedalsMax[0] + 1;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestCareerEnd(void *, const SH3CareerEnd *, sh3i32 *end)
{
    *end = 0;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestCareerAwards(void *, const SH3CareerCaptain *c, SH3CaptainAwards *a)
{
    a->rank = c->patrol == 1 ? 13 : 14;
    a->medals |= 1u;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestCareerOrders(void *, const SH3PatrolOrders *o, SH3PatrolArea *a)
{
    strcpy(a->name, o->patrol == 1 ? "AN45" : "A-1");
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestCareerTransfer(void *, const SH3CareerTransfer *t, sh3i32 *allow)
{
    if (t->rank == 13)
        *allow = 1;
    else if (t->rank == 11)
        *allow = 5;
    return SH3MOD_OK;                       // (rank 12: -1 left, the game decides)
}
static void SH3MOD_CALL TestCareerRelease(void *) { s_careerReleased++; }
// 5H H1: the radio role's test owner: the campaign's messages dropped without the time compression's drop, a
// mission's message answered out of range; reception deep down; no campaign messages at 12:00; groups reported
static int s_radioReleased = 0;
static int SH3MOD_CALL TestRadioMessage(void *, const SH3RadioIncoming *m, SH3RadioDelivery *d)
{
    if (m->source == SH3RS_CAMPAIGN) {
        d->deliver = 0;
        d->dropTimeCompression = 0;
        return SH3MOD_OK;
    }
    if (m->source == SH3RS_MISSION) {
        d->sound = 2;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestRadioCanReceive(void *, const SH3RadioReception *r, sh3i32 *receive)
{
    *receive = r->depth > 50.0f ? 1 : 7;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestRadioStep(void *, const SH3RadioStep *s, sh3i32 *play)
{
    if (s->time != 1200)
        return SH3MOD_DEFAULT;
    *play = 0;
    return SH3MOD_OK;
}
static int SH3MOD_CALL TestRadioContact(void *, const SH3RadioContact *c, sh3i32 *report)
{
    if (c->kind != SH3RR_GROUP)
        return SH3MOD_DEFAULT;
    *report = 1;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestRadioRelease(void *) { s_radioReleased++; }
// 5H H2: the time compression policy's test owner: a far contact (beyond 20 km) lifts ENEMY_DETECTED; a NaN answer
// for REAL_TIME (kept the game's); a cap of 64 with the map open
static int s_tcReleased = 0, s_tcChanges = 0;
static SH3EvTcChanged s_tcLast;
static int SH3MOD_CALL TestTcCause(void *, const SH3CtxTcCause *c, float *limit)
{
    if (c->cause == SH3TCC_ENEMY_DETECTED && c->unit == 0x10003u) {
        *limit = c->maximum;
        return SH3MOD_OK;
    }
    if (c->cause == SH3TCC_REAL_TIME) {
        float zero = 0.0f;
        *limit = zero / zero;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestTcFrame(void *, const SH3TcFrame *f, float *cap)
{
    if (!f->mapOpen)
        return SH3MOD_DEFAULT;
    *cap = 64.0f;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestTcRelease(void *) { s_tcReleased++; }
// 5I I1: the music's test owner: hunted (22..26) plays state 3 instead; an answer of 9 (out of range); the track of
// the "Calm" state replaced by a file of its folder, another state's by its track 1; a way out of the game folder
static int s_musicReleased = 0, s_musicChanges = 0;
static SH3EvMusicChanged s_musicLast;
static int SH3MOD_CALL TestMusicState(void *, const SH3MusicSituation *s, sh3i32 *state)
{
    if (s->situation >= 22 && s->situation <= 26) {
        *state = s->deep ? 3 : 9;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestMusicTrack(void *, const SH3MusicPick *p, SH3MusicTrack *t)
{
    if (!strcmp(p->stateName, "Calm"))
        strcpy(t->file, "zeta/music/calm.wav");
    else if (!strcmp(p->stateName, "Out"))
        strcpy(t->file, "../music/calm.wav");
    else
        t->track = p->tracks > 1 ? 1 : 5;
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestMusicRelease(void *) { s_musicReleased++; }
// 5I I2: the camera director's test owner: directs a ship sinking seen from 100 m south of the ship, 20 m up; an
// answer of 2 for the torpedo's cruise (out of range); in the last second a matrix that is no rotation
static int s_camReleased = 0;
static int SH3MOD_CALL TestCamEvent(void *, const SH3CameraEvent *e, sh3i32 *direct)
{
    if (e->event == SH3CE_SHIP_SINK && e->hasTarget && e->targetX == 1020.0 && e->targetZ == 2030.0
        && !strcmp(e->name, "Ship Sink")) {
        *direct = 1;
        return SH3MOD_OK;
    }
    if (e->event == SH3CE_TORPEDO_CRUISE) {
        *direct = 2;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static int SH3MOD_CALL TestCamFrame(void *, const SH3CameraFrame *f, SH3CameraPose *pose)
{
    pose->x = f->targetX;
    pose->z = f->targetZ - 100.0;
    pose->y = 20.0f;
    for (int i = 0; i < 9; i++)
        pose->rotation[i] = f->timeLeft < 1.0f ? 2.0f : (i % 4 ? 0.0f : 1.0f);
    return SH3MOD_OK;
}
static void SH3MOD_CALL TestCamRelease(void *) { s_camReleased++; }
static void SH3MOD_CALL OnCameraEvent(void *, const void *) {}   // (raised by EventCamera.act only)
static void SH3MOD_CALL OnMusicChanged(void *, const void *p)
{
    s_musicLast = *(const SH3EvMusicChanged *)p;
    s_musicChanges++;
}
static void SH3MOD_CALL OnTcChanged(void *, const void *p)
{
    s_tcLast = *(const SH3EvTcChanged *)p;
    s_tcChanges++;
}

static int SampleRun(const char *game)
{
    {   // step 5A: probe_sample's career (a stale data file from an earlier run goes)
        char p[MAX_PATH];
        sprintf(p, "%s\\Careers", game);
        CreateDirectoryA(p, 0);
        sprintf(s_careerFolder, "%s\\Careers\\Test Kapitan\\", game);
        CreateDirectoryA(s_careerFolder, 0);
        sprintf(p, "%sCareers.sh3mods", s_careerFolder);
        DeleteFileA(p);
        sprintf(p, "%s\\selftest_sample\\selftest_tally.txt", game);   // selftest_sample's tally and saves of an earlier run
        DeleteFileA(p);
        sprintf(p, "%s\\selftest_sample\\selftest_saves.txt", game);
        DeleteFileA(p);
    }
    sh3mod::Startup(game);
    CHECK(sh3mod::ModCount() == 16, "samples loaded: %d, expected 16", sh3mod::ModCount());   // (+ weather_sample, world_sample: step 3; prize_sample: step 7; probe_sample: step 5A; sky_sample: step 5B; graphics_sample: step 5C; combat_sample: step 5D; fleet_sample: step 5E; campaign_sample: step 5F; career_sample: step 5G; radio_sample: step 5H; director_sample: step 5I; selftest_sample)
    SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER, false)
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, 1024, 768)
    for (int i = 0; i < 5; i++)
        SH3MOD_EV_SIM_STEP(1.0f)
    SH3MOD_EV_COMMAND(12, "Interior fore camera", 0, 0, 0)
    SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1230L)
    Press(0x11, 0x10, 'P');                 // Ctrl+Shift+P: the ping
    Press(0x11, 0x10, 'R');                 // Ctrl+Shift+R: the radio report
    Press(0x11, 0x10, 'C');                 // Ctrl+Shift+C: the periscope command
    Press(0x11, 0x10, 'H');                 // Ctrl+Shift+H: the panel off
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, 1024, 768)   // (nothing drawn)
    // step 7: prize_sample stops the nearest ship (unit 1), orders it on, and logs a hit; the save keeps its control
    Press(0x11, 0x10, '1');
    Press(0x11, 0x10, '2');
    {
        SH3EvShellImpact hit = { sizeof(hit), SH3IK_HIT, SH3XK_SHELL, kUnits[0], kUnits[2], 0, -597600.0, 6000000.0,
                                 3.0f, 0.25f, 0.5f, 0.0f };
        sh3mod::Raise(SH3EV_SHELL_IMPACT, &hit);
        hit.kind = SH3IK_WATER;
        sh3mod::Raise(SH3EV_SHELL_IMPACT, &hit);
    }
    // step 5A: probe_sample reads the nearest ship's AI and logs a round
    Press(0x11, 0x10, '5');
    {
        SH3Round r = sh3mod::RoundOf(&s_ammo[0], SH3WK_TORPEDO, kUnits[0]);
        SH3EvRoundLaunched launched = { sizeof(launched), SH3WK_TORPEDO, r, kUnits[0], -600000.0, 6000010.0, -10.0f, 0.0f };
        sh3mod::Raise(SH3EV_ROUND_LAUNCHED, &launched);
    }
    {   // step 5B: sky_sample logs the optics, the sea and the sky; its demo (off at first) filters the stars, the
        // clouds' light, the sun and the lens; it logs a view change, a mast and a lightning strike
        float stars = sh3mod::FilterF32(SH3F_STARS, 0, 1.0f);
        CHECK(stars == 1.0f, "sky_sample: stars %g with the demo off", stars);
        Press(0x11, 0x10, '6');
        Press(0x11, 0x10, '7');             // the demo on (the frames of the key read the environment)
        SH3CtxStars sctx = { sizeof(sctx), -12.0f, 30.0f, 0.5f };
        stars = sh3mod::FilterF32(SH3F_STARS, &sctx, 1.0f);
        float day = sh3mod::FilterF32(SH3F_STARS, &sctx, 0.0f);
        float bright = sh3mod::FilterF32(SH3F_STARS, &sctx, 3.0f);
        CHECK(stars == 2.0f && day == 0.0f && bright == 4.0f, "sky_sample: stars %g %g %g", stars, day, bright);
        SH3CloudLight light = { { 1.0f, 0.9f, 0.8f }, { 0.1f, 0.1f, 0.1f }, 1.0f, { 0.0f, 1.0f, 0.0f } };
        SH3CtxCloudLight cctx = { sizeof(cctx), 0, 1 };
        sh3mod::FilterValue(SH3F_CLOUD_LIGHT, &cctx, &light, sizeof(light));
        CHECK(light.lightColor[0] == 0.8f * 0.35f && light.lightColor[2] == 0.35f && light.ambientColor[0] == 0.1f
                  && light.direction[0] == 0.866f && light.direction[1] == 0.5f,
              "sky_sample: cloud light %g %g %g, direction %g %g", light.lightColor[0], light.lightColor[1],
              light.lightColor[2], light.direction[0], light.direction[1]);
        SH3SunVisibility sun = { 1, 1.0f };
        SH3CtxSunVisibility uctx = { sizeof(uctx), SH3CAM_PERISCOPE, 6.0f, 0 };
        sh3mod::FilterValue(SH3F_SUN_VISIBILITY, &uctx, &sun, sizeof(sun));
        CHECK(sun.disc == 1 && sun.halo == 1.0f, "sky_sample: the sun %d %g under clear skies", sun.disc, sun.halo);
        SH3LensEffect lens = { SH3LE_DROPLETS, 0.75f };
        SH3CtxLensEffect lctx = { sizeof(lctx), SH3CAM_PERISCOPE, 0 };
        sh3mod::FilterValue(SH3F_GAME_LENS_EFFECT, &lctx, &lens, sizeof(lens));
        SH3LensEffect blur = { SH3LE_BLUR, 0.5f };
        sh3mod::FilterValue(SH3F_GAME_LENS_EFFECT, &lctx, &blur, sizeof(blur));
        CHECK(lens.effect == SH3LE_NONE && lens.amount == 0.0f && blur.effect == SH3LE_BLUR && blur.amount == 0.5f,
              "sky_sample: lens %d %g, blur %d %g", lens.effect, lens.amount, blur.effect, blur.amount);
        SH3EvViewChanged view = { sizeof(view), SH3CAM_CONNING_DECK, SH3CAM_UZO, 1, 1 };
        sh3mod::Raise(SH3EV_VIEW_CHANGED, &view);
        SH3EvMastMoved mast = { sizeof(mast), SH3MAST_ATTACK_PERISCOPE, SH3MC_HEAD_UP, 0.6f, 0.2f };
        sh3mod::Raise(SH3EV_MAST_MOVED, &mast);
        SH3EvLightning bolt = { sizeof(bolt), 1715.0f, 45.0f, 200.0f, 0, 1 };
        sh3mod::Raise(SH3EV_LIGHTNING, &bolt);
        Press(0x11, 0x10, '7');             // the demo off
    }
    {   // step 5C: graphics_sample: its demo on; three frames of the sky layer (the stars), the world above the water
        // and the overlay (the drops over the scene's picture; the moon asked in the first overlay, measured in the
        // second frame, answered in the fourth: its glow); its log, a
        // lost and reset device, the demo off
        struct { int viewportLeft, viewportTop, viewportRight, viewportBottom; } cam = { 0, 0, 1024, 768 };
        int dome = 0;
        float tr[12] = { 0 };
        Press(0x11, 0x10, '8');
        for (int f = 0; f < 4; f++) {
            SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
            SH3MOD_SKY_LAYER(true, &cam, &dome, tr)
            SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, false, 0x00808080u, 2.0f, 300.0f)
            SH3MOD_EV_RENDER3D(SH3RL_3D_OVERLAY, &cam, false, 0u, 0.0f, 0.0f)
            SH3MOD_EV_RENDER(SH3RL_TOP, 1024, 768)
        }
        Press(0x11, 0x10, '9');
        SH3EvHeader dev = { sizeof(dev) };
        sh3mod::Raise(SH3EV_DEVICE_LOST, &dev);
        SH3MOD_EV_DEVICE_RESET()
        Press(0x11, 0x10, '8');
    }
    {   // step 5D: combat_sample: an escort's sonar check with the echo in the scan (the game's) and one between
        // echoes (none); the pattern on, a torpedo of the player's launched and steered back on its second leg; an
        // air strike the date's factor (x0.5 in 1939) drops and one it keeps; the counts logged
        SH3ModOverrideMatch sm = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS | SH3SCOPE_SENSOR, 1, "Destroyer",
                                   kUnits[2], 0, SH3SK_SONAR };
        SH3SensorCheck sc = { sizeof(sc), SH3SK_SONAR, 0, kUnits[2], kUnits[0], 1500.0f, 10.0f, -5.0f, 3000.0f,
                              SH3SG_PASSED, 0.5f, 1, 0, 10.0f };
        SH3SensorResult sr = { 1, 0.5f };
        int heard = SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &sm, SH3MOD_SENSOR_CHECK, &sc, &sr);
        sc.dt = 1.0f;
        SH3SensorResult sr2 = { 1, 0.5f };
        int missed = SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &sm, SH3MOD_SENSOR_CHECK, &sc, &sr2);
        CHECK(heard == SH3MOD_DEFAULT && sr.detected == 1 && missed == SH3MOD_OK && sr2.detected == 0
                  && sr2.rate == 0.5f, "combat_sample: sonar %d %d, %d %d", heard, sr.detected, missed, sr2.detected);
        Press(0x11, 0x10, 'F');
        SH3ModOverrideMatch tm = { SH3SCOPE_WEAPON | SH3SCOPE_SIDE | SH3SCOPE_UNITS, 1, "U-boat", kUnits[0],
                                   SH3WK_TORPEDO, 0 };
        SH3GuidanceState gs;
        memset(&gs, 0, sizeof(gs));
        gs.size = sizeof(gs);
        gs.weapon = SH3WK_TORPEDO;
        gs.round = sh3mod::RoundOf(&s_ammo[1], SH3WK_TORPEDO, kUnits[0]);
        gs.owner = kUnits[0];
        SH3GuidanceOrder go = { 90.0f, 5.0f, 44.0f, 4.0f, 0.0f };
        int l = SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &tm, SH3MOD_GUIDANCE_LAUNCH, &gs, &go);
        gs.distanceRun = 600.0f;
        int s0 = SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &tm, SH3MOD_GUIDANCE_STEER, &gs, &go);
        gs.distanceRun = 1500.0f;
        int s1 = SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &tm, SH3MOD_GUIDANCE_STEER, &gs, &go);
        CHECK(l == SH3MOD_DEFAULT && s0 == SH3MOD_DEFAULT && s1 == SH3MOD_OK && go.course == 270.0f,
              "combat_sample: torpedo %d %d %d course %g", l, s0, s1, go.course);
        SH3AirPair ap;
        memset(&ap, 0, sizeof(ap));
        ap.size = sizeof(ap);
        ap.chance = 0.4f;
        ap.roll = 0.3f;
        ap.gameStrike = 1;
        ap.squadron = 0;
        ap.planes = 5;
        SH3AirDecision ad = { 1, 0, 5 };
        int drop = SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_PAIR, &ap, &ad);
        ap.roll = 0.1f;
        SH3AirDecision keep = { 1, 0, 5 };
        int kept = SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_PAIR, &ap, &keep);
        CHECK(drop == SH3MOD_OK && ad.strike == 0 && kept == SH3MOD_DEFAULT && keep.strike == 1,
              "combat_sample: air %d %d, %d %d", drop, ad.strike, kept, keep.strike);
        Press(0x11, 0x10, '4');
    }
    {   // step 5E: fleet_sample: a hunting pair for a confirmed contact (none for an unknown one), a due hunt kept once,
        // an escort fighting on below 0.9 flooding; a destroyed zone flooding faster, a damaged one pumped out; the
        // counts and the locked target's zones logged (unit 1: no zones)
        SH3ModOverrideMatch am = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS, 2, "Destroyer", kUnits[2], 0, 0 };
        SH3AIDecide d = { sizeof(d), SH3AD_ESCORT_TASK, kUnits[2], SH3AIK_ESCORT, SH3AT_HUNT, kUnits[0], 2, 0.0f, 0.0f };
        SH3AIChoice c1 = { SH3AT_HUNT, SH3_NO_UNIT };
        int t1 = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &am, SH3MOD_AI_DECIDE, &d, &c1);
        d.gameTarget = SH3_NO_UNIT;
        SH3AIChoice c2 = { SH3AT_HUNT, SH3_NO_UNIT };
        int t2 = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &am, SH3MOD_AI_DECIDE, &d, &c2);
        d.decision = SH3AD_GIVE_UP;
        d.game = 1;
        d.gameTarget = kUnits[0];
        SH3AIChoice g1 = { 1, SH3_NO_UNIT }, g2 = { 1, SH3_NO_UNIT };
        int u1 = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &am, SH3MOD_AI_DECIDE, &d, &g1);
        int u2 = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &am, SH3MOD_AI_DECIDE, &d, &g2);
        d.decision = SH3AD_RETIRE;
        d.flooding = 0.85f;
        SH3AIChoice r1 = { 1, SH3_NO_UNIT }, r2 = { 1, SH3_NO_UNIT };
        int x1 = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &am, SH3MOD_AI_DECIDE, &d, &r1);
        d.flooding = 0.95f;
        int x2 = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &am, SH3MOD_AI_DECIDE, &d, &r2);
        CHECK(t1 == SH3MOD_OK && c1.choice == SH3AT_HUNT_WAIT && t2 == SH3MOD_DEFAULT && c2.choice == SH3AT_HUNT
                  && u1 == SH3MOD_OK && g1.choice == 0 && u2 == SH3MOD_DEFAULT && g2.choice == 1 && x1 == SH3MOD_OK
                  && r1.choice == 0 && x2 == SH3MOD_DEFAULT && r2.choice == 1,
              "fleet_sample: task %d %d, %d %d; give up %d %d, %d %d; retire %d %d, %d %d", t1, c1.choice, t2,
              c2.choice, u1, g1.choice, u2, g2.choice, x1, r1.choice, x2, r2.choice);
        SH3ZoneFlood zf = { sizeof(zf), kUnits[2], 1, 5, 1, 1.0f, 1.0f, 0.5f, 60.0f, 0 };
        float f1 = 0.5f;
        int fl1 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &am, SH3MOD_DAMAGE_FLOOD, &zf, &f1);
        zf.zone = 2;
        zf.level = 0.5f;
        zf.flood = 0.005f;
        float f2 = 0.005f;
        int fl2 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &am, SH3MOD_DAMAGE_FLOOD, &zf, &f2);
        CHECK(fl1 == SH3MOD_OK && f1 > 0.5099f && f1 < 0.5101f && fl2 == SH3MOD_OK && f2 == 0.0f,
              "fleet_sample: flood %d %g, pumped %d %g", fl1, f1, fl2, f2);
        Press(0x11, 0x10, 'Z');
    }
    {   // step 5F: campaign_sample: the first logic step (12:30 above) set the schedule, due 6 hours on; at 18:30 the
        // convoy is queued (6 merchants of type 102, 2 escorts of type 4) and the game's step spawns it; the
        // next is due 72 hours on.  Ctrl+Shift+V logs the schedule and the random groups, Ctrl+Shift+B turns the
        // convoy (7 knots: the fake books -2), Ctrl+Shift+N removes it
        int made = s_spawnMade, removed = s_removed;
        SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1830L)   // due: queued
        int queued = sh3mod::g_campaignQueued;
        sh3mod::CampaignRun();
        SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1900L)   // not due
        CHECK(queued == 1 && s_spawnMade == made + 1 && strcmp(s_spawnName, "Sample convoy 1") == 0
                  && sh3mod::g_campaignQueued == 0,
              "campaign_sample: %d queued, %d spawned, '%s'", queued, s_spawnMade - made, s_spawnName);
        Press(0x11, 0x10, 'V');
        Press(0x11, 0x10, 'B');
        Press(0x11, 0x10, 'N');
        sh3mod::CampaignRun();
        CHECK(s_removed == removed + 1 && s_routeN == -2 && s_routeFlags == 0, "campaign_sample: removed %d, route %d %u",
              s_removed - removed, s_routeN, s_routeFlags);
    }
    {   // step 5G: career_sample: 4 watches (a man at work tires x0.75, at rest the game's); renown x0.5 below 2000
        // GRT, x1.5 from 10000 (the bonuses the game's); the career's events; Ctrl+Shift+J logs the records
        SH3CtxCrewFatigue fc = { sizeof(fc), 20, SH3CC_DIESEL, 0 };
        float work = sh3mod::FilterF32(SH3F_CREW_FATIGUE, &fc, 0.5f);
        fc.resting = 1;
        float rest = sh3mod::FilterF32(SH3F_CREW_FATIGUE, &fc, -0.25f);
        SH3CtxRenown rc = { sizeof(rc), SH3RN_UNIT, 102, 1, 1500, "Small Fry", "Coaster" };
        float light = sh3mod::FilterF32(SH3F_RENOWN, &rc, 100.0f);
        rc.tonnage = 12000;
        rc.name = "Big One";
        float heavy = sh3mod::FilterF32(SH3F_RENOWN, &rc, 100.0f);
        rc.tonnage = 5000;
        float mid = sh3mod::FilterF32(SH3F_RENOWN, &rc, 100.0f);
        SH3CtxRenown bc = { sizeof(bc), SH3RN_COMPLETED, 0, 0, 0, 0, 0 };
        float bonus = sh3mod::FilterF32(SH3F_RENOWN, &bc, 100.0f);
        CHECK(work == 0.375f && rest == -0.25f && light == 50.0f && heavy == 150.0f && mid == 100.0f
                  && bonus == 100.0f,
              "career_sample: fatigue %g %g, renown %g %g %g %g", work, rest, light, heavy, mid, bonus);
        SH3EvPatrolStart ps = { sizeof(ps), 2, "AN45" };
        sh3mod::Raise(SH3EV_PATROL_START, &ps);
        SH3CareerPatrol pe;
        memset(&pe, 0, sizeof(pe));
        pe.size = sizeof(pe);
        pe.patrol = 1;
        pe.ships = 2;
        pe.tonnage = 13581.0f;
        pe.renown = 77.0f;
        pe.careerRenown = 177.0f;
        sh3mod::Raise(SH3EV_PATROL_END, &pe);
        SH3EvCareerSaved saved = { sizeof(saved), 2 };
        sh3mod::Raise(SH3EV_CAREER_SAVED, &saved);
        Press(0x11, 0x10, 'J');
    }
    {   // step 5H: radio_sample: the BdU's traffic gets "Decoded: " (once; a mission's message not); a contact beyond
        // 20 km lifts its cause (unit 0x10055 at 22 km), a near one (0x10002, 1 km) and other causes are the game's;
        // the drops logged; Ctrl+Shift+K logs the radio and time compression
        char text[4096] = "BdU to all boats: war with England";
        SH3CtxRadioMessage mc = { sizeof(mc), SH3RS_CAMPAIGN, "BdU", "U-48", 200 };
        sh3mod::FilterValue(SH3F_RADIO_MESSAGE, &mc, text, sizeof(text));
        char again[4096];
        strcpy(again, text);
        sh3mod::FilterValue(SH3F_RADIO_MESSAGE, &mc, again, sizeof(again));
        char mission[4096] = "Rendezvous at 2200";
        mc.source = SH3RS_MISSION;
        sh3mod::FilterValue(SH3F_RADIO_MESSAGE, &mc, mission, sizeof(mission));
        SH3CtxTcCause tc = { sizeof(tc), SH3TCC_ENEMY_DETECTED, SH3TC_NEW_CONTACT, 0x10055u, 8.0f, 256.0f, 1024.0f };
        float farL = 8.0f, nearL = 8.0f, land = 4.0f;
        int r1 = SH3MOD_OVERRIDE(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &tc, &farL);
        tc.unit = 0x10002u;
        int r2 = SH3MOD_OVERRIDE(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &tc, &nearL);
        tc.cause = SH3TCC_LAND_PROXIMITY;
        tc.unit = SH3_NO_UNIT;
        int r3 = SH3MOD_OVERRIDE(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &tc, &land);
        CHECK(!strcmp(text, "Decoded: BdU to all boats: war with England") && !strcmp(again, text)
                  && !strcmp(mission, "Rendezvous at 2200") && r1 == SH3MOD_OK && farL == 1024.0f
                  && r2 == SH3MOD_DEFAULT && nearL == 8.0f && r3 == SH3MOD_DEFAULT && land == 4.0f,
              "radio_sample: '%s' '%s' '%s'; causes %d %g, %d %g, %d %g", text, again, mission, r1, farL, r2, nearL, r3,
              land);
        SH3RadioIncoming in = { sizeof(in), SH3RS_CAMPAIGN, "BdU", "U-48", text, 0, 1 };
        sh3mod::Raise(SH3EV_RADIO_MESSAGE, &in);
        SH3EvTcChanged drop = { sizeof(drop), 256.0f, 8.0f, SH3TCC_ENEMY_DETECTED, SH3TC_NEW_CONTACT, 0x10002u };
        sh3mod::Raise(SH3EV_TC_CHANGED, &drop);
        Press(0x11, 0x10, 'K');
    }
    {   // step 5I: director_sample: no file of its own for the state (the game's track), the game's state (DeepState
        // -1); a ship's sinking directed and raised 30 m at half its life (a torpedo's run not); the exterior field
        // of view the game's (ExteriorFov 0); the events logged (the first track: from -1); Ctrl+Shift+M logs the situation and the event view
        SH3MusicSituation ms = { sizeof(ms), 23, 1, 2, 2, 8 };
        sh3i32 state = 2;
        int m1 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_STATE, &ms, &state);
        SH3MusicPick mp = { sizeof(mp), 2, 3, "Hunted" };
        SH3MusicTrack mt = { sizeof(mt), 1, "data/sound/music/hunted2.ogg" };
        int m2 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_TRACK, &mp, &mt);
        SH3ModCameraScene cs;
        memset(&cs, 0, sizeof(cs));
        cs.event = SH3CE_TORPEDO_CRUISE;
        cs.lifeTime = cs.timeLeft = 10.0f;
        cs.name = "Torpedo Cruise";
        sh3i32 d1 = 0, d2 = 0;
        int c1 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_EVENT, &cs, &d1);
        cs.event = SH3CE_SHIP_SINK;
        cs.name = "Ship Sink";
        int c2 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_EVENT, &cs, &d2);
        for (int i = 0; i < 9; i++)
            cs.rotation[i] = i % 4 ? 0.0f : 1.0f;
        cs.position[1] = 1.0f;                      // (scene units: 10 m)
        cs.timeLeft = 5.0f;
        int c3 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_FRAME, &cs, &cs);
        SH3CtxCamera cc = { sizeof(cc), 3, 0, "CameraExt" };
        SH3CameraParams cp = { 75.0f, 0.5f, 16000.0f };
        sh3mod::FilterValue(SH3F_CAMERA, &cc, &cp, sizeof(cp));
        CHECK(m1 == SH3MOD_DEFAULT && state == 2 && m2 == SH3MOD_DEFAULT && mt.track == 1 && c1 == SH3MOD_DEFAULT
                  && d1 == 0 && c2 == SH3MOD_OK && d2 == 1 && c3 == SH3MOD_OK && cs.position[1] == 4.0f
                  && cp.fov == 75.0f,
              "director_sample: music %d %d, %d %d; camera %d %d, %d %d, frame %d %g; fov %g", m1, state, m2,
              mt.track, c1, d1, c2, d2, c3, cs.position[1], cp.fov);
        SH3EvMusicChanged mc = { sizeof(mc), 1, 2, 1, "Hunted", "data/sound/music/hunted2.ogg" };
        sh3mod::MusicStarted(&mc);
        SH3EvCameraEvent ce = { sizeof(ce), SH3CEK_STARTED, SH3CE_SHIP_SINK, 1, "Ship Sink" };
        sh3mod::Raise(SH3EV_CAMERA_EVENT, &ce);
        Press(0x11, 0x10, 'M');
    }
    char saves[MAX_PATH];
    sprintf(saves, "%s\\saves", game);
    CreateDirectoryA(saves, 0);
    SH3MOD_SAVE_BEGIN(saves, "samp")
    SH3MOD_SAVE_END(saves, "samp", true)
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER, false)
    SH3MOD_SAVE_LOADING(saves, "samp")
    SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1230L)   // the save's history, replayed during the load: not logged
    SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1232L)
    // step 2 WP4: the simulation's events reach sim_sample's counters, a group arranged while the mission loads too
    SH3GroupMember members[2] = { { 0x10001u, SH3GR_CONVOY, 1000.0, 2000.0 }, { 0x10002u, SH3GR_ESCORT, 1500.0, 2500.0 } };
    SH3EvGroupArranged group = { sizeof(group), 0x10001u, 0, 1, 500.0f, 2, members };
    sh3mod::Raise(SH3EV_GROUP_ARRANGED, &group);
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, 1024, 768)   // (still off: the save kept it)
    {   // step 3: weather_sample's provider passes the game's weather through; world_sample draws, filters the rain
        // and a report
        SH3WeatherCtx wctx;
        memset(&wctx, 0, sizeof(wctx));
        wctx.size = sizeof(wctx);
        wctx.load = 1;
        wctx.game.clouds = 2; wctx.game.precipitation = 1; wctx.game.fog = 3;
        wctx.game.windSpeed = 9.5f; wctx.game.windHeading = 360.0f;
        SH3WeatherState ws;
        memset(&ws, 0, sizeof(ws));
        ws.size = sizeof(ws);
        CHECK(SH3MOD_OVERRIDE(SH3OV_WEATHER, SH3MOD_WEATHER_INIT, &wctx, &ws) == SH3MOD_DEFAULT,
              "weather_sample: Init changed the start weather");
        wctx.load = 0; wctx.gameDt = 1.0f; wctx.gameStep = 1;
        int r = SH3MOD_OVERRIDE(SH3OV_WEATHER, SH3MOD_WEATHER_UPDATE, &wctx, &ws);
        CHECK(r == SH3MOD_OK && ws.mask == (SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_FOG | SH3WS_WIND)
                  && !memcmp(&ws.weather, &wctx.game, sizeof(ws.weather)),
              "weather_sample: Update %d mask %x, not the game's weather", r, ws.mask);
        struct { int viewportLeft, viewportTop, viewportRight, viewportBottom; } cam = { 0, 0, 1024, 768 };
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, true, 0x00808080u, 2.0f, 300.0f)    // (under the water: no markers)
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, false, 0x00808080u, 2.0f, 300.0f)   // the markers: lines, lights
        SH3MOD_EV_RENDER3D(SH3RL_3D_OVERLAY, &cam, false, 0u, 0.0f, 0.0f)            // (not world_sample's layer)
        SH3PrecipRender look = { 1, 0x11111111u, 0x22222222u, 1.0f };
        SH3CtxPrecipRender pctx = { sizeof(pctx), 0.5f, 400, 9.5f, 0.0f, 1.0f };
        sh3mod::FilterValue(SH3F_PRECIP_RENDER, &pctx, &look, sizeof(look));
        CHECK(look.draw == 1 && look.headColor == SH3_RGBA(255, 255, 255, 230) && look.tailColor == SH3_RGBA(255, 255, 255, 90)
                  && look.lengthFactor == 0.1f, "world_sample: rain %d %08x %08x %g", look.draw, look.headColor,
              look.tailColor, look.lengthFactor);
        static char text[4096];
        strcpy(text, "Patrol report");
        SH3CtxReport rctx;
        memset(&rctx, 0, sizeof(rctx));
        rctx.size = sizeof(rctx);
        rctx.kind = SH3RK_PATROL;
        rctx.maxLength = 255;
        rctx.torpedoes = 9;
        rctx.tonnage = 12345;
        sh3mod::FilterValue(SH3F_REPORT_TEXT, &rctx, text, sizeof(text));
        CHECK(!strcmp(text, "Patrol report\n[world_sample: 9 torpedoes aboard, 12345 GRT this patrol]"),
              "world_sample: report '%s'", text);
    }
    SH3EvWeaponFired fired = { sizeof(fired), SH3WK_DEPTH_CHARGE_RACK, 0x10002u, 1, 30, 0, 1500.0, 2500.0, 0.0f, 0.0f };
    sh3mod::Raise(SH3EV_WEAPON_FIRED, &fired);
    fired.kind = SH3WK_GUN;
    sh3mod::Raise(SH3EV_WEAPON_FIRED, &fired);
    SH3EvExplosion boom = { sizeof(boom), SH3XK_DEPTH_CHARGE, 0x10002u, 0, 1500.0, 2480.0, -40.0f, 30.0f };
    sh3mod::Raise(SH3EV_EXPLOSION, &boom);
    SH3EvWeatherChanged weather = { sizeof(weather), { 1, 0, 1, 5.0f, 90.0f }, { 2, 1, 3, 12.5f, 120.0f }, 0 };   // WP5
    sh3mod::Raise(SH3EV_WEATHER_CHANGED, &weather);
    SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1233L)   // live again
    {   // selftest_sample: 11 s of frames run its sweeps of the queries (every 2 s; the crew and zones every 10 s), the
        // scene's in the overlay layer; Ctrl+Shift+T its summary, drawn in the top layer
        struct { int viewportLeft, viewportTop, viewportRight, viewportBottom; } cam = { 0, 0, 1024, 768 };
        for (int i = 0; i < 110; i++) {
            SH3MOD_EV_FRAME(0.1f, 1.0f, false, true)
            SH3MOD_EV_RENDER3D(SH3RL_3D_OVERLAY, &cam, false, 0u, 0.0f, 0.0f)
        }
        Press(0x11, 0x10, 'T');
        SH3MOD_EV_RENDER(SH3RL_TOP, 1024, 768)
    }
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER_SAVE, false)
    sh3mod::Shutdown();
    printf(s_failures ? "test_host --samples: %d failure(s)\n" : "test_host --samples: ok\n", s_failures);
    return s_failures ? 1 : 0;
}

// ---- WP7: the crash note.  Windows error reporting shows nothing (SetErrorMode); the process ends with the
// exception, after the host's filter wrote the note into SH3Mods.log.
static int CrashRun(const char *game)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    sh3mod::Startup(game);
    SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)  // the "crash" mod's frame handler writes to address 0
    printf("test_host --crash: still running after the crash\n");
    return 3;
}

// ---- WP7: the host's tables for the generated hook table (run_tests.py: hook_table.py)
static int HookTable(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f)
        return 2;
    for (int id = 1; id < SH3EV_COUNT_; id++)
        if (sh3mod::EventName(id))
            fprintf(f, "event %d %s\n", id, sh3mod::EventName(id));
    sh3mod::DumpHookTable(f);
#define SH3MOD_TUNABLE_LINE(name, type, def, minimum, maximum, presentation, meaning) \
    fprintf(f, "tunable %s %s %g %g %g %s %s\n", name, type == sh3mod::kTunableInt ? "int" : "float", def, minimum, \
            maximum, presentation ? "presentation" : "simulation", meaning);
    SH3MOD_GAME_TUNABLES(SH3MOD_TUNABLE_LINE)
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: test_host <game folder> [--samples | --crash] | test_host <out> --hook-table\n");
        return 2;
    }
    if (argc > 2 && !strcmp(argv[2], "--samples"))
        return SampleRun(argv[1]);
    if (argc > 2 && !strcmp(argv[2], "--crash"))
        return CrashRun(argv[1]);
    if (argc > 2 && !strcmp(argv[2], "--hook-table"))
        return HookTable(argv[1]);
    // No event has a handler before Startup: the hooks cost one compare.
    CHECK(sh3mod::g_eventHandlers[SH3EV_FRAME] == 0, "FRAME handlers before startup");

    // The event macros evaluate nothing while no mod listens.
    SH3MOD_EV_FRAME((float)Touch(1), 1.0f, false, true)
    SH3MOD_EV_SIM_STEP((float)Touch(1))
    SH3MOD_EV_LOGIC_STEP(91.0f, Touch(1), 0)
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, Touch(1), 0)
    // (SH3MOD_EV_MISSION always runs: the host keeps the mission state and the save data)
    SH3MOD_EV_COMMAND(Touch(1), "x", 0, 0, 0)
    CHECK(s_evaluated == 0, "hook arguments evaluated %d times without a listener", s_evaluated);
    SH3MOD_TIME_CAPS()                                          // no cap: nothing reaches the game

    // WP6: the hooks this test stands in for (the game marks a filter or role present where its hook is)
    sh3mod::SetHookPresent(true, SH3F_AMBIENT_LIGHT);
    sh3mod::SetHookPresent(true, SH3F_CRASH_DIVE_DEPTH);
    sh3mod::SetHookPresent(true, SH3F_MOON_PHASE);
    sh3mod::SetHookPresent(true, SH3F_REPORT_TEXT);
    sh3mod::SetHookPresent(true, SH3F_PRECIP_RENDER);
    sh3mod::SetHookPresent(true, SH3F_CREW_FOG_DISTANCE_SEA);
    sh3mod::SetHookPresent(true, SH3F_CREW_FOG_DISTANCE_OBJECT);
    sh3mod::SetHookPresent(false, SH3OV_WEATHER);
    sh3mod::SetHookPresent(false, SH3OV_UNIT_AI);
    CHECK(SH3MOD_TUNABLE(0, 34000.0) == 34000.0, "a tunable before startup is not its default");

    // step 2 WP1: the DLL hooks before any mod is loaded: the plain value, nothing asked
    LoadHookDlls(argv[1]);
    CheckDllHooksPlain("before startup");

    {   // step 5A A4: the career's folder (a stale data file from an earlier run goes)
        char p[MAX_PATH];
        sprintf(p, "%s\\Careers", argv[1]);
        CreateDirectoryA(p, 0);
        sprintf(s_careerFolder, "%s\\Careers\\Test Kapitan\\", argv[1]);
        CreateDirectoryA(s_careerFolder, 0);
        sprintf(p, "%sCareers.sh3mods", s_careerFolder);
        DeleteFileA(p);
    }
    sh3mod::Startup(argv[1]);
    // step 5B: a tunable nobody set gives the site's own value (a property's from its file), not the table's default
    CHECK(SH3MOD_TUNABLE(1, 7.0) == 7.0, "an unset tunable: %g, expected the site's 7", SH3MOD_TUNABLE(1, 7.0));
    // good + zeta load; bad_api, fail_init, noinit, wrongarch, disabled do not; notmod.dll is never touched.
    CHECK(sh3mod::ModCount() == 2, "ModCount %d, expected 2", sh3mod::ModCount());
    CHECK(sh3mod::g_eventHandlers[SH3EV_FRAME] == 2, "FRAME handlers %d", sh3mod::g_eventHandlers[SH3EV_FRAME]);
    CHECK(sh3mod::CurrentModId() == 0, "a current mod outside callbacks");
    CHECK(GetModuleHandleA("notmod.dll") == 0, "notmod.dll was loaded");
    CHECK(GetModuleHandleA("bad_api.sh3mod.dll") == 0, "a refused mod stayed loaded");

    SH3EvFrame ev = { sizeof(SH3EvFrame), 0.016f, 1.0f, 0, 1 };
    sh3mod::Raise(SH3EV_FRAME, &ev);
    sh3mod::Raise(SH3EV_FRAME, &ev);
    TestFn frames = Find("good.sh3mod.dll", "Test_Frames");
    CHECK(frames && frames() == 2, "good saw %d frames", frames ? frames() : -1);

    // WP2: each event through its game-side macro, as the game raises it
    SH3MOD_EV_SIM_STEP(0.5f)
    SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1230L)
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, 1920, 1080)
    SH3MOD_EV_RENDER(SH3RL_TOP, 1920, 1080)
    {   // step 3: the 3D layers, as CGameSim::DrawMuseum raises them (the camera: its viewport is all the host reads)
        struct { int viewportLeft, viewportTop, viewportRight, viewportBottom; } cam = { 0, 0, 1600, 900 };
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, true, 0x00808080u, 2.0f, 300.0f)
        SH3MOD_EV_RENDER3D(SH3RL_3D_OVERLAY, &cam, false, 0u, 0.0f, 0.0f)
        // 5C C1: the sky layer, from Sky::AfterRender: the scene's camera, the reflection's, a dome without geometry,
        // a dome not drawn; then good as a mod built for 0.6 (not raised to it)
        int dome = 0;
        float tr[12] = { 0 };
        SH3MOD_SKY_LAYER(true, &cam, &dome, tr)
        SH3MOD_SKY_LAYER(true, &s_skyRefl, &dome, tr)
        SH3MOD_SKY_LAYER(true, &cam, &s_noDome, tr)
        SH3MOD_SKY_LAYER(false, &cam, &dome, tr)
        if (sh3mod::ModRecord *g = ModById("good")) {
            sh3u32 v = g->info.apiVersion;
            g->info.apiVersion = (SH3MOD_API_VERSION_MAJOR << 16) | 6;
            sh3mod::HostLog("sky layer to an 0.6 mod");
            SH3MOD_SKY_LAYER(true, &cam, &dome, tr)
            g->info.apiVersion = v;
        }
        // 5C C4: the sky's visibility (zeta asks in the pass above the water): no answer yet, the card still busy,
        // the answers
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, false, 0x00808080u, 2.0f, 300.0f)
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, false, 0x00808080u, 2.0f, 300.0f)
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, &cam, false, 0x00808080u, 2.0f, 300.0f)
    }
    SH3MOD_EV_RENDER(SH3RL_TOP, 1920, 1080)        // 5C C2: the copy in the frame's last layer, then gone
    SH3MOD_EV_RENDER(SH3RL_TOP, 1920, 1080)
    SH3MOD_EV_DEVICE_RESET()
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    // WP6: the filters combined by their rules, the override owners, the tunables (clash was refused: none of its own)
    {
        float light = sh3mod::FilterF32(SH3F_AMBIENT_LIGHT, 0, 0.8f);        // zeta 0.5 (its -1 is ignored)
        float dive = sh3mod::FilterF32(SH3F_CRASH_DIVE_DEPTH, 0, 120.0f);    // MIN of zeta's 100 and 80
        float moon = sh3mod::FilterF32(SH3F_MOON_PHASE, 0, 0.9f);            // REPLACE: zeta's 0.25
        char report[64] = "Report";
        sh3mod::FilterValue(SH3F_REPORT_TEXT, 0, report, sizeof(report));    // CHAIN in load order: zeta, good
        CHECK(light == 0.4f && dive == 80.0f && moon == 0.25f, "filters: light %g dive %g moon %g", light, dive, moon);
        CHECK(!strcmp(report, "Report Z G"), "chained report '%s'", report);
        CHECK(sh3mod::FilterF32(SH3F_SENSOR_RANGE, 0, 3.0f) == 3.0f && !sh3mod::FilterUsed(SH3F_SENSOR_RANGE),
              "an unused filter changed its value");
        CheckDllHooks(light, dive, report);
        CheckWeatherHooks();
        // step 7: zeta's unit controls (RunUnits at this mission start) as SH3Sim reads them; good's prop; the UI
        // events to their mods only; the impact event through the DLL route
        float throttle = -9.0f;
        double orderX = 0.0;
        int f2 = UnitFlags(kUnits[2], &throttle), f1 = UnitFlags(kUnits[1], 0, &orderX);
        CHECK(f2 == (int)(SH3UC_HOLD | SH3UC_WEAPONS_HOLD | SH3UC_LEADER | SH3MOD_UC_LEADER_NOW) && throttle == 0.0f,
              "unit 2 controls %x %g", f2, throttle);
        CHECK(f1 == SH3UC_ORDER && orderX == -590000.0, "unit 1 controls %x %g", f1, orderX);
        CHECK(UnitFlags(kUnits[0]) == -1 && sh3mod::g_unitControls == 3, "controls %d", sh3mod::g_unitControls);
        {   // released before the simulation served it: the request goes with the control; taken again, it is back
            sh3mod::OverrideMatch anyCase = { 0, 0, 0, 0, 0, 0 };
            const sh3mod::OverrideClaim *z = sh3mod::FindOverride(SH3OV_WEATHER, anyCase);
            CHECK(z != 0, "no weather owner (zeta)");
            sh3mod::CurrentScope scope(z->mod);
            int rel = sh3mod::g_api.UnitRelease(kUnits[2], SH3UC_LEADER);
            int f = UnitFlags(kUnits[2]);
            CHECK(rel == SH3MOD_OK && f == (SH3UC_HOLD | SH3UC_WEAPONS_HOLD) && sh3mod::g_unitControls == 2,
                  "leader release %d: flags %x, controls %d", rel, f, sh3mod::g_unitControls);
            rel = sh3mod::g_api.GroupSetLeader(kUnits[2]);
            f = UnitFlags(kUnits[2]);
            CHECK(rel == SH3MOD_OK && f == (int)(SH3UC_HOLD | SH3UC_WEAPONS_HOLD | SH3UC_LEADER | SH3MOD_UC_LEADER_NOW)
                      && sh3mod::g_unitControls == 3, "leader again %d: flags %x, controls %d", rel, f,
                  sh3mod::g_unitControls);
        }
        s_leader = kUnits[2];                                   // the simulation hands the group over, and says so
        s_hook7.done(kUnits[2], SH3UC_LEADER);
        f2 = UnitFlags(kUnits[2]);
        CHECK(f2 == (SH3UC_HOLD | SH3UC_WEAPONS_HOLD | SH3UC_LEADER) && sh3mod::g_unitControls == 2,
              "unit 2 controls after the takeover %x (%d)", f2, sh3mod::g_unitControls);
        CHECK(s_props == 1, "props %d", s_props);
        SH3MOD_UI_CLICK(0x5f000001u)                            // zeta's
        SH3MOD_UI_CHECK(0x5f000002u, 1)                         // good's
        SH3MOD_UI_CLICK(0x12345678u)                            // nobody's: nothing
        CHECK(s_hook7.impact(kUnits[0], kUnits[2]) == 1 && s_hook7Off.impact(kUnits[0], 0) == 0, "impact listeners");
        s_hook7.impact(kUnits[0], 0);
        SH3MOD_UNITS_FRAME()                                    // nothing sank: the controls stay
        CHECK(sh3mod::g_unitControls == 2, "controls after a frame %d", sh3mod::g_unitControls);
        sh3mod::OverrideMatch any = { 0, 0, 0, 0, 0, 0 }, s1 = { SH3SCOPE_SIDE, 1, 0, 0, 0, 0 }, s2 = s1;
        s2.side = 2;
        const sh3mod::OverrideClaim *w = sh3mod::FindOverride(SH3OV_WEATHER, any);
        const sh3mod::OverrideClaim *a1 = sh3mod::FindOverride(SH3OV_UNIT_AI, s1);
        CHECK(w && !strcmp(w->mod->id, "zeta") && w->callbacksSize == sizeof(SH3WeatherProvider), "weather owner");
        CHECK(a1 && a1->mod == w->mod, "unit AI side 1 owner");
        CHECK(!sh3mod::FindOverride(SH3OV_UNIT_AI, s2), "clash's released side-2 claim still answers");
        CHECK(!sh3mod::FindOverride(SH3OV_UNIT_AI, any), "a side claim answered a case without a side");
        {   // step 5A: a scoped role's owner per unit (cached), through the game's macro
            sh3mod::OverrideMatch u1 = { SH3SCOPE_SIDE | SH3SCOPE_UNITS, 1, 0, kUnits[1], 0, 0 }, u2 = u1;
            u2.side = 2;
            u2.unit = kUnits[2];
            CHECK(sh3mod::OwnerFor(SH3OV_UNIT_AI, u1) == a1 && sh3mod::OwnerFor(SH3OV_UNIT_AI, u1) == a1,
                  "the side-1 unit's owner (cached)");
            CHECK(!sh3mod::OwnerFor(SH3OV_UNIT_AI, u2) && !sh3mod::OwnerFor(SH3OV_UNIT_AI, u2), "a side-2 unit has an owner");
            SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_UNITS, 1, 0, kUnits[1], 0, 0 };
            CHECK(SH3MOD_OWNED(SH3OV_UNIT_AI) && SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, 1, 0, 0) == SH3MOD_DEFAULT,
                  "a role without game code answered");
            CHECK(s_hook7.overrideAt(SH3OV_UNIT_AI, &m) == SH3MOD_DEFAULT && s_hook7Off.overrideAt(SH3OV_UNIT_AI, &m)
                      == SH3MOD_DEFAULT, "the DLL route of a scoped call");
            s_rand[0] = Rand("zeta", 0);              // GetRandom: drawn before the save s1
            s_rand[1] = Rand("zeta", 0);
            s_rand[2] = Rand("zeta", 5);
            CHECK(s_rand[0] != s_rand[1] && s_rand[0] != s_rand[2] && Rand("good", 0) != s_rand[0],
                  "random streams %08x %08x %08x", s_rand[0], s_rand[1], s_rand[2]);
        }
        {   // step 5A: rounds.  Handles through the DLL route and the host's; the launch event; the data; the end
            SH3Round r1 = s_hook7.round(&s_ammo[0], SH3WK_TORPEDO, kUnits[2]);
            CHECK(r1 == 1 && s_hook7.round(&s_ammo[0], SH3WK_TORPEDO, kUnits[2]) == r1 && sh3mod::g_rounds == 1
                      && s_hook7Off.round(&s_ammo[1], SH3WK_TORPEDO, 0) == 0, "round handle %u (%d)", r1,
                  sh3mod::g_rounds);
            SH3Round r2 = sh3mod::RoundOf(&s_ammo[1], SH3WK_DEPTH_CHARGE_RACK, kUnits[1]);
            CHECK(r2 == 2 && sh3mod::g_rounds == 2, "second round %u (%d)", r2, sh3mod::g_rounds);
            SH3EvRoundLaunched launched = { sizeof(launched), SH3WK_TORPEDO, r1, kUnits[2], 100.0, 200.0, -3.0f, 0.0f };
            sh3mod::Raise(SH3EV_ROUND_LAUNCHED, &launched);
            sh3mod::ModRecord *z = ModById("zeta");
            CHECK(z != 0, "no zeta");
            if (z) {
                sh3mod::CurrentScope scope(z);
                SH3RoundInfo ri = { sizeof(ri), 0, 0, 0 };
                char b[8];
                sh3u32 n = 0;
                int q = sh3mod::g_api.GetRound(r2, &ri);
                CHECK(q == SH3MOD_OK && ri.round == r2 && ri.kind == SH3WK_DEPTH_CHARGE_RACK && ri.owner == kUnits[1],
                      "GetRound %d %u %d %08x", q, ri.round, ri.kind, ri.owner);
                CHECK(sh3mod::g_api.SetRoundData(r2, "k", "abc", 3) == SH3MOD_OK
                          && sh3mod::g_api.GetRoundData(r2, "k", b, sizeof(b), &n) == SH3MOD_OK && n == 3
                          && !memcmp(b, "abc", 3), "round data %u", n);
                CHECK(sh3mod::g_api.GetRoundData(r1, "fuse", b, sizeof(b), &n) == SH3MOD_E_NOTFOUND,
                      "good's round data seen by zeta");
                CHECK(sh3mod::g_api.SetRoundData(r1, "no key", "x", 1) == SH3MOD_E_INVALID
                          && sh3mod::g_api.SetRoundData(99, "k", "x", 1) == SH3MOD_E_NOTFOUND, "bad round data");
            }
            s_hook7.roundGone(&s_ammo[1]);          // its destructor ran: the handle and its data go
            if (z) {
                sh3mod::CurrentScope scope(z);
                SH3RoundInfo ri = { sizeof(ri), 0, 0, 0 };
                sh3u32 n = 0;
                CHECK(sh3mod::g_api.GetRound(r2, &ri) == SH3MOD_E_NOTFOUND
                          && sh3mod::g_api.GetRoundData(r2, "k", 0, 0, &n) == SH3MOD_E_NOTFOUND, "a gone round answers");
            }
            SH3Round r3 = sh3mod::RoundOf(&s_ammo[1], SH3WK_HEDGEHOG, kUnits[1]);
            CHECK(sh3mod::g_rounds == 2 && r3 == 3, "a round at a gone round's address: %u (%d)", r3, sh3mod::g_rounds);
        }
        // (5B: a set tunable wins over the site's value: zeta set Test.Count 5 at the mission's start)
        CHECK(SH3MOD_TUNABLE(1, 7.0) == 5.0 && sh3mod::g_tunablesSet == 4, "a set tunable over the site's value (%d set)",
              sh3mod::g_tunablesSet);
        CHECK(SH3MOD_TUNABLE(0, 0.0) == 30000.0 && SH3MOD_TUNABLE(1, 5.0) == 5.0 && SH3MOD_TUNABLE(2, 0.0) == 1.5
                  && SH3MOD_TUNABLE(3, 0.0) == 20.0, "tunables %g %g %g %g", SH3MOD_TUNABLE(0, 0.0),
              SH3MOD_TUNABLE(1, 5.0), SH3MOD_TUNABLE(2, 0.0), SH3MOD_TUNABLE(3, 0.0));
    }
    // WP4: good capped the time compression at mission start; the host applies the cap with the game's causes
    SH3MOD_TIME_CAPS()
    CHECK(sh3mod::g_keyBindings == 2, "active key bindings %d, expected 2", sh3mod::g_keyBindings);
    {
        s_keys[0x11] = 1; s_keys[0x78] = 1;                     // Ctrl+F9 goes down: zeta's "pause"
        SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
        s_keys[0x11] = 3; s_keys[0x78] = 3;                     // held: no second event
        SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
        s_keys[0x11] = 2; s_keys[0x78] = 2;                     // released
        s_keys[0x10] = 1; s_keys['M'] = 1;                      // Shift+M: good's "map" ([ModKeys] in the ini)
        s_keyboardFree = false;                                 // a text field has the keyboard: nothing
        SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
        s_keyboardFree = true;
        SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
        s_keys[0x10] = 0; s_keys['M'] = 1;                      // M goes down again without Shift: no binding
        SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
        memset(s_keys, 0, sizeof(s_keys));
    }
    SH3MOD_EV_COMMAND(12, "Interior fore camera", 1, -2, 3)
    SH3MOD_EV_COMMAND(99, (const char *)0, 0, 0, 0)
    {   // step 5A A4: the career and its data in a career patrol (the file is written at the patrol's end)
        sh3mod::ModRecord *z = ModById("zeta");
        if (z) {
            sh3mod::CurrentScope scope(z);
            SH3CareerInfo ci;
            memset(&ci, 0x55, sizeof(ci));
            ci.size = sizeof(ci);
            int rc = sh3mod::g_api.GetCareer(&ci);
            CHECK(rc == SH3MOD_OK && !strcmp(ci.captain, "Test Kapitan") && !strcmp(ci.boat, "U-48")
                      && ci.boatNumber == 48 && ci.flotilla == 0x387 && !strcmp(ci.baseName, "Kiel") && ci.rank == 11
                      && ci.renown == 1234.5f && ci.patrol == 3 && !strcmp(ci.folder, s_careerFolder),
                  "GetCareer %d: '%s' '%s' %d %x '%s' %d %g %d", rc, ci.captain, ci.boat, ci.boatNumber, ci.flotilla,
                  ci.baseName, ci.rank, ci.renown, ci.patrol);
            ci.size = 8;
            CHECK(sh3mod::g_api.GetCareer(&ci) == SH3MOD_E_INVALID, "GetCareer with a short size");
        }
        std::string v;
        CHECK(CareerGet("zeta", "plan", &v) == SH3MOD_E_NOTFOUND, "career data before any was put");
        CHECK(CareerPut("zeta", "plan", "convoy 3") == SH3MOD_OK && CareerPut("zeta", "tally", "7") == SH3MOD_OK
                  && CareerPut("good", "plan", "good's") == SH3MOD_OK, "PutCareerData refused");
        CHECK(CareerGet("zeta", "plan", &v) == SH3MOD_OK && v == "convoy 3", "zeta's career data '%s'", v.c_str());
        CHECK(CareerGet("good", "plan", &v) == SH3MOD_OK && v == "good's", "good's career data '%s'", v.c_str());
        CHECK(CareerPut("zeta", "@host", "x") == SH3MOD_E_INVALID, "a career data key of the host's");
        CHECK(!CareerFile(), "the career data written before the patrol's end");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5A A5: the AI queries pass the game's answers on
        sh3mod::CurrentScope scope(z);
        SH3AIContact c;
        memset(&c, 0x55, sizeof(c));
        c.size = sizeof(c);
        int rc = sh3mod::g_api.GetAIContact(kUnits[1], 0, &c);
        CHECK(rc == SH3MOD_OK && c.unit == kUnits[1] && c.target == kUnits[0] && c.flags == (SH3AIC_HYDROPHONE | SH3AIC_NEW)
                  && c.level == 2 && c.rate[SH3AIS_HYDROPHONE] == 0.75f && c.rate[SH3AIS_LOOKOUT] == 0.0f
                  && c.z == 6001000.0 && c.range == 1800.0f && c.reserved == 0.0f,
              "GetAIContact %d: %08x flags %x level %d", rc, c.target, c.flags, c.level);
        CHECK(sh3mod::g_api.GetAIContact(kUnits[1], 1, &c) == SH3MOD_E_NOTFOUND
                  && sh3mod::g_api.GetAIContact(kUnits[2], 0, &c) == SH3MOD_E_UNSUPPORTED
                  && sh3mod::g_api.GetAIContact(0x7777u, 0, &c) == SH3MOD_E_NOTFOUND, "GetAIContact's refusals");
        SH3AIState s;
        memset(&s, 0x55, sizeof(s));
        s.size = sizeof(s);
        rc = sh3mod::g_api.GetAIState(kUnits[1], &s);
        CHECK(rc == SH3MOD_OK && s.unit == kUnits[1] && s.kind == SH3AIK_ESCORT && s.skill == 0.6f && s.contacts == 1
                  && s.target == kUnits[0] && s.order == SH3AIO_SEARCH && s.orders == 2 && s.groupKind == 3
                  && s.groupLeader == 1 && s.depthCharges == 30 && s.guns == 0 && s.evading == 0,
              "GetAIState %d: kind %d order %d group %d", rc, s.kind, s.order, s.groupKind);
        CHECK(sh3mod::g_api.GetAIState(kUnits[2], &s) == SH3MOD_E_UNSUPPORTED, "GetAIState of a unit without a commander");
        s.size = 8;
        CHECK(sh3mod::g_api.GetAIState(kUnits[1], &s) == SH3MOD_E_INVALID, "GetAIState with a short size");
        {   // 5D D1: GetSensor passes the game's answers on; SH3F_SENSOR_AVAILABLE (zeta's: the player's hydrophone deaf)
            SH3SensorInfo si;
            memset(&si, 0x55, sizeof(si));
            si.size = sizeof(si);
            int rc = sh3mod::g_api.GetSensor(kUnits[0], 1, &si);
            CHECK(rc == SH3MOD_OK && si.size == sizeof(si) && si.kind == SH3SK_HYDROPHONE && si.player == 1 && si.slot == 3
                      && si.available == 1 && si.maxRange == 6000.0f && si.efficiency == 0.75f && si.minBearing == 0.0f
                      && si.sweepArc == 0.0f, "GetSensor %d: kind %d slot %d range %g", rc, si.kind, si.slot, si.maxRange);
            rc = sh3mod::g_api.GetSensor(kUnits[1], 0, &si);
            CHECK(rc == SH3MOD_OK && si.kind == SH3SK_SONAR && si.player == 0 && si.maxBearing == 180.0f
                      && si.efficiency == 0.0f, "GetSensor (AI) %d: kind %d", rc, si.kind);
            CHECK(sh3mod::g_api.GetSensor(kUnits[0], 2, &si) == SH3MOD_E_NOTFOUND
                      && sh3mod::g_api.GetSensor(kUnits[2], 0, &si) == SH3MOD_E_UNSUPPORTED
                      && sh3mod::g_api.GetSensor(0x7777u, 0, &si) == SH3MOD_E_NOTFOUND
                      && sh3mod::g_api.GetSensor(kUnits[0], -1, &si) == SH3MOD_E_INVALID, "GetSensor's refusals");
            si.size = 8;
            CHECK(sh3mod::g_api.GetSensor(kUnits[0], 0, &si) == SH3MOD_E_INVALID, "GetSensor with a short size");
            SH3CtxSensorAvailable a = { sizeof(a), SH3SK_HYDROPHONE, 1, kUnits[0], 3, -12.0f, 0 };
            int deaf = sh3mod::FilterI32(SH3F_SENSOR_AVAILABLE, &a, 1);
            a.player = 0;
            int ai = sh3mod::FilterI32(SH3F_SENSOR_AVAILABLE, &a, 1);
            a.player = 1;
            a.kind = SH3SK_VISUAL;
            int lookout = sh3mod::FilterI32(SH3F_SENSOR_AVAILABLE, &a, 0);
            CHECK(deaf == 0 && ai == 1 && lookout == 0, "SH3F_SENSOR_AVAILABLE: %d %d %d", deaf, ai, lookout);
            // SH3F_CONTACT_REPORT (zeta's: the bearing +365, the TDC's range -1, the angle not a number, the speed +1;
            // elsewhere the range doubled): the bearing wraps, a negative range is 0, only the site's fields count
            float tdc[4] = { 350.0f, 1000.0f, 30.0f, 8.0f };
            sh3mod::ContactReport(SH3CR_TDC, &s_fakeContact, tdc, SH3CRF_BEARING | SH3CRF_RANGE | SH3CRF_AOB | SH3CRF_SPEED);
            float rep[4] = { 10.0f, 2500.0f, 0.0f, 0.0f };
            sh3mod::ContactReport(SH3CR_NEW_CONTACT, &s_fakeContact, rep, SH3CRF_BEARING | SH3CRF_RANGE);
            float brg[4] = { 90.0f, 400.0f, 5.0f, 6.0f };
            sh3mod::ContactReport(SH3CR_TDC, 0, brg, SH3CRF_BEARING);
            CHECK(tdc[0] == 355.0f && tdc[1] == 0.0f && tdc[2] == 30.0f && tdc[3] == 9.0f && rep[0] == 15.0f
                      && rep[1] == 5000.0f && rep[3] == 0.0f && brg[0] == 95.0f && brg[1] == 400.0f && brg[3] == 6.0f,
                  "SH3F_CONTACT_REPORT: %g %g %g %g / %g %g %g / %g %g %g", tdc[0], tdc[1], tdc[2], tdc[3], rep[0], rep[1],
                  rep[3], brg[0], brg[1], brg[3]);
            // 5D D2 part 1: zeta's pistol (+50 m arming) and reload (halved) filters; a torpedo's hit to the listeners
            SH3CtxTorpedoFailure fc = { sizeof(fc), 0x2a, kUnits[0], 7, 1 };
            SH3TorpedoPistol pistol = { 400.0f, { 0.087f, 1.0f, 0.0f, 0.0f }, { 0.125f, 0.0025f, 0.0f, 0.0f }, 0.0125f, 1 };
            sh3mod::FilterValue(SH3F_TORPEDO_FAILURE, &fc, &pistol, sizeof(pistol));
            SH3CtxReloadTime rt = { sizeof(rt), SH3RS_TUBE, SH3WK_TORPEDO, kUnits[0], 0, 0.8f };
            float reload = sh3mod::FilterF32(SH3F_RELOAD_TIME, &rt, 600.0f);
            CHECK(pistol.armDistance == 450.0f && pistol.dudChance[1] == 0.0025f && pistol.magnetic == 1 && reload == 300.0f,
                  "SH3F_TORPEDO_FAILURE / SH3F_RELOAD_TIME: %g %g", pistol.armDistance, reload);
            SH3EvTorpedoHit th = { sizeof(th), SH3TH_DETONATED, SH3TC_MAGNETIC, 0x2a, kUnits[0], kUnits[1], -597600.0,
                                   6000000.0, -4.0f, 0.25f, 0.75f, 0.0f };
            sh3mod::Raise(SH3EV_TORPEDO_HIT, &th);
            th.kind = SH3TH_DUD;
            th.cause = SH3TC_CONTACT;
            th.damageAfter = 0.25f;
            th.impactCos = 0.5f;
            sh3mod::Raise(SH3EV_TORPEDO_HIT, &th);
            // 5D D3: zeta's air strike filters (the chance doubled, two more aircraft)
            SH3CtxAirStrikeOdds oc = { sizeof(oc), SH3AO_RADIO, SH3AL_ENEMY, SH3_NO_UNIT, SH3_NO_UNIT, 0.05f, 0.25f };
            float odds = sh3mod::FilterF32(SH3F_AIRSTRIKE_ODDS, &oc, 0.25f);
            SH3AirPair sp;
            memset(&sp, 0, sizeof(sp));
            sp.size = sizeof(sp);
            int planes = sh3mod::FilterI32(SH3F_AIRSTRIKE_SIZE, &sp, 4);
            CHECK(odds == 0.5f && planes == 6, "SH3F_AIRSTRIKE_ODDS / SIZE: %g %d", odds, planes);
            // 5E E2 part 3: zeta's order filter (a knot more; a station order dropped), its top speed (10 kn: MIN of
            // the proposals), and SH3EV_AI_STATE through the DLLs' link: raised on a change only (zeta counts them)
            SH3CtxAIOrder ao = { sizeof(ao), kUnits[1], 2 };
            SH3AIOrderEntry oe = { SH3AO_GO, 6.0f, 300.0f, 0.0f, 1000.0, 2000.0 };
            sh3mod::FilterValue(SH3F_AI_ORDER, &ao, &oe, sizeof(oe));
            SH3AIOrderEntry ow = { SH3AO_STATION, 0.0f, 600.0f, 0.0f, 0.0, 0.0 };
            sh3mod::FilterValue(SH3F_AI_ORDER, &ao, &ow, sizeof(ow));
            SH3CtxUnitMaxSpeed ms = { sizeof(ms), kUnits[1], SH3AIK_ESCORT, 0.0f, 0.0f };
            float top = sh3mod::FilterF32(SH3F_UNIT_MAX_SPEED, &ms, 30.0f);
            CHECK(oe.kind == SH3AO_GO && oe.speed == 7.0f && oe.value == 300.0f && oe.x == 1000.0 && ow.kind == 0
                      && top == 10.0f, "SH3F_AI_ORDER / SH3F_UNIT_MAX_SPEED: %d %g %d %g", oe.kind, oe.speed, ow.kind, top);
            const SH3ModHostLink *hl = SH3Mod_GetHost();
            SH3EvAIState as = { sizeof(as), kUnits[1], SH3AIST_PATROL, 0, SH3_NO_UNIT, 0, SH3AIO_NONE };
            hl->Raise(SH3EV_AI_STATE, &as);
            hl->Raise(SH3EV_AI_STATE, &as);
            as.state = SH3AIST_ATTACK;
            as.target = kUnits[0];
            as.groupKind = 1;
            as.order = SH3AIO_TURN_AWAY;
            as.previous = 7;                // (the host's own, whatever the sim sends)
            hl->Raise(SH3EV_AI_STATE, &as);
            hl->Raise(SH3EV_AI_STATE, &as);
            // 5E E3 part 1: zeta's damage filters (hits halved, groundings three times the force; MULTIPLY: the
            // others keep the value's bits), and SH3EV_DAMAGE through the DLLs' link
            SH3CtxDamage dc = { sizeof(dc), kUnits[1], SH3DK_HIT, 0.25f, 40.0f };
            float dk = sh3mod::FilterF32(SH3F_DAMAGE, &dc, 1.0f);
            dc.kind = SH3DK_PRESSURE;
            float dp = sh3mod::FilterF32(SH3F_DAMAGE, &dc, 1.0f);
            SH3CtxCollision cc = { sizeof(cc), kUnits[1], SH3_NO_UNIT, SH3CK_GROUND, 5000.0f };
            float cg = sh3mod::FilterF32(SH3F_COLLISION_DAMAGE, &cc, 2.5f);
            cc.kind = SH3CK_SHIP;
            cc.other = kUnits[0];
            float cs = sh3mod::FilterF32(SH3F_COLLISION_DAMAGE, &cc, 2.5f);
            CHECK(dk == 0.5f && dp == 1.0f && cg == 7.5f && cs == 2.5f, "SH3F_DAMAGE / SH3F_COLLISION_DAMAGE: %g %g %g %g",
                  dk, dp, cg, cs);
            SH3EvDamage de = { sizeof(de), kUnits[1], SH3DK_HIT, 0.25f, 0.5f, 20.0f };
            hl->Raise(SH3EV_DAMAGE, &de);
            // SpawnAirStrike: queued (the seed from the mod's stream), made at the next logic step with SH3EV_AIRSTRIKE
            int ok = sh3mod::g_api.SpawnAirStrike(kUnits[1], 1, 6, kUnits[0]);
            int e1 = sh3mod::g_api.SpawnAirStrike(kUnits[1], 0, 0, kUnits[0]);
            int e2 = sh3mod::g_api.SpawnAirStrike(kUnits[1], 0, 4, kUnits[1]);
            int e3 = sh3mod::g_api.SpawnAirStrike(kUnits[2], 0, 4, kUnits[0]);
            int e4 = sh3mod::g_api.SpawnAirStrike(0x77, 0, 4, kUnits[0]);
            int e5 = sh3mod::g_api.SpawnAirStrike(kUnits[1], 2, 4, kUnits[0]);
            CHECK(ok == SH3MOD_OK && e1 == SH3MOD_E_INVALID && e2 == SH3MOD_E_INVALID && e3 == SH3MOD_E_UNSUPPORTED
                      && e4 == SH3MOD_E_NOTFOUND && e5 == SH3MOD_E_INVALID && sh3mod::g_airQueued == 1 && s_airMade == 0,
                  "SpawnAirStrike: %d %d %d %d %d %d", ok, e1, e2, e3, e4, e5);
            sh3mod::AirSpawnRun();
            CHECK(s_airMade == 1 && s_airSeed != 0 && sh3mod::g_airQueued == 0, "the queued strike: %d", s_airMade);
            sh3mod::g_api.SpawnAirStrike(kUnits[1], 0, 2, kUnits[2]);
            sh3mod::AirStrikesMission();
            sh3mod::AirSpawnRun();
            CHECK(s_airMade == 1, "a strike queued across a mission's end was made");
            {   // 5F F2: SpawnGroup, RemoveGroup, SetRoute (queued to the logic step, reported by SH3EV_CAMPAIGN_ACTION),
                // GetRandomGroup (the error count kept: the mods log takes 50 per mod)
                sh3mod::ModRecord *cm = sh3mod::Current();
                int cmErrors = cm ? cm->errors : 0;
                CHECK(sh3mod::g_api.OnEvent(SH3EV_CAMPAIGN_ACTION, OnCampaignAction, 0) == SH3MOD_OK, "OnEvent(CAMPAIGN_ACTION)");
                SH3SpawnUnit su[3] = { { sizeof(SH3SpawnUnit), "C2Cargo", -1, -1, 0.0f, 0.0f },
                                       { sizeof(SH3SpawnUnit), 0, 3, 2, 0.0f, 0.0f },
                                       { sizeof(SH3SpawnUnit), "Flower", -1, 4, 0.0f, 0.0f } };
                SH3RoutePoint rp[2] = { { 1000.0, 2000.0, 8.0f, 0.0f }, { 5000.0, 9000.0, 6.0f, 200.0f } };
                SH3SpawnGroup sg;
                memset(&sg, 0, sizeof(sg));
                sg.size = sizeof(sg);
                sg.name = "HX 99";
                sg.country = "British";
                sg.side = 1;
                sg.formation = SH3FM_CONVOY;
                sg.x = -600000.0;
                sg.z = 6000000.0;
                sg.heading = 90.0f;
                sg.speed = 7.0f;
                sg.unitCount = 3;
                sg.units = su;
                sg.pointCount = 2;
                sg.route = rp;
                sh3u32 tk1 = 0, tk2 = 0, tk3 = 0, tk4 = 0, tkx = 0;
                int g0 = sh3mod::g_api.SpawnGroup(&sg, &tk1);
                sg.country = "Atlantis";
                int g1 = sh3mod::g_api.SpawnGroup(&sg, &tkx);
                sg.country = "British";
                sg.speed = 99.0f;
                int g2 = sh3mod::g_api.SpawnGroup(&sg, &tkx);
                sg.speed = 7.0f;
                int g3 = sh3mod::g_api.SpawnGroup(&sg, &tkx);       // (the name is queued already)
                su[1].type = 50;
                sg.name = 0;
                int g4 = sh3mod::g_api.SpawnGroup(&sg, &tkx);
                su[1].type = 3;
                int g5 = sh3mod::g_api.SpawnGroup(&sg, &tk2);       // ("ModGroup<ticket>")
                int r0 = sh3mod::g_api.RemoveGroup(kUnits[1], &tk3);
                int r1 = sh3mod::g_api.RemoveGroup(kUnits[0], &tkx);
                int r2 = sh3mod::g_api.RemoveGroup(0x77, &tkx);
                int q0 = sh3mod::g_api.SetRoute(kUnits[2], rp, 2, SH3RT_KEEP_AT_END, &tk4);
                int q1 = sh3mod::g_api.SetRoute(kUnits[2], rp, 2, SH3RT_KEEP_AT_END | SH3RT_DELETE_AT_END, &tkx);
                int q2 = sh3mod::g_api.SetRoute(kUnits[2], rp, 65, 0, &tkx);
                CHECK(g0 == SH3MOD_OK && g1 == SH3MOD_E_INVALID && g2 == SH3MOD_E_INVALID && g3 == SH3MOD_E_INVALID
                          && g4 == SH3MOD_E_INVALID && g5 == SH3MOD_OK && r0 == SH3MOD_OK && r1 == SH3MOD_E_INVALID
                          && r2 == SH3MOD_E_NOTFOUND && q0 == SH3MOD_OK && q1 == SH3MOD_E_INVALID && q2 == SH3MOD_E_INVALID
                          && tk1 && tk2 && tk3 && tk4 && tk1 != tk2 && tk3 != tk4 && sh3mod::g_campaignQueued == 4
                          && s_spawnMade == 0 && tkx == 0,
                      "SpawnGroup %d %d %d %d %d %d, RemoveGroup %d %d %d, SetRoute %d %d %d (%d queued)", g0, g1, g2, g3,
                      g4, g5, r0, r1, r2, q0, q1, q2, sh3mod::g_campaignQueued);
                sh3mod::CampaignRun();
                char tkName[32];
                sprintf(tkName, "ModGroup%u", tk2);
                CHECK(s_spawnMade == 2 && s_removed == 1 && s_routeN == 2 && s_routeFlags == SH3RT_KEEP_AT_END
                          && s_campActions == 4 && s_campActionOk == 4 && strcmp(s_spawnName, tkName) == 0
                          && sh3mod::g_campaignQueued == 0,
                      "the campaign actions: %d %d %d %u, events %d / %d, '%s'", s_spawnMade, s_removed, s_routeN,
                      s_routeFlags, s_campActions, s_campActionOk, s_spawnName);
                sg.name = "HX 100";
                int g6 = sh3mod::g_api.SpawnGroup(&sg, &tkx);
                sh3mod::CampaignActionsMission();
                sh3mod::CampaignRun();
                CHECK(g6 == SH3MOD_OK && s_spawnMade == 2 && s_campActions == 5 && s_campActionState == 1,
                      "a spawn queued across a mission's end: %d %d %d %d", g6, s_spawnMade, s_campActions, s_campActionState);
                SH3RandomGroupInfo rgi;
                rgi.size = sizeof(rgi);
                int gr0 = sh3mod::g_api.GetRandomGroup(1, &rgi);
                int gr1 = sh3mod::g_api.GetRandomGroup(2, &rgi);
                int gr2 = sh3mod::g_api.GetRandomGroup(-1, &rgi);
                CHECK(gr0 == SH3MOD_OK && rgi.count == 2 && strcmp(rgi.name, "Patrol") == 0 && gr1 == SH3MOD_E_NOTFOUND
                          && gr2 == SH3MOD_E_INVALID, "GetRandomGroup: %d %d %d", gr0, gr1, gr2);
                if (cm)
                    cm->errors = cmErrors;
            }
            // 5E E2: the AI actions: queued for the unit's commander, taken in order, dropped after a few frames
            int t0 = sh3mod::g_api.UnitSetTarget(kUnits[1], kUnits[2]);
            int t1 = sh3mod::g_api.UnitSetTarget(kUnits[1], kUnits[1]);
            int t2 = sh3mod::g_api.UnitSetTarget(kUnits[1], 0x77);
            int d0 = sh3mod::g_api.UnitDropCharges(kUnits[1], 50.0f);
            int d1 = sh3mod::g_api.UnitDropCharges(kUnits[1], -5.0f);
            int k0 = sh3mod::g_api.UnitThrowCharges(kUnits[1], 30.0f, 0.0f);
            int h0 = sh3mod::g_api.UnitFireHedgehog(kUnits[0]);
            int b0 = sh3mod::g_api.UnitReleaseBombs(kUnits[1], 0);
            int s0 = sh3mod::g_api.UnitStarShell(kUnits[2], -600500.0, 6001000.0);
            CHECK(t0 == SH3MOD_OK && t1 == SH3MOD_E_INVALID && t2 == SH3MOD_E_NOTFOUND && d0 == SH3MOD_OK
                      && d1 == SH3MOD_E_INVALID && k0 == SH3MOD_E_INVALID && h0 == SH3MOD_E_UNSUPPORTED
                      && b0 == SH3MOD_E_UNSUPPORTED && s0 == SH3MOD_OK && sh3mod::g_unitCommands == 3,
                  "the AI actions: %d %d %d, %d %d, %d, %d, %d, %d (%d queued)", t0, t1, t2, d0, d1, k0, h0, b0, s0,
                  sh3mod::g_unitCommands);
            SH3ModUnitCommand uc1, uc2, uc3;
            int c1 = sh3mod::UnitCommandOf(kUnits[1], &uc1);
            int c2 = sh3mod::UnitCommandOf(kUnits[1], &uc2);
            int c3 = sh3mod::UnitCommandOf(kUnits[1], &uc3);
            CHECK(c1 == SH3MOD_OK && uc1.kind == SH3MOD_CMD_TARGET && uc1.target == kUnits[2] && c2 == SH3MOD_OK
                      && uc2.kind == SH3MOD_CMD_DROP_CHARGES && uc2.depth == 50.0f && c3 == SH3MOD_E_NOTFOUND
                      && sh3mod::g_unitCommands == 1,
                  "the commands taken: %d %d %d, %d %d", c1, uc1.kind, c2, uc2.kind, c3);
            for (int f = 0; f < 9; f++)
                sh3mod::UnitsFrame();
            CHECK(sh3mod::g_unitCommands == 0, "a command nobody took is dropped (%d)", sh3mod::g_unitCommands);
            // 5E E2 part 2: UnitOrders (one command per order, the first replacing), GroupTask.  (The errors below
            // are not counted against the caller's 50 logged ones: later checks look for its log lines.)
            int errCode;
            sh3mod::ModRecord *errMod = sh3mod::Caller(&errCode);
            int errBefore = errMod ? errMod->errors : 0;
            SH3AIOrderEntry ord[3];
            memset(ord, 0, sizeof(ord));
            ord[0].kind = SH3AO_GO;
            ord[0].speed = 12.0f;
            ord[0].value = 300.0f;
            ord[0].x = -600000.0;
            ord[0].z = 6000000.0;
            ord[1].kind = SH3AO_ZIGZAG;
            ord[1].speed = 10.0f;
            ord[1].value = 600.0f;
            ord[1].side = 1.0f;
            ord[2].kind = SH3AO_FOLLOW;
            SH3AIOrderEntry bad = ord[1];
            bad.side = 0.0f;
            int o0 = sh3mod::g_api.UnitOrders(kUnits[1], ord, 3, 0);
            int o1 = sh3mod::g_api.UnitOrders(kUnits[1], &bad, 1, SH3AO_APPEND);
            int o2 = sh3mod::g_api.UnitOrders(kUnits[1], ord, 17, 0);
            int o3 = sh3mod::g_api.UnitOrders(kUnits[1], 0, 0, 0);
            int o4 = sh3mod::g_api.UnitOrders(kUnits[1], 0, 0, SH3AO_APPEND);
            int o5 = sh3mod::g_api.UnitOrders(kUnits[0], ord, 1, 0);
            CHECK(o0 == SH3MOD_OK && o1 == SH3MOD_E_INVALID && o2 == SH3MOD_E_INVALID && o3 == SH3MOD_OK
                      && o4 == SH3MOD_OK && o5 == SH3MOD_E_UNSUPPORTED && sh3mod::g_unitCommands == 4,
                  "UnitOrders: %d %d %d %d %d %d (%d queued)", o0, o1, o2, o3, o4, o5, sh3mod::g_unitCommands);
            SH3ModUnitCommand ocs[4];
            memset(ocs, 0, sizeof(ocs));
            for (int k = 0; k < 4; k++)
                sh3mod::UnitCommandOf(kUnits[1], &ocs[k]);
            CHECK(ocs[0].kind == SH3MOD_CMD_ORDER && ocs[0].count == (SH3AO_GO | SH3MOD_ORDER_REPLACE)
                      && ocs[0].depth == 12.0f && ocs[0].range == 300.0f && ocs[0].x == -600000.0
                      && ocs[1].count == SH3AO_ZIGZAG && ocs[1].side == 1.0f && ocs[2].count == SH3AO_FOLLOW
                      && ocs[3].kind == SH3MOD_CMD_ORDER && ocs[3].count == SH3MOD_ORDER_REPLACE,
                  "the order commands: %d %d %d %d", ocs[0].count, ocs[1].count, ocs[2].count, ocs[3].count);
            int g0 = sh3mod::g_api.GroupTask(kUnits[1], kUnits[2], SH3AT_HUNT);
            int g1 = sh3mod::g_api.GroupTask(kUnits[1], kUnits[2], 5);
            int g2 = sh3mod::g_api.GroupTask(kUnits[1], 0x77, SH3AT_SEARCH);
            SH3ModUnitCommand gc;
            int gt = sh3mod::UnitCommandOf(kUnits[1], &gc);
            CHECK(g0 == SH3MOD_OK && g1 == SH3MOD_E_INVALID && g2 == SH3MOD_E_NOTFOUND && gt == SH3MOD_OK
                      && gc.kind == SH3MOD_CMD_GROUP_TASK && gc.target == kUnits[2] && gc.count == SH3AT_HUNT,
                  "GroupTask: %d %d %d, %d", g0, g1, g2, gt);
            // the guns' target (a control; a 0.3 struct gets it too), its end when the target sinks; UnitFlyTo is
            // an aircraft's
            int f0 = sh3mod::g_api.UnitFireGuns(kUnits[1], kUnits[0]);
            int f1 = sh3mod::g_api.UnitFireGuns(kUnits[1], kUnits[1]);
            int f2 = sh3mod::g_api.UnitFireGuns(kUnits[1], 0x77);
            int y0 = sh3mod::g_api.UnitFlyTo(kUnits[1], -600000.0, 6000000.0, 500.0f, 150.0f, 300.0f);
            SH3UnitControl ucx;
            memset(&ucx, 0, sizeof(ucx));
            ucx.size = 112;
            int q0 = sh3mod::g_api.GetUnitControl(kUnits[1], &ucx);
            SH3ModUnitControl mcx;
            int q1 = sh3mod::UnitControlOf(kUnits[1], &mcx);
            CHECK(f0 == SH3MOD_OK && f1 == SH3MOD_E_INVALID && f2 == SH3MOD_E_NOTFOUND && y0 == SH3MOD_E_UNSUPPORTED
                      && q0 == SH3MOD_OK && (ucx.flags & SH3UC_GUNS) && ucx.gunTarget == kUnits[0] && q1 == SH3MOD_OK
                      && (mcx.flags & SH3UC_GUNS) && mcx.gunTarget == kUnits[0],
                  "UnitFireGuns: %d %d %d, UnitFlyTo %d, %d %x", f0, f1, f2, y0, q0, ucx.flags);
            s_sunk = kUnits[0];             // (the player's boat: no unit control of its own to end)
            sh3mod::UnitsFrame();
            s_sunk = SH3_NO_UNIT;
            memset(&mcx, 0, sizeof(mcx));
            int q2 = sh3mod::UnitControlOf(kUnits[1], &mcx);
            CHECK(q2 == SH3MOD_E_NOTFOUND || !(mcx.flags & SH3UC_GUNS), "the guns' target sank: %d %x", q2,
                  mcx.flags);
            // 5E E3 part 3: the damage zones
            SH3ZoneInfo zi, zx;
            memset(&zi, 0x55, sizeof(zi));
            zi.size = sizeof(zi);
            zx = zi;
            int z0 = sh3mod::g_api.GetZone(kUnits[2], 2, &zi);
            int z1 = sh3mod::g_api.GetZone(kUnits[2], 4, &zx);
            int z2 = sh3mod::g_api.GetZone(kUnits[1], 0, &zx);
            int z3 = sh3mod::g_api.GetZone(kUnits[2], -1, &zx);
            zx.size = 8;
            int z4 = sh3mod::g_api.GetZone(kUnits[2], 0, &zx);
            CHECK(z0 == SH3MOD_OK && zi.size == sizeof(zi) && zi.unit == kUnits[2] && zi.index == 2 && zi.count == 4
                      && zi.type == 5 && zi.category == 1 && zi.flood == 0.25f && zi.hitPoints == 100
                      && zi.floodRate == 0.0f && zi.flags == SH3ZF_DESTRUCTIBLE && !strcmp(zi.typeName, "Bulkhead")
                      && !strcmp(zi.compartment, "Propulsion") && z1 == SH3MOD_E_NOTFOUND
                      && z2 == SH3MOD_E_UNSUPPORTED && z3 == SH3MOD_E_INVALID && z4 == SH3MOD_E_INVALID,
                  "GetZone: %d %d %d %g '%s', %d %d %d %d", z0, zi.count, zi.type, zi.flood, zi.typeName, z1, z2, z3,
                  z4);
            volatile float zz = 0.0f;   // (a NaN)
            int w0 = sh3mod::g_api.SetZoneState(kUnits[2], 3, -1.0f, 1.0f, 0.5f);
            int w1 = sh3mod::g_api.SetZoneState(kUnits[2], 3, 1.5f, 1.0f, 0.5f);
            int w2 = sh3mod::g_api.SetZoneState(kUnits[2], 3, 0.0f, zz / zz, 0.5f);
            int w3 = sh3mod::g_api.SetZoneState(kUnits[1], 0, 0.0f, 0.0f, 0.0f);
            int sk0 = sh3mod::g_api.SinkUnit(kUnits[2]);
            int sk1 = sh3mod::g_api.SinkUnit(kUnits[2]);
            int sk2 = sh3mod::g_api.SinkUnit(kUnits[1]);
            int sk3 = sh3mod::g_api.SinkUnit(0x77);
            CHECK(w0 == SH3MOD_OK && s_zoneSet[0] == 3.0f && s_zoneSet[1] == -1.0f && s_zoneSet[2] == 1.0f
                      && s_zoneSet[3] == 0.5f && w1 == SH3MOD_E_INVALID && w2 == SH3MOD_E_INVALID
                      && w3 == SH3MOD_E_UNSUPPORTED && sk0 == SH3MOD_OK && sk1 == SH3MOD_DEFAULT
                      && sk2 == SH3MOD_E_UNSUPPORTED && sk3 == SH3MOD_E_NOTFOUND,
                  "SetZoneState: %d %d %d %d, SinkUnit: %d %d %d %d", w0, w1, w2, w3, sk0, sk1, sk2, sk3);
            // 5G G1 part 2: the crew's queries and changes
            SH3CrewMemberInfo cmi, cmx;
            memset(&cmi, 0x55, sizeof(cmi));
            cmi.size = sizeof(cmi);
            cmx = cmi;
            int cq0 = sh3mod::g_api.GetCrewMember(20, &cmi);
            int cq1 = sh3mod::g_api.GetCrewMember(21, &cmx);
            int cq2 = sh3mod::g_api.GetCrewMember(SH3_CREW_RECORDS, &cmx);
            SH3CrewCompartmentInfo cci;
            cci.size = sizeof(cci);
            int cq3 = sh3mod::g_api.GetCrewCompartment(SH3CC_DIESEL, &cci);
            int cq4 = sh3mod::g_api.GetCrewCompartment(SH3CC_COUNT, &cci);
            SH3CrewItemInfo cii;
            cii.size = sizeof(cii);
            int cq5 = sh3mod::g_api.GetCrewItem(7, &cii);
            int cq6 = sh3mod::g_api.GetCrewItem(SH3_CREW_ITEMS, &cii);
            CHECK(cq0 == SH3MOD_OK && cmi.size == sizeof(cmi) && cmi.member == 20 && cmi.category == SH3CC_DIESEL
                      && cmi.fullHitPoints == 8.0f && cmi.qualifications == 8u && cmi.medals == 0u
                      && !strcmp(cmi.name, "Hans Lange") && cq1 == SH3MOD_E_NOTFOUND && cq2 == SH3MOD_E_INVALID
                      && cq3 == SH3MOD_OK && cci.officer == 5 && cci.level == 0.66f && cq4 == SH3MOD_E_INVALID
                      && cq5 == SH3MOD_OK && cii.item == 7 && !strcmp(cii.name, "MainPump") && cq6 == SH3MOD_E_INVALID,
                  "crew queries: %d %d '%s', %d %d, %d %d %d, %d %d", cq0, cmi.member, cmi.name, cq1, cq2, cq3,
                  cci.officer, cq4, cq5, cq6);
            int cs0 = sh3mod::g_api.SetCrewState(20, 0.25f, -1.0f);
            int cs1 = sh3mod::g_api.SetCrewState(20, zz / zz, 0.5f);
            int cs2 = sh3mod::g_api.SetCrewState(21, 0.0f, 0.0f);
            int ch0 = sh3mod::g_api.SetCrewHealth(20, -0.5f);
            int ch1 = sh3mod::g_api.SetCrewHealth(20, -1.0f);
            int co0 = sh3mod::g_api.SetOxygen(0.5f);
            int co1 = sh3mod::g_api.SetOxygen(1.5f);
            int cm0 = sh3mod::g_api.MoveCrew(20, SH3CC_ELECTRIC);
            int cm1 = sh3mod::g_api.MoveCrew(5, SH3CC_ELECTRIC);
            int cm2 = sh3mod::g_api.MoveCrew(20, SH3CC_DAMAGE_CONTROL);
            CHECK(cs0 == SH3MOD_OK && s_crewSet[0] == 0.25f && s_crewSet[1] == -1.0f && cs1 == SH3MOD_E_INVALID
                      && cs2 == SH3MOD_E_NOTFOUND && ch0 == SH3MOD_OK && s_crewSet[2] == -0.5f
                      && ch1 == SH3MOD_E_INVALID && co0 == SH3MOD_OK && s_oxygen == 0.5f && co1 == SH3MOD_E_INVALID
                      && cm0 == SH3MOD_OK && s_crewMoved == 2004 && cm1 == SH3MOD_E_INVALID
                      && cm2 == SH3MOD_E_REFUSED,
                  "crew changes: %d %d %d, %d %d, %d %d, %d %d %d", cs0, cs1, cs2, ch0, ch1, co0, co1, cm0, cm1, cm2);
            // 5G G2 part 2: the career's records and changes
            SH3CareerPatrol cpr;
            memset(&cpr, 0x55, sizeof(cpr));
            cpr.size = sizeof(cpr);
            int kq0 = sh3mod::g_api.GetCareerPatrol(1, &cpr);
            int kq1 = sh3mod::g_api.GetCareerPatrol(2, &cpr);
            int kq2 = sh3mod::g_api.GetCareerPatrol(0, &cpr);
            SH3SunkShip ssh;
            ssh.size = sizeof(ssh);
            int kq3 = sh3mod::g_api.GetSunkShip(1, 0, &ssh);
            int kq4 = sh3mod::g_api.GetSunkShip(1, 1, &ssh);
            SH3DestroyedUnit dun;
            dun.size = sizeof(dun) - 4;
            int kq5 = sh3mod::g_api.GetDestroyedUnit(0, &dun);
            dun.size = sizeof(dun);
            int kq6 = sh3mod::g_api.GetDestroyedUnit(0, &dun);
            CHECK(kq0 == SH3MOD_OK && cpr.size == sizeof(cpr) && cpr.ships == 2 && cpr.renown == 77.0f
                      && cpr.crewMedalsMax[0] == 0 && kq1 == SH3MOD_E_NOTFOUND && kq2 == SH3MOD_E_INVALID
                      && kq3 == SH3MOD_OK && !strcmp(ssh.name, "Athenia") && kq4 == SH3MOD_E_NOTFOUND
                      && kq5 == SH3MOD_E_INVALID && kq6 == SH3MOD_OK && dun.type == 101,
                  "career records: %d %d %d %d, %d %d, %d %d", kq0, cpr.ships, kq1, kq2, kq3, kq4, kq5, kq6);
            int kc0 = sh3mod::g_api.SetRenown(12345.0f);
            int kc1 = sh3mod::g_api.SetRenown(zz / zz);
            int kc2 = sh3mod::g_api.AwardMedal(7, 1);
            int kc3 = sh3mod::g_api.AwardMedal(10, 1);
            int kc4 = sh3mod::g_api.SetPatrolGrid("AN45");     // (in a mission: refused)
            int kc5 = sh3mod::g_api.SetFlotilla(0x387);
            sh3mod::g_inMission = false;            // (between patrols)
            int kc6 = sh3mod::g_api.SetPatrolGrid("AN45");
            int kc7 = sh3mod::g_api.SetPatrolGrid("AN-45");
            int kc8 = sh3mod::g_api.SetFlotilla(0x387);
            int kc9 = sh3mod::g_api.SetFlotilla(0x390);
            sh3mod::g_inMission = true;
            CHECK(kc0 == SH3MOD_OK && s_careerRenown == 12345.0f && kc1 == SH3MOD_E_INVALID && kc2 == SH3MOD_OK
                      && s_captainMedal == 71 && kc3 == SH3MOD_E_INVALID && kc4 == SH3MOD_E_STATE
                      && kc5 == SH3MOD_E_STATE && kc6 == SH3MOD_OK && !strcmp(s_patrolGrid, "AN45")
                      && kc7 == SH3MOD_E_INVALID && kc8 == SH3MOD_OK && s_flotilla == 0x387
                      && kc9 == SH3MOD_E_NOTFOUND,
                  "career changes: %d %d %d %d, %d %d, %d %d %d %d", kc0, kc1, kc2, kc3, kc4, kc5, kc6, kc7, kc8,
                  kc9);
            // 5H H1 part 3: the radio's queries, ReportContact, RadioMessage's deferred messages
            int radioBefore = s_radioMessages;
            s_radioHears = false;
            int rd0 = sh3mod::g_api.RadioMessage(0, 0, "Deferred one", SH3RADIO_DEFERRED);
            int rd1 = sh3mod::g_api.RadioMessage(0, 0, "Deferred two", SH3RADIO_DEFERRED | SH3RADIO_SOUND);
            int rd2 = sh3mod::g_api.RadioMessage(0, 0, "Bad flag", 0x4);
            SH3RadioState rs;
            rs.size = sizeof(rs);
            int rq0 = sh3mod::g_api.GetRadioState(&rs);
            int queued = rs.deferred, heard = rs.canReceive;
            sh3mod::RadioDeferredStep();        // (the radio still hears nothing)
            int still = s_radioMessages - radioBefore;
            s_radioHears = true;
            sh3mod::RadioDeferredStep();        // both delivered
            int delivered = s_radioMessages - radioBefore;
            int rq1 = sh3mod::g_api.GetRadioState(&rs);
            SH3RadioLogEntry le;
            le.size = sizeof(le);
            int rq2 = sh3mod::g_api.GetRadioLog(0, &le);
            SH3RadioLogEntry past;
            past.size = sizeof(past);
            int rq3 = sh3mod::g_api.GetRadioLog(1, &past);
            int rc0 = sh3mod::g_api.ReportContact(0x10001u);
            int rc1 = sh3mod::g_api.ReportContact(0x10002u);
            int rc2 = sh3mod::g_api.ReportContact(SH3_NO_UNIT);
            CHECK(rd0 == SH3MOD_OK && rd1 == SH3MOD_OK && rd2 == SH3MOD_E_INVALID && rq0 == SH3MOD_OK && queued == 2
                      && heard == 0 && still == 0 && delivered == 2 && rq1 == SH3MOD_OK && rs.deferred == 0
                      && rs.patrolAnswer == 2 && rq2 == SH3MOD_OK && le.time == 1230
                      && !strcmp(le.text, "From BdU: war with England") && rq3 == SH3MOD_E_NOTFOUND
                      && rc0 == SH3MOD_OK && s_radioReported == 0x10001u && rc1 == SH3MOD_E_REFUSED
                      && rc2 == SH3MOD_E_INVALID,
                  "radio: deferred %d %d %d, %d queued %d heard %d, %d then %d; state %d %d %d; log %d %d %d '%s'; "
                  "report %d %d %d %x", rd0, rd1, rd2, rq0, queued, heard, still, delivered, rq1, rs.deferred,
                  rs.patrolAnswer, rq2, rq3, le.time, le.text, rc0, rc1, rc2, s_radioReported);
            if (errMod)
                errMod->errors = errBefore;
        }
        {   // step 5B B4: the sea
            float h = 0.0f, hb = 0.0f;
            static SH3SeaPatch patch;
            memset(&patch, 0x55, sizeof(patch));
            patch.size = sizeof(patch);
            CHECK(sh3mod::g_api.SeaHeight(-600000.0, 6000000.0, 0, &h) == SH3MOD_OK
                      && sh3mod::g_api.SeaHeight(-600000.0, 6000000.0, SH3SEA_BILINEAR, &hb) == SH3MOD_OK && h == 1.5f
                      && hb == 2.0f, "SeaHeight %g %g", h, hb);
            CHECK(sh3mod::g_api.GetSeaPatch(&patch) == SH3MOD_OK && patch.size == sizeof(patch) && patch.reserved == 0
                      && patch.periodX == 300.0f && patch.heights[13] == 1.5f && patch.originZ == 6000000.0,
                  "GetSeaPatch: period %g height %g", patch.periodX, patch.heights[13]);
            double nan = 0.0;
            nan = nan / nan;
            patch.size = 64;
            CHECK(sh3mod::g_api.SeaHeight(nan, 0.0, 0, &h) == SH3MOD_E_INVALID
                      && sh3mod::g_api.SeaHeight(0.0, 0.0, 0, 0) == SH3MOD_E_INVALID
                      && sh3mod::g_api.GetSeaPatch(&patch) == SH3MOD_E_INVALID, "the sea's refusals");
        }
        {   // step 5B B3: the optics: the query, the events polled per frame, the lens effect for one frame
            SH3Optics op;
            memset(&op, 0, sizeof(op));
            op.size = sizeof(op);
            CHECK(sh3mod::g_api.GetOptics(&op) == SH3MOD_OK && op.camera == SH3CAM_PERISCOPE && op.zoom == 6.0f
                      && op.mastRaised[2] == -1.0f && op.mastHead[0] == -3.0f && op.scene == 1, "GetOptics: camera %d",
                  op.camera);
            op.size = 8;
            CHECK(sh3mod::g_api.GetOptics(&op) == SH3MOD_E_INVALID, "GetOptics with a short size");
            CHECK(sh3mod::g_api.OnEvent(SH3EV_VIEW_CHANGED, OnViewChanged, 0) == SH3MOD_OK
                      && sh3mod::g_api.OnEvent(SH3EV_MAST_MOVED, OnMastMoved, 0) == SH3MOD_OK
                      && sh3mod::g_api.OnFilter(SH3F_GAME_LENS_EFFECT, LensFilter, 0) == SH3MOD_OK, "the optics' handlers");
            int mode = SH3LE_DROPLETS;
            float amount = 0.25f;
            SH3MOD_SCENE_LENS(&mode, &amount, false, true)
            CHECK(mode == SH3LE_BLUR && amount == 0.5f, "the lens filter: %d %g", mode, amount);
            SH3MOD_SCENE_LENS_END(&mode, &amount, true)
            CHECK(mode == 0 && amount == 0.25f, "the game's lens effect after the frame: %d %g", mode, amount);
            SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)  // the first poll: the starting point
            s_fakeMast = 0.1f;                  // the periscope goes up
            SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
            s_fakeMast = 0.6f;
            s_fakeHead = 0.5f;                  // its head out of the water
            SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
            SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)  // it stopped (and no scene drawn since: a page)
            CHECK(s_mastEvents[SH3MC_START] == 1 && s_mastEvents[SH3MC_HEAD_UP] == 1 && s_mastEvents[SH3MC_STOP] == 1
                      && s_mastEvents[SH3MC_HEAD_DOWN] == 0, "SH3EV_MAST_MOVED: %d %d %d", s_mastEvents[SH3MC_START],
                  s_mastEvents[SH3MC_HEAD_UP], s_mastEvents[SH3MC_STOP]);
            CHECK(s_views == 1 && s_viewFrom == SH3CAM_PERISCOPE && s_viewTo == SH3CAM_PERISCOPE && s_viewScene == 0,
                  "SH3EV_VIEW_CHANGED (the scene): %d", s_views);
            s_fakeCamera = SH3CAM_NAVIGATOR;
            mode = SH3LE_NONE;
            amount = 0.0f;
            SH3MOD_SCENE_LENS(&mode, &amount, false, true)  // not the periscope: the game's value
            SH3MOD_SCENE_LENS_END(&mode, &amount, true)
            SH3MOD_EV_FRAME(0.016f, 1.0f, false, true)
            CHECK(mode == SH3LE_NONE && s_views == 2 && s_viewTo == SH3CAM_NAVIGATOR && s_viewScene == 1,
                  "SH3EV_VIEW_CHANGED (the camera): %d to %d", s_views, s_viewTo);
            op.size = sizeof(op);
            CHECK(sh3mod::g_api.GetOptics(&op) == SH3MOD_OK && op.camera == SH3CAM_NAVIGATOR && op.lensEffect == SH3LE_NONE,
                  "GetOptics after: %d %d", op.camera, op.lensEffect);
            s_fakeCamera = SH3CAM_PERISCOPE;
        }
        {   // step 5B B5: the environment's 0.5 fields; the sun's disc and glare for one frame
            SH3Environment env;
            memset(&env, 0, sizeof(env));
            env.size = sizeof(env);
            CHECK(sh3mod::g_api.GetEnvironment(&env) == SH3MOD_OK && env.sunAzimuth == 270.0f && env.moonAzimuth == 90.0f
                      && env.moonDirection[1] == 0.5f && env.cloudsFrom == 2 && env.cloudTransition == -0.5f,
                  "GetEnvironment 0.5 / 0.13: %g %g %d %g", env.sunAzimuth, env.moonAzimuth, env.cloudsFrom, env.cloudTransition);
            env.size = offsetof(SH3Environment, sunAzimuth);    // a mod built for 0.2: the fields after stay as set
            env.sunAzimuth = -1.0f;
            CHECK(sh3mod::g_api.GetEnvironment(&env) == SH3MOD_OK && env.sunAzimuth == -1.0f, "GetEnvironment 0.2 size");
            CHECK(sh3mod::g_api.OnFilter(SH3F_SUN_VISIBILITY, SunFilter, 0) == SH3MOD_OK, "the sun's filter");
            struct { bool visible; } sun = { true };
            struct { float m_intensity; } halo = { 0.8f };
            SH3MOD_SCENE_SUN(&sun, false)
            bool hidden = !sun.visible;
            SH3MOD_SUN_HALO(&halo)
            float drawn = halo.m_intensity;
            SH3MOD_SUN_HALO_END()
            SH3MOD_SCENE_SUN_END()
            CHECK(hidden && drawn == 0.2f && sun.visible && halo.m_intensity == 0.8f,
                  "SH3F_SUN_VISIBILITY: hidden %d glare %g, after: %d %g", hidden, drawn, sun.visible, halo.m_intensity);
            s_fakeCamera = SH3CAM_NAVIGATOR;    // not the periscope: as the game
            SH3MOD_SCENE_SUN(&sun, false)
            SH3MOD_SUN_HALO(&halo)
            CHECK(sun.visible && halo.m_intensity == 0.8f && !sh3mod::g_sunHidden && !sh3mod::g_sunHaloScaled,
                  "SH3F_SUN_VISIBILITY at the game's value");
            SH3MOD_SUN_HALO_END()
            SH3MOD_SCENE_SUN_END()
            s_fakeCamera = SH3CAM_PERISCOPE;
        }
        static const SH3UnitAIProvider cb = { sizeof(cb), 0, 0, 0, 0, 0 };   // step 5A A6: no simulation claim during a mission
        SH3Scope sc;
        memset(&sc, 0, sizeof(sc));
        sc.size = sizeof(sc);
        sc.mask = SH3SCOPE_SIDE;
        sc.side = 3;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb)) == SH3MOD_E_STATE,
              "a simulation claim during a mission");
    }
    // WP5: saves.  The mods put their data at SAVE_BEGIN; the file goes in place only when the game's save succeeded
    char saves[MAX_PATH];
    sprintf(saves, "%s\\saves", argv[1]);
    SH3MOD_SAVE_BEGIN(saves, "s1")                              // (run_tests.py left a stale s1.sh3mods)
    SH3MOD_SAVE_END(saves, "s1", true)
    CHECK(Exists(saves, "s1.sh3mods") && !Exists(saves, "s1.sh3mods.tmp"), "save s1: the mods file is not in place");
    SH3MOD_SAVE_BEGIN(saves, "s2")                              // a failed save: its old mods file stays as it was
    CHECK(Exists(saves, "s2.sh3mods.tmp"), "save s2: no temporary while the game saves");
    SH3MOD_SAVE_END(saves, "s2", false)
    CHECK(!Exists(saves, "s2.sh3mods.tmp"), "save s2: the temporary of a failed save stayed");
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_SINGLE_MISSION, true)
    CHECK(UnitFlags(kUnits[2]) == -1 && !sh3mod::g_unitControls && s_props == 0,
          "step 7: controls %d or props %d after the mission's end", sh3mod::g_unitControls, s_props);
    CHECK(sh3mod::g_rounds == 0 && s_hook7.round(&s_ammo[0], SH3WK_TORPEDO, kUnits[2]) == 4,
          "step 5A: rounds after the mission's end %d", sh3mod::g_rounds);
    s_hook7.roundGone(&s_ammo[0]);
    {   // step 5A A4: the patrol's end wrote the career data; outside a patrol there is no career
        CHECK(CareerFile(), "no career data file after the patrol's end");
        std::string v;
        CHECK(CareerGet("zeta", "plan", &v) == SH3MOD_E_STATE && CareerPut("zeta", "plan", "x") == SH3MOD_E_STATE,
              "career data outside a patrol");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5B B4: no sea outside a mission
        sh3mod::CurrentScope scope(z);
        float h = 0.0f;
        CHECK(sh3mod::g_api.SeaHeight(0.0, 0.0, 0, &h) == SH3MOD_E_STATE, "SeaHeight outside a mission");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5A A6: scoped claims between missions: overlap, refusal, cache
        static const SH3UnitAIProvider cb = { sizeof(cb), 0, 0, 0, 0, 0 };   // (5E E1: the role's provider, no callbacks)
        sh3mod::CurrentScope scope(z);
        sh3mod::OverrideMatch u1 = { SH3SCOPE_SIDE | SH3SCOPE_UNITS, 1, 0, kUnits[1], 0, 0 }, u2 = u1, u0 = u1;
        u2.side = 2;
        u2.unit = kUnits[2];
        u0.side = 2;
        u0.unit = kUnits[0];
        const sh3mod::OverrideClaim *o = sh3mod::OwnerFor(SH3OV_UNIT_AI, u1);
        int side1 = o ? o->id : 0;                  // (ids, not pointers: a claim may move the list)
        CHECK(o && o->mod == z && !sh3mod::OwnerFor(SH3OV_UNIT_AI, u2) && !sh3mod::OwnerFor(SH3OV_UNIT_AI, u0),
              "the owners before the claims");      // (unit 2's and unit 0's "none" are now cached)
        SH3Scope sc;
        memset(&sc, 0, sizeof(sc));
        sc.size = sizeof(sc);
        sc.mask = SH3SCOPE_UNITS;                   // unit 1 on any side: inside zeta's side 1
        sc.units = &kUnits[1];
        sc.unitCount = 1;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb)) == SH3MOD_E_REFUSED,
              "a unit claim overlapping a side claim");
        sc.mask = SH3SCOPE_CLASS;                   // a class on any side: overlaps side 1 too
        sc.unitClass = "Destroyer";
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb)) == SH3MOD_E_REFUSED,
              "a class claim overlapping a side claim");
        sc.mask = SH3SCOPE_SIDE | SH3SCOPE_UNITS;   // side 2, unit 2: apart from side 1
        sc.side = 2;
        sc.units = &kUnits[2];
        sh3i32 c2 = sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb));
        o = sh3mod::OwnerFor(SH3OV_UNIT_AI, u2);
        CHECK(c2 > 0 && o && o->id == c2 && !sh3mod::OwnerFor(SH3OV_UNIT_AI, u0), "unit 2's cached owner after a claim (%d)",
              c2);
        sc.mask = SH3SCOPE_SIDE | SH3SCOPE_CLASS;   // side 2's destroyers: the same side as unit 2's claim
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb)) == SH3MOD_E_REFUSED,
              "a class claim on a claimed side");
        sc.mask = SH3SCOPE_SIDE | SH3SCOPE_UNITS;   // side 2, unit 0: no unit in common with unit 2's claim
        sc.units = &kUnits[0];
        sh3i32 c0 = sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb));
        const sh3mod::OverrideClaim *w0 = sh3mod::OwnerFor(SH3OV_UNIT_AI, u0), *w2 = sh3mod::OwnerFor(SH3OV_UNIT_AI, u2),
                                    *w1 = sh3mod::OwnerFor(SH3OV_UNIT_AI, u1);
        CHECK(c0 > 0 && w0 && w0->id == c0 && w2 && w2->id == c2 && w1 && w1->id == side1,
              "the owners with three claims (%d)", c0);
        CHECK(sh3mod::g_api.ReleaseOverride(c0) == SH3MOD_OK && sh3mod::g_api.ReleaseOverride(c2) == SH3MOD_OK
                  && sh3mod::g_api.ReleaseOverride(c2) == SH3MOD_E_NOTFOUND, "the releases");
        w1 = sh3mod::OwnerFor(SH3OV_UNIT_AI, u1);
        CHECK(!sh3mod::OwnerFor(SH3OV_UNIT_AI, u2) && !sh3mod::OwnerFor(SH3OV_UNIT_AI, u0) && w1 && w1->id == side1,
              "the cached owners after the releases");
        sc.mask = SH3SCOPE_WEAPON;                  // UNIT_AI has no weapon scope
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb)) == SH3MOD_E_INVALID,
              "a scope the role does not have");
        sc.mask = SH3SCOPE_UNITS;
        sc.unitCount = 0;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &cb, sizeof(cb)) == SH3MOD_E_INVALID, "an empty unit list");
        if (sh3mod::ModRecord *g = ModById("good")) {
            sh3mod::CurrentScope other(g);
            CHECK(sh3mod::g_api.ReleaseOverride(side1) == SH3MOD_E_NOTFOUND, "good released zeta's claim");
        }
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5D D1: the sensor role (a claim by sensor kind and side)
        sh3mod::CurrentScope scope(z);
        static SH3SensorProvider prov = { sizeof(SH3SensorProvider), 0, SH3SP_ASK_REJECTED, TestSensorCheck,
                                          TestSensorRelease };
        SH3Scope sc;
        memset(&sc, 0, sizeof(sc));
        sc.size = sizeof(sc);
        sc.mask = SH3SCOPE_SENSOR | SH3SCOPE_SIDE;
        sc.sensor = SH3SK_HYDROPHONE;
        sc.side = 2;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_SENSOR, &sc, &prov, 8) == SH3MOD_E_INVALID, "a short sensor provider");
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_SENSOR, &sc, &prov, sizeof(prov));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_SENSOR), "the sensor claim %d", claim);
        SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS | SH3SCOPE_SENSOR, 2, "Destroyer",
                                  kUnits[2], 0, SH3SK_HYDROPHONE };
        SH3SensorCheck c = { sizeof(c), SH3SK_HYDROPHONE, 0, kUnits[2], kUnits[0], 1500.0f, 45.0f, -2.0f, 4000.0f,
                             SH3SG_PASSED, 0.25f, 0, 0, 1.0f };
        SH3SensorResult r = { 0, 0.25f };
        int rc = SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r);
        CHECK(rc == SH3MOD_OK && r.detected == 1 && r.rate == 0.5f, "a passed check: %d %d %g", rc, r.detected, r.rate);
        s_sensorNaN = 1;
        r.detected = 1;
        r.rate = 0.25f;
        c.gameDetected = 1;
        rc = SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r);
        CHECK(rc == SH3MOD_OK && r.detected == 0 && r.rate == 0.25f, "a NaN rate: %d %d %g", rc, r.detected, r.rate);
        s_sensorNaN = 0;
        c.gate = SH3SG_REJECTED;
        r.detected = 0;
        r.rate = 0.0f;
        rc = SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r);
        CHECK(rc == SH3MOD_OK && r.detected == 1 && r.rate == 0.5f, "a rejected check: %d %d %g", rc, r.detected, r.rate);
        prov.flags = 0;                             // (the owner no longer asks for rejected checks)
        r.detected = 0;
        rc = SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r);
        CHECK(rc == SH3MOD_DEFAULT && r.detected == 0, "a rejected check without SH3SP_ASK_REJECTED");
        prov.flags = SH3SP_ASK_REJECTED;
        c.gate = SH3SG_PASSED;
        SH3ModOverrideMatch sonar = m, side1 = m;
        sonar.sensor = SH3SK_SONAR;
        side1.side = 1;
        side1.unit = kUnits[1];
        CHECK(SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &sonar, SH3MOD_SENSOR_CHECK, &c, &r) == SH3MOD_DEFAULT
                  && SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &side1, SH3MOD_SENSOR_CHECK, &c, &r) == SH3MOD_DEFAULT,
              "another sensor kind or side reached the provider");
        sc.mask = SH3SCOPE_SENSOR;                  // the hydrophones of every side: overlaps
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_SENSOR, &sc, &prov, sizeof(prov)) == SH3MOD_E_REFUSED,
              "an overlapping sensor claim");
        sc.mask = SH3SCOPE_WEAPON;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_SENSOR, &sc, &prov, sizeof(prov)) == SH3MOD_E_INVALID,
              "a weapon scope on the sensor role");
        CHECK(s_sensorChecks == 3 && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_sensorReleased == 1
                  && !SH3MOD_OWNED(SH3OV_SENSOR)
                  && SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r) == SH3MOD_DEFAULT,
              "the sensor claim's end: %d checks, %d releases", s_sensorChecks, s_sensorReleased);
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5D D2: the guidance role (torpedoes of side 1)
        sh3mod::CurrentScope scope(z);
        static SH3GuidanceProvider gp = { sizeof(SH3GuidanceProvider), 0, 0, TestLaunch, TestSteer, TestFuse,
                                          TestGuideRelease };
        SH3Scope sc;
        memset(&sc, 0, sizeof(sc));
        sc.size = sizeof(sc);
        sc.mask = SH3SCOPE_WEAPON | SH3SCOPE_SIDE;
        sc.weapon = SH3WK_TORPEDO;
        sc.side = 1;
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_WEAPON_GUIDANCE, &sc, &gp, sizeof(gp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE), "the guidance claim %d", claim);
        SH3ModOverrideMatch m = { SH3SCOPE_WEAPON | SH3SCOPE_SIDE | SH3SCOPE_UNITS, 1, "U-boat", kUnits[0],
                                  SH3WK_TORPEDO, 0 };
        SH3GuidanceState s;
        memset(&s, 0, sizeof(s));
        s.size = sizeof(s);
        s.weapon = SH3WK_TORPEDO;
        s.owner = kUnits[0];
        s.heading = 350.0f;
        SH3GuidanceOrder o = { 90.0f, 5.0f, 30.0f, 4.0f, 0.0f };
        int l = SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_LAUNCH, &s, &o);
        CHECK(l == SH3MOD_OK && o.depth == 7.0f && o.course == 90.0f, "Launch %d: %g %g", l, o.depth, o.course);
        int st = SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_STEER, &s, &o);
        CHECK(st == SH3MOD_OK && o.course == 360.0f && o.speed != o.speed, "Steer %d: %g", st, o.course);
        SH3GuidanceFuse f;
        memset(&f, 0, sizeof(f));
        f.size = sizeof(f);
        f.cause = SH3FC_CONTACT;
        sh3i32 d = 0, dm = 0;
        int fu = SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_FUSE, &f, &d);
        f.cause = SH3FC_MAGNETIC;
        SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_FUSE, &f, &dm);
        CHECK(fu == SH3MOD_OK && d == 1 && dm == 1, "Fuse %d: %d %d", fu, d, dm);
        s.owner = SH3_NO_UNIT;
        o.depth = 5.0f;
        CHECK(SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_LAUNCH, &s, &o) == SH3MOD_DEFAULT
                  && o.depth == 5.0f, "Launch's SH3MOD_DEFAULT changed the order");
        SH3ModOverrideMatch gun = m, side2 = m;
        gun.weapon = SH3WK_GUN;
        side2.side = 2;
        CHECK(SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &gun, SH3MOD_GUIDANCE_LAUNCH, &s, &o) == SH3MOD_DEFAULT
                  && SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &side2, SH3MOD_GUIDANCE_LAUNCH, &s, &o) == SH3MOD_DEFAULT,
              "another weapon or side reached the provider");
        sc.mask = SH3SCOPE_SENSOR;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_WEAPON_GUIDANCE, &sc, &gp, sizeof(gp)) == SH3MOD_E_INVALID,
              "a sensor scope on the guidance role");
        static SH3GuidanceProvider old = { offsetof(SH3GuidanceProvider, Steer), 0, 0, TestLaunch, TestSteer, TestFuse,
                                           TestGuideRelease };     // (a provider that ends before Steer)
        CHECK(sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_guideReleased == 1 && s_guideCalls == 6
                  && !SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE), "the guidance claim's end: %d calls, %d releases",
              s_guideCalls, s_guideReleased);
        sc.mask = SH3SCOPE_WEAPON;
        CHECK(sh3mod::g_api.ClaimOverride(SH3OV_WEAPON_GUIDANCE, &sc, &old, sizeof(old)) == SH3MOD_E_INVALID,
              "a guidance provider that ends before Release");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5E E1: the unit AI role (the destroyers of side 2)
        sh3mod::CurrentScope scope(z);
        static SH3UnitAIProvider up = { sizeof(SH3UnitAIProvider), 0,
                                        SH3AD_BIT(SH3AD_TARGET) | SH3AD_BIT(SH3AD_RETIRE) | SH3AD_BIT(SH3AD_ESCORT_TASK),
                                        TestThink, TestDecide, TestAIRelease };
        SH3Scope sc;
        memset(&sc, 0, sizeof(sc));
        sc.size = sizeof(sc);
        sc.mask = SH3SCOPE_SIDE;
        sc.side = 2;
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_UNIT_AI, &sc, &up, sizeof(up));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_UNIT_AI), "the unit AI claim %d", claim);
        SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS, 2, "Destroyer", kUnits[2], 0, 0 };
        SH3AIThink t = { sizeof(t), kUnits[2], SH3AIK_ESCORT, 3, kUnits[0] };
        int th = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_THINK, &t, 0);
        SH3AIDecide d = { sizeof(d), SH3AD_TARGET, kUnits[2], SH3AIK_ESCORT, 0, kUnits[0], 3, 0.0f, 0.0f };
        SH3AIChoice c = { 0, kUnits[0] };
        int tg = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &d, &c);
        d.decision = SH3AD_RETIRE;
        SH3AIChoice r = { 0, SH3_NO_UNIT };
        int rt = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &d, &r);
        d.decision = SH3AD_LEAVE_FORMATION;
        SH3AIChoice lf = { 1, SH3_NO_UNIT };
        int lv = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &d, &lf);
        SH3ModOverrideMatch side1 = m;
        side1.side = 1;
        int other = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &side1, SH3MOD_AI_DECIDE, &d, &lf);
        CHECK(th == SH3MOD_DEFAULT && s_thinks == 3 && tg == SH3MOD_OK && c.target == SH3_NO_UNIT && rt == SH3MOD_OK
                  && r.choice == 1 && lv == SH3MOD_DEFAULT && lf.choice == 1 && other == SH3MOD_DEFAULT && s_decides == 2,
              "unit AI: think %d (%d), target %d %08x, retire %d %d, leave %d, other side %d, %d decides", th, s_thinks,
              tg, c.target, rt, r.choice, lv, other, s_decides);
        SH3AIDecide et = { sizeof(et), SH3AD_ESCORT_TASK, kUnits[2], SH3AIK_ESCORT, SH3AT_HUNT, kUnits[0], 3, 0.0f, 0.0f };
        SH3AIChoice e1 = { SH3AT_HUNT, SH3_NO_UNIT };
        int es = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &et, &e1);
        et.gameTarget = kUnits[1];
        SH3AIChoice e2 = { SH3AT_HUNT, SH3_NO_UNIT };
        int eb = SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &et, &e2);
        CHECK(es == SH3MOD_OK && e1.choice == SH3AT_SEARCH && eb == SH3MOD_DEFAULT && e2.choice == SH3AT_HUNT
                  && s_decides == 4,
              "escort task: %d %d, a task out of range %d %d (%d decides)", es, e1.choice, eb, e2.choice, s_decides);
        CHECK(sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_aiReleased == 1
                  && SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &d, &lf) == SH3MOD_DEFAULT,
              "the unit AI claim's end");   // (zeta's side-1 claim of its init stays)
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5E E3 part 2: the damage role (side 2)
        sh3mod::CurrentScope scope(z);
        static SH3DamageProvider dp = { sizeof(SH3DamageProvider), 0, 0, TestDmgHit, TestDmgSink, TestDmgFlood,
                                        TestDmgRelease };
        SH3Scope sc;
        memset(&sc, 0, sizeof(sc));
        sc.size = sizeof(sc);
        sc.mask = SH3SCOPE_SIDE;
        sc.side = 2;
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_DAMAGE, &sc, &dp, sizeof(dp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_DAMAGE), "the damage claim %d", claim);
        SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS, 2, "Destroyer", kUnits[2], 0, 0 };
        SH3DamageHit h = { sizeof(h), kUnits[2], SH3DK_HIT, 0.25f, 40.0f, 300.0f, 400.0f, 0 };
        SH3DamageOutcome o1 = { 40.0f, 1.0f };
        int hr = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_HIT, &h, &o1);
        h.kind = SH3DK_COLLISION;
        SH3DamageOutcome o2 = { 40.0f, 1.0f };
        int hc = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_HIT, &h, &o2);
        SH3DamageSink sk = { sizeof(sk), kUnits[2], SH3DK_HIT };
        sh3i32 s1 = 1, s2 = 1;
        int sr1 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_SINK, &sk, &s1);
        sk.kind = SH3DK_COLLISION;
        int sr2 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_SINK, &sk, &s2);
        SH3ZoneFlood zf = { sizeof(zf), kUnits[2], 2, 5, 1, 1.0f, 1.0f, 0.5f, 0.1f, 0 };
        float f1 = 0.5f;
        int fr1 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_FLOOD, &zf, &f1);   // (no SH3DMG_FLOOD: not asked)
        SH3ModOverrideMatch side1 = m;
        side1.side = 1;
        side1.unit = kUnits[1];          // (the host keeps a unit's owner: another unit)
        h.kind = SH3DK_HIT;
        SH3DamageOutcome o3 = { 40.0f, 1.0f };
        int other = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &side1, SH3MOD_DAMAGE_HIT, &h, &o3);
        CHECK(hr == SH3MOD_OK && o1.hullHitPoints == 20.0f && o1.zoneFactor == 2.0f && hc == SH3MOD_DEFAULT
                  && o2.hullHitPoints == 40.0f && o2.zoneFactor == 1.0f && sr1 == SH3MOD_OK && s1 == 1
                  && sr2 == SH3MOD_OK && s2 == 0 && fr1 == SH3MOD_DEFAULT && f1 == 0.5f && other == SH3MOD_DEFAULT
                  && s_dmgCalls == 4,
              "damage: hit %d %g %g, collision %d %g, sink %d %d / %d %d, flood %d %g, other side %d, %d calls", hr,
              o1.hullHitPoints, o1.zoneFactor, hc, o2.hullHitPoints, sr1, s1, sr2, s2, fr1, f1, other, s_dmgCalls);
        CHECK(sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_dmgReleased == 1 && !SH3MOD_OWNED(SH3OV_DAMAGE),
              "the damage claim's end");
        dp.flags = SH3DMG_FLOOD;
        claim = sh3mod::g_api.ClaimOverride(SH3OV_DAMAGE, &sc, &dp, sizeof(dp));
        float f2 = 0.5f, f3 = 0.5f;
        int fr2 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_FLOOD, &zf, &f2);
        zf.zone = 3;
        int fr3 = SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_FLOOD, &zf, &f3);
        CHECK(claim > 0 && fr2 == SH3MOD_OK && f2 == 0.75f && fr3 == SH3MOD_OK && f3 == 1.0f
                  && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_dmgReleased == 2,
              "damage flood: %d %d %g %d %g", claim, fr2, f2, fr3, f3);
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5F F1: the campaign role
        sh3mod::CurrentScope scope(z);
        static SH3CampaignProvider cp = { sizeof(SH3CampaignProvider), 0, 0, TestCampLoad, TestCampInit, TestCampEvolve,
                                          TestCampSpawn, TestCampMaterialize, TestCampRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_CAMPAIGN, 0, &cp, sizeof(cp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_CAMPAIGN), "the campaign claim %d", claim);
        SH3CampaignLoad ld = { sizeof(ld), SH3GM_CAREER, 19410601 };
        SH3CampaignLayers l1, l2, l3;
        memset(&l1, 0, sizeof(l1));
        l1.daysBefore = 180;
        l1.daysAfter = 120;
        l3 = l2 = l1;
        int lr1 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_LOAD, &ld, &l1);
        ld.mode = SH3GM_CAREER_SAVE;
        int lr2 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_LOAD, &ld, &l2);
        ld.mode = SH3GM_SINGLE_MISSION;
        int lr3 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_LOAD, &ld, &l3);
        CHECK(lr1 == SH3MOD_OK && l1.daysBefore == 30 && l1.daysAfter == 60 && !l1.layer[0] && lr2 == SH3MOD_DEFAULT
                  && l2.daysBefore == 180 && !l2.layer[0] && lr3 == SH3MOD_DEFAULT && l3.daysAfter == 120,
              "campaign load: %d %d %d, %d %d '%s', %d", lr1, l1.daysBefore, l1.daysAfter, lr2, l2.daysBefore,
              l2.layer, lr3);
        SH3CampaignInit ci = { sizeof(ci), 19410601, 1200, 40, 5, 3 };
        SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_INIT, &ci, 0);
        SH3CampaignStep cs = { sizeof(cs), 1.0f, 19410601, 1201, 0 };
        SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_EVOLVE, &cs, 0);
        cs.dateChanged = 1;
        SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_EVOLVE, &cs, 0);
        SH3CampaignSpawn sp = { sizeof(sp), "Convoy", 2, 7, 10, 30, 1, 19410601, 1201, 0, 1000.0, 2000.0 };
        sh3i32 s1 = 0, s2 = 0;
        int sr1 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_SPAWN, &sp, &s1);
        sp.group = "Patrol";
        sp.roll = 5;
        s2 = 1;
        int sr2 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_SPAWN, &sp, &s2);
        SH3CampaignMaterialize mt = { sizeof(mt), SH3CM_RELEASE, kUnits[2], 0, 37000.0f, 0 };
        sh3i32 n1 = 1, n2 = 1;
        int mr1 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_MATERIALIZE, &mt, &n1);
        mt.what = SH3CM_SPAWN;
        int mr2 = SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_MATERIALIZE, &mt, &n2);
        CHECK(s_campInits == 40 && s_campSteps == 11 && sr1 == SH3MOD_OK && s1 == 1 && sr2 == SH3MOD_OK && s2 == 0
                  && mr1 == SH3MOD_OK && n1 == 0 && mr2 == SH3MOD_DEFAULT && n2 == 1,
              "campaign: init %d, steps %d, spawn %d %d / %d %d, materialize %d %d / %d %d", s_campInits, s_campSteps,
              sr1, s1, sr2, s2, mr1, n1, mr2, n2);
        // a multiplayer mission that loads: not owned until it ends (EvMission's end clears it)
        sh3mod::MissionLoading(true);
        bool mpOwned = SH3MOD_OWNED(SH3OV_CAMPAIGN);
        sh3mod::MissionLoading(false);
        CHECK(!mpOwned && SH3MOD_OWNED(SH3OV_CAMPAIGN), "campaign: owned while a multiplayer mission loads");
        CHECK(sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_campReleased == 1 && !SH3MOD_OWNED(SH3OV_CAMPAIGN),
              "the campaign claim's end");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5G G1: the crew role
        sh3mod::CurrentScope scope(z);
        static SH3CrewProvider crp = { sizeof(SH3CrewProvider), 0, 0, TestCrewTick, TestCrewEfficiency,
                                       TestCrewCasualties, TestCrewRepair, TestCrewHeal, TestCrewRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_CREW, 0, &crp, sizeof(crp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_CREW), "the crew claim %d", claim);
        SH3CrewTick tk;
        memset(&tk, 0, sizeof(tk));
        tk.size = sizeof(tk);
        SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_TICK, &tk, 0);
        SH3CrewEfficiency ef = { sizeof(ef), SH3CC_DIESEL, 3.0f, { 1.0f, 2.0f, 4.0f } };
        SH3CrewSkill k1 = { 0.66f, 0.75f }, k2 = { 0.66f, 0.75f }, k3 = { 0.33f, 0.4f };
        int er1 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_EFFICIENCY, &ef, &k1);
        ef.category = SH3CC_ELECTRIC;
        int er2 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_EFFICIENCY, &ef, &k2);
        ef.category = SH3CC_BRIDGE;
        int er3 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_EFFICIENCY, &ef, &k3);
        CHECK(s_crewTicks == 1 && er1 == SH3MOD_OK && k1.level == 1.0f && k1.strength == 0.9f && er2 == SH3MOD_DEFAULT
                  && k2.level == 0.66f && er3 == SH3MOD_DEFAULT && k3.strength == 0.4f,
              "crew: ticks %d, efficiency %d %g %g / %d %g / %d %g", s_crewTicks, er1, k1.level, k1.strength, er2,
              k2.level, er3, k3.strength);
        SH3CrewCasualties cc;
        memset(&cc, 0, sizeof(cc));
        cc.size = sizeof(cc);
        cc.category = SH3CC_DIESEL;
        cc.hits = 2.5f;
        cc.count = 3;
        sh3i32 h1[SH3_CREW_CASUALTIES_MAX] = { 5, 5, 5 }, h2[SH3_CREW_CASUALTIES_MAX] = { -1, -1, -1 };
        int cr1 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_CASUALTIES, &cc, h1);
        cc.category = SH3CC_FLAK;
        int cr2 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_CASUALTIES, &cc, h2);
        cc.category = SH3CC_ELECTRIC;
        int cr4 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_CASUALTIES, &cc, h2);
        cc.category = SH3CC_BRIDGE;
        int cr5 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_CASUALTIES, &cc, h2);
        cc.count = 0;
        int cr3 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_CASUALTIES, &cc, h2);
        CHECK(cr1 == SH3MOD_OK && h1[0] == 0 && h1[1] == 1 && h1[2] == 2 && cr2 == SH3MOD_DEFAULT && h2[0] == -1
                  && cr4 == SH3MOD_DEFAULT && cr5 == SH3MOD_DEFAULT && h2[1] == -1 && cr3 == SH3MOD_DEFAULT,
              "crew: casualties %d %d %d %d, %d %d, %d %d, %d", cr1, h1[0], h1[1], h1[2], cr2, h2[0], cr4, cr5, cr3);
        SH3CrewRepair rp = { sizeof(rp), SH3RK_ITEM, SH3CC_DIESEL, 7, 0.5f };
        float rs1 = 0.8f, rs2 = 0.8f, rs3 = 0.8f;
        int rr1 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_REPAIR, &rp, &rs1);
        rp.kind = SH3RK_FLOODING;
        int rr2 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_REPAIR, &rp, &rs2);
        rp.kind = SH3RK_COMPARTMENT;
        int rr3 = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_REPAIR, &rp, &rs3);
        SH3CrewHeal hl = { sizeof(hl), 20, SH3CC_QUARTERS_FORE, 0.0f, 5.0f };
        float gain = 1.0f;
        int hr = SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_HEAL, &hl, &gain);
        CHECK(rr1 == SH3MOD_OK && rs1 == 1.6f && rr2 == SH3MOD_DEFAULT && rs2 == 0.8f && rr3 == SH3MOD_DEFAULT
                  && rs3 == 0.8f && hr == SH3MOD_OK && gain == 0.5f,
              "crew: repair %d %g, %d %g, %d %g; heal %d %g", rr1, rs1, rr2, rs2, rr3, rs3, hr, gain);
        sh3mod::MissionLoading(true);
        bool mpOwned = SH3MOD_OWNED(SH3OV_CREW);
        sh3mod::MissionLoading(false);
        CHECK(!mpOwned && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_crewReleased == 1
                  && !SH3MOD_OWNED(SH3OV_CREW), "the crew claim in multiplayer, its end");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5G G2: the career role
        sh3mod::CurrentScope scope(z);
        static SH3CareerProvider cap = { sizeof(SH3CareerProvider), 0, 0, TestCareerPatrolResult, TestCareerEnd,
                                         TestCareerAwards, TestCareerOrders, TestCareerTransfer, TestCareerRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_CAREER, 0, &cap, sizeof(cap));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_CAREER), "the career claim %d", claim);
        SH3CareerPatrol pt;
        memset(&pt, 0, sizeof(pt));
        pt.size = sizeof(pt);
        pt.patrol = 1;
        pt.renown = 120.0f;
        pt.crewMedalsMax[0] = 3;
        pt.promotionsMax = 2;
        SH3CareerAwards a1 = { 120.0f, { 1 }, 0 }, a2 = a1, a3 = a1;
        int pr1 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_PATROL_RESULT, &pt, &a1);
        pt.patrol = 2;
        int pr2 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_PATROL_RESULT, &pt, &a2);
        pt.patrol = 3;
        int pr3 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_PATROL_RESULT, &pt, &a3);
        CHECK(pr1 == SH3MOD_OK && a1.renown == 500.0f && a1.crewMedals[0] == 3 && a1.promotions == 1
                  && pr2 == SH3MOD_DEFAULT && a2.crewMedals[0] == 1 && pr3 == SH3MOD_DEFAULT && a3.renown == 120.0f,
              "career: patrol result %d %g %d %d, %d %d, %d", pr1, a1.renown, a1.crewMedals[0], a1.promotions, pr2,
              a2.crewMedals[0], pr3);
        SH3CareerEnd ce = { sizeof(ce), 4, SH3CE_RENOWN, 10.0f, 50.0f };
        sh3i32 e1 = 1, e2 = 1;
        int ce1 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_END, &ce, &e1);
        ce.reasons = SH3CE_RENOWN | SH3CE_BOAT;
        int ce2 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_END, &ce, &e2);
        SH3CareerCaptain cc = { sizeof(cc), 1, 9000.0f, 11 };
        SH3CaptainAwards w1 = { 12, 0x80 }, w2 = w1;
        int aw1 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_AWARDS, &cc, &w1);
        cc.patrol = 2;
        int aw2 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_AWARDS, &cc, &w2);
        CHECK(ce1 == SH3MOD_OK && e1 == 0 && ce2 == SH3MOD_DEFAULT && e2 == 1 && aw1 == SH3MOD_OK && w1.rank == 13
                  && w1.medals == 0x81 && aw2 == SH3MOD_DEFAULT && w2.rank == 12,
              "career: end %d %d, %d %d; awards %d %d %x, %d %d", ce1, e1, ce2, e2, aw1, w1.rank, w1.medals, aw2,
              w2.rank);
        SH3PatrolOrders po;
        memset(&po, 0, sizeof(po));
        po.size = sizeof(po);
        po.patrol = 1;
        SH3PatrolArea ar1, ar2;
        strcpy(ar1.name, "CA12");
        strcpy(ar2.name, "CA12");
        int or1 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_ORDERS, &po, &ar1);
        po.patrol = 2;
        int or2 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_ORDERS, &po, &ar2);
        SH3CareerTransfer tf = { sizeof(tf), 5, 13, 0x387 };
        sh3i32 t1 = -1, t2 = -1, t3 = -1;
        int tr1 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_TRANSFER, &tf, &t1);
        tf.rank = 12;
        int tr2 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_TRANSFER, &tf, &t2);
        tf.rank = 11;
        int tr3 = SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_TRANSFER, &tf, &t3);
        CHECK(or1 == SH3MOD_OK && !strcmp(ar1.name, "AN45") && or2 == SH3MOD_DEFAULT && !strcmp(ar2.name, "CA12")
                  && tr1 == SH3MOD_OK && t1 == 1 && tr2 == SH3MOD_DEFAULT && t2 == -1 && tr3 == SH3MOD_DEFAULT
                  && t3 == -1,
              "career: orders %d %s, %d %s; transfer %d %d, %d %d, %d %d", or1, ar1.name, or2, ar2.name, tr1, t1, tr2,
              t2, tr3, t3);
        CHECK(sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_careerReleased == 1
                  && !SH3MOD_OWNED(SH3OV_CAREER), "the career claim's end");
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5H H1: the radio role
        sh3mod::CurrentScope scope(z);
        char game[] = "BdU to all boats";
        char *same = SH3MOD_RADIO_SOURCE(SH3RS_CAMPAIGN, game);     // (no owner, filter or listener: no source)
        int sourceBefore = sh3mod::g_radioSource;
        static SH3RadioProvider rp = { sizeof(SH3RadioProvider), 0, 0, TestRadioMessage, TestRadioCanReceive,
                                       TestRadioStep, TestRadioContact, TestRadioRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_RADIO, 0, &rp, sizeof(rp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_RADIO) && same == game && sourceBefore == SH3RS_OTHER,
              "the radio claim %d, the source %d", claim, sourceBefore);
        SH3MOD_RADIO_SOURCE(SH3RS_PATROL_REPLY, game);
        int sourceOwned = sh3mod::g_radioSource;
        sh3mod::g_radioSource = SH3RS_OTHER;
        SH3RadioIncoming in = { sizeof(in), SH3RS_CAMPAIGN, "BdU", "U-48", game, 0, 1 };
        SH3RadioDelivery d1 = { 1, 0, 1 }, d2 = d1, d3 = d1;
        int m1 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_MESSAGE, &in, &d1);
        in.source = SH3RS_MISSION;
        int m2 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_MESSAGE, &in, &d2);
        in.source = SH3RS_MOD;
        int m3 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_MESSAGE, &in, &d3);
        CHECK(sourceOwned == SH3RS_PATROL_REPLY && m1 == SH3MOD_OK && d1.deliver == 0 && d1.dropTimeCompression == 0
                  && m2 == SH3MOD_DEFAULT && d2.sound == 0 && m3 == SH3MOD_DEFAULT && d3.deliver == 1,
              "radio: source %d; message %d %d %d, %d %d, %d", sourceOwned, m1, d1.deliver, d1.dropTimeCompression,
              m2, d2.sound, m3);
        SH3RadioReception rr = { sizeof(rr), 1, 0, 80.0f };
        sh3i32 h1 = 0, h2 = 1;
        int c1 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_CAN_RECEIVE, &rr, &h1);
        rr.depth = 5.0f;
        int c2 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_CAN_RECEIVE, &rr, &h2);
        SH3RadioStep st = { sizeof(st), 19390903, 1200, 1, 0 };
        sh3i32 p1 = 1, p2 = 1;
        int s1 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_STEP, &st, &p1);
        st.time = 1230;
        int s2 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_STEP, &st, &p2);
        SH3RadioContact ct = { sizeof(ct), SH3RR_GROUP, 0x10001u, 102, 1, 10, 1 };
        sh3i32 r1 = 0, r2 = 0;
        int k1 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_CONTACT, &ct, &r1);
        ct.kind = SH3RR_UNIT;
        int k2 = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_CONTACT, &ct, &r2);
        CHECK(c1 == SH3MOD_OK && h1 == 1 && c2 == SH3MOD_DEFAULT && h2 == 1 && s1 == SH3MOD_OK && p1 == 0
                  && s2 == SH3MOD_DEFAULT && p2 == 1 && k1 == SH3MOD_OK && r1 == 1 && k2 == SH3MOD_DEFAULT && r2 == 0,
              "radio: receive %d %d, %d %d; step %d %d, %d %d; contact %d %d, %d %d", c1, h1, c2, h2, s1, p1, s2, p2,
              k1, r1, k2, r2);
        sh3mod::g_radioTcDrop = false;      // (the owner's "no drop": read once)
        bool drop1 = SH3MOD_RADIO_TC_DROP(), drop2 = SH3MOD_RADIO_TC_DROP();
        sh3mod::MissionLoading(true);
        bool mpOwned = SH3MOD_OWNED(SH3OV_RADIO);
        sh3mod::MissionLoading(false);
        CHECK(!drop1 && drop2 && !mpOwned && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_radioReleased == 1
                  && !SH3MOD_OWNED(SH3OV_RADIO), "the radio: drop %d %d, multiplayer %d, the claim's end", drop1,
              drop2, mpOwned);
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5H H2: the time compression policy
        sh3mod::CurrentScope scope(z);
        static SH3TcPolicyProvider tp = { sizeof(SH3TcPolicyProvider), 0, 0, TestTcCause, TestTcFrame, TestTcRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_TC_POLICY, 0, &tp, sizeof(tp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_TC_POLICY), "the time compression claim %d", claim);
        SH3CtxTcCause c = { sizeof(c), SH3TCC_ENEMY_DETECTED, SH3TC_NEW_CONTACT, 0x10003u, 8.0f, 256.0f, 1024.0f };
        float l1 = 8.0f, l2 = 8.0f, l3 = 1.0f;
        int a1 = SH3MOD_OVERRIDE(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &c, &l1);
        c.unit = 0x10001u;
        int a2 = SH3MOD_OVERRIDE(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &c, &l2);
        c.cause = SH3TCC_REAL_TIME;
        c.limit = 1.0f;
        int a3 = SH3MOD_OVERRIDE(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &c, &l3);
        bool inMission = sh3mod::g_inMission;
        sh3mod::g_inMission = true;
        s_fakeCap = -1.0f;
        sh3mod::TcFrame(false);
        float capClosed = s_fakeCap;
        sh3mod::TcFrame(true);
        float capOpen = s_fakeCap;
        SH3TimeCompression t;
        t.size = sizeof(t);
        int q = sh3mod::g_api.GetTimeCompression(&t);
        CHECK(a1 == SH3MOD_OK && l1 == 1024.0f && a2 == SH3MOD_DEFAULT && l2 == 8.0f && a3 == SH3MOD_DEFAULT
                  && l3 == 1.0f && capClosed == -1.0f && capOpen == 64.0f && q == SH3MOD_OK && t.limit == 1024.0f
                  && t.causes[SH3TCC_ENEMY_DETECTED] == 8.0f,
              "time compression: cause %d %g, %d %g, %d %g; frame %g %g; state %d %g %g", a1, l1, a2, l2, a3, l3,
              capClosed, capOpen, q, t.limit, t.causes[SH3TCC_ENEMY_DETECTED]);
        // SH3EV_TC_CHANGED: a drop to 8 the frame after ENEMY_DETECTED's cause; a rise with no cause
        CHECK(sh3mod::g_api.OnEvent(SH3EV_TC_CHANGED, OnTcChanged, 0) == SH3MOD_OK, "OnEvent(TC_CHANGED)");
        sh3mod::TcMission();
        sh3mod::TcFrameEvent(256.0f);       // (the first frame: nothing to compare)
        sh3mod::TcRecord(SH3TCC_ENEMY_DETECTED, SH3TC_NEW_CONTACT, 0x10002u, 8.0f);
        sh3mod::TcFrameEvent(256.0f);       // (the cause's frame: the compression drops at its end)
        sh3mod::TcFrameEvent(8.0f);
        SH3EvTcChanged drop = s_tcLast;
        int changes1 = s_tcChanges;
        sh3mod::TcFrameEvent(16.0f);
        CHECK(changes1 == 1 && drop.from == 256.0f && drop.to == 8.0f && drop.cause == SH3TCC_ENEMY_DETECTED
                  && drop.site == SH3TC_NEW_CONTACT && drop.unit == 0x10002u && s_tcChanges == 2
                  && s_tcLast.cause == SH3TCC_NONE && s_tcLast.from == 8.0f,
              "TC_CHANGED: %d %g->%g cause %d site %d unit %x; %d cause %d", changes1, drop.from, drop.to, drop.cause,
              drop.site, drop.unit, s_tcChanges, s_tcLast.cause);
        sh3mod::MissionLoading(true);
        bool mpOwned = SH3MOD_OWNED(SH3OV_TC_POLICY);
        sh3mod::MissionLoading(false);
        sh3mod::g_inMission = inMission;
        CHECK(!mpOwned && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_tcReleased == 1
                  && !SH3MOD_OWNED(SH3OV_TC_POLICY), "the time compression: multiplayer %d, the claim's end", mpOwned);
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5I I1: the music
        sh3mod::CurrentScope scope(z);
        static SH3MusicProvider mp = { sizeof(SH3MusicProvider), 0, 0, TestMusicState, TestMusicTrack, TestMusicRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_MUSIC, 0, &mp, sizeof(mp));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_MUSIC), "the music claim %d", claim);
        SH3MusicSituation s = { sizeof(s), 23, 1, 7, 2, 8 };
        sh3i32 st1 = 7, st2 = 7, st3 = 2;
        int a1 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_STATE, &s, &st1);
        s.deep = 0;
        int a2 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_STATE, &s, &st2);
        s.situation = 8;
        int a3 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_STATE, &s, &st3);
        SH3MusicPick p = { sizeof(p), 1, 3, "Calm" };
        SH3MusicTrack t1 = { sizeof(t1), 0, "data/sound/music/calm1.wav" };
        SH3MusicTrack t2 = t1, t3 = t1, t4 = t1;
        int k1 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_TRACK, &p, &t1);
        strcpy(p.stateName, "Hunted");
        int k2 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_TRACK, &p, &t2);
        p.tracks = 1;
        int k3 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_TRACK, &p, &t3);
        strcpy(p.stateName, "Out");
        int k4 = SH3MOD_OVERRIDE(SH3OV_MUSIC, SH3MOD_MUSIC_TRACK, &p, &t4);
        CHECK(a1 == SH3MOD_OK && st1 == 3 && a2 == SH3MOD_DEFAULT && st2 == 7 && a3 == SH3MOD_DEFAULT && st3 == 2
                  && k1 == SH3MOD_OK && !strcmp(t1.file, "zeta/music/calm.wav") && k2 == SH3MOD_OK && t2.track == 1
                  && !strcmp(t2.file, "data/sound/music/calm1.wav") && k3 == SH3MOD_DEFAULT && t3.track == 0
                  && k4 == SH3MOD_DEFAULT && !strcmp(t4.file, "data/sound/music/calm1.wav"),
              "music: state %d %d, %d %d, %d %d; track %d %s, %d %d, %d %d, %d %s", a1, st1, a2, st2, a3, st3, k1,
              t1.file, k2, t2.track, k3, t3.track, k4, t4.file);
        // SH3EV_MUSIC_CHANGED and GetSituation: two tracks start (the host keeps the last, its from the one before)
        CHECK(sh3mod::g_api.OnEvent(SH3EV_MUSIC_CHANGED, OnMusicChanged, 0) == SH3MOD_OK, "OnEvent(MUSIC_CHANGED)");
        bool inMission = sh3mod::g_inMission;
        sh3mod::g_inMission = true;
        SH3EvMusicChanged ev = { sizeof(ev), -1, 1, 0, "Calm", "data/sound/music/calm1.wav" };
        sh3mod::MusicStarted(&ev);
        SH3EvMusicChanged first = s_musicLast;
        SH3EvMusicChanged ev2 = { sizeof(ev2), -1, 3, -1, "Hunted", "zeta/music/hunted.wav" };
        sh3mod::MusicStarted(&ev2);
        SH3Situation sit;
        sit.size = sizeof(sit);
        int q = sh3mod::g_api.GetSituation(&sit);
        CHECK(s_musicChanges == 2 && first.to == 1 && first.track == 0 && s_musicLast.from == 1 && s_musicLast.to == 3
                  && s_musicLast.track == -1 && !strcmp(s_musicLast.file, "zeta/music/hunted.wav") && q == SH3MOD_OK
                  && sit.situation == 23 && sit.deep == 1 && sit.musicState == 3 && sit.musicTrack == -1
                  && !strcmp(sit.musicStateName, "Hunted") && !strcmp(sit.musicFile, "zeta/music/hunted.wav"),
              "MUSIC_CHANGED: %d, %d %d; %d->%d %d %s; situation %d: %d %d, %d %d %s %s", s_musicChanges, first.to,
              first.track, s_musicLast.from, s_musicLast.to, s_musicLast.track, s_musicLast.file, q, sit.situation,
              sit.deep, sit.musicState, sit.musicTrack, sit.musicStateName, sit.musicFile);
        sh3mod::g_inMission = false;
        int q2 = sh3mod::g_api.GetSituation(&sit);
        sh3mod::g_inMission = inMission;
        sh3mod::MissionLoading(true);
        bool mpOwned = SH3MOD_OWNED(SH3OV_MUSIC);       // (a presentation role: owned in multiplayer too)
        sh3mod::MissionLoading(false);
        CHECK(q2 == SH3MOD_E_STATE && mpOwned && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK
                  && s_musicReleased == 1 && !SH3MOD_OWNED(SH3OV_MUSIC),
              "the music: out of a mission %d, multiplayer %d, the claim's end", q2, mpOwned);
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5I I2: the camera director (the fake origin 100, 0, 200)
        sh3mod::CurrentScope scope(z);
        static SH3CameraDirector cd = { sizeof(SH3CameraDirector), 0, 0, TestCamEvent, TestCamFrame, TestCamRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_CAMERA_DIRECTOR, 0, &cd, sizeof(cd));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_CAMERA_DIRECTOR), "the camera director claim %d", claim);
        SH3ModCameraScene s;
        memset(&s, 0, sizeof(s));
        s.event = SH3CE_TORPEDO_CRUISE;
        s.priority = 3;
        s.lifeTime = s.timeLeft = 10.0f;
        s.name = "Torpedo Cruise";
        sh3i32 d1 = 0, d2 = 0;
        int a1 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_EVENT, &s, &d1);
        s.event = SH3CE_SHIP_SINK;
        s.name = "Ship Sink";
        s.hasTarget = 1;
        s.target[0] = 2.0f;
        s.target[1] = -0.1f;
        s.target[2] = 3.0f;
        int a2 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_EVENT, &s, &d2);
        for (int i = 0; i < 9; i++)
            s.rotation[i] = i % 4 ? 0.0f : 1.0f;
        s.timeLeft = 5.0f;
        int f1 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_FRAME, &s, &s);
        SH3ModCameraScene late = s;
        late.position[0] = 9.0f;
        late.timeLeft = 0.5f;
        int f2 = SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_FRAME, &late, &late);
        CHECK(a1 == SH3MOD_DEFAULT && d1 == 0 && a2 == SH3MOD_OK && d2 == 1 && f1 == SH3MOD_OK && s.position[0] == 2.0f
                  && s.position[1] == 2.0f && s.position[2] == -7.0f && s.rotation[0] == 1.0f && f2 == SH3MOD_DEFAULT
                  && late.position[0] == 9.0f,
              "camera director: event %d %d, %d %d; frame %d %g %g %g, %d %g", a1, d1, a2, d2, f1, s.position[0],
              s.position[1], s.position[2], f2, late.position[0]);
        bool inMission = sh3mod::g_inMission;
        sh3mod::g_inMission = true;
        SH3EventView v;
        v.size = sizeof(v);
        int q = sh3mod::g_api.GetEventView(&v);
        sh3mod::g_inMission = false;
        SH3EventView v2;
        v2.size = sizeof(v2);
        int q2 = sh3mod::g_api.GetEventView(&v2);
        sh3mod::g_inMission = inMission;
        CHECK(q == SH3MOD_OK && v.active == 1 && v.event == SH3CE_SHIP_SINK && v.directed == 1 && v.shown == 1
                  && !v.mainView && v.timeLeft == 6.0f && !strcmp(v.name, "Ship Sink") && v.pose.x == 1010.0
                  && v.pose.y == 5.0f && v.pose.z == 1980.0 && v.pose.rotation[4] == 1.0f && q2 == SH3MOD_E_STATE,
              "GetEventView %d: %d %d %d %d %d %g %s, %g %g %g; out of a mission %d", q, v.active, v.event, v.directed,
              v.shown, v.mainView, v.timeLeft, v.name, v.pose.x, v.pose.y, v.pose.z, q2);
        CHECK(sh3mod::g_api.OnEvent(SH3EV_CAMERA_EVENT, OnCameraEvent, 0) == SH3MOD_OK, "OnEvent(CAMERA_EVENT)");
        {   // step 8 WP6: GetBoatState, GetMenuString (any time); QueueCrewOrder (zeta: a simulation mod)
            bool inM = sh3mod::g_inMission;
            sh3mod::g_inMission = true;
            SH3BoatState b;
            b.size = sizeof(b);
            int qb = sh3mod::g_api.GetBoatState(&b);
            char m[64], tiny[4];
            int qm = sh3mod::g_api.GetMenuString(4409, m, sizeof(m));
            int qn = sh3mod::g_api.GetMenuString(1, m + 40, 8);
            int qt = sh3mod::g_api.GetMenuString(4409, tiny, sizeof(tiny));
            int o1 = sh3mod::g_api.QueueCrewOrder(13, 0, 0, 0, 0);
            int o2 = sh3mod::g_api.QueueCrewOrder(14, 0x40a00000, 0, 0, SH3CO_HEAD);
            int o3 = sh3mod::g_api.QueueCrewOrder(14, 0, 0, 0, 2);
            sh3mod::g_inMission = false;
            int qb2 = sh3mod::g_api.GetBoatState(&b);
            int o4 = sh3mod::g_api.QueueCrewOrder(14, 0, 0, 0, 0);
            sh3mod::g_inMission = inM;
            CHECK(qb == SH3MOD_OK && b.keelDepth == 20.0f && b.seaFloorDepth == 85.0f && b.periscopeDepth == 11.0f
                      && b.crashDepth == 70.0f && qb2 == SH3MOD_E_STATE && qm == SH3MOD_OK
                      && !strcmp(m, "We're in shallow waters, sir!") && qn == SH3MOD_E_NOTFOUND && qt == SH3MOD_E_INVALID
                      && o1 == SH3MOD_E_REFUSED && o2 == SH3MOD_OK && s_fakeOrder[0] == 14 && s_fakeOrder[1] == 0x40a00000
                      && s_fakeOrder[2] == 1 && o3 == SH3MOD_E_INVALID && o4 == SH3MOD_E_STATE,
                  "step 8 WP6: GetBoatState %d %g %g, %d; GetMenuString %d %d %d; QueueCrewOrder %d %d %d %d", qb,
                  b.keelDepth, b.seaFloorDepth, qb2, qm, qn, qt, o1, o2, o3, o4);
        }
        {   // step 8 WP7: UpdateTexture, GetEnvColorTable / SetEnvColorTable (zeta: a simulation mod)
            bool inM = sh3mod::g_inMission;
            sh3mod::g_inMission = true;
            const sh3u32 px[4] = { 0xff102030, 0xff405060, 0x80000000, 0xffffffff };
            int t1 = sh3mod::g_api.UpdateTexture("tex/Sky_atl1.tga", px, 2, 2);
            int t2 = sh3mod::g_api.UpdateTexture("tex/none.tga", px, 2, 2);
            int t3 = sh3mod::g_api.UpdateTexture("tex/Sky_atl1.tga", px, 1, 4);
            int t4 = sh3mod::g_api.UpdateTexture("tex/Sky_atl1.tga", 0, 2, 2);
            SH3EnvColorSet sets[2];
            memset(sets, 0, sizeof(sets));
            sets[1].sunAltitude = 30.0f;
            sets[1].fog = 0xff8090a0;
            sets[1].sunLightMultiplication = 1.25f;
            int e1 = sh3mod::g_api.SetEnvColorTable(1, sets, 2);
            int e2 = sh3mod::g_api.SetEnvColorTable(1, sets, 1);
            SH3EnvColorSet back[2];
            memset(back, 0, sizeof(back));
            sh3i32 n = 0, n2 = -1, n3 = -1;
            int e3 = sh3mod::g_api.GetEnvColorTable(1, back, 2, &n);
            int e4 = sh3mod::g_api.GetEnvColorTable(0, 0, 0, &n2);
            int e5 = sh3mod::g_api.GetEnvColorTable(5, 0, 0, &n3);
            sh3mod::g_inMission = false;
            int e6 = sh3mod::g_api.SetEnvColorTable(1, sets, 2);
            sh3mod::g_inMission = inM;
            CHECK(t1 == SH3MOD_OK && s_fakeTex[1] == 0xff405060 && t2 == SH3MOD_E_NOTFOUND && t3 == SH3MOD_E_INVALID
                      && t4 == SH3MOD_E_INVALID && e1 == SH3MOD_OK && e2 == SH3MOD_E_INVALID && e3 == SH3MOD_OK && n == 2
                      && back[1].fog == 0xff8090a0 && back[1].sunLightMultiplication == 1.25f && e4 == SH3MOD_OK && n2 == 2
                      && e5 == SH3MOD_E_NOTFOUND && e6 == SH3MOD_E_STATE,
                  "step 8 WP7: UpdateTexture %d %d %d %d; SetEnvColorTable %d %d; GetEnvColorTable %d %d %d %d %d; out of a "
                  "mission %d", t1, t2, t3, t4, e1, e2, e3, n, e4, n2, e5, e6);
        }
        sh3mod::MissionLoading(true);
        bool mpOwned = SH3MOD_OWNED(SH3OV_CAMERA_DIRECTOR);
        sh3mod::MissionLoading(false);
        CHECK(mpOwned && sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_camReleased == 1
                  && !SH3MOD_OWNED(SH3OV_CAMERA_DIRECTOR), "the camera director: multiplayer %d, the claim's end",
              mpOwned);
    }
    if (sh3mod::ModRecord *z = ModById("zeta")) {   // step 5D D3: the air strikes (the role, SpawnAirStrike)
        sh3mod::CurrentScope scope(z);
        static SH3AirStrikeProvider ap = { sizeof(SH3AirStrikeProvider), 0, 0, TestAirSession, TestAirPair,
                                           TestAirRelease };
        sh3i32 claim = sh3mod::g_api.ClaimOverride(SH3OV_AIRSTRIKE, 0, &ap, sizeof(ap));
        CHECK(claim > 0 && SH3MOD_OWNED(SH3OV_AIRSTRIKE), "the air strike claim %d", claim);
        SH3AirSession ss = { sizeof(ss), 2, 1, 5, 10, 0.1f, 0.1f, 0.05f };
        sh3i32 run = 0;
        int sr = SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_SESSION, &ss, &run);
        SH3AirPair pp;
        memset(&pp, 0, sizeof(pp));
        pp.size = sizeof(pp);
        pp.squadron = -1;
        SH3AirDecision d = { 0, -1, 0 };
        int pr = SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_PAIR, &pp, &d);
        pp.gameStrike = 1;
        SH3AirDecision g = { 1, 0, 4 };
        int pg = SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_PAIR, &pp, &g);
        CHECK(sr == SH3MOD_OK && run == 1 && pr == SH3MOD_OK && d.strike == 1 && d.squadron == -1 && d.planes == 3
                  && pg == SH3MOD_DEFAULT && g.strike == 1 && g.planes == 4,
              "Session / Pair: %d %d, %d %d %d %d, %d", sr, run, pr, d.strike, d.squadron, d.planes, pg);
        CHECK(sh3mod::g_api.ReleaseOverride(claim) == SH3MOD_OK && s_airReleased == 1 && s_airCalls == 3
                  && !SH3MOD_OWNED(SH3OV_AIRSTRIKE), "the air strike claim's end");
    }
    // loads: the data comes back at the mission start of a save mode, then SAVE_LOADED
    SH3MOD_SAVE_LOADING(saves, "s1")                            // the same mods: no message
    SH3MOD_EV_LOGIC_STEP(91.0f, 19400101L, 1)                  // the replay of its history: flagged
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_SINGLE_MISSION_SAVE, false)
    {
        std::string v;
        CHECK(CareerGet("zeta", "plan", &v) == SH3MOD_E_STATE, "career data in a single mission");
    }
    {   // step 7: the save's unit controls are back before the simulation runs; an order arrives; a unit sinks
        double orderX = 0.0;
        int f2 = UnitFlags(kUnits[2]), f1 = UnitFlags(kUnits[1], 0, &orderX);
        CHECK(f2 == (SH3UC_HOLD | SH3UC_WEAPONS_HOLD | SH3UC_LEADER) && f1 == SH3UC_ORDER && orderX == -590000.0,
              "controls after the load %x %x %g", f2, f1, orderX);
        s_hook7.done(kUnits[1], SH3UC_ORDER);
        CHECK(UnitFlags(kUnits[1]) == -1, "the arrived order stayed");
        s_rand[2] = Rand("zeta", 0);                  // step 5A: the stream goes on from the save
        s_sunk = kUnits[2];
        SH3MOD_UNITS_FRAME()
        CHECK(UnitFlags(kUnits[2]) == -1 && !sh3mod::g_unitControls, "a sunk unit's controls stayed");
        s_sunk = SH3_NO_UNIT;
    }
    SH3MOD_EV_LOGIC_STEP(91.0f, 19400101L, 2)                  // live: not flagged
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_SINGLE_MISSION_SAVE, false)
    SH3MOD_SAVE_LOADING(saves, "other")                         // another simulation mod set: the message, once
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    {   // step 5A A4: the next patrol reads the career data back; zeta removes its values, good keeps its own
        std::string v, g;
        CHECK(CareerGet("zeta", "plan", &v) == SH3MOD_OK && v == "convoy 3" && CareerGet("good", "plan", &g) == SH3MOD_OK
                  && g == "good's", "career data in the next patrol '%s' '%s'", v.c_str(), g.c_str());
        CHECK(CareerGet("zeta", "tally", &v) == SH3MOD_OK && v == "7", "zeta's second value '%s'", v.c_str());
        CHECK(CareerPut("zeta", "plan", 0) == SH3MOD_OK && CareerPut("zeta", "tally", 0) == SH3MOD_OK
                  && CareerGet("zeta", "plan", &v) == SH3MOD_E_NOTFOUND, "career data removed");
    }
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER_SAVE, false)
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER, false)
    {
        std::string v, g;
        CHECK(CareerGet("zeta", "plan", &v) == SH3MOD_E_NOTFOUND && CareerGet("good", "plan", &g) == SH3MOD_OK,
              "career data after the removal: zeta %d", CareerGet("zeta", "plan", &v));
        CHECK(CareerPut("good", "plan", 0) == SH3MOD_OK, "good's career data removed");
    }
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER, false)
    CHECK(!CareerFile(), "a career data file with no data left");
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER, false)
    CHECK(CareerPut("zeta", "plan", "again") == SH3MOD_OK, "career data put again");
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER, false)
    {   // the game deletes the career: the data goes with it
        char cfg[MAX_PATH];
        sprintf(cfg, "%sCareers.cfg", s_careerFolder);
        CHECK(CareerFile(), "no career data file before the career's deletion");
        SH3MOD_CAREER_DELETED(cfg)
        CHECK(!CareerFile(), "the career data stayed after the career's deletion");
    }
    {   // step 5A A6: a damaged career data file is kept aside, the patrol starts empty; the deletion takes it too
        char p[MAX_PATH], cfg[MAX_PATH];
        sprintf(p, "%sCareers.sh3mods", s_careerFolder);
        sprintf(cfg, "%sCareers.cfg", s_careerFolder);
        if (FILE *f = fopen(p, "wb")) {
            fputs("SH3MODC damaged", f);
            fclose(f);
        }
        SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER, false)
        std::string v;
        CHECK(!CareerFile() && Exists(s_careerFolder, "Careers.sh3mods.bad") && CareerGet("zeta", "plan", &v)
                  == SH3MOD_E_NOTFOUND, "a damaged career data file");
        SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER, false)
        CHECK(!CareerFile(), "a career data file written with no data");
        SH3MOD_CAREER_DELETED(cfg)
        CHECK(!Exists(s_careerFolder, "Careers.sh3mods.bad"), "the kept damaged file stayed after the career's deletion");
    }
    SH3MOD_SAVE_LOADING(saves, "none")                          // no mods file
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER_SAVE, false)
    SH3MOD_SAVE_LOADING(saves, "bad")                           // a damaged file
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER_SAVE, false)
    SH3MOD_SAVE_LOADING(saves, "newer")                         // a later format
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER_SAVE, false)
    SH3MOD_SAVE_LOADING(saves, "s1")                            // a load that does not start a saved mission:
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER, false)  // no data, no SAVE_LOADED
    {   // step 5A: a fresh start seeds the streams again (the same game state: the same numbers)
        sh3u32 r0 = Rand("zeta", 0), r1 = Rand("zeta", 0), r2 = Rand("zeta", 0);
        CHECK(r0 == s_rand[0] && r1 == s_rand[1] && r2 == s_rand[2], "random after a fresh start %08x %08x %08x, "
              "the load's third %08x", r0, r1, r2, s_rand[2]);
    }
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_CAREER, true)
    // step 3: in a multiplayer mission a simulation role has no owner (the game's weather runs); after it, again
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_SINGLE_MISSION, true)
    CHECK(!s_hook.owned(SH3OV_WEATHER) && !sh3mod::g_roleOwned[SH3OV_WEATHER], "the weather owned in a multiplayer mission");
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_SINGLE_MISSION, true)
    CHECK(s_hook.owned(SH3OV_WEATHER), "the weather not owned again after the multiplayer mission");
    SH3MOD_EV_FRAME((float)Touch(1), 1.0f, false, true)
    CHECK(s_evaluated == 1, "FRAME arguments evaluated %d times with listeners", s_evaluated);

    TestFn now = Find("good.sh3mod.dll", "Test_LogNow");
    CHECK(now && now() == SH3MOD_E_STATE, "API call outside a callback gave %d", now ? now() : 0);
    TestFn thread = Find("good.sh3mod.dll", "Test_LogFromThread");
    CHECK(thread && thread() == SH3MOD_E_THREAD, "API call from a thread gave %d", thread ? thread() : 0);

    sh3mod::Shutdown();
    CHECK(sh3mod::ModCount() == 0, "mods left after shutdown");
    {   // step 5A: the owner cache follows the claims (all ended)
        sh3mod::OverrideMatch u1 = { SH3SCOPE_SIDE | SH3SCOPE_UNITS, 1, 0, kUnits[1], 0, 0 };
        CHECK(!sh3mod::OwnerFor(SH3OV_UNIT_AI, u1), "a cached owner after shutdown");
    }
    CHECK(sh3mod::g_keyBindings == 0 && !sh3mod::g_timeCapActive, "key bindings or caps left after shutdown");
    CHECK(s_imageLoads == 2, "images loaded %d times, expected 2 (pic.tga once, the missing file once)", s_imageLoads);
    CHECK(GetModuleHandleA("good.sh3mod.dll") == 0, "good.sh3mod.dll still loaded after shutdown");
    CHECK(sh3mod::g_eventHandlers[SH3EV_FRAME] == 0, "handlers left after shutdown");

    printf(s_failures ? "test_host: %d failure(s)\n" : "test_host: ok\n", s_failures);
    return s_failures ? 1 : 0;
}
