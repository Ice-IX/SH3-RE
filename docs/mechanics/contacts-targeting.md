# Contacts, target selection and the TDC (sh3.exe)

What the player's side "knows" about other units, and how the player's boat aims torpedoes and
guns at them. All of this is in sh3.exe.

Source: `src/silenthunter_root/silenthunter3/src/Mission/`: `MisContacts.cpp/.h` (contact list),
`ContactSettings.cpp` (Contacts.cfg), `MisTargeting.cpp` (`CSubTargeting`, the player's targeting
object `g_pSubWeapon`), `MisSelection.cpp/.h` (selected contact and aim point), `MisTDC.cpp` with
the class in `MisEvTrigObj.h` (torpedo data computer), `MisUnits.cpp` (`CGunTargeting`).

How a sensor detects something is in [sensors.md](sensors.md); the station pages that display
all this are in [stations.md](stations.md); the torpedo's own run in [weapons.md](weapons.md).
Unit types are numbered as in [README.md](README.md#conventions-used-throughout) (0-13 warships,
100-104 merchants, 200-203 submarines, 300-306 aircraft). Facts are read from the reconstructed
code; *(uncertain)* marks inferences.

## The contact list

Every report goes through `CContactsManager::UpdateContact(unit, time, position, heading vector,
speed, range, sensor flags, type, side, group size)` and creates or refreshes an `sUnitContact` in
the global list; the own boat is a separate contact refreshed every frame. A contact keeps its last
three samples (time in seconds since the mission start, position, heading vector, heading and speed (ContactSample::m_fHeading / m_fSpeed; named speed and range until cleanup C5: MIS-74);
-1000 means "not measured") and the sensor flags of the last two reports.

Sensor flags, with the letters of the game's own table: 0x01 V, 0x02 R, 0x04 S, 0x08 H, 0x10 W,
0x20 D, 0x40 M. The first six are the sensor types of the detection code (`ESensorType`, see
[sensors.md](sensors.md#units-and-conventions)): visual, radar, active sonar, hydrophone, radar
warning, radio direction finding. 0x40 is the radio message report *(by its use here)*.

* **Lifetime** (seconds of mission time, from Contacts.cfg): V or R report = precise-sensor decay
  (default 60 s); flags 0x04-0x20 = imprecise-sensor decay (600 s); radio message = important radio
  decay (172800 s) for types 0-13, opportunity radio decay (32400 s) otherwise. Expired contacts are
  deleted every 7.13 s.
* A V report is ignored while a report with any of 0x0f is younger than 90 s.
* Imprecise-only reports carry a random noise factor in [-0.1, 0.1] (halved for flag 0x04).
* Type and side are only taken from V or M reports; otherwise the contact gets the generic type
  0 (warship) for warships and submarines (types 0-13 and 200-203) or 100 (merchant) for the
  rest.
* Kind (what the reported object is): 0 a group, 1 a unit in a group, 2 a loose unit, 3 a report of a
  random group. Only kinds 1 and 2 (single units) are targets. (The source names these values
  CONTACT_OWN / SENSOR / REPORTED / FRIENDLY, which is misleading: BUG_AUDIT MIS-74.)
* A new visual contact within 100 km of the own boat drops time compression; a new sensor or
  reported contact does too (separate events for types 300-306).
* Group size class (single/small/medium/large) from Contacts.cfg's minimum sizes; range and speed
  classes for the display from `[ContactRange]` and `[ContactSpeeds]`.
* `m_pClosest[category]`: the nearest newly seen enemy contact of a unit category, set when the
  category had no visual contact before *(uncertain: used for the crew's "new contact" calls)*.
* In a network game contacts are MessageNet objects (type 0xc317); the manager's save hook posts all
  of them and receivers link them into their list.

### Contacts.cfg (Data/Cfg/Contacts.cfg)

| Section / key | Default | Use |
|---------------|---------|-----|
| ContactSettings / Display Range To Opportunity Radio Contacts | 100 | km; radio contact reports of units outside types 0-13 |
| ContactSettings / Display Range To Important Radio Contacts | 1000 | km; reports of types 0-13 |
| ContactSettings / Decay Time For Important / Opportunity Radio Contacts | 172800 / 32400 | s |
| ContactSettings / Decay Time For Imprecise / Precise Sensor Contacts | 600 / 60 | s |
| ContactSettings / Single, Small, Medium, Large Contact Min Size | 0, 3, 7, 13 | units in a group |
| ContactRange / Short, Medium, Long | 1000, 3000, 20000 | m |
| ContactSpeeds / Merchant, Warship, Air, Convoy | "0.1,8,12,35" | four thresholds each |

## Selection and aim point

`Selection_Set(contact, kind)` keeps four slots: 1 the TDC's source contact, 2 the aimed (locked)
contact, 3 the deck gun target, 4 the AA gun target. The target's 3D model has "selection points"
(aim points with part ids); `CMisSelection::Update` picks, among the points of the selected part,
the one nearest to the viewer and keeps it in the target's model space so it moves with the
target. An aimed contact is dropped when it is no longer visual or its last sample is older than
3 s.

## Player targeting (CSubTargeting, every frame)

Refreshes the own-boat contact; every 0.23 s the selection; every 0.78 s a terrain check ahead of
the boat (terrain above the boat's depth - 5 m within 200 m along its course drops time
compression); feeds the TDC; updates the deck gun and weapon-station helpers.

* Auto-lock of the TDC only without the realism option "manual targeting" (GameplaySettings +0x1c),
  without manual mode, and with the target inside the firing envelope.
* Gun target orders refuse a contact beyond CrewAI.cfg's selection range (cannon 8000 m, AA 2500 m)
  or outside the gun's arc. Contacts of types 300-306 go to the AA guns, all others to the deck gun.

## The TDC (CTDC)

Two sets of values: the **observation** (bearing, range, angle on the bow, speed from the
periscope/UZO and the selected aim point; -1e10 = not observed) and the **solution inputs**
(bearing, range, AoB, speed). Angles in degrees, range in metres, speeds in knots (converted with
0.515 m/s per knot).

* `ApplyObservation`: copies the observed values into the inputs; with the realism option only the
  bearing, and the AoB follows bearing changes (the target is assumed to hold its course).
* `Solve` computes gyro angles for bow and stern tubes from the inputs and the selected torpedo's
  speed setting (`ComputeFiringSolution`); the selected tube's gyro is the firing angle. With the
  lock on, the setters need a force flag.
* Firing envelope (auto-lock): observed range 300-1000 m, gyro within +-15 degrees (+-25 for the
  wide check), observed AoB 45-100 degrees.
* Tubes: a bit mask of selected tubes; stern tubes have a negative mount angle; tube keys map
  beyond-last keys to the last tube; manual mode allows several bow tubes and up to eight stored
  salvo masks. Start state: tube 1, range 500 m, locked, automatic.

## Deck gun helper (CGunTargeting)

Finds the deck gun (station flag 8) and AA gun (flag 4) among the ten weapon stations, follows the
gun sight's locked target, reports what the sight sees as contacts (sensor flag 8), and keeps a
class guess (unknown / merchant 100-104 / warship 0-13) that the player can cycle. Active: the gun
runs at a third of its rate value in mode 0.
