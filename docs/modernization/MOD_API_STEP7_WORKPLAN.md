# Mod API step 7: work plan

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 15 step 7, section 8);
step 3: [MOD_API_STEP3_WORKPLAN.md](MOD_API_STEP3_WORKPLAN.md). Started 2026-12-23, after step 3 was done in code.
The user chose the order 7, then their testing, then 6 (the scripting host); steps 4 and 5 stay parked.

Step 7 is AI unit control and UI controls: what SH3 Prize Rules v0.3.4 (design section 8) would need. AI unit
overrides, `SH3EV_SHELL_IMPACT`, the unit classification query, mod UI controls, props, per-unit mod data. Scope as
before: the interface only; the samples exercise it and reproduce no analysed mod.

## 1. Ground rules (in addition to steps 1 to 3)

- **Pass-through stays identical by construction.** With no mod holding a unit the hooks are one test of a count
  (`SH3MOD_LINKED` first, so a run without the host reads nothing 1.4b doesn't); no UI control registered, no prop,
  no unit data: nothing runs.
- **Unit control is simulation.** The unit actions are refused to presentation mods (`SH3MOD_E_PRESENTATION`) and
  in multiplayer missions, like every simulation change; they are made in a mission only. Props, the UI controls
  and the message log are presentation.
- **Already there:** the message-log line (`CrewMessage`, step 1), the target lock (`GetLockedTarget`, step 1),
  `SH3EV_EXPLOSION` for a shell's hit and its fuse (step 2), the unit list and `GetUnit`. Step 7 adds what is
  missing around them.
- **Repository rules** as always.

## 2. Where the game does it (traced for this plan)

- **Steering and throttle:** `cmdr_AIShip::Navigate` (SH3Sim/AIShip.cpp, 0x1001cab0) computes `rudder` and `speed`
  from the waypoints, the formation or the current order, then sends the rudder (`Message(0, rudder * 40 deg)`) and
  the throttle (`OrderPropeller`) at its end; `cmdr_AIShip::AvoidCollisions` (0x1001d110) may overwrite both after
  it. The two ends are the sites of a hold (Prize Rules patches the same four calls).
- **Orders:** the ship's order list (`m_pOrders`; type 1 `CAIShipGo`: a point, speed, radius, side). A "go there"
  order from a mod is a `CAIShipGo` appended as the AI's own escort sweeps do (`SimAIShipAppend`).
- **Weapons:** `cmdr_AIFight::ShareContact` and `FireControl` (AIFight.cpp) run only after a scan pass
  (`m_bContactsScanned`, +0xdd), `cmdr_AIShip::ChooseTarget` picks the target: a weapons hold skips the two and
  clears the target, where Prize Rules patches the three reads.
- **Groups:** `CUnitGroup::m_pLeader`; the leader's commander is what the others keep station on (Navigate's
  `SimAIShipKeep`). A new leader is the group's leader record changed and the formation re-arranged
  (`SH3EV_GROUP_ARRANGED` follows).
- **Shells:** `amun_Shell::Update` (Shell.cpp, 0x100206f0): the splash where the shell enters the water (no event
  yet), the fuse (`SH3EV_EXPLOSION`, no unit), the hit (`SH3EV_EXPLOSION` with the unit struck), then
  `SH3ColManager::Explode`, which deals the damage. The bombs and depth charges have the same three places.
