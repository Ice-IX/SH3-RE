# U-boat page: boat, conning tower, guns, torpedoes, equipment (sh3.exe)

How the player spends renown on the boat between patrols, and the configuration tables behind it.

Source: `src/silenthunter_root/silenthunter3/src/SH3/Pages/PageUboat.cpp`
(class `CPageUboat`, menu page id `0x07000000`), with `PageTorpedo.cpp` (the torpedo room page,
embedded in tab 3), `PageUboatUpgr.cpp` (page `0x2f000000`, a page with only a back button) and
the career data tables declared in `SH3/GameShared.h` (loaded by `game/gameinfo.cpp`, not part
of this directory; see [career.md](career.md)). The career flow around it is in
[career-campaign.md](career-campaign.md). All class and member names are reconstructions; facts below come from the
code. Uncertain points are marked *(uncertain)*.

## What the page does

Between patrols the player spends **renown** (`g_PlayerRenown`, a float) on the boat. The page
has six tabs (`CPageUboat::m_638` = the open tab):

| Tab | Content | Purchase function |
|-----|---------|-------------------|
| 0 | boat class and version (II, VII, IX, XXI) | `SwitchCampaign` |
| 1 | conning tower type (decides the gun mounts) | `BuyBoat` |
| 2 | guns on the mounts M01, A01, A02, S01, S02, S03 | `InstallGun` |
| 3 | torpedo loadout (the torpedo room page embedded) | `LoadTorpedo` |
| 4 | equipment, eight groups (one button each) | `BuyEquip` |
| 5 | two further groups (presumably the hull coatings, career names ALB / TAR) and the emblem | `InstallEquip` |

Every purchase follows the same pattern: a confirmation prompt; refused with a message when the
item is already installed or `g_PlayerRenown` is below its cost; otherwise the item is
installed, the cost subtracted, the career calendar advanced (`AdvanceCareerDays`, in
`CareerUtils.cpp`) and the career's "equipment changed" flag (`m_1d9cf7`) set.

Messages handled by `CPageUboat::Message`: `0xaaaa0007` (a tab radio button was checked),
`0xaaaa0023` (a list line activated: runs the tab's purchase), `0xaaaa0004` (button released:
the buy button `0x0700000b`, gun-slot and equipment buttons that jump to the matching tab,
`0x0700001c` back to the career menu `0x04000000`), `0xaaaa0002` (hover), `0xaaaa000e`
(selection changed: fills the info box).

## The context: "campaign" = boat family

Everything is filtered by the current boat: `g_CampaignMode` is the boat family (0 type II,
1 type VII, 2 type IX, 3 type XXI, judging by the pictures `Typ2/Typ7/Typ9/Typ21` and the
name tests), `g_subVersion` the version inside the family, and the career date
(`g_startYear`, `g_startMonth`, `g_startDay`). Availability tests compare dates as
`(year * 100 + month) * 100 + day` (YYYYMMDD) or year / month pairs.

## Data tables

All from `data/cfg/basic.cfg` (read by gameinfo, see `game/gameinfo.cpp`), except where noted.

