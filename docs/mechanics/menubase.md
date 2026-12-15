# Menu framework (menubase library, sh3.exe)

The menubase library is the widget toolkit that every Silent Hunter III screen is built
with: the main menu, the career pages, and the in-game stations and maps. It is a static
library linked into **sh3.exe** at 0x4c9f40-0x4d6640.

It provides the item tree, the standard controls, input handling, fonts and the localised
string table. It does not provide the screens themselves. The game code builds those
(`game/`, `SH3/Pages/`, `Menu/`; see `docs/mechanics/menu.md` and `menu-pages.md`).

Source: `src/silenthunter_root/silenthunter3/src/menubase/`

| File | Contents |
|---|---|
| `menubase.h` / `menubase.cpp` | `MenuItem` and its mix-ins `MenuText` and `MenuMaterials`; the move and timer controllers |
| `menucontrols.h` / `menucontrols.cpp` | the controls, groups and pages, bitmap drawing, the runtime class registry |
| `menuruntime.h` / `menumanagers.cpp` | `CMenuInput` (`g_MenuInput`), `CMenuFontList`, `CMenuStrings` (`g_MenuStrings`) |

## The item tree

Every element is a `MenuItem`. A `MenuItem` is a Kernel `sRefTarget`, so it can be found by
ID and animated by Kernel controllers. Two mix-ins add the text and the bitmaps:

* **`MenuText`** holds the item's text. The text is either a direct string or an index into
  the string table. It also holds the font and the format.
* **`MenuMaterials`** holds the item's bitmaps. Each bitmap is a reference-counted Kernel
  material with an optional TGA texture and a texture rectangle (u0, v0, u1, v1).
  * `m_frame` selects the bitmap that multi-frame controls draw.
  * Each loaded texture is tagged with its file name (`MenuTexName`), so that it can be
    reloaded after the graphics device loses its surfaces.

**Tree structure.**
* An item is linked at the head of its parent's child list when it is created.
* Deleting an item deletes its children.
* `FindByID` searches a subtree depth-first.
* `CopyTo` and `CloneItem` copy whole subtrees. A subtree cannot be copied or re-parented
  into itself; the game shows a warning box if this is attempted.

**Coordinates.**
* `m_x` and `m_y` are relative to the parent. `GetAbsPos` adds up the parents' offsets.
* The point is the item's top-left corner, with y pointing up: the item covers y down to
  y - h.
* The conversion to the mouse cursor uses 768 - y: the menu space is 768 units high. The game's
  pages lay their controls out in a 1024 x 768 space (see [game-loop.md](game-loop.md) and
  [menu.md](menu.md)).

**Fading and moving.**
* `Show(show, time, recurse)` fades `m_alpha` to 1 or 0 over `time` seconds, or instantly
  when `time` is 0 or less.
* `Show` also starts the item's show or hide key animation (`SetAnimation`, which can start
  after a delay through a `MenuTimerController`).
* `MoveTo(x, y, w, h, time)` moves and resizes the item to the new rectangle along an ease
  curve. The curve is a Bezier through the keys 0, 0.15, 0.5, 0.85, 1.
* While anything fades or moves, menu input is locked for that frame.

**Notifications to the parent.** The parent receives these messages, with p1 = the item's
ID: shown, hidden, faded in, faded out, show or hide animation started, move started, move
done, focus lost and focus got (`MenuMessage` in `menubase.h`).

## Controls

The Kernel class IDs are 0x400 + n. The names in quotes are the default item names.

| Class | ID | Behaviour |
|---|---|---|
| `MenuControl` ("Menu focus itm") | 0x401 | The base of every focusable control. The arrow keys move the focus to the neighbour IDs in `m_nav` (`LinkMenuItemsV` and `LinkMenuItemsH` chain these, optionally wrapping). `m_label` holds the control's label, which is also its tool tip. |
| `MenuGroup` | 0x402 | A container. It translates its children's notifications into game events (see below). It can slide its contents in and out as the mouse enters or leaves it (`m_scroll`; speed `g_MenuScrollSpeed`, in pixels per second). |
| `MenuPage` | 0x403 | A top-level group; `m_state` 1 = the open page. `Open(prev, delay)` remembers the page it came from, and `Back()` returns to that page. |
| `MenuStaticText` / `MenuStaticBmp` | 0x405 / 0x406 | Plain text and plain bitmaps. |
| `MenuStatBmpArray` | 0x407 | A multi-frame bitmap button; see below. |
| `MenuButton` | 0x408 | A push button. Its state is 1 normal, 2 focused, 3 pressed; the state selects the bitmap, the text offset and the text colour. A click, or its hot key while it is focused, presses it; releasing over it sends "clicked". |
| `MenuCheckBox` / `MenuRadio` | 0x409 / 0x40c | Enter or a click toggles the box. Boxes of the same group, and radios of the same group, exclude each other. |
| `MenuSlider` | 0x40a | An integer value from 0 to max, horizontal or vertical. The arrow keys step the value; a click or drag on the track sets it. |
| `MenuEditBox` | 0x40b | A one-line text input. Enter or a click starts editing and the box becomes modal; Enter, a click or Escape ends it. |
| `MenuListBox` / `MenuHorizListBox` | 0x40d / 0x411 | `MenuListBox` is a scrolling list: keys, arrows, the mouse wheel and clicks change the selection. `MenuHorizListBox` is a spinner that shows only the selected item between two arrows. |
| `MenuScrollText` | 0x410 | Multi-line text with scroll arrows and a scroll bar. |