- **Units:** the mission's `CUnit` (type, side, group) and, when spawned, the simulation's ship (`unit_Ship`: hit
  points, the damage and flooding, the guns of its armament `SSimArmament`). The game's own category of a type
  (`GetUnitCategory`, sh3.exe: the crew order menu's 0..4) is the classification the API gives.
- **UI:** every menu button click goes through `MenuButton::Action` (menubase/menucontrols.cpp, sh3.exe 0x4d01a0),
  which sends `0xaaaa0004` (BUTTON_RELEASED) with the item's id to its page; Stiebler's grid button already hooks
  there (`CP_MENU_BUTTON_RELEASED`). Check boxes send BUTTON_CHECKED with the new state. A control's look is its
  `m_state` (0 hidden / disabled, 1 normal, 2 pressed); pages find items with `FindByID`. The menu ini
  (`data/Menu/menu_1024_768.ini` and the other resolutions) is data: a mod adds its buttons there, with ids of its
  own.
- **Props:** the object library (data/Library) is loaded into the scene at start (`CGameSim::LoadObjectLibrary`);
  the game clones its templates with `SimSpawn` (Sim/Amun.h: `Clone`, `RecCloneSubHierarchy`, `ChangeParent`), as
  for a shell's splash.

## 3. Work packages

| WP | Content | Depends on |
|---|---|---|
| WP1 | The interface (API 0.3): the unit actions (`UnitHold`: throttle and rudder held; `UnitWeaponsHold`; `UnitOrder`: go to a point or along a course for a distance at a speed; `UnitRelease`; `GroupSetLeader`) and the query of a unit's control state; `SH3EV_SHELL_IMPACT` and its payload; `GetUnitDetails` (category, armed, guns, hit points, damage and flooding fractions, tonnage, maximum speed, the game's type and class names) and `GroupMember`; `RegisterUiControl`, `SetUiControl`, `SH3EV_UI`; `SpawnProp`, `MoveProp`, `RemoveProp`; `SetUnitData` / `GetUnitData`; the test host's coverage (the refusals, the owner of a held unit, the events through the DLL route) | – |
| WP2 | Unit control in SH3Sim: the hold at the ends of `Navigate` and `AvoidCollisions`, the weapons hold at `ShareContact`, `FireControl` and `ChooseTarget`, the order as a `CAIShipGo`, the group leader; released when the unit sinks or leaves the mission; kept across a save (section 5) | WP1 |
| WP3 | `SH3EV_SHELL_IMPACT` at the shells' (and bombs' and depth charges') water entry and hits, with the damage the hit dealt (the unit's damage before and after `Explode`); `GetUnitDetails` and `GroupMember` in ModGame.cpp | WP1 |
| WP4 | UI controls: the click and check hooks in `MenuButton::Action` and the check box, routed to the mod that registered the id; `SetUiControl` (shown, enabled, pressed, the tooltip text) through `FindByID` on the open pages | WP1 |
| WP5 | Props (clones of library templates attached to a unit at an offset, presentation only, removed with the unit, at mission end or by the mod) and per-unit data (kept with the unit, saved in the side file, dropped when the unit leaves the mission) | WP1 |
| WP6 | Tests and documentation: the pass-through test over the new sites (and `--effects` cases: a hold, a weapons hold, the impact event); a sample (a mod button that holds and releases the locked target, the shell impacts logged, a prop on the held ship, unit data across a save); the in-game check; the hook table; the guide's chapter | WP2-WP5 |

Order: WP1, then WP2 to WP5 in any order (each committed on its own and listed here when done), then WP6.

## 4. Not in step 7

- `RegisterCommand` (design 8.4): the game build has no debug console; key bindings (`BindKey`) and a mod's own
  files cover test commands.
- `SH3OV_UNIT_AI` as a role with callbacks (a mod deciding every step of a unit's AI): a later step if an author
  asks; the actions here cover what Prize Rules does.
- New menu pages (design 11.8): still out of reach; new controls on existing pages are in.
- The loader's other features (design 8.5): their domains belong to design step 5.

## 5. Decisions

Made by the user on 2026-12-23:

- **Unit control as per-unit actions** (`UnitHold`, `UnitWeaponsHold`, `UnitOrder`, `GroupSetLeader`), kept until
  released. The first mod that holds a unit owns it; another mod's action on that unit is refused (`E_REFUSED`,
  logged). No `SH3OV_UNIT_AI` callbacks in this step.
- **The host saves the holds** in the `.sh3mods` side file and restores them at the load, before the first
  simulation step; the owner gets them back with its claim (a mod that is not loaded loses its holds, logged).
- **Props are geometry only:** a clone of a library model without its controllers, so a prop cannot touch the
  simulation; presentation, not saved (the mod spawns its props again after a load).
- **API 0.3** for step 7; the 0.2 table is a prefix of it.

## 6. Open points (to settle in the WP that meets them)

- **Which units a hold applies to.** Ships (`cmdr_AIShip`) first; submarines and aircraft answer
  `SH3MOD_E_UNSUPPORTED` unless their commanders have the same two ends (WP2 checks).
- **The units that are not spawned.** A unit only on the map has no commander: a hold on it is kept and applies
  when it spawns; its map point keeps moving at its ordered speed (WP2 decides whether a hold stops the map point
  too).
- **Prop models.** Which library objects can be cloned safely (no controllers that act on the simulation), and how
  a prop follows a ship's roll (WP5).

## 7. Progress

