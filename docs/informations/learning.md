# Learning: drive a setting with a key

MapMap can link a key of the computer keyboard to a setting of a layer or a source: the key then drives the setting, during a show as well as while preparing it. The links are saved in the project.

## Learn a key

1. Choose Edit > Keyboard Learn (<kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>K</kbd>). A blue banner across the top of the window says that keys are being learned, with a button to stop. The controls one can link are outlined in blue: the eye, the solo and the lock of each layer in the list, and the rows of the inspector that have a position between two ends (a slider, a switch, chips or a menu).
2. Click a control. The status bar asks for a key.
3. Press a key, alone or with modifiers. The status bar confirms: "M → Facade: Visible". The key is written on the outline.
4. Click another control to link another key, or press <kbd>Escape</kbd> to stop learning. While learning, the learned keys do not act: stop learning to try them.

A right-click on a row of the inspector, then "Learn a Key", starts learning with that row already chosen.

MapMap refuses a key it already uses, and names the command: "H is already the shortcut of Flip Horizontal". The keys of the editors are refused too: R, S and T, the arrows, Space, Escape, Delete, Backspace, Tab and Return.

A key drives one setting: learning it for another setting moves it there. A setting has one key for each action (see below): learning another key for it replaces the key that toggles it.

## What a key does

| Setting | The key |
| --- | --- |
| A switch, such as the eye, the solo or the lock of a layer | Turns it on or off |
| A menu | Chooses the next option, then the first one after the last |
| A slider | Sends the value to one end, then to the other |

A key toggles. In Window > Links, the Action menu of a link makes its key always turn the setting on ("Turn on", "Set to maximum", "Last option") or always turn it off ("Turn off", "Set to minimum", "First option"): during a show, a key that only hides cannot show the layer again by mistake. A setting has one key for each action, so that one key can show a layer and another hide it: learn a second key for the same control, then change the action of each in Window > Links.

A key acts once each time it is pressed, not while it is held. It does nothing while one types text (renaming a layer, typing a value in the inspector) or in a dialog. It acts in the output window, full screen on the projector.

A key keeps working on the same letter whatever the layout of the keyboard (French, AZERTY, QWERTY).

## Turn the learned keys off

To type for something else during a show without changing it, choose Edit > Learned Keys Active (<kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>K</kbd>): the learned keys do nothing until it is chosen again. When the project has links, the status bar says "Learned keys: on" or "Learned keys: off".

## See and remove the keys

- The tooltip of a row of the inspector, or of the eye, the solo or the lock of a layer, names its key: "Keyboard: M".
- A row of the inspector that has a key shows a keyboard button at its end; a click on it opens the same menu as a right-click.
- Window > Links lists every link of the project, with a button to remove each one. The row of a link lights up for a moment when its key is pressed: one sees which key does what without looking at the output.
- While learning, choose a control and press <kbd>Delete</kbd> to remove its key, or choose "Remove the Key" in the menu of an inspector row.

When a project opens, the status bar says how many links act, and how many this version cannot use, because their layer, source or setting is missing or because they come from a later version of MapMap: "File loaded: 6 links active, 1 kept but not usable here". Those links do nothing, but they stay in the project file; Window > Links counts them.

Deleting a layer makes its keys do nothing; undoing the deletion brings them back. Duplicating a layer does not copy its keys.

## MIDI: drive a setting with a knob, a fader or a pad

A MIDI device (a control surface with knobs and faders, pads, a DJ controller, a piano keyboard) drives settings the same way. MapMap listens to every MIDI device connected: plug it in, by cable, and it works. The MIDI tab of Preferences > Controls lists the devices, with a box to ignore each, and shows the last message received ("Control 21, channel 1, value 64"): turn a knob to see its number.

### Learn a MIDI control

1. Choose Edit > MIDI Learn (<kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>M</kbd>). The blue banner says that MIDI is being learned, and the controls one can link are outlined, as for keys.
2. Click a control in MapMap.
3. Move a knob or a fader, or press a pad or a key of the device. The status bar confirms: "Control 21, channel 1 → Facade: Opacity". A knob takes the setting to its position at once.
4. Click another control to link another one, or press <kbd>Escape</kbd> to stop learning. While learning MIDI, the MIDI controls already learned act: turn the knob to try it.

A right-click on a row of the inspector, then "Learn a MIDI Control", starts learning MIDI with that row already chosen; "Remove the MIDI Control" removes it.

A MIDI control drives one setting: learning it for another setting moves it there. A setting may have both a key and a MIDI control. A MIDI control is known by its channel and its number, not by its device: the same device plugged into another port keeps its links.

### What a MIDI control does

| MIDI control | Setting | It |
| --- | --- | --- |
| A knob or a fader (a control change) | A slider | Follows it: the setting goes to the position of the knob, from its minimum to its maximum |
| A knob or a fader | A switch | Turns it on from the middle of its travel (64 of 127) |
| A knob or a fader | A menu | Chooses an option along its travel, in order |
| A pad or a key (a note) | Any | Acts when pressed, like a key of the keyboard: turns a switch on or off, chooses the next option, sends a slider to the other end. Releasing it does nothing |

A knob follows: in Window > Links, its Action menu says "Follow the control". Some buttons of control surfaces send a control change, 127 when pressed and 0 when released: linked as they are, they show a layer only while held. Change their action to "Toggle" in Window > Links: they then act once on each press, like a pad. The actions "Turn on" and "Turn off" are offered for MIDI controls as for keys.

When a knob is turned, the setting jumps to its position, even if it was elsewhere.

The MIDI controls keep acting when Edit > Learned Keys Active is off: only the keys are turned off, for typing. Window > Links lights the row of a MIDI control when it acts. The tooltips name it: "MIDI: Control 21, channel 1".

## Move a vertex with keys or MIDI controls

To set a corner of a shape right from in front of the surface, far from the computer, link keys or MIDI controls to a vertex: they move it a pixel at a time.

1. Choose Edit > Keyboard Learn or Edit > MIDI Learn.
2. Choose the layer, then click a vertex of its shape in the output editor (or in the input editor). MapMap then asks, one after the other, for the key that moves it right, left, up, then down: "Facade: Point 3, x: Move right".
3. Press a key, or a pad, for each direction. With MIDI, turning a knob for "Move right" links the knob to the whole x: turning it moves the vertex both ways, and MapMap goes on to the y. Turned up, a knob moves the vertex right, or up.
4. Press <kbd>Escape</kbd> to stop learning. <kbd>Delete</kbd>, while a vertex is chosen, removes its links of the kind being learned.

In the inspector, a right-click on the row of a point gives "Learn Keys to Move It", "Learn MIDI Controls to Move It" and "Remove the Links That Move It".

A key held down keeps moving the vertex. A knob moves it as many pixels as it turned since its last message, wherever it was: a knob with stops, at the end of its travel, moves it no further, so turn it back and start again. The arrow keys are kept for moving the selected vertex in the editors: choose other keys.

The same steps move a slider: in Window > Links, the Action menu of a key or a pad linked to a slider offers "Increase" and "Decrease", a hundredth of its range at a time, and that of a knob "Follow the turns".
