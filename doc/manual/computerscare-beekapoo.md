![Beekapoo panel](images/panels/computerscare-beekapoo.webp)

Turn a section of a patch into a module. Cables going into or out of the selection are exposed on the Beekapoo front panel.

Say you have an oscillator patched into a filter, and you keep copying the two of them from patch to patch. Select them both, right-click and choose **Create Beekapoo**. Click the eye, turn on **Expose**, click the cutoff knob and hit **Done**. Now you've got a little 8 HP oscillator with a filter knob. Hit **Save** to use it in another patch.

The original modules are still there, with all the same cable connections. Beekapoo merely hides them from view. There is no additional latency introduced by Modulizing a section of a patch.

To hide the command, uncheck **Plugin settings → Show "Create Beekapoo" in Rack menus**.

## Editing the Subpatch

Click the eye or press **E**. Use **Adjust** to play with the modules, **Expose** to put their controls on the front panel and **Lock** to keep certain knobs where you left them.

- **P** shows or hides the Beekapoo panel.
- **N** switches whether new modules go inside or outside the Subpatch.
- **F** moves the Subpatch out of the way. **Shift+F** brings it back near the Beekapoo.
- **Esc** finishes editing.

Choose **Eject Subpatch** in the three-dot or right-click menu to return all Subpatch modules to the main rack and remove the Beekapoo.

More modules can be added to a Beekapoo's Subpatch, just select another set of modules and click the chomping Beekapoo logo to add the selection to that Subpatch.

To return specific modules to the main rack, select them in Edit mode, right-click the selection, and choose **Beekapoo → Remove selected members**.

**Plugin settings → Start new Beekapoos empty** skips generation when adding from the browser. When creating from a selection, it exposes only patched inputs and outputs, with no params.

## Exposing Controls

In Edit mode, turn on **Expose** and click a param or jack to toggle its exposure on the front panel. Jacks connected to the rest of the rack stay exposed. You can also right-click a front-panel control and choose **Unexpose**.

When a jack has hidden wiring, Beekapoo omits extra commands from the original module’s jack menu to protect those connections.

Use **+** to expose another control, **−** to remove one, and dice to re-roll the exposed controls. Patched jacks stay exposed.

**Simplify exposed ports** in the three-dot menu gets rid of the extra unpatched jacks and leaves the knobs alone.

Use **Clear exposed...** in the three-dot menu to clear **Params**, **Inputs**, **Outputs**, or **Everything**. Jacks patched on the front panel stay exposed. Clearing a jack leaves its internal cables connected.

Use **Lock exposure** in the three-dot menu to hide the front-panel section controls that appear on hover. You can still expose controls in Edit mode.

Right-click a param or jack on the front panel and choose **Rename control** to change its front-panel label. In a layout grouped by module, the param and jack menus also offer **Rename module**.

## Use with modules that map parameters

Existing mappings keep working when you move a module into Beekapoo. You can leave the mapping module outside and keep the mapped params hidden.

To copy or duplicate the setup, select the mapping module and Beekapoo together. With MindMeld PatchMaster, the copied controls map to the copied Subpatch. Other mapping modules may need to be remapped.

## Front Panel

The panel can be resized by dragging the handles on either side of the module. The params and jacks will re-arrange and re-size themselves to fit. The generated module title and visual look is completely determined by the manufacturers, modules, and internal cables of the Subpatch. So, the same patch will always have the same generated name. A name you enter yourself is kept until you clear it.

Right-click and choose **Panel arrangement**.

- **By control type** puts the params together, the inputs together and the outputs together.
- **Parameters by module** gives each module its own group of params. Inputs and outputs are still grouped by type.
- **All controls by module** puts each module's jacks in with its knobs and buttons.

**Hide Beekapoo controls** makes more room for exposed controls.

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

### Module sets

If you keep getting oscillators you don't like, make a set with just the ones you do. In Edit mode open **Module sets**. Choose **New…** or **Duplicate…**, click modules in either list to add or remove them, then **Save**. Check **Default for new Beeks** if you want to start with this set every time.

## Parameter Sequencing

Get a sound you like and press **N** over the front panel. Now you have two copies of that sound and you're on step 2. Change a few knobs and press **S**. Use **Z** and **X** to go back and forth between the two sounds.

- **N** adds a step. **S** updates the current step. **V** recalls it. Changing steps throws out any changes you haven't saved to the step.
- **Delete** removes the current step. **Clear all sequence steps** keeps just the current sound.
- Each step remembers all the params in the Subpatch, even the ones you can't see, except momentary buttons. Recall skips locked and MIDI-mapped params.
- Saving the Rack patch saves the sequence and whatever the knobs happen to be set to at the time.

Pick a step in **Sequencer**, or patch a clock into the jack at the top. With the clock enabled and **Scan** off (the default), each pulse advances one step. To pick steps with CV, put 0–10 V on channel 2. **Continuous** follows the voltage. **Clocked** reads it when channel 1 gets a pulse.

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
- **Shift+N** generates a new Subpatch. **Shift+S** quick saves it.
- **E**: Edit. **E / X** in Edit: Expose; **Esc**: Done.
- **L**: toggle front-panel Lock mode. In Edit: **L** Lock, **P** Panel, **N** New Inside/Outside, **F** Far, **Shift+F** Near.
- **1–9, 0**: exposed buttons. **[ / ]**: switch banks of ten. Hold for momentaries.
