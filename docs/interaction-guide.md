# Interaction guide

What the mouse, the touchpad and the keyboard do in the two editors and in the output window. It completes the [UX charter](ux-charter.md), which gives the principles. The list of all the shortcuts is in Help > Keyboard Shortcuts (`docs/informations/mapmap-keyboard-shortcuts.md`).

The same gesture does the same thing in the input editor and in the output editor. The output window has the same gestures too, except those that move the view: it always shows the whole output.

## Five rules

1. **Moving the view changes nothing else.** The selection stays, and a drag in progress goes on.
2. **Shift constrains, Ctrl refines, Escape cancels.** This holds for every drag. Alt is the key of the sticky vertices. On macOS, Ctrl is Cmd and Alt is Option.
3. **The right button opens a menu, and does nothing else.**
4. **Letters and digits belong to the user**, alone or with Shift. MapMap never takes one: a key linked to a setting keeps working in every later version.
5. **Nothing moves by accident during a show.** In performance mode, or on a locked layer, no gesture and no key moves a shape.

## Moving the view

| | Mouse | Touchpad | Keyboard |
| --- | --- | --- | --- |
| Zoom, around the pointer | Wheel | Two fingers moving apart or together | Ctrl + plus, Ctrl + minus |
| Move the view | Drag with the middle button | Two fingers | Arrows, when no layer is selected |
| See everything | | | Ctrl + 0 |

A computer does not always say whether it has a mouse or a touchpad. When MapMap guesses wrong, Preferences > Interface > Wheel in the editors decides.

## Dragging

A vertex, a layer, its handle and the handles of a curve are dragged with the left button. The vertex under the pointer lights up: it is the one a click takes.

| Key held | Vertex or layer | Handle of the layer | Handle of a curve |
| --- | --- | --- | --- |
| Shift | Straight, across or up and down | Steps of 15° or 10 % | Across, up and down or at 45° |
| Ctrl | Fine motion, without sticking | Fine motion | This handle alone (or Alt) |
| Alt | The other state of Sticky Vertices | | This handle alone |
| Escape | Cancel | Cancel | Cancel |

A key can be pressed or released during the drag: nothing jumps. The status bar recalls the keys. A cancelled drag leaves nothing in the undo history.

With Sticky Vertices, a dragged vertex sticks to the nearest vertex of another visible layer, when the pointer comes near it on the screen, at any zoom. With Shift, it stays on its line and stops level with that vertex. Alt takes the other state for as long as it is held: no sticking when Sticky Vertices is on, sticking when it is off.

## Vertices with the keyboard

| Key | What it does |
| --- | --- |
| Tab, Shift + Tab | Next vertex, previous vertex |
| Shift + Alt + arrows | The nearest vertex of the shape in that direction; past the last one, it goes round |
| Arrows | Move the vertex by 1 pixel; Shift: 10 pixels; Ctrl: a quarter of a pixel |
| Alt + arrows | Stick to the nearest vertex of another layer in that direction, however far; again, to the next one |
| Backspace | Remove the vertex, on a free shape |

When no vertex is selected, the arrows move the layer, and Backspace deletes it as Delete does.

Alt is the key of the sticky vertices, with the mouse and with the keyboard. Alt + arrows work whether Sticky Vertices is on or off, and each press is one step to undo.

View > Vertex Numbers shows the numbers. They follow the image, not the screen, so that a number is the same corner in both editors:

- mesh: the four corners first, clockwise from the top left, then the other vertices row by row;
- triangle: clockwise from the top;
- ellipse: clockwise from the left, then the center;
- free shape: along its outline.

These numbers are for people. In project files, OSC and MCP, the indices of the vertices start at 0 and keep their own order.

## Menus

A right-click opens the menu of what the editor shows: the source in the input editor, the layer in the output editor. In the menu of the source, the flips and the rotations turn the image inside the layer; in the menu of the layer, they turn the layer.

## Adding a gesture or a shortcut

- Look first for a gesture that already does something close, and use the same one.
- Put the command in a menu too: a shortcut is a faster way, never the only one.
- Do not use a letter or a digit alone or with Shift, Alt + letter, or Ctrl + Alt.
- Check that it does nothing on a locked layer and in performance mode.
- Update this guide, the list of the shortcuts and the changelog with the code.
