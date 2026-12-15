# State machines (StateMachine.dll, StateMachineCtl.act)

Silent Hunter III drives scripted behaviour with a small, generic state-machine engine. The
engine lives in **StateMachine.dll**. It has no game knowledge of its own. The behaviour comes
from the clients that use it:

* **sh3.exe** registers its own actions. One example is the sound state machine actions in
  `Menu/SoundSM.cpp`; see `docs/mechanics/menu.md`.
* **StateMachineCtl.act** is a plugin that attaches state machines to animated characters
  (crew figures). It supplies the animation, speech, eye and variable actions.

Source:
* `src/silenthunter_root/silenthunter3/src/StateMachine/`: `StateMachine.cpp` and the public
  header `StateMachine.h`, which sh3.exe also includes.
* `src/silenthunter_root/silenthunter3/src/StateMachineCtl/`.

Build and matching notes are in `re/archive/docs/statemachine.md` and `re/archive/docs/statemachinectl.md`.

## The model (StateMachine.dll, namespace `SME`)

| Class | Role |
|---|---|
| `CStateMachineClass` (public: `IStateMachineClass`) | A graph: a vector of states, the initial state, and a shared *handle* cell that points back at the class. |
| `CState` | An ordered list of transitions, plus one user-data pointer. |
| `CTransition` | Holds three things: a **condition** call, a list of **action** calls, and a target state (which may be none). Each call is an action name plus an argument string. |
| `CStateMachine` (public: `IStateMachine`) | A running instance. It holds the current state, the candidate next state, a running flag and a user pointer. StateMachineCtl sets the user pointer to the controlled object. |
| `CAction` | The base class of every scripted action. `Execute(owner, args)` returns a bool, and `owner` is the running instance. |
| `CArgsParser` | Splits an argument string into words at spaces and commas (at most 40 words, 255 characters in all). It gives each word as a string, an int (`atoi`) or a float (`atof`), numbered from 1. |

### Actions and their registry

* An action is registered with `CAction::RegisterAction(name, object, type)`.
  * Type 0 is a **condition**, tested by transitions.
  * Type 1 is an **execution action**, run when a transition fires.
  * The two types have separate name spaces.
  * A name that is already taken is refused, and the offered object is deleted.
* Calls inside a graph refer to actions by name.
  * The name is resolved to a registry index when the graph is built, or lazily the first time
    the call runs if the action did not exist yet.
  * Unknown names set bit 0 of `GetInfoFlags()`. `UpdateInfoFlags()` recomputes that bit.
* Registration scopes group actions so that they can be removed together.
  * A `CActionRegister` object is one scope; its destructor deletes the scope's actions.
  * `RegisterManual()` returns a scope number, and `UnRegisterActions(n)` removes that scope's
    actions.
  * When the DLL unloads, every action is deleted.

### Building a graph

The calls are `AddStates(n)`, `AddTransition(state, target, cond, args, prio, mode)`,
`AddAction(state, transition, action, args)` and `SetInitialState(i)`. `Load(data, size)` is
an alternative that reads a compiled binary description.

**Transition order.** Each state keeps its transitions sorted by a key. AddTransition's `mode`
argument supplies that key:
* With `prio == 0`, a new transition goes in front of the first one with a larger key.
* With `prio == 1`, it goes in front of the first one with an equal or larger key.
* Key 1000 with prio 0 just appends.

**The binary format.** A sequence of 4-byte tags, each followed by its fields. Ints are 4
bytes, and strings are NUL-terminated with at most 260 bytes.

| Tag | Fields |
|---|---|
| `0x73a2500a` | number of states to add |
| `0x6cf46e74` | state index, state name |
| `0x596344fb` | transition: state, target, key, condition name, condition arguments |
| `0x7e03767b` | action: state, transition index, action name, arguments |
| `0x24ce7f70` | initial state index |
| `0x423b410f` | graph (class) name |

The states must come before the chunks that use their indices.

### Running

`IStateMachine::Update()` runs only while the instance is started and has a current state. It
calls `Process`, which does the following:

1. If the class was replaced under the instance (the class ID changed), the instance is reset
   to the initial state.
2. The current state's transitions are tried in their sorted order. Before each condition runs,
   the instance's *next state* is set to that transition's target, so a condition can look at
   where the transition would lead.
3. The first condition that returns true fires:
   * its actions run in order;
   * the target becomes the current state. A transition with no target leaves the machine
     without a state, and it then stays idle.
