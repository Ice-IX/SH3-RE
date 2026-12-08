// t_cp.cpp - differential tests of the community-patch calculators (CommunityPatches/*Calc.cpp, pure functions).
// Compiled with the CommunityPatches TUs' own flags under each compiler (run_diff.py); see diffrec.h.
#include "diffrec.h"
#include "CPHsieCore.h"
#include "CPHsieCrew.h"
#include "CPHsieSensors.h"
#include "CPStieblerCmd.h"
#include "CPStieblerSim.h"
#include "CPHsieRadio.h"

using namespace cp;

// edge values mixed into the float inputs (one in eight samples)
// (index 1 is -0.0: VC7.1 folds a -0.0f literal to +0.0, so it is made from its bits)
static const float kEdge[] = { 0.0f, 0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, 2.5f, 3.5f, 0.49999997f, 0.50000006f,
                               1000.0f, 1000.5f, 2000.0f, 4000.0f, 9000.0f, 12000.0f, 1e-30f, 1e30f, 8388608.5f,
                               16777216.0f, 2147483648.0f, -2147483648.0f };
static float EdgeOr(DrRng& r, float v)
{
    if ((r.u32() & 7) == 0) {
        unsigned i = r.u32() % (sizeof kEdge / sizeof kEdge[0]);
        return i == 1 ? dr_bits_f(0x80000000u) : kEdge[i];
    }
    return v;
}
static double EdgeOrD(DrRng& r, double v)
{
    static const double e[] = { 0.0, 0.5, 1.5, 2.5, -0.5, -1.5, 0.49999999999999994, 4503599627370495.5,
                                4503599627370496.0, 2147483647.5, -2147483648.5, 1e15 + 0.5 };
    if ((r.u32() & 7) == 0)
        return e[r.u32() % (sizeof e / sizeof e[0])];
    return v;
}

