# Beekapoo

**Patch Modulizer**

Turn a section of a patch into a module. Modulize a working patch by selecting its modules and choosing **Create Beekapoo** from the right-click context menu. Any cables that are going into, or out of the selected modules will be automatically "exposed" on the Beekapoo front panel.

The original modules are still there, running their DSP exactly as before, with all the same internal and external cable connections. Beekapoo merely hides them from view. There is no additional latency introduced by Modulizing a section of a patch.

Choose **Eject Subpatch** in the three-dot or right-click menu to return all Subpatch modules to the main rack and remove the Beekapoo.

More modules can be added to a Beekapoo's Subpatch, just select another set of modules and click the chomping Beekapoo logo to add the selection to that Subpatch.

To return specific modules to the main rack, select them in Edit mode, right-click the selection, and choose **Beekapoo → Remove selected members**.

To make new Beekapoos from the module browser start empty, enable **Start new Beekapoos empty** under **Plugin settings** in the module's right-click menu.

With this enabled, **Create Beekapoo** exposes only patched inputs and outputs, with no parameters.

## Exposing Controls

In Edit mode, turn on **Expose** and click a param or jack to toggle its exposure on the front panel. Jacks connected to the rest of the rack stay exposed.

The parameter section's **+** and dice buttons spread random choices across modules, with a modest preference for modules with more eligible params.

Use **Clear exposed...** in the three-dot menu to clear **Params**, **Inputs**, **Outputs**, or **Everything**. Patched jacks stay exposed.

Use **Lock exposure** in the three-dot menu to hide the front-panel section controls that appear on hover. You can still expose controls in Edit mode.

Right-click an exposed param or jack and choose **Rename control** to change its front-panel label. In a layout grouped by module, the param and jack menus also offer **Rename module** on the front panel and in Edit mode.

## MIDI Mapping

Any existing MIDI maps to a module's params should remain un-changed when the module is put inside a Beekapoo Subpatch. The Param (Knob or Button) shown on the front panel is acutally the exact same param behind-the-scenes.

## Front Panel

The panel can be resized by dragging the handles on either side of the module. The params and jacks will re-arrange and re-size themselves to fit. The generated module title and visual look is completely determined by the manufacturers, modules, and internal cables of the Subpatch. So, the same patch will always have the same generated name. A name you enter yourself is kept until you clear it.

Use **Hide Beekapoo controls** in the three-dot menu to free up panel space. The **Actions CV** jack moves to the left of the header buttons. At narrow widths, **Edit** becomes an eye icon or moves into the three-dot menu.

Buttons with more than two options show their current value and stay raised until pressed. Clicking cycles through the options.

## Randomization and patch generation

More controls appear as the panel gets wider. The module's right-click menu has **Random ranges** for adjusting all four range and probability settings.

- **Wiggle exposed / Wiggle all**: move params a random amount up or down from their current values.
- **Randomize exposed / Randomize all**: choose new param values. Exposed affects only the front-panel controls; All affects the Subpatch modules. All respects the modules' own randomization behavior.
- **Range**: Wiggle and Randomize have separate range knobs. At 100%, Wiggle moves a param by up to 20% of its full range in either direction. Randomize at 100% uses the full range; reducing it scales the result toward zero, or the nearest allowed value to zero.
- **Probability**: the chance that each param will be changed. Wiggle and Randomize have separate probability knobs.
- **Generate new Subpatch**: replace the Subpatch with a randomly generated one, using the selected module set. Module sets are shared between all Beekapoos; each Beekapoo chooses which set to use.
- **Grow**: add a cable or a module to the existing Subpatch. This favors adding cables, or inserting a VCA into an existing connection.

Locked and MIDI-mapped params are not wiggled or randomized. Lock params or whole modules in Edit mode, or press **L** over the front panel to lock exposed params. With locks present, Generate new Subpatch varies and grows the unlocked parts instead of replacing the Subpatch.

## Parameter Sequencing

Beekapoo can also sequence the paramaters of a Subpatch. This can be used as "presets", or to sequence. The various transport controls are:

Save parameter snapshots and recall them manually or with a clock. Steps change parameter values, not modules or cables.

