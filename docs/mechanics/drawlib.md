# 2D overlay drawing (DrawLib.dll)

`DrawLib.dll` is a small retained-mode 2D drawing library. sh3.exe builds a tree of drawing
objects once and renders it through an `sCamera` every frame. sh3.exe's navigation map
(`Menu/NavMap.cpp`) is one user.

Source: `src/silenthunter_root/silenthunter3/src/DrawLib/`:

* `DrawLib.h` (the umbrella header for sh3.exe);
* `DrawingBase.h/.cpp` (`CDrawing`);
* `DrawingLayer.cpp` (`CDrawingLayer`);
* `DrawingObjects.h/.cpp` (the objects).

Notes: `re/archive/docs/drawlib.md`.

## Structure

* **CDrawing** owns a list of layers sorted by ascending priority. `NewLayer(priority, name)`
  inserts a new layer after the existing ones of equal priority. `Render(cam, x, y)` draws the
  visible layers in list order, so lower priorities end up underneath. `Render(cam)` uses the
  offset set with `SetOffset`.
* **CDrawingLayer** (`GetLayerType` 0x7B37E277) is named and has a visibility flag and a list of
  objects, drawn in insertion order.
* **CDrawingObject** (`GetObjectType` 0xE8CFE5B7) is the base drawable:
  * name, rectangle `m_fRect` (x0, y0, x1, y1), packed colour and visibility;
  * a child list. Children are drawn after the object itself, with the same offset.

Every object draws at `(x, y) + its own coordinates`. The library defines no unit of its own:
the coordinates are whatever the camera's 2D calls use.

## Object types

| class | type id | draws |
|---|---|---|
| CDrawingBitmap | 0x64D180A7 | one textured quad: a material (reference counted), crop rectangle (u0, v0, u1, v1; default the whole texture), tint from the colour (converted to four floats); depth -1 |
| CDrawingPrimitive | 0x66431AC7 | a vertex primitive of `sPoint` vertices (0x3C bytes each) with a material. `SetScale(center, sx, sy)` scales about a centre and `SetRotation(center, angle)` rotates in the screen plane about another, applied at render time to a copy of the points |
| CDrawingText | 0xD0810F97 | a string in the rectangle, drawn by one of sh3.exe's `font::CFont` objects (slot 2 of its vtable); `SetText(text, copy)` either borrows the string or keeps a private copy |
| CDrawingLines | 0x0E524CD7 | a 2D path in one colour: `MoveTo`, `LineTo`, `Rectangle`, `Ellipse(cx, cy, rx, ry, step)` (step in degrees), `EllipseArc(cx, cy, rx, ry, a0, a1, step, pie)` (angles taken as radians: there is no degree conversion in this one), optional pie edges to the centre |

For a bitmap or text object the rectangle's width is `x1 - x0` and its height `y0 - y1`.

## Open points

* The boolean passed to `sCamera::BeginDrawPrimitive` by `SetPoints`, and the one passed to
  `BeginLines`, have no established meaning. The lines' flag is "more connected segments than
  half the points".
* `RenderMatLines` (lines with a material) draws exactly like plain lines: the material is not
  used.
