"""cpenv / p4emu harness (N3): SEnvMgr::Animate 0x1000d8c0 with the weather features on, against GWX's EnvSim.act
(random first weather period + Stiebler's weather) or H.sie's V16B1 supplement EnvSim.act (random first weather
period + bad weather).  P4's h_animate.py lays out the SEnvMgr, the game root, the mission and the clouds / rain;
on top of it, per case:
  * the master flag (+0x4DB) set in 7 of 8 cases (the weather block runs only there), m_bMPMode3 (+0x4DC) 0
    in 3 of 4, m_bUseControllersWeatherData (+0x60) 0 in 7 of 8;
  * m_fWeatherTimer (+0x3B8) exactly +0.0 (the random first period), -0.0 (not +0.0 by the cave's bit test),
    just below / above the period, or anywhere; m_nWeatherHours 1..12 (P4);
  * m_fog.m_nTarget (+0x2BC) 0..3 (3 = rain fog: Stiebler's reset and rain start, H.sie's fog count);
  * the winds: m_fEndWindSpeed (+0x3D4) 0..20, m_fMinWindSpeed (+0x3DC) 0.45 / 3 / 7.5, m_fMaxWindSpeed
    (+0x3E0) 6 / 10 / 15 / 20 (the target exceeds the maximum both ways; H.sie's storm test 14.5 both ways);
  * the clouds' m_nChangeToWeather (+0x68) 0..2 (H.sie's forced roll needs 2 after the clamp);
  * the game time: the root's SYSTEMTIME (+0x82C) in May 1940, day 9..14, any hour (Stiebler's stamp; the runs
    set the rain start so that "rain within 72 h" goes both ways), one case in 16 in December 1945 / January
    1938 (the byte arithmetic); GWX's g_pSim (0x554A88) = the same root;
  * the exe constants GWX / H.sie read: 0x63C0D8 / 0x63C0DC (Val22 / Val23: our options +0xC / +0x10 at
    0x00A00000, the same values), 0x63C0E0 = 1.9f, the selector 0x63CF15 (--hopt bad=1: 0xFF, else 0).
--hopt map=1: eosB's h_animate_map.py (a real ship list and multimap) instead of P4's h_animate.py."""
import os
import random
import runpy
import struct

_D = os.path.dirname(os.path.abspath(__file__))
_P4 = runpy.run_path(os.path.join(_D, '..', '..', 'p4', 'h_animate.py'))
_MAP = runpy.run_path(os.path.join(_D, '..', '..', 'eosB', 'h_animate_map.py'))
OPTS = 0x00a00000


def _u32(mem, a):
    return struct.unpack('<I', mem.ovl[a][:4])[0] if a in mem.ovl else None


def case(seed, case, regs, args, opts, mem):
    (_MAP if opts.get('map') == '1' else _P4)['case'](seed, case, regs, args, opts, mem)
    rng = random.Random(seed * 9973 + case + 101)
    this = regs['ecx']
    mem.b(this + 0x4db, 0 if case % 8 == 3 else 1)
    mem.b(this + 0x4dc, 1 if case % 4 == 2 else 0)
    mem.b(this + 0x60, 1 if case % 8 == 5 else 0)
    root = _u32(mem, this + 0x394)
    hours = 1
    if root:
        mis = _u32(mem, root + 0x7e4)
        hours = rng.randint(1, 12)
        mem.i(mis + 0x2780, hours)
        if case % 16 == 9:
            st = (1945, 12, 31, 23) if rng.random() < 0.5 else (1938, 1, 1, 0)
        else:
            st = (1940, 5, rng.randint(9, 14), rng.randint(0, 23))
        year, month, day, hour = st
        mem.h(root + 0x82c, year, month, 0, day, hour, rng.randint(0, 59), 0, 0)
        mem.i(0x554a88, root)
    period = hours * 3600.0
    tm = case % 6
    if tm == 0:
        mem.i(this + 0x3b8, 0)
    elif tm == 1:
        mem.i(this + 0x3b8, 0x80000000)
    elif tm == 2:
        mem.f(this + 0x3b8, period - rng.uniform(0, 0.5))
    elif tm == 3:
        mem.f(this + 0x3b8, period + rng.uniform(0, 100))
    else:
        mem.f(this + 0x3b8, rng.uniform(0, 2 * period))
    mem.i(this + 0x2bc, rng.randint(0, 3))
    mem.f(this + 0x3d4, rng.choice([rng.uniform(0, 20), 14.5, rng.uniform(13, 16)]))
    mem.f(this + 0x3dc, rng.choice([0.45, 3.0, 7.5]), rng.choice([6.0, 10.0, 15.0, 20.0]))
    clouds = _u32(mem, this + 0x388)
    if clouds:
        mem.i(clouds + 0x68, rng.randint(0, 2))
    v22 = rng.choice([1.0, 3.0, 10.0, rng.uniform(1, 10)])
    v23 = rng.choice([1.0, 5.0, 15.0, rng.uniform(1, 15)])
    mem.f(0x63c0d8, v22, v23, 1.9)
    mem.f(OPTS + 0xc, v22, v23)
    mem.b(0x63cf15, 0xff if opts.get('bad') == '1' else 0)
