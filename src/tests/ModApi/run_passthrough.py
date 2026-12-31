r"""run_passthrough.py: the mod API's pass-through property (MOD_API_STEP2_WORKPLAN.md WP7), in the emulator.

Usage: python run_passthrough.py --vs2022 [--bin DIR] [--cases N] [--only IMAGE,...] [--fn TEXT] [--list]
                                  [--teeth | --effects | --provider]

(Without --vs2022, run_all's VC7.1 column: that build has no mod API; the run passes with a note.)

Every function of our VS2022 x86 build that asks the mod API (a hook: a filter or an event) runs twice on the same
generated inputs (re/tools/emucheck.py: registers, arguments and the memory they point to):

  no host       the game without the API's host: the DLLs' GetProcAddress("SH3Mod_GetHost") finds nothing; in
                sh3.exe the host's handler counts are all 0;
  pass-through  a host on which every filter and every event has a handler, and every handler gives the game's
                value back unchanged (filters) or does nothing (events).

The two runs must agree on everything the game can see: the outcome, the return value, the callee-saved registers,
every byte written outside the stack and the calls with their arguments.  Not compared: the host's own bookkeeping
(the DLLs' Link() statics), the memory reads (a hook reads more to build its context) and the stack (the contexts
live there).  The fake host lives in emucheck's intrinsics region, whose code runs for real without being traced.

The hooked functions are found in the images, not listed: in a DLL, the functions that read the inline Link()'s
static (ModFilterHooks.h); in sh3.exe, the functions outside the host's own objects (Mod*.obj) that read
sh3mod::g_filterCount, g_eventHandlers, or step 7's counts g_uiControls and g_unitControls (set to 1 in both runs:
the host's functions behind them do nothing).  Not run: the hooks' helpers (Mod..., SimMod...), which ask the host
without testing for it first and are called only while a mod has the hook (their callers are run).  Every other
input has small integers (0..7) for its arguments, so that a hook behind an index test is reached as well.  The
function's callees are emucheck's stubs (the same generated results in both runs), except the API's own code, which
runs for real: Link() and the hooks' helpers (their own calls are not compared, and the stubs' results are keyed by
call site, so the helpers' calls leave the game's stubs alone), malloc / free (a heap in the host's region, not
compared: the event payloads), and the CRT functions they call (_finite, floor, memcmp: small
implementations here, used by both runs alike and not traced: a stub's generated result would differ between the
runs once the helper's extra calls had moved the stubs' sequence).  A
function counts as reached when the pass-through run called a handler
at least once; a function no input reaches is listed (generated memory rarely gets past a type check) but does not
fail.  A difference fails.  Images: the VS2022 x86 Release folder (build_vs.cmd -Arch x86), or --bin.
Exit status 0 = no function differs.

--teeth: the host's handlers change every value (a float negated, an integer's low bit flipped, a value struct's
first byte inverted); then at least one reached function must differ (the test can see a hook that is no
pass-through).  Exit status 0 = it did.

--effects: whether each filter works: the handlers return a known value per filter (EFFECTS: one a mod could
return, unlike any the game computes) and the hooked function must apply it.  Per filter: the value must turn up in
the function's memory writes, call arguments or return value (and not in the run without a host); a hook that
transforms it (a flag flipped, an offset added to positions) must change the outcome; a value only compared against
or spread over units (the sensor range, the group spacing) must decide the outcome against a second run with the
other extreme (ALT_VALUES), and is "not shown" when no generated input gets that far.  sh3.exe's ENV_PROFILE runs
a third time with FileManager's ExistFile answering no: the game's sea type must then reach the colour loaders.
Exit status 0 = every filter that was asked applied its value.

--provider: the pass-through run has a weather provider too (MOD_API_STEP5_WORKPLAN.md B7): SH3OV_WEATHER is owned,
and the provider answers every update with the game's own targets, with SH3WS_FOG_IN_RAIN and
SH3WS_PRECIP_INTENSITY set (the state the host filled in: the game's fog, level and rain target); its init and its
pending call answer SH3MOD_DEFAULT, as weather_sample's game mode.  SH3OV_SENSOR is owned too (5D D1), by a provider
that answers every check with the game's answer (SH3MOD_OK, the result as the site filled it in; in sh3.exe the
host's OverrideCallAt, which answers so, and g_roleOwned set).  SH3OV_CAMPAIGN, SH3OV_UNIT_AI,
SH3OV_WEAPON_GUIDANCE and SH3OV_DAMAGE are owned in the DLLs by the same kind of provider, and SH3OV_CREW,
SH3OV_CAREER (5G) and SH3OV_RADIO (5H) in sh3.exe.  The game must not change.  Not compared: the
weather path's own statics (SEnvMgr.cpp's s_mod..., the provider's kept state).  Exit status 0 = no function differs.
"""
import argparse
import bisect
import os
import re
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
import thistree  # noqa: E402,F401
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
import emucheck  # noqa: E402

DEFAULT_BIN = os.path.join(REPO, 'build', 'vs2022', 'Release')
LINK_STATIC = re.compile(r'\?s_looked@\?1\?\?Link@sh3mod_dll@@')
LINK_STATICS = re.compile(r'\?s_(looked|link)@\?1\?\?Link@sh3mod_dll@@')
EXE_COUNTS = ('?g_filterCount@sh3mod@@3PAEA', '?g_eventHandlers@sh3mod@@3PAHA')
EXE_FLAGS = ('?g_uiControls@sh3mod@@3HA', '?g_unitControls@sh3mod@@3HA')   # step 7: an int each, 1 in both runs
# The host's bookkeeping that hooked sh3.exe functions write, not compared (5H H1: the radio message's source, set by
# its caller and taken by ShowRadioMessage; the campaign's time compression drop; a delivery under way)
EXE_OWN = ('?g_radioSource@sh3mod@@3HA', '?g_radioTcDrop@sh3mod@@3_NA', '?g_radioBusy@sh3mod@@3HA')
# Not run: CGame::Action (its SH3MOD_UNITS_FRAME is a bare call of the host's UnitsFrame, no game value in or out;
# the function's own step-1 code leaves the emulator's stack astray in both runs alike)
EXE_NOT_RUN = ('?Action@CGame@@UAEXM@Z',)
# Not run in the DLLs (5D D2): amun_Torpedo::Detonate.  Since D2 part 1 it is a function of its own (before, it was
# inlined into amun_Torpedo::Update, which no generated input reaches), and its SH3EV_EXPLOSION hook (a listened event
# here) is the first one the inputs reach: SimModExplosion's SimModUnit asks the owner's Message(SIMMSG_QUERYKIND,
# iid, 0), whose stub writes through the null third argument and returns a made-up interface pointer that is then
# read (the game's Message answers a valid pointer or 0 and writes nothing).  Without the SH3EV_EXPLOSION listener it
# passes (12 of 12 equal, checked by hand); its SH3EV_TORPEDO_HIT code is covered by test_host and the in-game check.
DLL_NOT_RUN = ('?Detonate@amun_Torpedo@@QAEXPAUSRayHit@@@Z',)
EXE_HANDLERS = {            # sh3mod's dispatchers in sh3.exe -> the pass-through stub that replaces them
    'FilterF32': 'f32', 'FilterF64': 'f64', 'FilterI32': 'i32', 'FilterValue': 'val', 'Raise': 'ret'}