void RunCp(int n)
{
    DrRng r(0xC0FFEE);
    {   // RoundNearestEven(double): floor + compare + (int)
        DrTable t = dr_table("cp.RoundNearestEven", "D:x i:ret");
        for (int k = 0; k < n; k++) {
            double x = EdgeOrD(r, (k & 1) ? dr_grid(r, -5000.0, 5000.0, 2) : dr_logd(r, -4, 31));
            dr_fpu_game();
            int v = core::RoundNearestEven(x);
            dr_d(t, x); dr_i(t, v);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.RangeRoundOf", "F:x f:ret");
        for (int k = 0; k < n; k++) {
            float x = EdgeOr(r, dr_gridf(r, 0.0, 20000.0));
            dr_fpu_game();
            float v = core::RangeRoundOf(x);
            dr_f(t, x); dr_f(t, v);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.TelegraphCapOf", "F:tel F:limit b:ret f:capped");
        for (int k = 0; k < n; k++) {
            float tel = EdgeOr(r, dr_gridf(r, -1.0, 1.0)), lim = dr_gridf(r, 0.0, 1.0);
            float cap = -7.0f;
            dr_fpu_game();
            bool b = core::TelegraphCapOf(tel, lim, &cap);
            dr_f(t, tel); dr_f(t, lim); dr_b(t, b); dr_f(t, cap);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.AtLeastOnceOf", "F:p F:n d:ret");
        for (int k = 0; k < n; k++) {
            float p = dr_gridf(r, 0.0, 1.0), m = (k & 1) ? dr_gridf(r, 0.0, 1024.0) : (float)r.range(0, 64);
            dr_fpu_game();
            double v = core::AtLeastOnceOf(p, m);
            dr_f(t, p); dr_f(t, m); dr_d(t, v);
        }
        dr_close(t);
    }
    {   // iterated: the per-second gate at a fixed dt
        DrTable t = dr_table("cp.PerSecondStep (iterated)", "F:dt I:step f:acc b:ret");
        static const float dts[] = { 0.01f, 1.0f / 30.0f, 0.0333f, 0.1f, 0.37f };
        int steps = g_drQuick ? 20000 : 400000;
        for (int j = 0; j < 5; j++) {
            float acc = 0.0f;
            for (int s = 0; s < steps; s++) {
                dr_fpu_game();
                bool b = core::PerSecondStep(&acc, dts[j]);
                if (s % 50 == 49 || b) {
                    dr_f(t, dts[j]); dr_i(t, s); dr_f(t, acc); dr_b(t, b);
                }
            }
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.NightFactorOf", "F:sunY F:factor F:high F:low f:ret");
        for (int k = 0; k < n; k++) {
            float y = dr_gridf(r, -1.0, 1.0), f = dr_gridf(r, 0.0, 1.0), hi = dr_gridf(r, 0.0, 0.25),
                  lo = dr_gridf(r, -0.25, 0.0);
            dr_fpu_game();
            float v = core::NightFactorOf(y, f, hi, lo);
            dr_f(t, y); dr_f(t, f); dr_f(t, hi); dr_f(t, lo); dr_f(t, v);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.InRangeOf", "B:career F:range F:rain F:wind F:limW F:limR I:fog b:ret b:weather "
                             "i:fog f:rain i:rainX2 f:wind i:windInt i:bad i:badWind");
        for (int k = 0; k < n; k++) {
            bool career = (r.u32() & 1) != 0;
            float range = dr_gridf(r, 0.0, 20.0), rain = EdgeOr(r, dr_gridf(r, 0.0, 10.0)),
                  wind = EdgeOr(r, dr_gridf(r, 0.0, 20.0)), lw = dr_gridf(r, 0.0, 20.0), lr = dr_gridf(r, 0.0, 10.0);
            int fog = r.range(0, 3);
            core::WeatherSnapshot s;
            memset(&s, 0, sizeof s);
            dr_fpu_game();
            bool b = core::InRangeOf(career, range, rain, wind, lw, lr, fog, &s);
            dr_b(t, career); dr_f(t, range); dr_f(t, rain); dr_f(t, wind); dr_f(t, lw); dr_f(t, lr); dr_i(t, fog);
            dr_b(t, b); dr_b(t, s.weather); dr_i(t, s.fog); dr_f(t, s.rain); dr_i(t, s.rainX2); dr_f(t, s.wind);
            dr_i(t, s.windInt); dr_i(t, s.badWeather); dr_i(t, s.badWeatherWind);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.RepairHoursOf+RepairStepOf", "F:t F:factor i:hours f:step");
        for (int k = 0; k < n; k++) {
            float tt = dr_gridf(r, 0.0, 200000.0), f = dr_gridf(r, 0.0625, 8.0);
            dr_fpu_game();
            int h = crew::RepairHoursOf(tt, f);
            float st = crew::RepairStepOf(tt, f);
            dr_f(t, tt); dr_f(t, f); dr_i(t, h); dr_f(t, st);
        }
        dr_close(t);
    }
    {   // iterated: the oxygen model, one tick per game second under water
        DrTable t = dr_table("cp.OxygenTickOf (iterated)", "I:mode I:crew I:step i:ret f:pct b:resetTC f:deficit "
                             "f:last i:latch f:air");
        int steps = g_drQuick ? 20000 : 200000;
        for (int mode = 0; mode < 4; mode++) {
            crew::O2State s;
            memset(&s, 0, sizeof s);
            float air = 0.0f;
            int crewN = 20 + 7 * mode;
            for (int st = 0; st < steps; st++) {
                s.activity = (st / 600) & 3;
                float pct = -1.0f;
                bool reset = false;
                dr_fpu_game();
                int m = crew::OxygenTickOf(&s, &air, mode, crewN, 1.0f, 3.0f, &pct, &reset);
                if (st % 100 == 99 || m) {
                    dr_i(t, mode); dr_i(t, crewN); dr_i(t, st); dr_i(t, m); dr_f(t, pct); dr_b(t, reset);
                    dr_f(t, s.deficit); dr_f(t, s.lastPercent); dr_i(t, s.bottledLatch); dr_f(t, air);
                }
            }
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.UTankerFuelOf+StoreOf", "D:fuel D:max F:frac U:rnd d:fuel f:store");
        for (int k = 0; k < n; k++) {
            double fuel = dr_grid(r, 0.0, 120000.0, 8), mx = dr_grid(r, 1.0, 120000.0, 8);
            float fr = dr_gridf(r, 0.0, 1.0);
            unsigned rn = r.u32() & 0xffff;
            dr_fpu_game();
            double v = crew::UTankerFuelOf(fuel, mx, fr);
            float s = crew::UTankerStoreOf((float)fuel, (float)mx, rn);
            dr_d(t, fuel); dr_d(t, mx); dr_f(t, fr); dr_u(t, rn); dr_d(t, v); dr_f(t, s);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.WatchOfficerRangeOf", "F:hundreds B:km B:fix f:ret");
        for (int k = 0; k < n; k++) {
            float h = EdgeOr(r, dr_gridf(r, 0.0, 200.0));
            bool km = (r.u32() & 1) != 0, fix = (r.u32() & 1) != 0;
            dr_fpu_game();
            float v = hsie::WatchOfficerRangeOf(h, km, fix);
            dr_f(t, h); dr_b(t, km); dr_b(t, fix); dr_f(t, v);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.Diesel", "F:tel I:damaged F:tc F:e0 F:e1 d:prob d:perReal b:tie i:engine f:dmg "
                             "i:nDamaged i:nDestroyed");
        hsie::DieselParams p = { 0.0001f, 0.5f, { 1.0f, 1.5f, 2.0f }, { 2.0f, 1.5f, 1.0f } };
        for (int k = 0; k < n; k++) {
            float tel = dr_gridf(r, 0.0, 1.0), tc = (k & 3) ? (float)r.range(1, 256) : dr_gridf(r, 0.0, 256.0);
            float e0 = (k & 7) ? dr_gridf(r, 0.0, 1.0) : 1.0f, e1 = (k & 5) ? dr_gridf(r, 0.0, 1.0) : e0;
            int dmg = r.range(0, 3), d1 = 0, d2 = 0;
            dr_fpu_game();
            double pr = hsie::DieselProbabilityOf(tel, dmg, p);
            double pp = hsie::DieselPerRealSecondOf(pr, tc);
            hsie::DieselCountOf(e0, e1, &d1, &d2);
            bool tie = hsie::DieselTieOf(e0, e1, d2);
            int eng = hsie::DieselEngineOf(e0, e1, d2, (k & 1) != 0);
            float dd = hsie::DieselDamageOf(e0, e1);
            dr_f(t, tel); dr_i(t, dmg); dr_f(t, tc); dr_f(t, e0); dr_f(t, e1); dr_d(t, pr); dr_d(t, pp); dr_b(t, tie);
            dr_i(t, eng); dr_f(t, dd); dr_i(t, d1); dr_i(t, d2);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.Sensors misc", "F:depth I:class F:speed F:wind I:day I:mag F:tel b:radar i:fogw "
                             "b:vib b:lower f:snorkelCap f:dud i:count i:deaf f:diveMin");
        static const float impact[3] = { 0.3f, 0.15f, 0.05f }, magnetic[3] = { 0.5f, 0.3f, 0.1f };
        for (int k = 0; k < n; k++) {
            float depth = dr_gridf(r, -2.0, 300.0), sp = dr_gridf(r, -20.0, 20.0), wind = dr_gridf(r, 0.0, 20.0),
                  tel = dr_gridf(r, -1.0, 1.0);
            int cls = r.range(-1, 4), day = r.range(0, 2400), mag = r.range(0, 1);
            bool vib = false, low = false;
            int count = r.range(-1, 12), deaf = -1;
            int fogNow = r.range(0, 3), fogPrev = r.range(0, 3), wait = r.range(-100, 100000);
            dr_fpu_game();
            bool rad = hsie::RadarClearMannedOf(depth, cls);
            int fw = hsie::FogWarningOf(fogNow, fogPrev, depth, cls);
            hsie::PeriscopesOf(depth, cls, sp, 4.0f, 6.0f, &vib, &low);
            float sc = hsie::SnorkelCapOf(wind, 8.0f, 12.0f);
            float dud = hsie::DudProbabilityOf(depth, wind, mag, day, impact, magnetic);
            hsie::HydrophoneStepOf(depth, cls, (k & 1) != 0, tel, &count, &deaf);
            float dw = hsie::DiveWaitMinutesOf(wait);
            dr_f(t, depth); dr_i(t, cls); dr_f(t, sp); dr_f(t, wind); dr_i(t, day); dr_i(t, mag); dr_f(t, tel);
            dr_b(t, rad); dr_i(t, fw); dr_b(t, vib); dr_b(t, low); dr_f(t, sc); dr_f(t, dud); dr_i(t, count);
            dr_i(t, deaf); dr_f(t, dw);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.Stiebler Cmd", "F:elapsed I:minutes U:rnd F:hull I:total I:excl F:compr F:minTC "
                             "b:dueTime b:saved i:surv i:dead b:minTC f:compr");
        for (int k = 0; k < n; k++) {
            float el = dr_gridf(r, 0.0, 7200.0), hull = dr_gridf(r, 0.0, 100.0), compr = dr_gridf(r, 0.0, 64.0),
                  mtc = dr_gridf(r, 0.0, 64.0);
            int mins = r.range(0, 120), tot = r.range(0, 60), ex = r.range(0, 60);
            unsigned rn = r.u32();
            int sv = 0, dd = 0;
            float pm = 0, mx = 0;
            dr_fpu_game();
            bool due = stiebler::ScuttleDueByTimeOf(el, mins);
            bool saved = stiebler::SavedByUboatOf(rn, hull);
            stiebler::SurvivorSplitOf(tot, ex, rn, &sv, &dd);
            float c2 = compr;
            bool mt = stiebler::MinimumTCOf(&c2, &pm, &mx, mtc);
            dr_f(t, el); dr_i(t, mins); dr_u(t, rn); dr_f(t, hull); dr_i(t, tot); dr_i(t, ex); dr_f(t, compr);
            dr_f(t, mtc); dr_b(t, due); dr_b(t, saved); dr_i(t, sv); dr_i(t, dd); dr_b(t, mt); dr_f(t, c2);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.Stiebler Sim", "F:h F:depth I:fog I:wind F:zoom F:ordered F:saved F:speed F:tc "
                             "f:asdic i:band f:meter i:mark f:silent f:fido b:fidoHit");
        static const float bands[3] = { 50.0f, 100.0f, 150.0f }, minS[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
        static const float limits[5] = { 1.0f, 4.0f, 10.0f, 25.0f, 50.0f };
        for (int k = 0; k < n; k++) {
            float h = dr_gridf(r, -250.0, 10.0), depth = dr_gridf(r, 0.0, 250.0), zoom = dr_gridf(r, 0.0, 60.0),
                  ord = dr_gridf(r, 0.0, 300.0), sav = dr_gridf(r, 0.0, 300.0), sp = dr_gridf(r, 0.0, 8.0),
                  tc = dr_gridf(r, 0.0, 512.0);
            int fog = r.range(0, 3), wind = r.range(0, 15), band = -1;
            unsigned r4 = r.u32() & 15;
            dr_fpu_game();
            float a = stiebler::AsdicMinSurfaceOf(h, bands, minS, &band);
            float m = stiebler::WeatherMeterZoomOf(depth, fog, wind);
            int mk = stiebler::LayoutMarkOf(zoom, limits);
            float s = stiebler::SilentRunningStepOf(ord, sav, sp, tc);
            float fh = stiebler::FidoHullAfterHitOf(ord, sav);
            bool fhit = stiebler::FidoHitOf(r4, sp * 2.0f);
            dr_f(t, h); dr_f(t, depth); dr_i(t, fog); dr_i(t, wind); dr_f(t, zoom); dr_f(t, ord); dr_f(t, sav);
            dr_f(t, sp); dr_f(t, tc); dr_f(t, a); dr_i(t, band); dr_f(t, m); dr_i(t, mk); dr_f(t, s); dr_f(t, fh);
            dr_b(t, fhit);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.Wolfpack geometry", "F:course F:bearing F:dist D:px D:pz f:b0 f:b1 f:b2 f:b3 d:x d:z "
                             "i:abort i:avail i:packFail");
        for (int k = 0; k < n; k++) {
            float course = dr_gridf(r, 0.0, 360.0), br = dr_gridf(r, -360.0, 720.0), dist = dr_gridf(r, 0.0, 30000.0);
            double px = dr_grid(r, -4000000.0, 4000000.0, 4), pz = dr_grid(r, -4000000.0, 8000000.0, 4);
            float b[4];
            double x = 0, z = 0;
            dr_fpu_game();
            wolfpack::PackBearingsOf(course, b);
            wolfpack::PlaceOneOf(br, dist, px, pz, &x, &z);
            int w = r.range(0, 20), gap = r.range(0, 600), pu = r.range(0, 12), ix = r.range(-4000000, 4000000);
            int iz = r.range(-4000000, 8000000), day = r.range(0, 2400), day2 = r.range(0, 2400);
            int ab = wolfpack::AbortPercentOf(w, gap);
            int av = wolfpack::AvailablePercentOf(pu, ix, iz, day);
            int pf = wolfpack::PackFailPercentOf(day2);
            dr_f(t, course); dr_f(t, br); dr_f(t, dist); dr_d(t, px); dr_d(t, pz);
            for (int i = 0; i < 4; i++)
                dr_f(t, b[i]);
            dr_d(t, x); dr_d(t, z); dr_i(t, ab); dr_i(t, av); dr_i(t, pf);
        }
        dr_close(t);
    }
    {
        DrTable t = dr_table("cp.PatrolGrid", "D:fuel D:cap F:minFuel F:chance U:rnd i:request b:deny");
        for (int k = 0; k < n; k++) {
            double fuel = dr_grid(r, 0.0, 120000.0, 6), cap = dr_grid(r, 1.0, 120000.0, 6);
            float mf = dr_gridf(r, 0.0, 1.0), ch = (k & 1) ? dr_gridf(r, 0.0, 1.0) : (float)r.range(0, 4) * 0.25f;
            unsigned rn = r.u32();
            dr_fpu_game();
            int req = stiebler::GridRequestOf((rn & 1) != 0, (rn & 2) != 0, fuel, cap, mf, (rn & 4) != 0);
            bool dn = stiebler::GridDenyOf(rn, ch);
            dr_d(t, fuel); dr_d(t, cap); dr_f(t, mf); dr_f(t, ch); dr_u(t, rn); dr_i(t, req); dr_b(t, dn);
        }
        dr_close(t);
    }
}