4. **At most one transition fires per Update.** Update returns whether one fired.

**Hot reload.**
1. `DetachInstances()` hands the class's handle cell to a token, and running instances stop
   updating.
2. `AttachInstances(token)` on a newly loaded class adopts the cell, so the old instances run
   the new graph from its initial state.

## StateMachineCtl.act: state machines on characters

These are the controllers and objects. Property names are in quotes.

* **StateMachineCtl** (controller, "State machine manager for characters").
  * Properties: "GraphName" (up to 63 characters), "ShowDebug" (a key code) and "DebugDefault"
    (a bool).
  * On its first update it finds or creates the object's **StateMachineWrapper**, passes these
    settings to it and moves itself under the wrapper. It also creates the object's
    **SMActionInst** sub-object.
  * After that it watches the object's first child, which is the body model:
    * without one, the machine is paused;
    * when the child changes, the action state and the machine are reset.
* **StateMachineWrapper** (render controller). It has the same three properties.
  * It looks for the loaded graph whose name equals GraphName. Graphs are
    "StateMachineClass" runtime instances, which the engine creates when it loads a graph file.
  * It retries every frame, at most 4 times, and gives up for good after that.
  * Once it finds the graph, it creates an instance whose user data is the controlled object,
    and updates it once per frame.
  * The ShowDebug key toggles a debug display.
  * An object without geometry gets an empty one.
* **SMActionInst** (sub-object). It holds the character's animation and speech state:
  * the AnimationControl of the body, which it creates if it is missing;
  * the LipsSync and facial controllers;
  * up to two eyeball controllers;
  * a queue of pending animations.
* **FakeActionCtl** (controller). It registers keyboard conditions, which are useful for
  testing graphs.
  * Each entry of its "Inputs" list has these fields:
    * "Key", a key code;
    * "EventType": KeyStill (true while the key is held), KeyDown (true once, on press) or
      KeyUp (true once, on release);
    * "InputName", the condition name;
    * "ParamName", an optional argument filter.
  * Entries with the same InputName form one condition. The first entry whose key event holds
    decides the result.
* **Console command `reload <file.grf> <graph> ...`.** It detaches the running instances of
  the named graphs and asks the game to load the file again. It then attaches the instances to
  the new graphs of the same names.

### Actions provided by StateMachineCtl.act

The conditions are type 0 and the actions type 1. The `AnimActions.cpp` header comment has
the full list.

* **Conditions:**
  * `true`, `false`;
  * `random [p]`: true with probability p, default 0.5;
  * `WaitForAnim`: an animation is playing; when none is, it starts the next queued one;
  * `IsTalking`, `IsNotTalking`;
  * `IsGlobalVarEqual name,value`, `IsGlobalVarBetween name,lo,hi`;
  * `IsLocalVarEqual`, `IsLocalVarBetween` (the same arguments as the global versions).
* **Actions:**
  * `PlayAnim <anim>`: play the animation, or queue it if one is already playing;
  * `PlayAnimIntr <anim>`: interrupt the current animation if it is interruptible;
  * `StopAnim`;
  * `PlayPhrase <phrase>`;
  * `LipsChangeSet <set>`, `FacialChangeSet <set>`;
  * `EyeballSetTarget CrtCamera|Cursor|Neutral|<object name>`;
  * `ChangeAnimSpeed <speed>[,<anim>]`;
  * `WaitUntilElapsed <seconds>`: wall-clock time, not game time. It is registered as an
    action, so its result has no effect there.
  * `SetGlobalVar name,value`, `RemoveGlobalVar name`;
  * `SetLocalVar name,value`, `RemoveLocalVar name`.

Variables are floats:
* the global ones are kept in Utils.dll's default variable set;
* the local ones are kept in the variable set of the character object.

**Waiting for animations.** The first time `PlayAnim` runs in a given state, it adds a
self-transition to that state. The transition has the condition `WaitForAnim`, prio 1 and key
10. The machine therefore stays in the state while the animation and its queue play. This
changes the loaded graph itself, so it affects every instance of that graph.

**Paused time.** While two of the engine's time-compression values compare as "stopped", the
animation and speech actions do nothing and report success. The exact meaning of indices 18
and 13 is not known.

## Open points

* The original names of the graph files and of the tool that compiles them are not known from
  the code. The usage text of `reload` mentions `.grf` files.
* Method names in `IStateMachine` and `IStateMachineClass` are reconstructed (the vtable slots
  are known).