HOST_OBJS = set(n.lower() + '.obj' for n in ('ModActions', 'ModConflicts', 'ModEvents', 'ModGame', 'ModHost',
                                             'ModLoader', 'ModSave', 'ModSound', 'ModTunables', 'ModUnits',
                                             'ModPresent', 'ModSensor', 'ModGuidance', 'ModAirStrike', 'ModUnitAI',
                                             'ModDamage', 'ModCampaign', 'ModCrew', 'ModCareer',
                                             'ModRadio', 'ModTime', 'ModMusic', 'ModCamera'))   # sh3.exe's host
HELPER = re.compile(r'\?(Sim|Col|SH3)?Mod[A-Z]')   # a hook's helper (ModFogEnd, SimModWeaponFired, ColModCollision,
                                                  # SH3ModRainFallSpeed, ...)
COUNTS = 64                 # handler counts set: one per filter and event id (below 64; checked by CheckCounts)


def CheckCounts():
    """Every SH3F_ and SH3EV_ id of sh3mod.h has a handler count among the COUNTS set (a filter id of 64 or more
    would silently never run here)."""
    path = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'ModApi', 'sh3mod.h')
    with open(path, encoding='cp1252') as f:
        text = f.read()
    ids = [int(n) for name, n in re.findall(r'\b(SH3(?:F|EV)_\w+)\s*=\s*(\d+)', text) if not name.endswith('COUNT_')]
    if max(ids) >= COUNTS:
        raise SystemExit('run_passthrough: an id of sh3mod.h is %d: raise COUNTS above it' % max(ids))
# step 2's events (SH3EV_WEAPON_FIRED .. SH3EV_WEATHER_CHANGED): the only events with a listener here.  Step 1's
# events (frame, render, commands, ...) do work of their own with a listener (the widescreen code's state around a
# HUD layer, ...): step 1's in-game check covers them, and their raisers are no test targets.
STEP2_EVENTS = range(15, 19)
# 5G's crew and career events (SH3EV_CREW_TICK .. SH3EV_CAREER_SAVED), raised in sh3.exe's CPageBarracks, PageFinal
# and CareerUtils (SH3EV_PATROL_START by the host), and 5H's SH3EV_RADIO_MESSAGE (CRadioReports::ShowRadioMessage): a
# listener each, and the functions that read their counts or the g_roleOwned bytes of SH3OV_CREW, SH3OV_CAREER and
# SH3OV_RADIO are hooked functions too.
CREW_EVENTS = range(32, 40)
SH3OV_CREW = 7
SH3OV_RADIO = 9
SH3OV_TC_POLICY = 11
EVENT_COUNTS = b''.join(struct.pack('<I', 1 if i in STEP2_EVENTS or i in CREW_EVENTS else 0) for i in range(COUNTS))
# The DLLs' fake link also has a SH3EV_RENDER (4) listener: step 5C's sky layer (Sky::AfterRender) calls SkyLayer, the
# counting 'ret' (no DLL draws anything of its own for a render listener); and a SH3EV_AI_STATE (29) listener (5E E2:
# cmdr_AIShip::Update reports each frame, reading the ship's state only); and a SH3EV_DAMAGE (30) listener (5E E3:
# ColisionableObject::HitDamage, which reads the hull's hit points before and after)
DLL_EVENT_COUNTS = b''.join(struct.pack('<I', 1 if i in STEP2_EVENTS or i in (4, 29, 30) else 0) for i in range(COUNTS))


def log(msg):
    print(msg)
    sys.stdout.flush()


# ------------------------------------------------------------------------------------------------ the fake host
class Asm:
    """A little x86 assembler with labels (only what the host needs), placed at a known address."""

    def __init__(self, base):
        self.base, self.code, self.labels, self.fix = base, bytearray(), {}, []

    def label(self, n):
        self.labels[n] = self.base + len(self.code)

    def emit(self, *parts):
        for p in parts:
            if isinstance(p, tuple):        # ('abs', label) / ('rel8', label)
                self.fix.append((len(self.code), p))
                self.code += b'\0\0\0\0' if p[0] == 'abs' else b'\0'
            else:
                self.code += p

    def align(self, n=16):
        while len(self.code) % n:
            self.code += b'\xcc'

    def done(self):
        for off, (kind, n) in self.fix:
            if kind == 'abs':
                struct.pack_into('<I', self.code, off, self.labels[n])
            else:
                d = self.labels[n] - (self.base + off + 1)
                assert -128 <= d < 128
                self.code[off] = d & 0xff
        return bytes(self.code)