- With one step, Beek is a live patch. Save new Sequence Step starts a sequence with two copies of the current sound.
- **Save new Sequence Step** adds a snapshot. **Update** replaces the current snapshot. **Recall** restores it.
- Edits affect the live patch without overwriting a snapshot. Changing steps replaces unsaved edits.
- Delete steps or keep only the current sound.
- Recall steps manually, by clock, or by scan CV.
- Steps include all inner parameters except momentary buttons. Locked and MIDI-mapped parameters are left unchanged during recall, randomize and wiggle.
- Saving the Rack patch preserves both the live parameter values and the snapshots.

Note 1: When you **Eject** the Subpatch, the sequence will be lost. The Subpatch modules keep their current live param values, including any unsaved changes.

Note 2: Steps of a Beekapoo do not include patch assets. A sampler or something could potentially end up with a huge amount of data when creating new sequence steps, so I felt it best to just leave that out.

## Actions CV

A single polyphonic cable is used to control the various functions. A monophonic cable controls only Clock. Missing channels do not repeat the first channel.

| Channel | Action                       |
| ------- | ---------------------------- |
| 1       | Clock                        |
| 2       | Scan: 0–10 V selects a step  |
| 3       | Reset                        |
| 4       | Wiggle exposed params        |
| 5       | Wiggle all Subpatch params   |
| 6       | Randomize exposed params     |
| 7       | Randomize all Subpatch       |
| 8       | Generate new Subpatch        |
| 9       | Grow                         |
| 10      | Wiggle amount                |
| 11      | Wiggle probability           |
| 12      | Randomize amount             |
| 13      | Randomize probability        |
| 14      | Save new sequence step       |
| 15      | Save current sequence step   |
| 16      | Recall current sequence step |

Amount and probability CV add to their knobs: +10 V adds 100 percentage points, negative CV subtracts. The result is limited to 0–100%. At 0 V or with no channel connected, the knob applies unchanged.

Grow and Save New each accept the first rising edge and rearm after one second without a rising edge on their own channel. Edges during that second restart the wait and are discarded. The panel buttons can still be used during the wait.

The snapshot actions apply on the next UI update, using the step active at that time. If they arrive together, Save Current runs before Save New, then Recall.

## Saving and Loading

### Saving

A Beekapoo module can be saved for future use or sharing with the panel's **Save** button or **Quick Save Subpatch** in the three-dot or context menu. This will save as a normal `.vcv` patch file, which will include the Beekapoo instance and all the Subpatch modules.

Files go in `patches/Beek_Presets` in the Rack user folder. The filename uses your custom module name if you have set one, otherwise the generated patch name. Each save makes a new file: `name-1.vcv`, `name-2.vcv`, etc. Existing files are not overwritten. To choose a filename and folder yourself, use **Save Subpatch...** in the three-dot menu.

The file includes internal cables, self-patches, live param values, sequence steps, exposed controls and custom labels. Connections to modules outside the Beekapoo are not included. Assets stored by modules in the Rack patch are included; files referenced elsewhere on your computer are not automatically copied.

### Loading

Use **Load Subpatch…** in the module's right-click menu. This replaces the current Subpatch. The required plugins must be installed.

- A saved Beekapoo `.vcv` file loads its Subpatch and Beekapoo settings, including sequence steps and custom labels.
- Any other `.vcv` patch can be modulized. If it contains Beekapoos, choose one to load, or **Entire patch** to combine them with the other modules.
- A `.vcvs` file loads a saved Rack module selection and its cables.

When importing a patch with VCV Audio or Stoermelder Audio 64 interfaces, choose **Expose** to remove the interfaces and expose their patched connections, or **Keep** to leave them inside the Subpatch. If one interface output feeds several inputs, one exposed input will feed all of them.

## Shortcuts

Hold **~** or **F2** to see the available keyboard shortcuts. To turn off Beekapoo's front-panel shortcuts, use **Plugin settings → Disable keyboard shortcuts** in the module's right-click menu. Edit mode shortcuts still work.

- **Q / W**: wiggle exposed / all. **R / T**: randomize exposed / all.
- **Space**: clock on/off. **Z / X**: previous / next step. **B**: reset.
- **N**: Save new Sequence Step. **S**: save current step. **V**: Recall. **Shift+D**: Delete step.
- **E**: Edit; **E / X** in Edit: Expose; **Esc**: Done.
- **L**: toggle front-panel Lock mode. In Edit: **L** Lock, **P** Panel, **N** New Inside/Outside, **F** Far, **Shift+F** Near.
- **1–9, 0**: exposed buttons. **[ / ]**: switch banks of ten. Hold for momentaries.