* **Boat families** `[SUBMARINE%d]` (`g_submarineCfg[4]`; the page's view `g_UboatTypes`):
  `NbVersion`, `Version%d`, `Name%d`, `Year%d`, `Month%d` (when each version enters service),
  `DaysSpentInBase` (days the switch to this class costs).
* **Default loadout per boat and year** `[SUBMARINE_AMMO%d]` (`SSubAmmoCfg g_subAmmoCfg[12]`,
  GameShared.h): `Type`/`Version` (which boat), tube and reload counts (`ForeTubes`,
  `AftTubes`, `ForeResIntern`, `ForeResExtern`, `ForeResExtra`, `AftResIntern`,
  `AftResExtern`), `Year%d` (row years) and per year: `Renown%d` (price of the boat), the
  torpedo type of every tube and reload position, the default tower type and guns
  (`m_guns[year][0]` = tower type, `[1..6]` = gun per mount, -100 = no such mount), and the
  default upgrades (`m_upgrades[year][0]` engine, `[1]` hull, `[2..7]` special equipment,
  `[8..9]` the two tab-5 items; -100 missing). The year row index is `year - Year0`.
* **Conning tower types** `[CONING_TYPE%d]` (career `m_boatDefs[13]`): `Idx`, `Year`, `Month`,
  the boats it fits (`SubType%d` / `SubVersion%d`), the guns of its mounts (`M01`, `A01`,
  `A02`, `S01`, `S02`, `S03`), `Renown` (price).
* **Torpedo types** `[TORPEDO_TYPE%d]` (career `m_torpInfo[10]`): `Idx`, `Year`, `Month`,
  `PrototypeYear` / `PrototypeMonth`, `Renown` (price per torpedo).
* **Gun / ammunition types** `[AMMO_TYPE%d]` (career `m_ammoTypes[11]`, seen by the page as
  `m_gunDefs` / `m_gunInfo`): `Idx` (gun id), `Year`, `Month`, the shell allowance `AP`, `HE`,
  `AA`, `SS`, and `Renown` (price of the gun).
* **Gun mount sections** `Z01`, `M01`, ... (career `m_equipCats` / `m_gunCfg`): `NbGuns`, the
  gun dummy names and ids, `DaysSpent` (refit days of a gun change on that mount;
  `InstallGun` uses the value of the slot, `BuyBoat` that of the first section).
* **Equipment** `[EQUIP%d]` (career `m_equipCfg`, one per equipment button) and the tab-5
  groups `[SPECIAL%d]` (`m_special[3]`): `Nb`, `DaysSpent`, and per item `NameIdx%d` (string
  id, also the item's type id), `Year%d`, `Month%d`, the boats (`NbSub%d`, `Sub%d%d`,
  `Vers%d%d` with -1 = any version), `Renown%d` (price), plus `SpeedBoost%d` / `Energy%d`
  values for the first two groups (gameinfo comment: 0 speed boost, 1 energy).
* **Flotilla torpedo supply** (`data/cfg/Flotilla.cfg`, career `m_flotillas[].m_subs[year]`,
  keys `T%d_%d%d%d`): a minimum and a maximum count per torpedo type and year.
* **Renown thresholds** `FirstRankRenown`, `SecondRankRenown` (emblems, see below), compared
  with `g_playerExperience`.

Layout files (pictures and positions only): `data/menu/cfg/game/conning_barracks_<tower>.cfg`
(section `[CT]` the tower picture and `PozEmblem`; sections `M01`..`S03` with `Nb`,
`GunIdx<k>`, `Pos<k>`, `Mat<k> <j>`, `Crop<k> <j>` per gun picture; `[RadarAntenna]`,
`[RadarWarningReceiver]`), `data/menu/cfg/game/damage_<family>.cfg` (`[Snorkel]`, `SUBS43`),
`data/menu/cfg/menu/equip_<family>.cfg` (`[EQUIP<i>]` button pictures `Pos/Mat/Crop`, and
`NbPct` / `Pct<j>` points of the polyline drawn for each equipment button).

## Tab 0: boat class

`FillBoatList` lists every version of every family that is in service at the career date and
operated by the player's flotilla. `SwitchCampaign` decodes the version from the class name
of the line (VIIB 0, VIIC 1, VIIC/41 2, VIIC/42 3; IIA 0, IIB 1; IXB 0, IXC 1, IXC/40 2,
IXD2 3; XXI 0). It refuses when `CheckCampaignDate` says the class is not available (the
function shows the reason), when the boat is the current one, when the renown is below the
boat's `Renown<year>`, and refuses type II once the player has a larger class
(`g_CampaignMode >= 1`). On success: the barracks rebalances its crew (`RebalanceSpecial`,
`RebalanceCareer(8)`, `ArrangeCrewForSide`), the family / version change, a random boat name
is picked (`PickBoatName`: from the unit roster, country "German", class = the career's
`m_subClassName`, names in service at the date), and tower type, crew stations and guns are
reset to the year's defaults; then the price is paid and the calendar advances by the
family's `DaysSpentInBase`.

## Tab 1: conning tower

`FillTypeList` lists the tower types available at the date that fit the boat. `BuyBoat`
costs the type's `Renown`, advances the calendar, sets the six gun mounts to the type's
default guns (mounts the tower lacks become -100, their buttons hidden) and re-lays the
boat picture.

## Tab 2: guns

`FillGunLists` sorts the guns available at the date into three classes:

* class 0, needs mount 1 (M01, deck gun): gun id 0 (offered to family 2 only) and id 1
  (family 1 only);
* class 1, needs mount 4: gun ids 2..5;
* class 2, needs mount 2: gun ids 6..10 (id 9 is offered to family 3 only, and family 3 gets
  only id 9).

`InstallGun` (not available for family 3) mounts the gun on the selected slot, or on a free
one (class 0: slot 1; class 1: the last free of 4, 5, 6; class 2: the last free of 2, 3).
Price = the gun's `Renown`. A gun put on slot 2 is also put on slot 3 if that mount exists,
and paid a second time. Each mount has a crew station (slot 1: 0x18, 2/6: 0x1a, 3/5: 0x1b,
4: 0x1c) that `UpdateGun` enables or frees in the career's compartment crew table
(`m_compCrew`); two mounts that share a station free it only when both are empty.

## Tab 3: torpedoes

`FillTorpedoStock` builds the base's stock: for each torpedo type in service, a random count
`[min, max)` from the flotilla's supply table for the year (types with 0 are left out).
`LoadTorpedo` puts the selected type into the slot selected on the torpedo page, at the type's
`Renown` per torpedo; the torpedo that was there goes back to the stock. Rearranging
by drag and drop on the torpedo page is free (it only swaps the configured types). Slot
layout and the in-game behaviour: see [stations.md](stations.md).

## Tab 4: equipment

`FillEquipLists` offers, per equipment group, the items whose date has come and whose boat
list includes this family / version. The special item with string id `0x4ee` of group 0 is
shown as its own button 7 (the snorkel picture of `UpdateEquip`). Group indices map to
`m_upgrades[i]`; GameShared.h names `[0]` engine and `[1]` hull; `UpdateEquip` shows pictures
for 4 (radar antenna), 5 (radar warning receiver) and 7 (snorkel). `BuyEquip` costs
`m_equipCfg[g].m_renown[item - first item]` and advances the calendar by the group's
`DaysSpent`. Each equipment group also enables a crew station (`ResetCrewSlots`,
`LoadEquipPictures`: groups 0..7 <-> stations 9, 0x10, 4, 0x29, 6, 0x28, 0x2a, 0x19).

## Tab 5: coatings and emblem

`FillEquipList` offers the items of the three `[SPECIAL%d]` groups. The emblems are a renown
reward: none below `FirstRankRenown`, only the flotilla emblem below `SecondRankRenown`, above
that every `data/emblems/subemblems/*.tga` plus the flotilla emblem (always the last entry,
`data/emblems/subemblems/flotillas/<name>.tga`). The emblem costs `m_emblemCost`
(`m_special[2].m_renown[0]`), the other items `m_special[g].m_renown[item]`; the calendar
advances by `m_special[g].m_daysSpent`. *(uncertain)* that the two other groups are the
Alberich / Tarnmatte coatings: the code only shows that they are stored in `m_upgrades[10]` /
`[11]`, which GameShared.h names ALB and TAR.

## Defaults at career start

`InitBoat` (also called by the career pages) resets, before the first patrol
(`m_curPatrol <= 0`), the tower type (`UpdateBoatType`), crew stations and engine / hull /
special equipment (`ResetCrewSlots`), the two tab-5 items (`ResetEquipDefaults`) and the guns
(`ResetGuns`) to the row of the start year in `g_subAmmoCfg`.

## Odd constructs kept from the original

* `m_bac[7]` is indexed 0..7 (`m_bac[7]` overlaps `m_be4[0]`).
* `InstallEquip` writes the emblem path before checking the renown, so a refused emblem
  purchase still changes the emblem shown.
* The page's view of the torpedo page calls its three slot groups tubes / slots / reserve;
  they are really the external containers, the fore room + fore tubes, and the aft tubes +
  aft room.