# --effects: what each filter's handler returns, and where the hooked function must show it.  The value is one a
# mod could return (inside the hook's accepted range), unlike any the game computes, so it can be found again:
#   'seen'     its bytes must turn up in what the function gives the game: a memory write, a call's arguments, the
#              return value (where: 'args' = in a call's arguments only)
#   'changed'  the hook transforms it (a flag flipped, an offset applied to positions): the outcome must differ
#              from the run without a host
#   'controls' it is only compared against or applied through state the generated inputs may lack (a range against
#              the target's distance, a spacing over the group's units): the run with this value and a run with
#              ALT_VALUES' must differ (the value decides the outcome).  When no input reaches a use of the value
#              (generated memory: the sensor checks before the range fault, the group has no units of a known
#              category), it is reported as not shown, not as a failure: the in-game check covers it
# (filter id, name, kind, value, expectation)
EFFECTS = [
    (1, 'AMBIENT_LIGHT', 'f32', 0.375, 'seen'),
    (2, 'LIGHT_COLOR', 'val', struct.pack('<4f', 0.25, 0.5, 0.75, 0.875), 'seen'),
    (3, 'MOON_PHASE', 'f32', 0.3125, 'seen'),
    (4, 'ENV_COLOR', 'val', struct.pack('<I', 0x12345678), 'seen'),
    (5, 'CREW_FOG_DISTANCE_OBJECT', 'f32', 777.0, 'seen'),
    (6, 'CREW_FOG_DISTANCE_SEA', 'f32', 555.0, 'seen'),
    (7, 'SENSOR_RANGE', 'f32', 1.0e9, 'controls'),
    (8, 'CRASH_DIVE_DEPTH', 'f32', 37.5, 'seen'),
    (9, 'GROUP_SPACING', 'f32', 100000.0, 'controls'),
    (10, 'GROUP_SLOT', 'val', struct.pack('<2d', 123.25, 456.5), 'changed'),
    (11, 'WEATHER_TRANSITION', 'val', struct.pack('<3i2f', 1, 0, 1, 7.25, 123.5), 'seen'),
    (12, 'LIGHTNING', 'flip', None, 'changed'),
    (13, 'CLOUD_TEXTURE', 'val', b'data/Misc/zz_demo.tga\0', 'changed'),   # (0.13: the transition's end reaches it; the
    #  file goes to Kernel's GetTexture / FileManager's loader, other images: the texture swap changes the outcome)
    (14, 'ENV_PROFILE', 'i32', 90, 'args'),
    # (step 3) the rain off: the random inputs draw no streaks, so the colours reach no call; the drawing's end does
    (15, 'PRECIP_RENDER', 'val', struct.pack('<iIIf', 0, 0x13572468, 0x24681357, 0.375), 'changed'),
    (16, 'REPORT_TEXT', 'val', b'ZZ demo report\0', 'seen'),
    (17, 'AMBIENT_VOLUME', 'f32', 42.0, 'seen'),
    # (step 5B) the first four of the twelve: the waves' scales
    (20, 'WAVE_PARAMS', 'val', struct.pack('<4f', 3.25, 0.625, 3.5, 1.125), 'seen'),
    (21, 'GAME_LENS_EFFECT', 'val', struct.pack('<if', 2, 0.4375), 'seen'),
    # (step 5B) the stars' size scale (it reaches no call as it is) and the clouds' light (into the shader constants)
    (22, 'STARS', 'f32', 2.75, 'changed'),
    # (the constants reach LoadVParameters only when the shader compiled: generated memory mostly has its error text)
    (25, 'LIGHTNING_STRIKE', 'val', struct.pack('<3f2i', 2500.0, 45.0, 300.0, 0, 1), 'changed'),
    # (5D D1) a sensor's availability flipped (UpdateSensorStates and the AI's Detect both show it)
    (26, 'SENSOR_AVAILABLE', 'flip', None, 'changed'),
    # (5D D1) a ping silenced, another interval; the crew's bearing / range (and the TDC's angle and speed); the random
    # inputs do not reach these sites (no filter asked)
    (27, 'SONAR_PING', 'val', struct.pack('<2fi', 42.0, 3.5, 0), 'changed'),
    (28, 'CONTACT_REPORT', 'val', struct.pack('<4f', 123.25, 456.5, 78.0, 9.5), 'changed'),
    # (5D D2) another pistol (arming, dud table, premature rate, contact only); a reload of 12.5 s
    (29, 'TORPEDO_FAILURE', 'val', struct.pack('<10fi', 77.0, 0.0, 0.5, 0.75, 1.0, 1.0, 0.5, 0.25, 0.125, 0.375, 0), 'changed'),
    (30, 'RELOAD_TIME', 'f32', 12.5, 'changed'),
    # (5D D3) a chance of 0.4375 (a level at the decay and raises); 37 aircraft (only where the roll made a strike)
    (31, 'AIRSTRIKE_ODDS', 'f32', 0.4375, 'changed'),
    (32, 'AIRSTRIKE_SIZE', 'i32', 37, 'changed'),
    # (5E E2) the current order at 3.25 kn, 75 m, side 0.5, to (1000, 2000) (what applies to its kind); a 2.5 kn top
    (33, 'AI_ORDER', 'val', struct.pack('<i3f2d', 1, 3.25, 75.0, 0.5, 1000.0, 2000.0), 'changed'),
    (34, 'UNIT_MAX_SPEED', 'f32', 2.5, 'changed'),
    # (5E E3) a hit's damage at 0.375 (the hull's and the zones'); a collision's force of 37.5
    (35, 'DAMAGE', 'f32', 0.375, 'changed'),
    (36, 'COLLISION_DAMAGE', 'f32', 37.5, 'changed'),
    # (5F F2) a spawn held back (the unit or group is not set up this step)
    (37, 'SPAWN', 'flip', None, 'changed'),
    # (5I I2) a camera's projection at its activation: 37.5 degrees, 2.5 m, 7777 m (the engine takes a tenth and the
    # half angle's tangent, so the outcome changes)
    (50, 'CAMERA', 'val', struct.pack('<3f', 37.5, 2.5, 7777.0), 'changed'),
    # (8 WP1) the sea's tile size for the frame: 7.5 by 2.5
    (51, 'SEA_TILE_SCALE', 'val', struct.pack('<2f', 7.5, 2.5), 'changed'),
    # (8 WP3) a scene light's values and a particle kind's opacity
    (52, 'SCENE_LIGHT', 'val', struct.pack('<7f', 0.25, 0.5, 0.75, 0.125, 0.375, 0.625, 2.5), 'changed'),
    (53, 'PARTICLE_OPACITY', 'f32', 0.375, 'changed'),
    # (8 WP4) the detection parameter rows: every term on, with other values
    (54, 'DETECTION_PARAMS', 'val', struct.pack('<11f', 0.03125, 0.0625, 0.375, 0.5, 0.25, 0.75, 0.125, 0.5, 0.25, 0.125, 0.875), 'changed'),
    (18, 'TEXTURE_LOAD', 'val', struct.pack('<I', 0x35545844), 'seen'),
    (58, 'RAIN_FALL_SPEED', 'f32', 2.5, 'changed'),
    (59, 'WEATHER_DUE', 'i32', 1, 'changed'),
    (60, 'WEATHER_START', 'val', struct.pack('<3i2f', 1, 0, 2, 4.5, 90.0), 'changed'),
    (61, 'WIND_TARGET', 'f32', 3.5, 'changed'),
    (56, 'UNIT_STEP', 'val', struct.pack('<3f', 0.25, 0.0, -0.5), 'changed'),
    (57, 'CRUSH_DEPTH', 'f32', 37.5, 'changed'),
    (55, 'CREW_SENSOR_PARAMS', 'val', struct.pack('<11f', 0.5, 0.25, 0.75, 0.125, 0.0625, 0.375, 0.25, 0.5, 0.125, 0.75, 2.5), 'changed'),
    (23, 'CLOUD_LIGHT', 'val', struct.pack('<10f', 0.3125, 0.4375, 0.5625, 0.0625, 0.125, 0.1875, 0.75, 0.0, 1.0, 0.0), 'controls'),
]
EFFECT_BY_ID = dict((e[0], e) for e in EFFECTS)
ALT_VALUES = {7: 0.0, 9: 1.0,       # 'controls': the other extreme (no range; the closest spacing)
              23: struct.pack('<10f', 0.875, 0.75, 0.625, 0.5, 0.375, 0.25, 0.125, 1.0, 0.0, 0.0)}   # another light
EFFECTS_ON = [False]
# --effects: functions whose filters need state the generated inputs seldom hold get more inputs (cmdr_AIShip::
# Navigate: AI_ORDER changes only an order of a real kind, 1..6, and UNIT_MAX_SPEED only caps a ship whose top speed
# is above the cap and whose flooding leaves it some throttle; the cap also hides some of the order's changes)
EFFECT_CASES = {'?Navigate@cmdr_AIShip@@UAEXM@Z': 36}
PROVIDER = [False]                  # --provider: SH3OV_WEATHER owned, the game's targets given back
PROVIDER_MASK = 0x60f               # SH3WS_CLOUDS | PRECIPITATION | FOG | WIND | FOG_IN_RAIN | PRECIP_INTENSITY
EXE_ROLES = '?g_roleOwned@sh3mod@@3PAEA'   # --provider: SH3OV_WEATHER and SH3OV_SENSOR owned in sh3.exe too
PROVIDER_STATICS = re.compile(r'\?s_mod\w+@@3')   # the weather path's statics (SEnvMgr.cpp), not compared
EFFECTS_ALT = [False]               # the host's tables take ALT_VALUES (the third run)
# sh3.exe's ENV_PROFILE refuses a sea type without colour files (FileManager's ExistFile): the cases run once with
# the files there (the value must reach GetEnvColors / GetSkyColors) and once without (it must not)
EXIST_FILE = None           # its import key in emucheck's INTRINSICS (install_exist)


def install_exist(side):
    """--effects in sh3.exe: FileManager's ExistFile as an intrinsic (set per run in run_image)."""
    global EXIST_FILE
    for key in [k for k in emucheck.INTRINSICS if k.endswith('!?ExistFile@@YA_NPAD@Z')]:
        del emucheck.INTRINSICS[key]
    EXIST_FILE = None
    if not EFFECTS_ON[0]:
        return
    for name in side.pe.iat.values():
        if name.endswith('!?ExistFile@@YA_NPAD@Z'):
            EXIST_FILE = 'imp:' + name
            emucheck.INTRINSICS[EXIST_FILE] = b'\xb0\x01\xc3'
            emucheck.SILENT.add(EXIST_FILE)


