// ModRadio.cpp -- the radio traffic to the player, the override role SH3OV_RADIO (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md H1).  Host side: the owner's Message, CanReceive, Step or ContactReport for one call.  The
// game's side asks through SH3MOD_OVERRIDE(SH3OV_RADIO, call, &context, &out) with its own answer in *out: sh3.exe
// CRadioReports::ShowRadioMessage (every message the player receives), CRadioReports::AreRadioReportsOn,
// CRadioMessageList::Update (the campaign's messages), CMisUnitsConfig::UpdateRadioReports (the contact reports).  An
// answer out of range keeps the game's (logged once per mod and call).
// Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_RADIO_*
#include <string.h>
#include <string>
#include <vector>

namespace sh3mod
{
int g_radioSource = SH3RS_OTHER;            // (ModHost.h)
bool g_radioTcDrop = true;
int g_radioBusy = 0;

namespace
{
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3RadioProvider *p = (const SH3RadioProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}

bool Bit(sh3i32 v) { return v == 0 || v == 1; }

void Refused(const OverrideClaim &owner, const char *call)
{
    static const ModRecord *s_logged[8];
    static const char *s_call[8];
    for (int i = 0; i < 8; i++) {
        if (s_logged[i] == owner.mod && s_call[i] == call)
            return;
        if (!s_logged[i]) {
            s_logged[i] = owner.mod;
            s_call[i] = call;
            break;
        }
    }
    HostLog("radio: '%s' answered %s out of range: the game's answer stands", owner.mod->id, call);
}

// CanReceive, Step, ContactReport: an sh3i32 0 / 1
template <class C>
int AskBit(const OverrideClaim &owner, int (SH3MOD_CALL *fn)(void *, const C *, sh3i32 *), const char *name,
           const void *context, void *out)
{
    const SH3RadioProvider *p = (const SH3RadioProvider *)owner.callbacks;
    sh3i32 work = *(sh3i32 *)out;
    int r;
    {
        CurrentScope scope(owner.mod);
        r = fn(p->user, (const C *)context, &work);
    }
    if (r != SH3MOD_OK)
        return SH3MOD_DEFAULT;
    if (!Bit(work)) {
        Refused(owner, name);
        return SH3MOD_DEFAULT;
    }
    *(sh3i32 *)out = work;
    return SH3MOD_OK;
}
}

int RadioCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3RadioProvider *p = (const SH3RadioProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_RADIO_MESSAGE: {
        if (!Has(owner, offsetof(SH3RadioProvider, Message)) || !p->Message)
            return SH3MOD_DEFAULT;
        SH3RadioDelivery work = *(SH3RadioDelivery *)out;
        int r;
        {
            CurrentScope scope(owner.mod);
            r = p->Message(p->user, (const SH3RadioIncoming *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (!Bit(work.deliver) || !Bit(work.sound) || !Bit(work.dropTimeCompression)) {
            Refused(owner, "Message");
            return SH3MOD_DEFAULT;
        }
        *(SH3RadioDelivery *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_RADIO_CAN_RECEIVE:
        if (!Has(owner, offsetof(SH3RadioProvider, CanReceive)) || !p->CanReceive)
            return SH3MOD_DEFAULT;
        return AskBit<SH3RadioReception>(owner, p->CanReceive, "CanReceive", context, out);
    case SH3MOD_RADIO_STEP:
        if (!Has(owner, offsetof(SH3RadioProvider, Step)) || !p->Step)
            return SH3MOD_DEFAULT;
        return AskBit<SH3RadioStep>(owner, p->Step, "Step", context, out);
    case SH3MOD_RADIO_CONTACT:
        if (!Has(owner, offsetof(SH3RadioProvider, ContactReport)) || !p->ContactReport)
            return SH3MOD_DEFAULT;
        return AskBit<SH3RadioContact>(owner, p->ContactReport, "ContactReport", context, out);
    default:
        return SH3MOD_DEFAULT;
    }
}

// ---- part 3: the queries, ReportContact, RadioMessage's SH3RADIO_DEFERRED queue
namespace
{
struct Deferred {
    std::string from, title, text;
    bool hasFrom, hasTitle, sound;
};
const size_t kMaxDeferred = 64;             // (all mods together)
std::vector<Deferred> s_deferred;
}

int g_radioDeferred = 0;                    // s_deferred.size(), for the logic step hook

int RadioDefer(const char *from, const char *title, const char *text, bool sound)
{
    if (s_deferred.size() >= kMaxDeferred)
        return SH3MOD_E_REFUSED;
    Deferred d;
    d.hasFrom = from != 0;
    d.hasTitle = title != 0;
    d.from = from ? from : "";
    d.title = title ? title : "";
    d.text = text;
    d.sound = sound;
    s_deferred.push_back(d);
    g_radioDeferred = (int)s_deferred.size();
    return SH3MOD_OK;
}

void RadioDeferredStep()
{
    if (s_deferred.empty() || g_replaying || !g_inMission || !Game().RadioCanReceive())
        return;
    std::vector<Deferred> due;
    due.swap(s_deferred);                   // (a message the game refuses now is not kept)
    g_radioDeferred = 0;
    for (size_t i = 0; i < due.size(); i++)
        Game().RadioMessage(due[i].hasFrom ? due[i].from.c_str() : 0, due[i].hasTitle ? due[i].title.c_str() : 0,
                            due[i].text.c_str(), due[i].sound);
    g_radioDeferred = (int)s_deferred.size();     // (a mod deferred another while one was delivered)
}

void RadioMission()
{
    s_deferred.clear();
    g_radioDeferred = 0;
}

int SH3MOD_CALL Api_GetRadioState(SH3RadioState *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3RadioState))
        return ApiError(mod, "GetRadioState", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    SH3RadioState s;
    memset(&s, 0, sizeof(s));
    int r = Game().RadioState(&s);
    if (r != SH3MOD_OK)
        return r;
    s.deferred = (sh3i32)s_deferred.size();
    s.size = out->size;
    memcpy(out, &s, sizeof(s));
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetRadioLog(sh3i32 index, SH3RadioLogEntry *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3RadioLogEntry) || index < 0)
        return ApiError(mod, "GetRadioLog", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    sh3u32 size = out->size;
    memset(out, 0, sizeof(SH3RadioLogEntry));
    out->size = size;
    return Game().RadioLog(index, out);
}

int SH3MOD_CALL Api_ReportContact(SH3Unit unit)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (unit == SH3_NO_UNIT)
        return ApiError(mod, "ReportContact", SH3MOD_E_INVALID);
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "ReportContact", SH3MOD_E_PRESENTATION);
    return Game().RadioReport(unit);
}

void RadioClaimEnded(const OverrideClaim &claim)
{
    const SH3RadioProvider *p = (const SH3RadioProvider *)claim.callbacks;
    g_radioTcDrop = true;
    if (Has(claim, offsetof(SH3RadioProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
}
