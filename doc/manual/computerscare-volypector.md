![Voly Pector panel](images/panels/computerscare-volypector.webp)

Edit 16 bands of CV, each with up to 16 output channels.

## Outputs

- Alpha-Papa band outputs: 16 polyphonic outputs
- Poly Channels: sets the number of channels sent by every band output, from 1-16

Each output channel value is set by the main knobs, then shaped by both the band and channel scale/offset settings:

`output voltage = value × band scale × channel scale + band offset + channel offset`

## Focus

Click a band letter to focus a band. The 16 main knobs edit channels 1-16 for that band, and the scale/offset knobs edit that band.

Click a channel number to focus a channel. The 16 main knobs edit Alpha-Papa for that channel, and the scale/offset knobs edit that channel.

Inactive channel controls are dimmed when they are above the selected Poly Channels count.

Focus CV divides positive and negative 10V ranges into 16 equal steps. 0V and positive voltages focus bands Alpha-Papa, and negative voltages focus channels 1-16. Voltages outside +/-10V clamp to the highest step. While Focus CV is connected, the band/channel focus controls are disabled.

This can be useful for MIDI mapping the main knobs: apply CV to the Focus CV input to choose which band/channel is being edited, then move the mapped main knobs to edit those values. (Thanks to fiddlercrabseason for the idea)

## Randomize

**RAND** picks new voltages. **WIG** wiggles the ones you already have. **INIT** resets all the values, scales and offsets.

Each has 3 trigger inputs. Try sending a trigger on channel 3 of a polyphonic cable.

- **Channel** changes the 3rd voltage on every output.
- **Band** changes all 16 voltages on output C.
- **All** does the whole thing. A trigger on any channel will do.

RAND and WIG each have their own Probability and Range Scale. Try RAND at 10% probability. Each time you hit it, about a tenth of the knobs will get new values. Turn down Range Scale to narrow the range.

WIG at 100% Range Scale moves a knob up to 2V either way. At 200% it's 4V. CV adds 10 percentage points per volt to either control, so with CV you can get WIG up to 300%.

Rack's Initialize sets the probability and range knobs back to 100%.

## Right-Click Options

- Knob Range: choose Unipolar (0V to 10V) or Bipolar (-10V to 10V). Defaults to Bipolar.

## Keyboard focus

While the mouse is over Voly Pector:

| Key                   | Focus                                |
| --------------------- | ------------------------------------ |
| a–p                   | Bands A–P                            |
| 1–9                   | Channels 1–9                         |
| 0                     | Channel 10                           |
| q / w / r / t / y / u | Channels 11 / 12 / 13 / 14 / 15 / 16 |

Focus CV overrides keyboard selection while patched. Focus shortcuts are ignored while editing a value or using Control, Alt or Command modifiers. Button tooltips include the key in brackets.

Hold **~** or **F2** over the module to show shortcut badges and the keyboard guide. **Z** randomizes the current view; **X** or **Mod+W** (Cmd+W on macOS, Ctrl+W elsewhere) wiggles it. Both preserve scale and offset and support Undo.

### Multiple selections

Mod-click a few letters to edit several bands at once. Mod is Cmd on Mac, Ctrl elsewhere. Try clicking A, then Mod-clicking C and F. With just those outputs patched and the polyphony set to 4, you've got 3 groups of 4 knobs. You can do the same thing with the numbered channels.

Mod-click again to remove one, or click normally to go back to one. You can select up to 4 bands or 4 channels. The selection saves with the patch. Plugging in Focus CV takes you back to one view.

To make room, Voly Pector leaves out unpatched bands and channels above the polyphony setting. With nothing patched you get all the bands. If you specifically select an inactive one you can still edit its grey knobs.

Hover a value or band scale/offset knob to see where it's patched. If there's no room for the scale and offset knobs, click a single letter or number to get them back.

**Z** and **X** only randomize or wiggle the values you can see. Scale and offset stay put.