def effect_patterns(e):
    """The byte strings that show filter e's value in the game's outputs."""
    fid, name, kind, value, expect = e
    if kind == 'f32':
        return [struct.pack('<f', value)]
    if kind == 'i32':
        return [struct.pack('<i', value)]
    if kind == 'val':
        if value.endswith(b'\0'):
            return [value[:-1]]
        return [value[i:i + 4] for i in range(0, len(value), 4)][:1] + ([value] if len(value) > 4 else [])
    return []


def found(r, pats, where):
    """Whether any pattern is in r's writes (where 'any'), call arguments or return value."""
    blobs = []
    for cl in r['calls']:
        blobs.append(struct.pack('<%dI' % len(cl['args']), *cl['args']))
        if cl.get('stack'):
            blobs.append(struct.pack('<%dI' % len(cl['stack']), *cl['stack']))
        for v in (cl.get('deref') or {}).values():
            blobs.append(bytes(v))
    if where == 'any' and r['outcome'] == 'return':
        blobs.append(struct.pack('<I', r['regs']['eax'] & 0xffffffff))
        blobs.append(struct.pack('<f', r['st0']) if abs(r['st0']) < 3e38 else b'')
        w = r['writes']
        for p in pats:
            for a in w:
                if w[a] == p[0] and all(w.get(a + i) == p[i] for i in range(1, len(p))):
                    return True
    return any(p in b for p in pats for b in blobs)


def host_blob(base, present, teeth=False):
    """The fake host at base: GetProcAddress (the SH3Mod_GetHost name gives the host's function when present, 0
    when not; any other name emucheck's --stab-off function), the host's function, its link block (every count 1)
    and the pass-through handlers, each counting its calls (a dword written: the test's "reached")."""
    a = Asm(base)
    a.label('GetProcAddress')               # stdcall (hModule, name)
    a.emit(b'\x8b\x44\x24\x08', b'\xba', ('abs', 'name'))      # mov eax, [esp+8]; mov edx, name
    a.label('cmp')
    a.emit(b'\x8a\x08', b'\x3a\x0a', b'\x75', ('rel8', 'other'))   # mov cl, [eax]; cmp cl, [edx]; jne other
    a.emit(b'\x40', b'\x42', b'\x84\xc9', b'\x75', ('rel8', 'cmp'))  # inc eax; inc edx; test cl, cl; jne cmp
    a.emit(b'\xa1', ('abs', 'flag'), b'\xc2\x08\x00')             # mov eax, [flag]; ret 8
    a.label('other')
    a.emit(b'\xb8' + struct.pack('<I', emucheck.STAB_FAKE_PROC) + b'\xc2\x08\x00')
    a.align()
    a.label('GetHost')
    a.emit(b'\xb8', ('abs', 'link'), b'\xc3')
    stubs = {'f32': b'\xd9\x44\x24\x0c',    # fld dword [esp+12]
             'f64': b'\xdd\x44\x24\x0c',    # fld qword [esp+12]
             'i32': b'\x8b\x44\x24\x0c',    # mov eax, [esp+12]
             'ret': b''}
    if teeth:
        # (changes a hook accepts: a doubled factor or value, not a negative one that it would refuse)
        stubs = {'f32': b'\xd9\x44\x24\x0c\xd8\xc0',          # fld; fadd st0, st0
                 'f64': b'\xdd\x44\x24\x0c\xd8\xc0',
                 'i32': b'\x8b\x44\x24\x0c\x83\xf0\x01',       # mov eax, [esp+12]; xor eax, 1
                 'val': b'\x8b\x44\x24\x0c\xfe\x00',          # mov eax, [esp+12]; inc byte [eax]
                 'ret': b''}
    else:
        stubs['val'] = b''
    if EFFECTS_ON[0]:
        # (each records its filter id in the bitmap 'asked'; ecx = the id)
        mark = (b'\x8b\x4c\x24\x04', b'\x0f\xab\x0d', ('abs', 'asked'))          # mov ecx, [esp+4]; bts [asked], ecx
        stubs = {'f32': mark + (b'\xd9\x04\x8d', ('abs', 'ftab')),             # fld dword [ftab + ecx*4]
                 'f64': mark + (b'\xdd\x44\x24\x0c',),
                 'i32': mark + (b'\x8b\x44\x24\x0c', b'\x23\x04\x8d', ('abs', 'imask'),   # mov eax, value; and eax, mask
                                b'\x33\x04\x8d', ('abs', 'itab')),                     # xor eax, [itab + ecx*4]
                 'val': (b'\x56\x57', b'\x8b\x4c\x24\x0c', b'\x0f\xab\x0d', ('abs', 'asked'),  # push esi, edi; id
                         b'\x8b\x7c\x24\x14', b'\x8b\xc1\xc1\xe0\x05', b'\x8d\xb0', ('abs', 'vtab'),   # edi = value
                         b'\x8b\x0c\x8d', ('abs', 'vlen'), b'\x3b\x4c\x24\x18\x76\x04\x8b\x4c\x24\x18',  # n = min
                         b'\xf3\xa4\x5f\x5e'),                                         # rep movsb; pop edi, esi
                 'ret': b''}
    for k, body in stubs.items():
        a.align()
        a.label(k)
        body = body if isinstance(body, tuple) else (body,)
        a.emit(b'\xff\x05', ('abs', 'calls'), *body, b'\xc3')      # inc dword [calls]; ...; ret
    a.align()
    a.label('override')                     # Override(role, call, ctx, out): SH3MOD_DEFAULT (no role is owned)
    if PROVIDER[0]:
        # --provider: SH3OV_CAMPAIGN (2, 5F F1), SH3OV_UNIT_AI (3, 5E E1), SH3OV_WEAPON_GUIDANCE (4, 5D D2),
        # SH3OV_SENSOR (5, 5D D1), SH3OV_DAMAGE (6, 5E E3), SH3OV_CREW (7, 5G G1), SH3OV_CAREER (8, 5G G2): SH3MOD_OK,
        # the answer unchanged (the
        # game's, as the
        # site filled it in), counted; SH3OV_WEATHER (1), SH3MOD_WEATHER_UPDATE (2): out->mask = PROVIDER_MASK
        # (the host filled in the game's state), counted, SH3MOD_OK; every other call SH3MOD_DEFAULT
        a.emit(b'\x83\x7c\x24\x04\x02', b'\x72\x10',                  # cmp dword [esp+4], 2; jb +16
               b'\x83\x7c\x24\x04\x08', b'\x77\x09',                  # cmp dword [esp+4], 8; ja +9
               b'\xff\x05', ('abs', 'calls'), b'\x33\xc0\xc3')            # inc dword [calls]; xor eax, eax; ret
        a.emit(b'\x83\x7c\x24\x04\x01', b'\x75\x18',                  # cmp dword [esp+4], 1; jne +24
               b'\x83\x7c\x24\x08\x02', b'\x75\x11',                  # cmp dword [esp+8], 2; jne +17
               b'\x8b\x44\x24\x10',                                      # mov eax, [esp+16]
               b'\xc7\x40\x04' + struct.pack('<I', PROVIDER_MASK),        # mov dword [eax+4], mask
               b'\xff\x05', ('abs', 'calls'),                              # inc dword [calls]
               b'\x33\xc0\xc3')                                           # xor eax, eax; ret
    a.emit(b'\xb8\x01\x00\x00\x00\xc3')
    a.align()
    a.label('unitctl')                      # step 7: UnitControl(unit, out): SH3MOD_E_NOTFOUND (no unit is controlled)
    a.emit(b'\xff\x05', ('abs', 'calls'))                          # inc dword [calls] (the hook was reached)
    if teeth:
        # every unit controlled: hold (throttle 0.5, rudder -0.5), weapons hold, an order to (0, 0) at 6 kn, 100 m
        a.emit(b'\x8b\x44\x24\x08',                                   # mov eax, [esp+8]
               b'\xc7\x00' + struct.pack('<I', 7),                     # flags HOLD | WEAPONS_HOLD | ORDER
               b'\xc7\x40\x04' + struct.pack('<f', 0.5),              # throttle
               b'\xc7\x40\x08' + struct.pack('<f', -0.5),             # rudder
               b'\xc7\x40\x0c' + struct.pack('<f', 6.0),              # orderSpeed
               b'\xc7\x40\x10' + struct.pack('<f', 100.0),            # orderRadius
               b'\xc7\x40\x18\0\0\0\0', b'\xc7\x40\x1c\0\0\0\0',     # orderX
               b'\xc7\x40\x20\0\0\0\0', b'\xc7\x40\x24\0\0\0\0',     # orderZ
               b'\x33\xc0\xc3')                                       # xor eax, eax (SH3MOD_OK); ret
    else:
        a.emit(b'\xb8\xfb\xff\xff\xff\xc3')
    a.align()
    a.label('unitcmd')                      # step 5E: UnitCommand(unit, out): SH3MOD_E_NOTFOUND, counted
    a.emit(b'\xff\x05', ('abs', 'calls'), b'\xb8\xfb\xff\xff\xff\xc3')
    a.align()
    a.label('round')                        # step 5A: Round(ammo, kind, owner): handle 7 (any non-zero handle)
    a.emit(b'\xb8\x07\x00\x00\x00\xc3')
    a.align()
    a.label('tunable')                      # step 5B: Tunable(index, def): def (teeth: twice def), counted
    a.emit(b'\xff\x05', ('abs', 'calls'), b'\xdd\x44\x24\x08', b'\xd8\xc0' if teeth else b'', b'\xc3')
    # SH3ModHostLink (x86; step 3: roleOwned and Override; step 7: the units; step 5A: OverrideAt, answered as
    # Override, and the rounds: one known, so CSimAmmo's destructor tells RoundGone, the counting 'ret'; step 5B: the
    # tunables; step 5C: SkyLayer, the counting 'ret'; step 5E: one AI command queued, so the ships ask, and
    # 'unitctl' answers SH3MOD_E_NOTFOUND: none for this unit).  Its size
    # must be the DLLs' sizeof: a smaller block is refused and every hook passes through.
    a.label('link')
    a.emit(struct.pack('<II', 92, 1), ('abs', 'filters'), ('abs', 'events'),
           ('abs', 'f32'), ('abs', 'f64'), ('abs', 'i32'), ('abs', 'val'), ('abs', 'ret'), ('abs', 'roles'),
           ('abs', 'override'), ('abs', 'unitcount'), ('abs', 'unitctl'), ('abs', 'ret'), ('abs', 'override'),
           ('abs', 'unitcount'), ('abs', 'round'), ('abs', 'ret'),
           ('abs', 'unitcount'), ('abs', 'tunable'),      # (step 5B: one tunable set, so the sites ask)
           ('abs', 'ret'), ('abs', 'unitcount'), ('abs', 'unitcmd'))
    a.align()
    a.label('unitcount')                    # units controlled: 1, so the AI hooks ask (and are told: not this one)
    a.emit(struct.pack('<I', 1))
    a.align()
    a.label('roles')
    a.emit(b'\0\x01\x01\x01\x01\x01\x01' + b'\0' * 5 + b'\x01\x01' + b'\0' * 242 if PROVIDER[0] else b'\0' * 256)    # (--provider: weather, campaign, unit AI, guidance, sensor, damage; 5I: music, camera director)
    a.label('filters')
    a.emit(b'\x01' * COUNTS)
    a.label('events')
    a.emit(DLL_EVENT_COUNTS)
    a.label('name')
    a.emit(b'SH3Mod_GetHost\0')
    a.align(4)
    a.label('flag')
    a.emit(b'\0\0\0\0')
    a.label('calls')
    a.emit(b'\0\0\0\0')
    a.label('asked')
    a.emit(b'\0' * 32)
    if EFFECTS_ON[0]:
        ftab, itab, imask, vlen, vtab = [0.0] * 256, [0] * 256, [-1] * 256, [0] * 256, bytearray(256 * 32)
        for fid, name, kind, value, expect in EFFECTS:
            if kind == 'f32':
                ftab[fid] = ALT_VALUES[fid] if EFFECTS_ALT[0] and fid in ALT_VALUES else value
            elif kind == 'i32':
                itab[fid], imask[fid] = value, 0
            elif kind == 'flip':
                itab[fid] = 1
            elif kind == 'val':
                if EFFECTS_ALT[0] and fid in ALT_VALUES:
                    value = ALT_VALUES[fid]
                vlen[fid] = len(value)
                vtab[fid * 32:fid * 32 + len(value)] = value
        a.label('ftab')
        a.emit(struct.pack('<256f', *ftab))
        a.label('itab')
        a.emit(struct.pack('<256i', *itab))
        a.label('imask')
        a.emit(struct.pack('<256i', *imask))
        a.label('vlen')
        a.emit(struct.pack('<256I', *vlen))
        a.label('vtab')
        a.emit(bytes(vtab))
    a.label('heapptr')
    a.emit(('abs', 'heap'))
    a.align()
    a.label('malloc')                       # cdecl malloc(n): a bump allocator in the host's region (not compared)
    a.emit(b'\x8b\x4c\x24\x04', b'\xa1', ('abs', 'heapptr'), b'\x83\xc1\x0f\x83\xe1\xf0', b'\x01\x0d', ('abs', 'heapptr'),
           b'\xc3')
    a.align()
    a.label('free')
    a.emit(b'\xc3')
    a.align()
    a.label('heap')
    a.emit(b'\0' * HEAP)
    code = bytearray(a.done())
    if present:
        struct.pack_into('<I', code, a.labels['flag'] - base, a.labels['GetHost'])
    return bytes(code), a.labels


