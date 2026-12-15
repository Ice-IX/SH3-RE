# Keyframe animation clips (anim.act)

`anim.act` is a Kernel plugin. It plays named animation clips on a model's sub-objects and
lets game values drive a clip's position, for example a gauge needle or a lever that follows a
number. It has four runtime classes:

| class | id | role |
|---|---|---|
| AnimationObject | 2000 | the clip data: controller templates plus records naming their targets |
| AnimationControl | 2001 | plays clips on its target's hierarchy |
| ExtAnimCtl | 0xEF37EFE4 | maps a value onto the time of one clip |
| MngExtAnim | 0xA42D1514 | drives several ExtAnimCtl with one value |

Source: `src/silenthunter_root/silenthunter3/src/anim/anim.h`, `Anim.cpp`, `ExtAnim.h`,
`ExtAnim.cpp`. Notes: `re/archive/docs/anim.md`.

## Clip data (AnimationObject)

The saved block is 4 bytes followed by the clip name (NUL-terminated), then records of the
form `{ID (8 bytes), name\0}`:

* **`name` is an object name.** The record's ID names a key controller among the
  AnimationObject's own controllers (the template). The template is cloned onto the first
  sub-object of the animated model whose name contains `<name>` (substring search,
  depth-first). The template's byte +0x59 says what it drives:
  * 4: the object's local transform;
  * 5: the geometry's vertices;
  * 6: the geometry's texture coordinates;
  * 7: the object's visibility.
* **`name` has the form `!name!`.** The record drives a parameter animation of that name,
  created on first use.

## Playing (AnimationControl)

`Play(name, flags, speed)` (vtable slot 14, or `Message(1, name, {int flags, float speed})`):

1. On first use the clip is built by cloning the templates as above.
2. Every controller of the clip gets the speed.
3. Controllers that overlap one already running on the same target are handled according to
   the flags:
   * **flags & 2:** the overlapping running controller is stopped;
   * **otherwise:** the new controller is queued behind it (the `self` link: the controller to
     continue with when one ends).

Two controllers overlap when they drive the same target. For masked float-array controllers
(class 0x18) they must also share a channel bit within both channel counts.

The remaining flags:

* **flags & 1:** loop (the controller continues with itself);
* **flags & 4:** keep an existing link; without 1 or 4 the link is cleared.

`Play(NULL, flags)` stops all running clips (flags & 2) or clears their links.

Other calls:

| call | effect |
|---|---|
| SetSpeed | playback speed of a clip |
| IsPlaying | whether any clip is playing |
| Seek(anim, t) | reset, then run to time t |
| Step(anim, dt) | advance by dt |
| Rewind | reset |
| GetLength | time of the main controller's last key |
| FindAnim | look up a built clip |

`Message(3)` deletes all built clips.

## Value-driven clips

**ExtAnimCtl** has the properties MinValue, MaxValue and AnimName. On its first step:

* It takes the AnimationControl of its target's first child, creating one through the runtime
  class "AnimationControl" if missing.
* It builds AnimName there and stops it.
* If MinValue equals MaxValue, MaxValue becomes MinValue + 10.

After that the value, clamped to MinValue..MaxValue, maps linearly onto `0..length`:
`t = (v - min) / (max - min) * length`. The clip is stepped by the difference from the last
`t`.

The value comes from `IExtAnim::SetValue` (the interface from `Message(0x8EDF18B4)`) or from a
float that `SetInput` points at, polled every step. If the target's first child changes, the
binding is redone.

**MngExtAnim** has the properties MinValue, MaxValue, AnimGroup and AnimList.

* On its first step it sweeps the hierarchy below its target (`utl::FullHSweep`) and collects
  every ExtAnimCtl whose AnimName is in AnimList.
* Its value, clamped to its own range, is mapped linearly into each collected controller's
  range and passed on.
* `SetValue(v, index)` with an index sets only that one (in collection order).
* It offers its interface only after the sweep.

## Open points

* The key-controller field +0x38, cleared for the duration of Seek, Step and Rewind.
* `Play` computes a clip length on the first call but does not use it.
* The use of `!name!` parameter animations by game code.