**Per-state text colours (a wrong source comment).** The control member `m_sounds[4]` (+0xdc) is
documented in `menucontrols.h` as "per-state sound IDs", but the code uses it as the per-state
**text colours**: `SetSounds(a, b, c, d)` fills it, the copy code copies it, and the drawing code
passes `m_sounds[state]` to `DrawText` as the colour (`menucontrols.cpp`; one constructor sets the
defaults 0xb0b0b0ff and 0xff). The menu ini's `StatesColors` key and `Menu/MenuCtlFactory.cpp`
fill it the same way ([menu.md](menu.md#smaller-parts)). The header comment is deliberately left
unedited: in this TU the length of comments changes the compiled objects (see
`re/archive/docs/cl-emission-order.md`), so the name and comment stay as they are and this note stands in
for a correction.

**`MenuStatBmpArray` in detail.** This is the class that most of the game's screens are built
from.
* A hot key or a click presses it and releases the other pressed members of its group.
* Releasing it advances it to its next frame.
* It can be dragged, it can react to the mouse wheel, and it can draw one of its frames as a
  partial fill bar or rotated.

**Bitmap layouts** (`DrawMenuBitmap`):
1. natural size, centred;
2. stretched;
3. a horizontal bar with end caps;
4. a nine-part frame;
5. rotated.

An optional opening animation first grows the frame in width and then in height.

## Events for the game

The controls notify their parent with message codes 0xaaaa00xx.
* `MenuGroup::Message` turns each notification into `PostEvent(1, code, item ID)`.
* `PostEvent` sends the event to `g_MenuEventSink`, the game's handler for the menus.
* The message is then also passed on up the tree.

| Code | Source |
|---|---|
| 1 | button pressed |
| 2 | slider moved |
| 3 | page shown, move done |
| 4 | show animation, move started |
| 5 | hide animation |
| 8 | focus |
| 9, 10, 11 | edit box steps |
| 0xc-0x13 | arrow keys |
| 0x16 / 0x17 | check box, radio or list selection |

The names of the event codes are not known.

## Runtime class registry

* Each menu class has a static `TMenuRuntimeClass<T>`; `Game.cpp` alone has about 85.
* The registrations form a list sorted by ID.
* `CMenuRuntimeClass::Find(id)->Create(parent, name)` creates the menu object on demand.

## Input (`CMenuInput`, `g_MenuInput`)

The menus' input state is rebuilt every frame from the engine's input table.

**Keys.** Only the virtual keys the menus use are tracked: Escape, the arrow keys, Page
Up/Down, Return, Delete, Space, Backspace, Home, End, 0-9, A-Z, Scroll Lock, '-', '/' and '.'.
* `m_pressed` is set on the frame a key goes down, and again every 0.25 s while it is held
  (auto-repeat).
* `m_released` is set on the frame the key goes up.

**Mouse.**
* Clicks and releases of both buttons are reported as event bits.
* A drag starts once the cursor has moved more than 4 pixels horizontally or 3 vertically
  with the left button held.

**Locking and modal items.**
* `Lock()` cancels all input for the current frame.
* A modal item (`SetModal`) limits input to itself and its direct children.

**Cursors.** The cursors are configured in `DATA/Menu/MouseCurs/Mouse.cfg`:
* `[Mouse] Cursors = n`;
* `[Cursor N]` sections with `Name`, which must be one of the names below, and `XO`/`YO`,
  the hot spot.

The cursor names are `EMC_Default`, `EMC_Pencil`, `EMC_Line`, `EMC_Square`, `EMC_Compass`,
`EMC_Course`, `EMC_Eraser`, `EMC_Highlight`, `EMC_Drag`, `EMC_Protractor`, plus the `...Ext`
variants of the map tools. Each cursor bitmap is `DATA/Menu/MouseCurs/<Name>.tga`. A name that
is not in the list is reported in the game's message log.

## Texts and fonts

**`CMenuStrings` (`g_MenuStrings`)** reads `DATA/Menu/<language>_menu.txt`.
* The file is an ini file with a `[STRINGS]` section containing `MaxStrings` and numbered
  entries `0`, `1`, ....
* Menu items, commands and messages all refer to texts by these numbers.
* On a language change the new table must have the same number of entries; a mismatch is
  reported. Every item's text pointer is then remapped to the new table.

**`CMenuFontList`** holds the bitmap fonts, which are referred to by index. A font that fails
to load leaves its slot empty.

## Open points

* The meaning of `m_flags` of MenuPage apart from bit 1, which keeps the page's render-target
  textures. (`m_escPage` is the page Escape leads to, as the game's pages use it; see
  [game-loop.md](game-loop.md#showing-hiding-and-switching-pages).)
* The names of the game event codes (`PostEvent`) are not known. The names of the 0xaaaa00xx
  notification codes are listed in [game-loop.md](game-loop.md#notifications-messages).