- **WP1 (interface).** sh3mod.h API 0.3 (the 15 functions, the 3 events, the structs and their layouts in
  ModHost.cpp); ModUnits.cpp (the controls, their owners, their end, the "@controls" and "@unitdata" blocks in the
  side file: keys starting with '@' inside a mod's record, file version still 1, refused to GetSaveData);
  ModPresent.cpp (the UI registrations, the props' handles); the DLL link grows by the controls' count and two calls
  (SH3MOD_UNIT_CONTROL, SH3MOD_UNIT_DONE).  Tests: the host test drives every function, the side file's blocks byte
  for byte, the restore at load, the refusals.
- **WP2 (unit control in SH3Sim).** cmdr_AIShip (AIShip.cpp), all under `SH3MOD_DLL` and asked only while a mod
  controls a unit (`SH3MOD_UNITS_CONTROLLED`):
  - weapons hold: after Scan the frame counts as one without contacts (`m_bContactsScanned` false), so
    ShareContact, FireControl and ChooseTarget do nothing, exactly the three reads Prize Rules patches;
  - order: after the game's own steering, steer to the map point as an own "go" order does (world origin * 10 +
    the ship's frame), speed through SimAIShipThrottle; the torpedo evasion still wins; within the radius
    `SH3MOD_UNIT_DONE(unit, SH3UC_ORDER)` and the host ends it (SH3EV_UNIT_CONTROL_ENDED, ARRIVED);
  - hold: throttle and rudder win over everything at Navigate's end, AvoidCollisions sends nothing over them;
  - leader: a spawned ship takes the lead in the simulation at its next step, as LeaveFormation hands a formation
    over (the mission's leader through the host, the others' station offsets re-based on it), then reports
    `SH3MOD_UNIT_DONE(unit, SH3UC_LEADER)`; a group only on the map changes at once through the game's
    `CMisUnitsConfig::SetGroupLeader`.  The host keeps a takeover request apart from the controls
    (`SH3MOD_UC_LEADER_NOW` in the link's control).
  - ModGame.cpp: ControlCheck (AI warships and merchants only: the player, human units, submarines, aircraft and
    land units answer E_UNSUPPORTED; a spawned unit's commander must be a cmdr_AIShip), SetGroupLeader,
    GroupMember, the category and group size of GetUnitDetails (WP3 fills the rest).
  - Open points settled: a control on a unit only on the map is kept and acts when it spawns; the map point
    of an unspawned unit moves as the game moves it (no change).
  - Found on the way: step 1's `SH3UF_SUBMARINE` tested types 100..104 (the merchants); the game's submarine types
    are 200..203 (the stock Submarine folder, CPageLayout's categories).  Fixed to 200..299; the type comment in
    sh3mod.h corrected.
- **WP3 (impacts, details).** SH3EV_SHELL_IMPACT in SH3Sim (SimModHooks.h `SimModShellImpact`, `SimModHullDamage`):
  a shell's water entry (the step that crosses the surface, splash model or not) and hit (Shell.cpp), a bomb's water
  entry and hit (DepthCharge.cpp, `IsKindOf(BOMB_CLASSID)`; depth charges raise SH3EV_EXPLOSION only).  The damage
  before and after is the struck hull's `ColisionableObject` hit points (`1 - left / full`), read around
  `SH3ColManager::Explode`, which deals the hit at once (ApplyDamage -> HitDamage).  All under `SH3MOD_DLL` and
  `SH3MOD_DLL_LISTENING`.  GetUnitDetails: the class data from `CPlatformsLibrary::FindPlatform(CUnit *)`
  (Displacement, MaxSpeed, Length, Width), the hull's hit points and damage, an AI ship's guns (free and engaged)
  and flooding (CheckDamage's weighted sum, refreshed about once a second).
- **WP4 (UI controls).** menucontrols.cpp: `SH3MOD_UI_CLICK` after the page's 0xaaaa0004 (hot key release, mouse
  release over the button), `SH3MOD_UI_CHECK` after both 0xaaaa0005 of the check box; the include only with
  SH3MOD_ENABLED (empty macros otherwise, as the CP hooks there).  SetUiControl: the item under the game's menu root
  (`g_pGame->FindByID`), `Show` at once, `m_state` 1 / 0, a check box's state, the text in a per-id buffer of the
  adapter (the item keeps the pointer).  SH3UIF_CHECKED is for check boxes only (doc corrected).
- **WP5 (props, unit data).** A prop is a new hierarchy of scene objects sharing the library model's geometries (no
  controllers, render controllers or sub-objects), under the unit's 3D object like its equipment; the library
  lookup as CGameSim's equipment pass (`sStdNameFinder` over `m_equipmentLib`).  The adapter tags the prop's root
  (ID[1]) and finds it among the unit's object's children before each use, so a prop the game deleted with its unit
  is never touched; at the mission's end only the records go.  Unit data: done in WP1 (host side).
- **WP6 (sample, tests, docs).** `prize_sample` (keys: stop, escort, lead, release; impacts; unit data after a
  load; optional prop and UI control) built and run in the samples session; run_passthrough finds sh3.exe's
  functions that read `g_uiControls` / `g_unitControls` (both 1 in both runs) and, with `--teeth`, its fake link
  controls every unit (hold, weapons hold, an order), so the AI hooks must change something;
  MOD_API_STEP7_INGAME_CHECK.md; the guide's section 10 (API 0.3), the samples README.
  - Still open for the in-game check: whether the game's save keeps a group leader changed by GroupSetLeader (the
    host does not set it again at load; the mission's own leader message may be part of the save's history).
- **Audit fixes (2026-12-23, after the Fable audit and the user's storm screenshot).**
  - B1: a weapons hold drops the ship's target after a scan pass (the pass may recycle the target's point while
    ChooseTarget does not run), with the net message ChooseTarget sends.
  - B2: the shell impact copies the hit (body, collisionable object, point) before `SH3ColManager::Explode`, which
    refills the manager's one static `SRayHit` for every object in the blast radius (`SimModTakeHit`).
  - B3: SetUiControl uses the menu library's states: enabled 1, `SH3UIF_DISABLED` 2 (drawn, no mouse, no hot key),
    `SH3UIF_HIDDEN` 0 + alpha 0; new `SH3UIF_TEXT_ONLY` (0x8) changes the text alone.
  - B4: SH3CtxReport's weather fields named after what `SEnvMgr::GetWeather` gives (fog, clouds, precipitation,
    windHeading, windSpeed; the string table 0x1004/0x100e/0x1018 and format 0x1020 agree); RadioReports' locals
    likewise; world_sample's line is `[fog N, wind N m/s from NNN]`.
  - B5: SH3EV_DEVICE_RESET also after a reset on the loading page (PageLoading.cpp's two BufferSwap sites).
  - B6: SH3F_LIGHT_COLOR always starts from the game's intensity: the colour table does not set the ambient and
    sun-reflection lights' intensity each update, so a changed one is remembered and given back.
  - B7: a provider's wind target is capped at 6 m/s near a port as the game caps it after, so the next frame's
    targets compare equal (no SH3EV_WEATHER_CHANGED every frame).
  - B8: releasing a leader control (UnitRelease, a mod's release) cancels the simulation's pending request; the
    lead of a group belongs to the first mod that changed it (another mod's GroupSetLeader on any member:
    E_REFUSED); a restored leader control asks for the leader again when the save did not keep it.
  - B9 (user decision): a mod built for a newer minor version loads (logged); SH3MOD_HAS decides.
  - B10: prize_sample: a second stop releases the first ship; the hold stays when UnitOrder fails;
    GetUnitControl's result is checked; the prop comes back when the ship enters the 3D scene after a load.
  - B11 (the user's screenshot): a provider's fog also sets the mission's fog (`CMission::m_nFog`), as the game's
    weather step does; the readers (MisFight's air patrols, the community patches' weather snapshot and meter) saw
    the mission's fog before.
  - R1 (user decision): SH3EV_MISSION_END is raised before the host drops the mission's state (save data, unit
    controls and data, props), so the queries answer in it, as sh3mod.h says.
  - R5: the "@controls" restore applies the API calls' range checks and ControlCheck.
  - R7: SH3WS_WAVES is taken only when the sea can use it (`SH3ModWavesValid`: finite, the wind speeds strictly
    rising, the first set's height scale above 0, harmonics 0..32); SetWeather answers E_INVALID.
  - Tests: zeta declares API 0.99 (loads, logged); good's MISSION_END queries; a leader release before the
    simulation served it (test_host, as zeta); SetUiControl TEXT_ONLY and a bad flag; SetWeather with bad wave
    sets.  The SEnvMgr, SH3Sim, menu and adapter fixes need the game: MOD_API_STEP7_INGAME_CHECK.md part D.
  - Not changed (documented risks): R3 (ModTakeLead does not move the old leader's orders), R4 (reused unit ids),
    R8, R9, R10 and the report's DOC/TEST/NIT items, for the full audit planned when the whole API is done.
