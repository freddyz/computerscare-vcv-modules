# Beekapoo

**Patch Modulizer**

Turn a section of a patch into a module. Modulize a working patch by selecting its modules and choosing **Create Beekapoo** from the right-click context menu. Cables going into or out of the selection are exposed on the Beekapoo front panel.

To hide the command, uncheck **Plugin settings → Show "Create Beekapoo" in Rack menus**.

The original modules are still there, running their DSP exactly as before, with all the same internal and external cable connections. Beekapoo merely hides them from view. There is no additional latency introduced by Modulizing a section of a patch.

New Beekapoos start at 8 HP. Click the eye button on the panel or choose **Edit Subpatch** from the three-dot menu.

Choose **Eject Subpatch** in the three-dot or right-click menu to return all Subpatch modules to the main rack and remove the Beekapoo.

More modules can be added to a Beekapoo's Subpatch, just select another set of modules and click the chomping Beekapoo logo to add the selection to that Subpatch.

In **Expose** or **Lock** while editing, click **Done** to return to Edit. Click **Done** on the Edit toolbar to finish editing.

Beekapoo is hidden in the module browser while editing a subpatch.

To return specific modules to the main rack, select them in Edit mode, right-click the selection, and choose **Beekapoo → Remove selected members**.

Under **Plugin settings**, choose the panel arrangement, control visibility, and exposure lock for new Beekapoos. Each Beekapoo can override these settings independently.

**Plugin settings → Start new Beekapoos empty** skips generation when adding from the browser. When creating from a selection, it exposes only patched inputs and outputs, with no params.

## Exposing Controls

In Edit mode, turn on **Expose** and click a param or jack to toggle its exposure on the front panel. Jacks connected to the rest of the rack stay exposed. **Expose** and **Unexpose** are also in each control's Beekapoo menu.

Use **+** to expose another control, **−** to remove one, and dice to re-roll the exposed controls. Re-rolling a module block keeps the same number of controls from that module. Patched jacks stay in their slots during a re-roll.

Use **Clear exposed...** in the three-dot menu to clear **Params**, **Inputs**, **Outputs**, or **Everything**. Jacks patched on the front panel stay exposed. Clearing a jack leaves its internal cables connected.

Use **Lock exposure** in the three-dot menu to hide the front-panel section controls that appear on hover. You can still expose controls in Edit mode.

## Panel arrangement

Choose **Panel arrangement** in the three-dot menu.

- **By control type** groups all params together, with separate sections for inputs and outputs.
- **Parameters by module** gives each module its own block of params. Jacks stay in the input and output sections.
- **All controls by module** puts each module’s params and jacks in the same block.
- **Custom** lets you mix params from different modules in your own blocks. Jacks stay separate.

All four views share the same exposed controls and control names. The two module views also share their block and param order.

### Arrange/Rename

Press **A** on the panel or in Edit mode. Drag a control to either edge of another to insert it before or after. Drop on the center to swap. Drag a block by its heading or any empty space inside it. **Esc** cancels a drag. **Done** finishes arranging.

Under **Labels**, set the maximum text size for module headings and for params and jacks. Long names wrap or shrink to fit. **Reset custom labels** restores the original names.

Click a label to rename it. Outside Arrange/Rename, right-click a param or jack for **Rename control** or, in either module view, **Rename module**. **Tab** and **Shift+Tab** save and move to the next or previous label. You can also click another control, including the original in Edit mode (**E**). **Use calculated name** clears the custom label.

### Panel appearance

- **Control styles > Theme** sets matching knobs and switches for the whole panel. Each theme has small, medium, large and huge variants. **Auto** uses the generated artwork. Pick a style in the rename dialog to override it. **Panel** follows the panel setting.
- **Control styles > Knob finish** sets the panel default. **Auto** contrasts with the block behind each knob. Choose **Light** or **Dark** to keep a finish. Override it in the knob’s menu or rename dialog. **Panel** follows the default.
- **Labels > Repeated controls** sets how matching params share a label. Choose **Individual** for separate labels or **Unnumbered** to drop the numbers. You can change this for one group in the dialog.
- **Hide** frees the label space. **Labels > Show hidden labels** brings them back.
- Click a block heading in Arrange/Rename to pick a color. To edit the six **Custom** colors, enter a hex color under **Control styles > Custom palette** and press **Enter**. Existing blocks keep their colors.

