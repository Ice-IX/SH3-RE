# Faces: lip sync, expressions and eyes (LipsSync.act)

The crew faces of Silent Hunter III are animated by three action controllers of the plugin
`LipsSync.act`: **EyeBall** (eye direction), **FacialExpression** (mood + blinking) and
**LipsSync** (mouth shapes while a phrase is spoken), plus a singleton **LipsSyncMng** that holds
the mouth-key data of all phrases. The image has no source file names; all names are
reconstructions.

Source: `src/silenthunter_root/silenthunter3/src/LipsSync/` - `EyeBall.h/.cpp`,
`FacialExpression.h/.cpp`, `LipsSyncCtl.h`, `LipsSyncMng.h`, `LipsSync.cpp`, `Morph.cpp`,
`LipsSync.h` (shared). Notes: `re/archive/docs/lipssync.md`.

The controllers are driven by the crew state machines (StateMachineCtl.act actions such as
EyeballSetTarget, FacialChangeSet, StopFacial, PlayPhrase, IsTalking, LipsChangeSet, StopLips).
Each controller hands out a small interface when sent its interface message:

| controller | class id | interface message | interface |
|---|---|---|---|
| EyeBall | 0x39A27CA1 | 0xC7E9CE64 | `IEyeball::SetTarget(object, mode)` |
| FacialExpression | 0x3F9F5A74 | 0xD4872CF4 | `IFacial`: Disable, ChangeSet(name), SetInterpTime, SetLowTime, SetHighTime, SetSpeedDown, SetSpeedUp, SetStayDown |
| LipsSync | 0x7BE57436 | 0x41456409 | `ILipsSync`: StopTalking, Say(phrase), IsTalking, ChangeSet(name) |
| LipsSyncMng | 0x365A358C (ID 0x187B5BAA/0x17A064B3) | 0xE0B3DA34 = clear all phrases | - |

## Morph sets

Facial animation uses the engine's morph controller (engine class 24): a key controller whose
key values are morph-target indices and which blends the face geometry between target vertex
sets. A *morph set* is found by name with `FindMorphCtl(name, obj)`: it scans the scene's named
data blocks (engine class 2000) called `name`; a block holds the ID of a morph controller and the
name of a target set, which must equal the `<...>` part of the face object's name (an object
named `Something<X>` uses the sets tagged `X`). This is how one head model can carry several
variants.

Each FacialExpression/LipsSync controller clones the morph controller of every set it lists
(`CMorph`). The first clone is attached to the face geometry and played; the other clones only
lend their target vertex sets: switching a mood (`ChangeSet`) attaches the targets of another set
to the played clone. Sets with fewer than 2 targets, or a different target count than the first,
are dropped. When a set has a neutral target, it is the last one.

## EyeBall

Properties: `UpLimit` (default 7), `DownLimit` (18), `RightLeftLimit` (20), all in degrees, and
`TargetToTarget` (seconds to turn to a new target, default 0 = instant).

* On its first frame the eye records its rest transform and looks at the active camera.
* `SetTarget(obj, mode)`: new target; `mode & 1` with a camera target makes the eye follow the
  mouse: the point looked at is the 3D point under the mouse cursor at 0.4 x the camera distance.
* Each frame the target is expressed in the eye's rest frame; during a move the direction is
  blended linearly from the previous one by the elapsed fraction of `TargetToTarget`. The direction
  becomes yaw and pitch (degrees), clamped to +-RightLeftLimit, +UpLimit and -DownLimit, and is
  applied as a rotation on top of the rest transform.

## FacialExpression

Properties (seconds): `InterpTime` (0.6, time to blend into an expression), `LowTime` (1) and
`HighTime` (8) (blink interval range), `SpeedDown` (0.08, eyelid closing), `StayDown` (0.04, closed),
`SpeedUp` (0.15, opening), and `ExpressionNames` (default four sets, one per mood: normal, happy,
angry, scared).

`ChangeSet(name)` selects the expression and (re)starts a 7-key blink cycle on the played clone:

| key | target | time |
|---|---|---|
| 0 | neutral | 0 |
| 1, 2 | 0 (eyes open) | InterpTime, then held for t/2 |
| 3, 4 | 1 (eyes closed) | + SpeedDown, then held StayDown |
| 5 | 0 | + SpeedUp |
| 6 | 0 | + t/2 |

with `t = random(LowTime..HighTime) - SpeedDown - StayDown - SpeedUp` (0.1 if negative, at least
`2 * InterpTime`). After each cycle Action starts a new one with a new random interval, keeping the
current expression. `Disable` makes the next frame re-initialise and restart the cycle.

## LipsSync and LipsSyncMng

Phrase data: LipsSyncMng (one instance, created on demand and found again by its ID) loads one
phrase per data chunk: the phrase name, a NUL, then 8-byte keys `{float time in seconds, u16
target + 1 (0 = neutral), 2 unused bytes}`. A name loaded twice keeps the first. Message 0xE0B3DA34
forgets all phrases. (Which game files carry these chunks is not visible in this DLL.)

LipsSync properties: `MorphSetNames` (default four mouth sets, one per mood) and `Phrases` (a list of
{key code, phrase name}; loaded and copied, but not used by this DLL's code).

* `Say(phrase)` queues `"<voice variant>\<phrase>"` (at most 50 queued phrases). The voice variant
  comes from the unit (the face object's grandparent): its voice controller (id1 0x78D85A4C) answers
  `Message(0xE79A8174)`; values outside 0..100 become 1. The special phrase `sil` (silence) is
  queued without a prefix.
* Each frame, when the played clone has stopped, the next queued phrase is played: its mouth keys
  are copied into the clone (target numbers outside the set fall back to target 0; the first key
  starts from the neutral target when the set has one) and the clone restarts. Unless the phrase is
  `sil`, the same name is passed to the object's "Speech" controller (id1 0x2FF57816; created by
  runtime class name when missing), which plays the audio. So audio and mouth keys are looked up by
  the same name.
* When a phrase has run to its end, the clone is evaluated at its last key time once more so the
  mouth rests on the last shape.
* `IsTalking` = the played clone is running. `StopTalking` clears the queue and forces the
  controller to re-initialise. `ChangeSet(name)` switches the mouth targets to another set and
  queues `sil`.

## Open points

* The flag the LipsSync end-of-phrase logic reads at morph controller +0x38 is not identified.
* Exact meaning of the morph controller's neutral-target flag (+0x58) is inferred from its use.