GPA = 'imp:kernel32.dll!GetProcAddress'
# The CRT functions the helpers call, run for real (cdecl): _finite(double), floor(double), memcmp(a, b, n),
# memcpy(dst, src, n) (step 3: the report text's copies).
CRT = {
    '_finite': bytes.fromhex('8B442408' '250000F07F' '3D0000F07F' '0F95C0' '0FB6C0' 'C3'),
    'floor': emucheck._round(0x0400),
    'memcmp': bytes.fromhex('5657' '8B74240C' '8B7C2410' '8B4C2414' '33C0' 'F3A6' '740A' '0FB646FF' '0FB64FFF'
                            '2BC1' '5F5E' 'C3'),
    'memcpy': bytes.fromhex('5657' '8B7C240C' '8B742410' '8B4C2414' '8BC7' 'F3A4' '5F5E' 'C3'),
}


def install_crt(side):
    for name in side.pe.iat.values():
        short = name.split('!')[-1]
        if short in CRT:
            emucheck.INTRINSICS['imp:' + name] = CRT[short]
            emucheck.SILENT.add('imp:' + name)


TEETH = [False]


HEAP = 0x6000
HEAP_IMPORTS = []           # the image's malloc / free imports (install_heap)


def install_heap(side):
    """The image's malloc and free go to the host's bump allocator (its region is not compared): a hook's helper
    allocates its event payload there.  The entries are placeholders until install_host fills in the address."""
    HEAP_IMPORTS[:] = []
    for name in side.pe.iat.values():
        short = name.split('!')[-1]
        if short in ('malloc', 'free'):
            emucheck.INTRINSICS['imp:' + name] = b'\xb8\0\0\0\0\xff\xe0'     # mov eax, target; jmp eax
            emucheck.SILENT.add('imp:' + name)
            HEAP_IMPORTS.append(('imp:' + name, short))