Each view saves its layout. Resizing the panel or changing the exposed controls can move things. To give a block more or less room, choose **Block size on repack**, then **Repack**. This leaves the knob size settings alone.

### Param size

Right-click a knob or button and choose **Size**. In Arrange/Rename, **Shift+scroll** changes the size under the pointer.

In the rename dialog, choose **Auto** or set the control size to **Small**, **Medium**, **Large**, or **Huge**. Pick a size and press **Tab** to move on. Sizes take effect immediately. A control keeps its size across views. Tight spaces limit how big a control can get.

### Custom blocks

Custom starts with a copy of **Parameters by module**. Drag a param to another block or onto **+ New block**. You can also right-click a param and choose **Move to new block**. Click the heading to name the block. Moving the last param out removes the block.

Click **+ New block** to start with an empty block. Drop a param into it or right-click it and choose **Remove empty block**.

Newly exposed params go into **Other** unless you use the **+** on a specific block.

Adding or removing a param leaves the other blocks in place when there’s room. Choose **Repack blocks** to resize the blocks around their current params. This keeps their names and order.

Switching views keeps your blocks. **Reset custom layout** replaces them with a fresh copy of **Parameters by module**. **Reset panel order** restores automatic ordering in the other three views.

## Use with modules that map parameters

Existing mappings keep working when you move a module into Beekapoo. You can leave the mapping module outside and keep the mapped params hidden.

To copy or duplicate the setup, select the mapping module and Beekapoo together. With MindMeld PatchMaster, the copied controls map to the copied Subpatch. Other mapping modules may need to be remapped.

## Front Panel

The panel can be resized by dragging the handles on either side of the module. The params and jacks will re-arrange and re-size themselves to fit. The generated module title and visual look is completely determined by the manufacturers, modules, and internal cables of the Subpatch. So, the same patch will always have the same generated name. A name you enter yourself is kept until you clear it.

**Hide Beekapoo controls** hides the action strip to make more room for exposed controls.

Click buttons with multiple options to cycle through their values.

## Randomization and patch generation

More controls appear as the panel gets wider. The module's right-click menu has **Random ranges** for adjusting all four range and probability settings.

- **Wiggle exposed / Wiggle all**: move params a random amount up or down from their current values.
- **Randomize exposed / Randomize all**: choose new param values. Exposed affects only the front-panel controls; All affects the Subpatch modules. All respects the modules' own randomization behavior.
- **Range**: Wiggle and Randomize have separate range knobs. At 100%, Wiggle moves a param by up to 20% of its full range in either direction. Randomize at 100% uses the full range; reducing it scales the result toward zero, or the nearest allowed value to zero.
- **Probability**: the chance that each param will be changed. Wiggle and Randomize have separate probability knobs.
- **Generate new Subpatch**: replace the Subpatch with a randomly generated one, using the selected module set. Module sets are shared between all Beekapoos; each Beekapoo chooses which set to use.
- **Grow**: add a cable or module to the existing Subpatch.

Locked and MIDI-mapped params are not wiggled or randomized. Lock params or whole modules in Edit mode, or press **L** over the front panel to lock exposed params. With locks present, Generate new Subpatch varies and grows the unlocked parts instead of replacing the Subpatch.

## Parameter Sequencing

Save parameter snapshots and recall them manually or with a clock. Steps change parameter values, not modules or cables.

- With one step, Beek is a live patch. Save new Sequence Step starts a sequence with two copies of the current sound.
- Click the step counter in the header to choose a step.
- **Save new Sequence Step** adds a snapshot. **Update** replaces the current snapshot. **Recall** restores it.
- Edits affect the live patch without overwriting a snapshot. Changing steps replaces unsaved edits.
- **Delete** removes the current step. **Clear all sequence steps** keeps only the current sound.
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

Amount and probability CV add to their knobs: +10 V adds 100 percentage points. The result is limited to 0–100%.

Triggers on channels 8 and 9 wait until menus close and drags end. Repeated triggers on the same channel count once during that wait.

Grow and Save New triggers require one second without a rising edge before they can trigger again. The panel buttons work during this wait.

## Saving and Loading

### Saving

Use **Save** on the panel or **Quick Save Subpatch** in the menu to save a `.vcv` patch containing the Beekapoo and its Subpatch modules.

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
