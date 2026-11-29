# Sensors and detection (sh3.exe)

How the player's boat (and every other unit that carries the sensors controller) decides what it
detects. The detection model lives in **sh3.exe**, in a small static-library piece of its own
(0x518100-0x519ff2, source `src/silenthunter_root/silenthunter3/src/Sensors/`). It reads the
unit's sensor controllers (class 0xdf28478d: ranges, height windows, arcs, sweep period/speed/arc,
power) through a partial view. That class is `CSensorData`, the "SensorData" render controller of
SH3Controllers.act (`src/silenthunter_root/silenthunter3/src/SH3Controllers/SensorData.cpp`,
`TRuntime<CSensorData, 0xDF28478D, ...>`; its properties and sweep are described in
[sh3controllers.md](sh3controllers.md#sensors)). The AI units' own detection (`obj_Sensor` and
`cmdr_AIFight::Detect` in the SH3Sim.act plug-in, which has ranges, height band, cones, minimum
target area and sensitivity but no sweep or power) is described in
[simulation.md](simulation.md#sensors-in-sh3sim) and [ai.md](ai.md).

Source: `src/silenthunter_root/silenthunter3/src/` (files below):

| File | Contents |
|------|----------|
| `Sensors/Sensors.cpp` | `CSensorsCtl`, the per-unit controller: sensor collection, per-frame sensor state, the detection model `Detect`, the contact updates |
| `Sensors/SensorParams.cpp` | `SSensorParams g_SensorParams[6]` (defaults) and the `Data/Cfg/Sensors.cfg` loader |
| `Sensors/Sensors.h` | the classes and the parameter struct |
| `Sensors/TU_MAP.md` | address map and reconstruction notes |

Detected units end up in the Mission project's contacts manager (`CContactsManager::UpdateContact`,
Mission/MisContacts), which the navigation map, the crew reports and the AI read.

## Units and conventions

* Sim positions and all ranges/distances: metres. Scene-node coordinates and hull bounding boxes
  are in units of 10 m (the code multiplies them by 10).
* Bearings, arcs and elevation angles: degrees, 0..360.
* `dt`: seconds of game time per frame (the time-compressed step).
* Sensor type flags (`ESensorType`), also used as the contact's "seen by" flags:
  visual 0x01, radar 0x02, sonar (active) 0x04, hydrophone 0x08, radar warning 0x10, radio DF 0x20.

## Configuration: Data/Cfg/Sensors.cfg

Section `[SensorParameters]`, keys `<Type> <factor>` for the types `Visual`, `Radar`, `Sonar`,
`Hydrophone`, `Radar Warning`, `Radio DF`. Read once at start-up by a global object's constructor;
a missing key keeps the built-in default (table in `SensorParams.cpp`).

| Key suffix | Field | Used as |
|------------|-------|---------|
| `range factor` | `m_fRangeFactor` | range fall-off |
| `fog factor` | `m_fFogFactor` | fog fall-off |
| `light factor` | `m_fLightFactor` | divides the target's visibility value |
| `waves factor` | `m_fWavesFactor` | wave-height penalty |
| `speed factor` | `m_fSpeedFactor` | own-speed penalty |
| `aspect` | `m_fAspect` | small-silhouette penalty |
| `enemy speed` | `m_fEnemySpeed` | target-speed term |
| `noise factor` | `m_fNoiseFactor` | target noise term |
| `sensor height factor` | `m_fSensorHeightFactor` | sensor height vs. waves |
| `already tracking modifier` | `m_fTrackingModifier` | bonus for a contact already held |
| `decay time` | `m_fDecayTime` | seconds over which that bonus fades (clamped to >= 0.001) |
| `uses crew efficiency` | `m_bUsesCrewEfficiency` | multiply by the station's crew efficiency (see the note below) |

A factor of 0 switches its term off. Most terms (all except fog, light and crew efficiency)
also apply only with the "realistic sensors" realism option on (GameplaySettings +0x24).

**`uses crew efficiency` works only with `[Stability] IniParserFix=1`** (communitypatches.ini; the default, with
`[Stability] Enabled=1`). 1.4b's ini reader keeps the padding of a value, and the shipped files write this key as
`... uses crew efficiency=true<tabs>;[true or false]` (stock 1.4b: 3 sensor types, GWX and OneAlex: 6), which
1.4b's `GetPrivateProfileBool` reads as `"true\t\t"`, i.e. false. So in the original game (and with
IniParserFix=0) the crew-efficiency multiplier is off for those sensors, whatever the file says; the built-in
defaults (radar, sonar, hydrophone and radar warning on) apply only to a key that is missing. With the fix the
file's value counts. Sensors.cfg is read before WinMain; the stage-2 switches are read from communitypatches.ini
at each request, so that first read already has the switch ([GAMEPLAY_FIXES.md INI-PARSER](../stability/GAMEPLAY_FIXES.md#ini-parser)).

## Per-frame flow (`CSensorsCtl::Action`)

1. **First call: binding.** Finds the unit's root object, its unit controller (class 0x2dd99997)
   and its mission record (`CUnit`), then sweeps the unit's object hierarchy; every controller of
   class 0xdf28478d (a sensor) is collected, up to 10. A unit without sensors would switch to an
   "omniscient" fallback, but the code as shipped always leaves that flag off.
2. **Environment** (every later call):
   * clear-visibility distance `g_fSensorLight = visibility * light(+7a8) * 10` and full-fog
     distance `g_fSensorMoon = visibility * light(+7ac) * 10` (metres; the names of the two
     globals and of the two light fields are historical, the exact meaning of +7a8/+7ac is not
     established);
   * wave height `g_fSensorWaves`: |water height at the origin| in metres, smoothed as
     `w += (h - w) * min(dt, 10) * 0.1` and kept >= 0.0001.
3. **Sensor states** (`UpdateSensorStates`), per collected sensor:
   * height above the sea (m) and whether it is above the local wave surface. Visual, radar, RWR
     and DF need to be above water; sonar and hydrophone below it; and the sensor's height must be
     inside its own [min, max] height window. Otherwise it is inactive this frame.
   * crew efficiency: radio operator (radar/RWR/DF), sonar operator (sonar/hydrophone), the best
     watch-crew value (visual). A manned station never goes below 0.5. Only for a sensor type whose
     `uses crew efficiency` is true, which for the padded values of the shipped files needs
     `[Stability] IniParserFix=1` (see above).
   * damage: the larger of a damage controller (0x1d477b17) value on the sensor's object and the
     boat-equipment damage that the career code keeps for radar, RWR, sonar and hydrophone. A
     damage of 0.6 or more makes the sensor unusable.
   * powered (active) sensors are switched on/off following their "wanted on" flag.
4. **Detection pass** (`UpdateSensors`): every other unit in the scene, except a few unit types
   (105, 203, 306, 408) and units with missing class/name/country, goes through `Detect`.

## The detection model (`CSensorsCtl::Detect`)

### Target geometry
* distance `dist` (m) and unit direction from the own unit to the target;
* bearing (relative to the own heading) and elevation angle to the target;
* visible width: `|dir x velocity|` (the target's course across the line of sight) times a
  per-unit width scale, at least the unit's minimum width;
* hull top / bottom from its bounding box (m); funnel smoke height (highest of up to 6 smoke
  sources, ships only);
* for submarine targets: speed (knots), noise level, mean |propeller speed|, and one more value
  (`GetValue318`, meaning unknown) used by the enemy-speed term.

Friendly human players (multiplayer) are always reported as visual contacts.

### Per-sensor gates
A sensor takes part only if it is collected, active, staffed (efficiency > 0), not destroyed, on,
and allowed to detect, and:
* its type suits the target's class group (from the unit type): group 3 is not seen by sonar or
  hydrophone, group 4 only by visual/RWR/DF, group 2 not by radar; radio DF never detects here;
  the radar warning receiver only detects a target whose own radar is on;
* `dist <= max range`;
* with realistic sensors, an active sensor's current sweep arc must contain the bearing and the
  sensor's `CanSee(bearing)` must agree;
* the sensor's height must be inside its target-height window, and the target must lie outside
  at least one of the sensor's blind elevation arcs and one of its blind bearing arcs;
* the visible part of the target (hull box plus smoke, clipped to the sensor's [min, max] target
  height) must be taller than 0.001 m. Smoke counts in full (with a 0.1 m width) when the hull is
  below the window, and at 20 % otherwise.

### Detection rate
The base rate is `1 / sweepPeriod` per second; a powered (active) sensor uses
`sweepSpeed * sweepArc / (power * sweepPeriod)` instead. For a contact already held, with
`age` = seconds since its last report and `f = (decay - age) * trackingModifier / decay`
while `age < decay` (else `f = 1`): active sensors multiply the rate by `f`, passive ones use
`max(f, 1)` as the rate.

Then each term multiplies the rate (a term that brings it to <= 0 ends this sensor's check):

| Term | Formula (factor = Sensors.cfg value) | Condition |
|------|------------------------------------|-----------|
| fog | `1 - (dist - clearDist) * fog / (fullFogDist - clearDist)` | `dist > clearDist` |
| light | `visibility(dir) / light` | light factor > 0 |
| waves | `1 - waveHeight * waves / (smoke + hullTop)` | realistic |
| range | `1 - (dist - minRange) * range / (maxRange - minRange)` | realistic, `dist > minRange` |
| aspect | `1 - aspect * need / area`, with `area = width * visibleHeight / 2`, `need = (dist/maxRange)^2 * sensorAspectFactor` | realistic, `area < need` |
| own speed | `1 - ownSpeedKnots * speedFactor / v` (v = an own-unit value, meaning unknown) | realistic |
| enemy speed | `1 - enemySpeed * targetSpeedKnots / v'` (v' = the target sub's `GetValue318`) | realistic |
| noise | `(propNoise / (targetNoise * sensorNoiseFactor) - 1) * noise` | realistic |
| sensor height | `min(1, sensorHeight * heightFactor / waveHeight)` | realistic |
| crew | station efficiency | `uses crew efficiency` (as read: needs IniParserFix=1 for the shipped files) |

The sensor detects when `rate * dt >= random(0, 1)`. All sensors that succeed are OR-ed into
the contact's "seen by" flags; the highest successful visual/radar/sonar/hydrophone sensor gives
the eye height for the next steps.

### Occlusion and line of sight
Only for the visual/radar/sonar/hydrophone bits, with realistic sensors, and not for unit types
300-306:
* **Other units.** Each other unit between observer and target (projection on the line of sight
  between 1 m and `dist`) covers an angular interval; where it is taller (above the eye height,
  scaled to the target's distance) than the target, it hides the target's left/right edge. If it
  covers both edges, those bits are dropped (radar-warning and DF bits survive).
* **Terrain.** A ray from the eye point to 30 % of the target's height is cast against the terrain
  over `dist + 5` m; a hit cancels the detection.

### Reporting
A contact that was seen visually within the last 2 s is not overwritten by a non-visual report.
Otherwise `UpdateContact` gets the time, the target's position, heading, speed and the flags; a
group leader also updates its group's contact (with the group size).

## Omniscient fallback (`UpdateOmniscient`, not used)
Reports every unit within 15000 m as a hydrophone contact, plus visual while the own keel is
shallower than 14 m. Reachable only for a unit without sensors, which the shipped initialisation
never flags.

## Open points

* The light levels at scene-root offsets +7a8/+7ac and the visibility value at +7c0 are named
  after their use here; their source is in the scene/environment code (see [scene.md](scene.md)).
* `GetValue318` (Mission Logging.cpp) and the angle from `GetObjectHeading` are used as divisor and
  elevation reference respectively; what they represent is not established.
* Class 0x3b180ecd (this controller) is also looked up as the unit's "weapons" sub-object by
  Mission code (MisFight.h, CrewAI.cpp); whether those views describe the same object is open.