FOLLOWED = []               # (lo, hi): the followed helpers of the image being tested
_HELPER_POPS = {}


def indirect_pop(side, ret_addr):
    """emucheck's INDIRECT_POP: a virtual call's pop from its call site, in the function tested
    (emucheck.site_indirect_pop) or in a followed helper (SimModUnit's Message(SIMMSG_QUERYKIND), ...)."""
    p = emucheck.site_indirect_pop(side, ret_addr)
    if p is not None:
        return p
    for lo, hi in FOLLOWED:
        if lo <= ret_addr < hi:
            if (side.label, lo) not in _HELPER_POPS:
                _HELPER_POPS[side.label, lo] = emucheck.site_pops(side, lo)
            return _HELPER_POPS[side.label, lo].get(ret_addr)
    return None


def calls_part(ra, rb):
    """--effects, 'changed': both runs stopped at the limit (a loop over long generated lists: the outcomes compare
    equal), but the calls both made before it differ (SpawnUnits with SPAWN held back: no SetupUnit, 5F F2)."""
    if ra['outcome'] != 'timeout' or rb['outcome'] != 'timeout':
        return False
    for x, y in zip(ra['calls'], rb['calls']):
        if sorted(x['callee']) != sorted(y['callee']):
            return True
    return False


def install_host(present):
    """The fake host as emucheck's GetProcAddress intrinsic; returns its labels (addresses)."""
    emucheck.INTRINSICS.pop(GPA, None)
    off = 0
    for code in emucheck.INTRINSICS.values():       # (emulate() places the intrinsics in this order)
        off += (len(code) + 15) & ~15
    base = emucheck.INTR_BASE + off
    blob, labels = host_blob(base, present, TEETH[0])
    emucheck.INTRINSICS[GPA] = blob
    for key, short in HEAP_IMPORTS:
        emucheck.INTRINSICS[key] = b'\xb8' + struct.pack('<I', labels[short]) + b'\xff\xe0'
    labels['_lo'], labels['_hi'] = base, base + len(blob)
    return labels


# ------------------------------------------------------------------------------------------------ the images
class Same(emucheck.Translator):
    """Both runs are of one image: addresses are the same."""

    def orig_to_new(self, va):
        return va


