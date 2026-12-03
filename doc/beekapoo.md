# Beekapoo

**Patch modulizer**

Turn a section of a patch into a module. Modulize a working patch by selecting its modules and choosing **Create Beek-A-Poo** from the selection menu. Expose the parameters, inputs, and outputs you want on the Beekapoo panel.

The original modules keep running inside the Beek, with their settings and connections intact.

## Modulize a patch

- Select the modules to include
- Choose which parameters, inputs, and outputs to expose
- Add more modules or combine existing Beeks

## Edit

- Edit the original modules and cables
- Expose parameters, inputs, and outputs
- Add or remove modules
- Eject returns the inner modules to the rack and removes the Beek. Deleting a Beek deletes its inner modules too.

## Panel

The visual look is completely determined by the manufacturers, modules, and internal cables of the subpatch.

- Resize and arrange controls: by control type, parameters by module, or all controls by module.
- Rename
- Light and dark themes
- Patching, polyphony, and MIDI mapping

## Randomization and patch generation

- Wiggle and Randomize: exposed versus all. At 100% Wiggle range, each change is at most ±20% of the parameter’s full range.
- Generate new subpatch
- Grow subpatch
- Module sets choose which modules generation and Grow can use. Sets are shared; each Beek chooses its own set.
- Lock parameters or whole modules to exclude them from randomization and parameter-step recall.

## Parameter steps

Save parameter snapshots and recall them manually or with a clock. Steps change parameter values, not modules or cables.

- With one step, Beek is a live patch. Capture New starts a sequence with two copies of the current sound.
- **Capture New** adds a snapshot. **Update** replaces the current snapshot. **Recall** restores it.
- Edits affect the live patch without overwriting a snapshot. Changing steps replaces unsaved edits.
- Delete steps or keep only the current sound.
- Recall steps manually, by clock, or by scan CV. Scan is off by default.
- Steps include all inner parameters except momentary buttons. Locked and MIDI-mapped parameters are left unchanged during recall, randomize and wiggle.
- Saving the Rack patch preserves both the live parameter values and the snapshots.

## Actions CV

Each channel controls one action. A mono cable controls only channel 1.

| Channel | Action                      |
| ------- | --------------------------- |
| 1       | Wiggle exposed              |
| 2       | Wiggle all                  |
| 3       | Randomize exposed           |
| 4       | Randomize all               |
| 5       | Generate new subpatch       |
| 6       | Grow                        |
| 7       | Clock                       |
| 8       | Reset                       |
| 9       | Scan: 0–10 V selects a step |

## Save and share

- Save Beek / Load Beek
- Duplicate, with or without cables
- Presets and selections
- Samples and required plugins

## Shortcuts

Hold **~** for keyboard shortcuts.

- **Q / W**: wiggle exposed / all. **R / T**: randomize exposed / all.
- **Space**: clock on/off. **Z / X**: previous / next step. **B**: reset.
- **N**: Capture New. **S**: save current step. **V**: Recall. **Shift+D**: Delete step.
- **E**: Edit; **E / X** in Edit: Expose; **Esc**: Done.
- **L**: toggle front-panel Lock mode. In Edit: **L** Lock, **P** Panel, **N** New Inside/Outside, **F** Far, **Shift+F** Near.
- **1–9, 0**: exposed buttons. **[ / ]**: switch banks of ten. Hold for momentaries.
