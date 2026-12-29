Edit 16 bands of CV, each with up to 16 output channels.

![Voly Pector panel](images/computerscare-volypector.webp)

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

- RAND: replace-randomizes all band/channel values
- WIG: wiggles all band/channel values from their current positions
- INIT: initializes all band/channel values and all band/channel scale/offset values
- Randomize Output Channel input: each polyphonic input channel randomizes the matching channel across all bands
- Randomize Output Band input: each polyphonic input channel randomizes the matching band across all channels
- Randomize all input: any high input channel randomizes all band/channel values
- Wiggle Output Channel input: each polyphonic input channel wiggles the matching channel across all bands
- Wiggle Output Band input: each polyphonic input channel wiggles the matching band across all channels
- Wiggle all input: any high input channel wiggles all band/channel values
- Initialize Output Channel input: each polyphonic input channel initializes the matching channel across all bands
- Initialize Output Band input: each polyphonic input channel initializes the matching band across all channels
- Initialize all input: any high input channel initializes all band/channel values and all band/channel scale/offset values
- Randomize Probability and Range Scale affect RAND and randomize trigger inputs
- Wiggle Probability and Range Scale affect WIG and wiggle trigger inputs

CV adds `voltage / 10` to each Probability or Range Scale knob.

Range Scale narrows RAND's full knob range. Wiggle Range Scale sets WIG movement from 0x to 2x the normal +/-2V movement, or up to 3x with CV.

Rack initialize resets the visible Probability and Range Scale knobs to 100%.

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

Mod+click a band or channel button to add or remove it. Mod is Cmd on macOS, Ctrl elsewhere. A normal click returns to one selection. Up to four can be selected; a fifth click is ignored. At least one stays selected. Switching between bands and channels starts a new selection; the two axes cannot both have multiple selections.

Selected bands each get a block of channel knobs. Selected channels each get a block of band knobs. Each group’s normal offset and scale knobs sit above its values. Hover a value or band offset/scale knob to see its patched destinations. Dense selections hide these pairs; select one band/channel to access them. Multi-selection shows connected bands and channels within the polyphony setting. With no outputs connected, all bands remain available.

Inactive members are hidden automatically; explicitly selecting an inactive band or channel still shows its controls. Its main knobs are grey but editable; offset and scale keep their normal colors.

Groups share the available height evenly. Values use a regular two-, three-, or four-column grid, with each row rising evenly to the right. Labels stay above the left side of each knob. Incomplete rows keep the same column positions. Knobs shrink to fit; offset/scale controls are hidden when space is too tight. The module always stays 8HP. Drag to edit, hold Mod for fine adjustment, double-click to reset, or right-click to enter a value. Changes support undo even after switching views.

Z and X/Mod+W affect only the values displayed in the selected blocks, leaving offset/scale alone. Focus CV takes precedence and shows one view. Selections are saved with the patch. Existing single-view parameter mappings are unchanged.