def map_objects(map_path):
    """{symbol: object file} of a link map."""
    out = {}
    for line in open(map_path, encoding='latin1'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$', line, re.I)
        if m:
            out[m.group(1)] = m.group(2)
    return out


def load(path):
    side = emucheck.Side('new', path, map_path=os.path.splitext(path)[0] + '.map')
    emucheck.place_fixed((side,))
    side.imp_at = {emucheck.imp_target(n): 'imp:' + n for n in side.pe.iat.values()}
    buf = bytearray(side.hi - side.lo)
    hdr = side.pe.raw[:emucheck.PAGE]
    buf[side.pe.base - side.lo:side.pe.base - side.lo + len(hdr)] = hdr
    for name, va, vsize, ch, rawp, rawn in side.pe.sections:
        data = side.pe.raw[rawp:rawp + min(rawn, vsize)]
        buf[va - side.lo:va - side.lo + len(data)] = data
    for slot, name in side.pe.iat.items():
        struct.pack_into('<I', buf, slot - side.lo, emucheck.imp_target(name))
    side.image_bytes = bytes(buf)
    return side


def referrers(side, ranges, calls=(), skip=lambda n: False):
    """[(name, va, end)] of the functions whose code has an absolute memory operand in one of ranges [(lo, hi)]
    (an element of an array: the address plus a constant index) or a direct call to one of calls."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    found = []
    seen = set()
    starts = side.code_starts
    for i, va in enumerate(starts):
        names = sorted(side.pe.names.get(va, ()))
        if not names or va in seen or skip(names[0]):
            continue
        seen.add(va)
        end = starts[i + 1] if i + 1 < len(starts) else va + 0x1000
        code = side.image_bytes[va - side.lo:end - side.lo]
        # (a quick byte search first: an operand's top 3 bytes, or a call's opcode, must be in the function)
        if not any(struct.pack('<I', lo)[1:] in code or struct.pack('<I', hi - 1)[1:] in code for lo, hi in ranges) \
                and not (calls and b'\xe8' in code):
            continue
        for ins in md.disasm(code, va):
            if ins.mnemonic == 'call' and ins.op_str.startswith('0x') and int(ins.op_str, 16) in calls:
                found.append((names[0], va, end))
                break
            if any(op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0
                   and any(lo <= (op.mem.disp & 0xffffffff) < hi for lo, hi in ranges) for op in ins.operands):
                found.append((names[0], va, end))
                break
    return found


def symbol_range(side, name):
    va = side.by_name[name]
    starts = sorted(set(side.pe.names))
    i = bisect.bisect_right(starts, va)
    return va, starts[i] if i < len(starts) else va + 4


# ------------------------------------------------------------------------------------------------ the runs
def run_image(path, ncases, fn_filter, listing):
    side = load(path)
    image = os.path.basename(path)
    exe = image.lower().endswith('.exe')
    t = Same(side, side)
    emucheck.STAB_OFF = True
    emucheck.NEW_ONLY_RANGES[:] = emucheck.stab_off_setup(side)
    emucheck.READS = False
    emucheck.MAX_PAGES = 2048           # (a loop over generated memory: a timeout, not an endless run)
    emucheck.MAX_ACCESSES = 400000
    install_crt(side)
    install_heap(side)
    install_exist(side)
    emucheck.STUB_SEED_BY_SITE = True       # (a helper's extra calls leave the game's stubs' results alone)
    emucheck.INDIRECT_POP = indirect_pop    # (a virtual call's pop from its call site)
    ret_kind = None
    base_bytes = side.image_bytes
    own = []                # (lo, hi): the host's bookkeeping, not compared
    patches = []            # (va, bytes): the pass-through run's image (sh3.exe: counts and dispatchers)
    host_patches = []       # (va, bytes): both runs' image (sh3.exe: the host's functions do nothing)
    follow = []
    if exe:
        if not all(n in side.by_name for n in EXE_COUNTS):
            log('%s: no mod API (sh3mod::g_filterCount missing): skipped' % image)
            return 0, 0
        objs = map_objects(os.path.splitext(path)[0] + '.map')
        host = lambda n: objs.get(n, '').split(':')[-1].lower() in HOST_OBJS or '@sh3mod@@' in n
        ev = side.by_name[EXE_COUNTS[1]]
        ranges = [(side.by_name[EXE_COUNTS[0]], side.by_name[EXE_COUNTS[0]] + COUNTS),
                  (ev + 4 * STEP2_EVENTS[0], ev + 4 * (STEP2_EVENTS[-1] + 1)),
                  (ev + 4 * CREW_EVENTS[0], ev + 4 * (CREW_EVENTS[-1] + 1))]
        if EXE_ROLES in side.by_name:
            ranges.append((side.by_name[EXE_ROLES] + SH3OV_CREW, side.by_name[EXE_ROLES] + SH3OV_RADIO + 1))
            ranges.append((side.by_name[EXE_ROLES] + SH3OV_TC_POLICY, side.by_name[EXE_ROLES] + SH3OV_TC_POLICY + 1))
        for name in EXE_OWN:
            if name in side.by_name:
                own.append((side.by_name[name], side.by_name[name] + 4))
        for flag in EXE_FLAGS:
            if flag in side.by_name:
                ranges.append((side.by_name[flag], side.by_name[flag] + 4))
                lo, _ = symbol_range(side, flag)
                patches.append((lo, struct.pack('<I', 1)))
        fns = referrers(side, ranges, skip=lambda n: host(n) or n in EXE_NOT_RUN)
        lo, _ = symbol_range(side, EXE_COUNTS[0])
        patches.append((lo, b'\x01' * COUNTS))
        lo, _ = symbol_range(side, EXE_COUNTS[1])
        patches.append((lo, EVENT_COUNTS))
        if PROVIDER[0] and EXE_ROLES in side.by_name:
            lo, _ = symbol_range(side, EXE_ROLES)
            patches.append((lo, b'\0\x01\x01\x01\x01\x01\0\x01\x01\x01\0\x01'))   # (+ SH3OV_CAMPAIGN, 5F; SH3OV_CREW, SH3OV_CAREER, 5G; SH3OV_RADIO, SH3OV_TC_POLICY, 5H)
        # The host's functions the hooked functions call (its event raisers, the tunables, ...): in both runs a host
        # whose handlers do nothing (they return at once, a tunable its default), run for real and so not traced;
        # the filter dispatchers go to the handlers (EXE_HANDLERS, below).
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        targets = set()
        for n, va, end in fns:
            for ins in md.disasm(side.image_bytes[va - side.lo:end - side.lo], va):
                if ins.mnemonic == 'call' and ins.op_str.startswith('0x'):
                    targets.add(int(ins.op_str, 16))
        for tva in sorted(targets):
            names = sorted(side.pe.names.get(tva, ()))
            if not names or not host(names[0]) or any(names[0].startswith('?%s@sh3mod@@' % s) for s in EXE_HANDLERS):
                continue
            kind = emucheck.name_info(names[0])[0]
            if names[0].startswith('?TunableValue@sh3mod@@'):
                code = b'\xdd\x44\x24\x08\xc3'      # fld qword [esp+8] (def); ret
            elif kind == 'float':
                code = b'\xd9\xee\xc3'                # fldz; ret
            elif kind in (None, 'void'):
                code = b'\xc3'
            else:
                code = b'\x33\xc0\xc3'                # xor eax, eax; ret
            pop = side.callee_pop(tva) or 0        # (stdcall / thiscall with arguments: ret N)
            if pop:
                code = code[:-1] + b'\xc2' + struct.pack('<H', pop)
            host_patches.append((tva, code))
            follow.append((tva, tva + len(code)))
    else:
        looked = [va for n, va in side.by_name.items() if LINK_STATIC.match(n)]
        if not looked:
            log('%s: no hook: skipped' % image)
            return 0, 0
        link = set(va for n, va in side.by_name.items() if n.startswith('?Link@sh3mod_dll@@'))
        fns = [f for f in referrers(side, [(v, v + 1) for v in looked], calls=link) if f[1] not in link]
        for f in fns:
            if f[0] in DLL_NOT_RUN:
                log('---- %s!%s  not run (DLL_NOT_RUN)' % (image, f[0]))
        fns = [f for f in fns if f[0] not in DLL_NOT_RUN]
        for n, va in side.by_name.items():
            if LINK_STATICS.match(n):
                own.append((va, va + 4))
        if PROVIDER[0]:                     # the weather path's statics: to the next symbol (at most 1 KB)
            vas = sorted(set(side.by_name.values()))
            for n, va in side.by_name.items():
                if PROVIDER_STATICS.match(n) and not side.pe.is_code(va):
                    i = bisect.bisect_right(vas, va)
                    own.append((va, min(vas[i] if i < len(vas) else va + 1024, va + 1024)))
    fns = [f for f in fns if not HELPER.match(f[0]) and (not fn_filter or fn_filter in f[0])]
    for n, hva in side.by_name.items():     # (the API's own code runs for real in both runs)
        if (HELPER.match(n) or n.startswith('?Link@sh3mod_dll@@')) and side.pe.is_code(hva):
            follow.append((hva, side.extent(hva)))
    FOLLOWED[:] = follow
    log('%s: %d hooked function(s)' % (image, len(fns)))
    if listing:
        for n, va, end in fns:
            log('  %08x %s' % (va, n))
        return 0, 0
    failed = 0
    for name, va, end in fns:
        ret_kind = emucheck.name_info(name)[0] or 'int'
        st = {'equal': 0, 'fault': 0, 'timeout': 0, 'different': 0, 'reached': 0, 'examples': [], 'extra': set(),
              'effects': {}}
        t0 = time.time()
        for c in range(max(ncases, EFFECT_CASES.get(name, 0)) if EFFECTS_ON[0] else ncases):
            regs, args = emucheck.make_inputs(1, c, ',' .join(['i:0:7'] * emucheck.NARGS) if c % 2 else '', '')
            res = []
            loaders = EFFECTS_ON[0] and exe and EXIST_FILE in emucheck.INTRINSICS
            runs = (False, True) + (('alt',) if EFFECTS_ON[0] else ()) + (('nofile',) if loaders else ())
            for present in runs:
                EFFECTS_ALT[0] = present == 'alt'
                if loaders:
                    emucheck.INTRINSICS[EXIST_FILE] = b'\x32\xc0\xc3' if present == 'nofile' else b'\xb0\x01\xc3'
                labels = install_host(bool(present))
                buf = bytearray(base_bytes)
                emucheck.FOLLOW_RANGES.clear()
                emucheck.FOLLOW_RANGES[side.label] = list(follow)
                for pva, b in host_patches:
                    buf[pva - side.lo:pva - side.lo + len(b)] = b
                if present and exe:
                    for pva, b in patches:
                        buf[pva - side.lo:pva - side.lo + len(b)] = b
                    for short, stub in EXE_HANDLERS.items():
                        hva = next((v for n, v in side.by_name.items()
                                    if n.startswith('?%s@sh3mod@@' % short)), None)
                        if hva is None:
                            continue
                        jmp = b'\xe9' + struct.pack('<i', labels[stub] - (hva + 5))
                        buf[hva - side.lo:hva - side.lo + 5] = jmp
                        emucheck.FOLLOW_RANGES.setdefault(side.label, []).append((hva, hva + 5))
                side.image_bytes = bytes(buf)
                try:
                    r = emucheck.emulate(side, va, end, dict(regs), list(args), 1, c,
                                         {'fill': 'mixed', 'max_insns': 400000, 'pops': {}, 'fpcw': 0x027f})
                finally:
                    side.image_bytes = base_bytes
                calls = labels['calls']
                n_calls = sum(r['writes'].get(calls + i, 0) << (8 * i) for i in range(4))
                asked = [i for i in range(256) if r['writes'].get(labels['asked'] + i // 8, 0) >> (i % 8) & 1]
                for a in [a for a in r['writes'] if labels['_lo'] <= a < labels['_hi']
                          or any(lo <= a < hi for lo, hi in own)]:
                    del r['writes'][a]
                # (the calls made by the API's own code, Link() and the helpers: not the game's)
                r['calls'] = [cl for cl in r['calls'] if not any(lo <= cl.get('site', 0) < hi for lo, hi in follow)]
                res.append((r, n_calls, asked))
            EFFECTS_ALT[0] = False
            more = dict(zip(runs[2:], [x[0] for x in res[2:]]))
            (ra, _, _), (rb, nb, asked) = res[:2]
            # The pass-through run may make calls of its own in the hooked function (an inlined helper's queries:
            # SimModUnit's Message(SIMMSG_QUERYKIND), FromScene for an event's position): the game's calls must all
            # be there, in order and with the same arguments; the extra ones are listed in the report.
            kept, extra, j = [], [], 0
            for cl in rb['calls']:
                if j < len(ra['calls']) and cl['callee'] & ra['calls'][j]['callee']:
                    kept.append(cl)
                    j += 1
                else:
                    extra.append(cl)
            if j == len(ra['calls']):
                rb['calls'] = kept
                for cl in extra:
                    nm = sorted(cl['callee'])[0]
                    st['extra'].add('indirect' if nm.startswith('indirect:') else nm)
            diffs, _ = emucheck.compare(t, ra, rb, ret_kind, 0.0)
            # Both runs faulted with control outside the image (a generated pointer called, its return taken from
            # the wrong slot: the bytes run then are the stack's or the generated memory's, and the hook's frame
            # leaves other values in the dead slots): the fault kind compares nothing the game does
            left = (diffs and str(ra['outcome']).startswith('fault') and str(rb['outcome']).startswith('fault') and
                    not side.in_image(ra.get('eip', 0)) and not side.in_image(rb.get('eip', 0)))
            # Likewise the game's run looping on generated memory until the limit and the hooked run faulting with
            # control outside the image: generated pointers that overwrite the function's own frame (EvolveRandomGroup,
            # case 11 of --provider: 'this' changes every pass) make it read the dead stack below, where the helper's
            # frame left other bytes than the game's run has (5F F1)
            left = left or (diffs and ra['outcome'] == 'timeout' and str(rb['outcome']).startswith('fault') and
                            not side.in_image(rb.get('eip', 0)))
            if left:
                diffs = []
                st['left'] = st.get('left', 0) + 1
            if EFFECTS_ON[0]:
                for fid in asked:
                    e = EFFECT_BY_ID.get(fid)
                    if not e:
                        continue
                    ef = st['effects'].setdefault(fid, [0, 0, 0])
                    ef[0] += 1
                    if e[4] == 'changed':
                        ok_ = bool(diffs) or calls_part(ra, rb)
                    elif e[4] == 'controls':
                        ok_ = bool(emucheck.compare(t, more['alt'], rb, ret_kind, 0.0)[0])
                    else:       # (and not in the run without a host: no coincidence)
                        where = 'args' if e[4] == 'args' else 'any'
                        ok_ = found(rb, effect_patterns(e), where) and not found(ra, effect_patterns(e), where)
                    ef[1] += ok_
                    if len(res) > 2 and fid == 14:      # (no colour files: the mission's type stays)
                        ef[2] += not found(more['nofile'], effect_patterns(e), 'args')
                continue
            if nb:
                st['reached'] += 1
            if diffs:
                st['different'] += 1
                if len(st['examples']) < 3:
                    st['examples'].append('case %d: %s' % (c, ' | '.join(diffs)[:600]))
            elif ra['outcome'] == 'timeout':
                st['timeout'] += 1
            elif ra['outcome'] != 'return':
                st['fault'] += 1
            else:
                st['equal'] += 1
        if EFFECTS_ON[0]:
            if not st['effects']:
                log('---- %s!%s  no filter asked (%d inputs)' % (image, name, ncases))
                continue
            for fid, (n_, k_, refused) in sorted(st['effects'].items()):
                e = EFFECT_BY_ID[fid]
                good = k_ > 0 and (fid != 14 or refused == n_)
                shown = good or e[4] != 'controls'
                failed += not good and shown
                log('%s %s!%s  %s: asked in %d input(s), the value %s in %d%s' % (
                    'PASS' if good else 'FAIL' if shown else 'NOT SHOWN', image, name, e[1], n_,
                    {'changed': 'changed the outcome', 'controls': 'decided the outcome (against %s)' % (
                        'another value' if isinstance(ALT_VALUES.get(fid), bytes) else '%g' % ALT_VALUES.get(fid, 0))
                     }.get(e[4], 'reached the game'), k_,
                    '; without the colour files kept the game\'s in %d' % refused if fid == 14 else ''))
            continue
        ok = st['different'] == 0
        failed += not ok
        log('%s %s!%s  %d inputs: %d equal, %d both faulted%s, %d both timed out, %d different; a handler called in %d%s'
            '  (%.1f s)' % (('SAME' if ok else 'DIFF') if TEETH[0] else 'PASS' if ok else 'FAIL', image, name, ncases, st['equal'], st['fault'],
                            ' (%d outside the code)' % st['left'] if st.get('left') else '', st['timeout'],
                            st['different'], st['reached'], '' if st['reached'] else ' (not reached)',
                            time.time() - t0))
        if st['extra']:
            log('       the pass-through run\'s own calls: ' + ', '.join(sorted(st['extra'])))
        for e in st['examples']:
            log('       ' + e)
    emucheck.INTRINSICS.pop(GPA, None)
    return len(fns), failed


def main(argv=None):
    CheckCounts()
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--bin', default=DEFAULT_BIN, help='the VS2022 x86 images and their maps')
    ap.add_argument('--cases', type=int, default=12)
    ap.add_argument('--only', default='', help='image names (sh3.exe, EnvSim.act, ...)')
    ap.add_argument('--fn', default='', help='only functions whose name contains this')
    ap.add_argument('--list', action='store_true', help='list the hooked functions only')
    ap.add_argument('--teeth', action='store_true', help='handlers that change the values: some function must differ')
    ap.add_argument('--effects', action='store_true',
                    help='handlers that return a known value per filter: each hook must apply it')
    ap.add_argument('--provider', action='store_true',
                    help='the pass-through run with a weather provider that gives the game\'s targets back')
    ap.add_argument('--vs2022', action='store_true', help='run (the VC7.1 build has no mod API: without it, a note)')
    a = ap.parse_args(argv)
    if not a.vs2022:
        log('run_passthrough: the VC7.1 build has no mod API (nothing to compare); run with --vs2022')
        return 0
    TEETH[0] = a.teeth
    EFFECTS_ON[0] = a.effects
    PROVIDER[0] = a.provider and not (a.teeth or a.effects)
    if a.effects:       # (a report's text goes to the game's log by a pointer to the stack: read what it points to;
        emucheck.DEREF = 192    # the clouds' shader constants c0 to c11, 5B's CLOUD_LIGHT, by one too)
    if not os.path.isfile(os.path.join(a.bin, 'sh3.exe')):
        log('run_passthrough: no VS2022 x86 build in %s (build_vs.cmd -Arch x86)' % a.bin)
        return 1
    emucheck.DLL_DIRS[:] = [a.bin]
    only = set(x.strip().lower() for x in a.only.split(',') if x.strip())
    images = sorted(f for f in os.listdir(a.bin) if f.lower().endswith(('.exe', '.dll', '.act'))
                    and os.path.isfile(os.path.join(a.bin, os.path.splitext(f)[0] + '.map'))
                    and (not only or f.lower() in only))
    total = failed = 0
    for f in images:
        n, bad = run_image(os.path.join(a.bin, f), a.cases, a.fn, a.list)
        total += n
        failed += bad
    if a.list:
        return 0
    if a.effects:
        log('run_passthrough --effects: %d hooked function(s), %d filter result(s) not applied' % (total, failed))
        return 1 if failed else 0
    if a.teeth:
        log('run_passthrough --teeth: %d hooked function(s), %d differ with value-changing handlers%s' % (
            total, failed, '' if failed else ' (FAIL: the test sees no change)'))
        return 0 if failed else 1
    log('run_passthrough%s: %d hooked function(s), %d differ' % (' --provider' if PROVIDER[0] else '', total, failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
