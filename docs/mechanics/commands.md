# Commands and key bindings (sh3commands library, sh3.exe)

Every player action in the game goes through one command system: keys, menu buttons,
voice phrases and the crew AI all use it. The system lives in the `sh3commands` static
library, which is linked into **sh3.exe** at 0x50ed50-0x517590.

Source: `src/silenthunter_root/silenthunter3/src/sh3commands/`

| File | Contents |
|---|---|
| `Commands.h` | the command enumeration `ECommand` (`CMD_...`, 299 entries) |
| `CommandList.h` | the same list as text, from which the command names are derived |
| `SH3Commands.h/.cpp` | the dispatcher, the input contexts and the configuration loading |
| `InOutCmd/*.cpp` | the command handlers, one module per family |

## The dispatcher (`SH3Commands`)

**Posting.** Commands are posted with `SH3Commands::PostCommand(cmd, p1, p2, p3)` (also
`SendCommand`). The id is the `ECommand` value, optionally with flag bits:
* `CMDF_CREW` (0x20000): a crew order;
* `CMDF_VOICE` (0x40000): given by voice;
* `CMDF_REPEAT` (0x10000): repeated while the key is held.

The three parameters are ints. For the "set value" commands they carry the bits of a float.

**Acceptance.** A command is accepted only if it is valid in the **current input context**,
the context on top of a stack of at most 8.
* The game enters a context by name (`EnterContext`) and leaves it with `PopContext`.
* When the stack is full, the oldest entries are dropped and the game's message log reports
  it.

**Execution.**
* At most 32 commands are queued per frame.
* On the next `SH3Commands::Action` the queue is swapped, and every command is offered to
  every registered handler (`InOutCmd::Execute`).
* Each frame, before that, every handler gets `Action` and `Update`.

**Handlers.**
* Handlers are runtime classes derived from `InOutCmd` (`DECLARE_INOUTCMD_CLASS`).
* The dispatcher's constructor creates one instance of each, and each instance registers on
  its first `Action`.

**Command names.**
* A name is the identifier without `CMD_`, with `_` and blanks treated alike and compared
  case-insensitively (`GetCommandID`).
* "Crew" stands for the crew-order flag.
* There are six crew groups for orders: AnyManeuver, AnyNavigation, AnyWeapons, AnyWatch,
  AnyRadio and AnySonar.
* Each crew member owns a range of command ids, from `CMD_Maneuver_officer` to
  `CMD_Sonar_operator_end`.

## Configuration: `data/cfg/Commands_<language>.cfg`

The file is read at start-up and again on every language change (`SetLanguage`).

| Section / key | Meaning |
|---|---|
| `[Contexts] ContextsNb`, `Context0..` | the names of the input contexts |
| `[Commands] CommandsNb` | the number of `[CmdN]` sections |
| `[Commands] MaxKeyCommandsNb` | the size of the key binding table (a warning tells you to increase it when it overflows) |
| `[CmdN] Name` | the command name |
| `[CmdN] Ctxt` | comma-separated, 1-based context numbers in which the command is valid. A command without a context is reported in the game's message log when it is posted. |
| `[CmdN] Key0, Key1, ...` | key bindings, `"0xKK,flags,label"` (see below) |
| `[CmdN] Str` | the confirmation text of a crew order (OrdersQueue) |

**Key bindings** (`KeyCmd`):
* `KK` is the engine's input key code, the DirectInput scan code.
* The flags are letters:
  * `C`: a crew order;
  * `R`: repeat while held (the key's analog value is passed as p1);
  * `c`: Ctrl;
  * `s`: Shift;
  * `m`: only while the mouse cursor is shown;
  * `n`: only while it is hidden.
* The rest of the line is the label shown in the game's key list.
* A binding with `m` or `n` must match the modifier state exactly. The others ignore the
  mouse state.

## Handler families (`InOutCmd/`)

| Module | Handles |
|---|---|
| `KeyCmd` | Polls the keyboard and posts the bound commands. |
| `VoiceCmd` | Speech recognition through `VoiceCommand.dll`, push-to-talk on numpad 0, enabled by `[SETTINGS] VoiceCommand` in the game's main configuration. A fixed table maps phrases ("Periscope view", "Attack map", ...) to commands. |
| `MenuCmd` | Opens the interface pages (maps, crew management, log, orders, radio messages, recognition manual) and the station views. It also drives the event camera, time compression and pause. It forwards camera turn and zoom commands to the open page. |
| `CameraCmd` | The camera views and camera movement: turn, move and strafe (normal, fast and slow), zoom, lock target, the next or previous unit (external camera), and the museum and remote cameras. It talks to CameraManager.act through its messages; see `camera/CameraManager.cpp` and `docs/mechanics/camera.md`. |
| `SubCmd` | The boat: engine telegraph and speed, rudder and course, depth (dive, periscope or snorkel depth, crash dive, surface), torpedo tubes and launch, TDC inputs, torpedo settings, guns, periscopes, snorkel, radar, sonar, decoys, silent running, and the navigator's reports. It is also a MessageNet object (multiplayer). |
| `SoundCmd` | Hydrophone and sonar (activate, rotate, volume, ping), the sounding, the dive alarm and the gramophone. |
| `MisCmd` | Contact reports (nearest visual, sound, warship or radio contact) and the contact and patrol reports to headquarters. It also makes automatic announcements: weather changes (four weather dial values, at fixed levels) and speed changes in steps of 10 knots. These are silent for the first 300 frames after a reset. |
| `AI_SM_Actions` | The crew orders queue. Commands posted with `CMDF_CREW` are queued for the crew member's state machine (StateMachine.dll, see `statemachine.md`) instead of being executed directly. The actions `Order`, `OrderPositiveVal`, `OrderNegativeVal`, `Camera`, `EndOrder` and `OrderMngInit` let the crew AI graphs read and complete the orders. `EndOrder` posts the command again in the "Game" context and shows its `Str` confirmation. If the crew member cannot take orders, the command is executed at once without the crew flag. |

Some behaviours of the boat commands, from `SubCmd.cpp`:
* **Depth under keel** is the sea floor depth minus the keel depth, with a random error of up
  to +-5%.
* **Range to target** is exact without the realistic-recognition option. With it, the first
  estimate is off by up to 10% (1% for the "precise" orders), and every repeat moves the
  estimate 10% (50%) towards the true range.
* **Time and range to the end of the plotted course** are derived from the remaining
  waypoint legs and the current speed in knots.
* **"Engage target"** sends aircraft (unit types 300-306) to the flak crew and everything
  else to the deck gun crew.

## Open points

* The meaning of each input context number depends on the shipped `Commands_*.cfg`. The code
  only uses names (for example "Game").
* The `KEYMOD_*` values are in `InOutCmd/KeyCmd_decls.h`. Their names are reconstructions.
