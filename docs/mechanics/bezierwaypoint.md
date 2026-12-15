# Bezier waypoint paths (BezierWaypoint.act)

`BezierWaypoint.act` is a Kernel plugin. It turns a chain of waypoint objects into a smooth
path made of cubic curves. Each waypoint object carries a **BezierWP** controller that links to
the next waypoint. Path-following code queries the controllers through the
`IBezierWaypoint` interface and samples the curves (`sBezier`).

Which game code walks these paths is not established from this module alone.
`IBezierWaypoint` is our own name for the interface.

Source: `src/silenthunter_root/silenthunter3/src/BezierWaypoint/BezierWaypoint.h` and
`BezierWaypoint.cpp`. Notes: `re/archive/docs/bezierwaypoint.md`.

## Classes

| class | role |
|---|---|
| `sBezier` (exported) | one curve segment: per axis `p(t) = w + x t + y t^2 + z t^3`, coefficients from Kernel's `GetBezierCoefs(p0, p1, t0, t1)` |
| `BezierWP` | the controller (`sController`, 0x80 bytes, class ID 0xFA477EF7) on a waypoint object |
| `IBezierWaypoint` | interface at +0x40, returned by `Message(0xDBCD5934)` |
| `CBezierWPProps` | runtime class "BezierWP" (category 1000); describes the properties for the editor and for loading |

## Properties (saved data)

| name | type | meaning |
|---|---|---|
| Link | object ID (8 bytes) | the next waypoint; (0,0) = end of the chain |
| Tangent | float x, y, z | tangent at this waypoint, in the parent object's frame; (0,0,0) = automatic |
| Speed | float | default 10; the unit is not established here (only exposed through `GetSpeed`) |
| WaitTime | float | wait time at the waypoint; seconds is likely but not established |
| Flags | int | bit 0 `LinInterpSpeed` (default set) |
| Events | list of {SetName: string, Coef: float 0..1} | "Generate events": morph set names with a curve coefficient |

`Load` also accepts an older fixed record: link ID (2 x uint32), tangent (3 floats), speed
(float). It is recognised because the class name "BezierWP" is missing at offset 8.

## How a segment is built (`UpdateBezier`)

* The curve is computed at most once per frame. `Action` clears the flag every frame. On its
  first frame `Action` also deletes the waypoint's own geometry, so waypoints are not
  rendered.
* The next waypoint is resolved from the link ID on first use. The search looks under the
  controller's root object first (depth-first, a zero ID half matches anything), then among all
  objects (`sObject::globallist`). The match is the object's BezierWP controller.
* Start point: this waypoint's world position. End point: the next waypoint's world position.
* Start tangent: `Tangent`, rotated from the parent's frame into world space.
* End tangent: the next waypoint's `Tangent`. If that is zero, the end tangent is the unit
  direction from this waypoint to the next one, scaled by 0.01, then rotated the same way.
* With no next waypoint, the curve collapses to the waypoint's position.
* With `recurse`, the rest of the chain is updated too.

`sBezier::GetTangent` is the derivative `3 z t^2 + 2 y t + x` (not normalised).
`GetLength(step)` approximates the arc length by the polyline through `t = step, 2 step, ..., 1`
and caches it until the next `Init`.

## Editing helpers

* `SetLink(id, from)` stores the link and derives an automatic tangent from the horizontal
  (y = 0) offset between `from` and this waypoint. That offset is used as is when the link was
  empty, and averaged with the current tangent otherwise. The final rescale keeps the vector
  unchanged, as in the original. `from` inherits the tangent when it has no link of its own.
* `ClearLink` removes the link. The waypoint that was linked gets its automatic tangent back if
  it is the end of a chain.
* `DrawPath` / `Draw` draw the chain in magenta (0xFF00FF), 20 line segments per curve. A
  parity flag (`m_bDrawn`) makes a closed loop terminate. Only waypoints that still have
  geometry are drawn, i.e. before their first `Action`.
