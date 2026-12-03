# Beek-A-Poo

**Patch Modulizer**

Turn a section of a patch into a module. Modulize a working patch by selecting its modules and choosing **Create Beek-A-Poo** from the right-click context menu. Any cables that are going into, or out of the selected modules will be automatically "exposed" on the Beek-A-Poo front panel.

The original modules are still there, running their DSP exactly as before, with all the same internal and external cable connections. Beek-A-Poo merely hides them from view. There is no additional latency introduced by Modulizing a section of a patch.

The **Eject** button will put all the subpatch modules back in the main rack, and remove the instance of Beek-A-Poo.

More modules can be added to a Beek-A-Poo's subpatch, just select another set of modules and click the chomping Beek-A-Poo logo to add the selection to that subpatch.

## Exposing Controls

Any param, input jack, or output jack can be exposed to the Beek-A-Poo front panel. In Edit mode, toggle the "Expose" button to see which controls/jacks are currently exposed. Clicking an item will toggle it between being exposed or unexposed. A input or output jack which is externally connected (to the rest of the patch NOT in the Beek-A-Poo subpatch) cannot be un-Exposed.

## MIDI Mapping

Any existing MIDI maps to a module's params should remain un-changed when the module is put inside a Beekapoo subpatch. The Param (Knob or Button) shown on the front panel is acutally the exact same param behind-the-scenes.

## Front Panel

The panel can be resized by dragging the handles on either side of the module. The params and jacks will re-arrange and re-size themselves to fit. The module title and visual look is completely determined by the manufacturers, modules, and internal cables of the subpatch. So, the same patch will always have the same name.

## Randomization and patch generation

There are a number of buttons and controls on the front panel, which will appear as the module gets wider.

<FILL IN>

## Parameter Sequencing

Beekapoo can also sequence the paramaters of a subpatch. This can be used as "presets", or to sequence. The various transport controls are:

Save parameter snapshots and recall them manually or with a clock. Steps change parameter values, not modules or cables.

- With one step, Beek is a live patch. Capture New starts a sequence with two copies of the current sound.
- **Capture New** adds a snapshot. **Update** replaces the current snapshot. **Recall** restores it.
- Edits affect the live patch without overwriting a snapshot. Changing steps replaces unsaved edits.
- Delete steps or keep only the current sound.
- Recall steps manually, by clock, or by scan CV. Scan is off by default.
- Steps include all inner parameters except momentary buttons. Locked and MIDI-mapped parameters are left unchanged during recall, randomize and wiggle.
- Saving the Rack patch preserves both the live parameter values and the snapshots.

Note 1: When you **Eject** the subpatch, the sequence will be lost, and the param values of the subpatch modules will be set at the currently active Beekapoo sequence step.

Note 2: Steps of a Beekapoo do not include patch assets. A sampler or something could potentially end up with a huge amount of data, so I felt it best to just leave that out.

## Actions CV

A single polyphonic cable is used to control the various functions. Note that this cable does NOT obey "standard polyphonic behavior": a monophonic cable will only control the ch1 action: which wiggles the exposed params.

| Channel | Action                      |
| ------- | --------------------------- |
| 1       | Wiggle exposed params       |
| 2       | Wiggle all subpatch params  |
| 3       | Randomize exposed params    |
| 4       | Randomize all subpatch      |
| 5       | Generate new subpatch       |
| 6       | Grow                        |
| 7       | Clock                       |
| 8       | Reset                       |
| 9       | Scan: 0–10 V selects a step |

## Saving and Loading

### Saving

A Beekapoo module can be saved for future use or sharing by the "Save" button on the panel, or the three-dot menu. This will save as a normal `.vcv` patch file, which will include the Beekapoo instance and all the subpatch modules.

### Loading

- A previously saved Beekapoo `.vcv` file. This will load as expected.

- Any `.vcv` patch file
  - When importing another patch, Beekapoo will ask if you want to remove the Audio Interface modules, and expose all patched inputs/outputs from them as the Beekapoo inputs/outputs. You can also choose to leave the Audio modules where they are.

- A `.vcvm` file <fill in>

## Shortcuts

Hold **~** to see the available keyboard shortcuts

- **Q / W**: wiggle exposed / all. **R / T**: randomize exposed / all.
- **Space**: clock on/off. **Z / X**: previous / next step. **B**: reset.
- **N**: Capture New. **S**: save current step. **V**: Recall. **Shift+D**: Delete step.
- **E**: Edit; **E / X** in Edit: Expose; **Esc**: Done.
- **L**: toggle front-panel Lock mode. In Edit: **L** Lock, **P** Panel, **N** New Inside/Outside, **F** Far, **Shift+F** Near.
- **1–9, 0**: exposed buttons. **[ / ]**: switch banks of ten. Hold for momentaries.
