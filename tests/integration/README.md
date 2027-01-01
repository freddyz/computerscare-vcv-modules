# Rack integration tests

Run a single suite from the repository root on macOS. Set `RACK_SOURCE_DIR` to
a built Rack source checkout. The SDK alone lacks the graphical runtime assets.
The test runner uses a hidden GLFW window and isolated scratch data in
`build/integration/<suite>/`. Use `--no-build` to reuse the plugin binary.
For ordinary screenshots see [Module previews](../../scripts/preview/README.md).

```sh
scripts/test-rack.sh window-reopen
scripts/test-rack.sh beekapoo    # requires Fundamental in Rack/plugins
scripts/test-rack.sh blunch
scripts/test-rack.sh phlooper
scripts/test-rack.sh voly-pector
scripts/test-rack.sh shortcuts
scripts/test-rack.sh watcher
scripts/test-rack.sh jacks
```

Each suite may capture diagnostic images. Shared window setup, framebuffer
capture and simulated playback live in `scripts/rack/`. Keep assertions and
third-party plugin setup here.

## Benchmarks

```sh
# Compare editor stepping/rendering cost (excludes PNG writing).
BLUNCH_EDITOR_BENCHMARK=1 scripts/test-rack.sh blunch

# Benchmark Phlooper playback at 3 and 16 loops (no PNG capture).
PHLOOPER_DSP_BENCHMARK=1 scripts/test-rack.sh phlooper --no-build
```

## Interaction checks

Run `scripts/test-rack.sh jacks` to verify that all six shared jack variants load at their expected dimensions. Jack names and artwork are listed in [Jack artwork](../../doc/development/jacks.md).

Blunch’s checks include a two-thread regression for editing, staging,
cancellation, serialization, and Ctrl+Space while real audio callbacks process all
16 channels. A deterministic contention test verifies that the callback never
waits on the GUI and that a queued formula cannot be consumed while the GUI owns
the model. Blunch UI/event/render access uses `BlunchStateLock`; model entry points
use `StateGuard`. Keep direct access to formula maps and runtime programs inside
those guards. The audio callback uses a nonblocking attempt and retains elapsed
clock time when access is deferred.

Blunch editor captures also include `theme-Mauer.png`, `theme-Garnett.png`, `theme-Moss.png`, and `theme-Puckett.png`. These use different channel arrangements to check both overview and detail views. Theme changes are checked against the same caret and viewport geometry.

Voly Pector normally renders just its browser preview. Run `scripts/test-rack.sh voly-pector` to run the keyboard and multi-selection interaction checks and capture their example states.

Blunch's checks also exercise Settings navigation, shared context-menu values, immediate changes, and formula/focus preservation. They capture `settings-root.png`, `settings-playback.png`, `settings-wait.png`, and `settings-splash.png`. Set `BLUNCH_SETTINGS_ANIMATION=1` to export 60 fps transition frames under `settings-animation/`.

Blunch Help is generated from `doc/manual/computerscare-blunch.md` with `python3 scripts/generate-blunch-help.py`. `scripts/dev.sh check` checks that it is current. The Settings fixture compiles every copyable example and checks reader navigation, clipboard copying, and preservation of editor text and selection; it also captures the Help pages.

The Blunch interaction checks include repeat-argument sequences across line/page cycles and resets, plus complete Rack save/reload of per-channel started/stopped states with master Run on or off.

## Beekapoo

Run the full Beekapoo native regression suite with
`scripts/test-rack.sh beekapoo --renderer glfw`. Its full-scene tests need
the hidden GLFW window. Use that backend for focused checks that exercise
cursor or full-scene events too. The full suite includes file import/export, invalid-cable rollback,
custom-label preservation during entire-patch import, and native undo/redo.
These integration checks require a built Rack source checkout and are separate
from `scripts/dev.sh check` and the SDK-only CI tests.

For a sparse Beekapoo print spectrum, render 36 cases (mostly zero to five
exposed controls, including mixed knobs/buttons and empty cases):

```sh
BEEKAPOO_PRINT_SPECTRUM=1 scripts/test-rack.sh beekapoo --scale 3 --output build/integration/beekapoo-print
python3 scripts/preview/make-spectrum-pdf.py build/integration/beekapoo-print output/pdf/beekapoo-spectrum-36.pdf
```

The PDF command requires ReportLab and embeds its bundled Vera fonts. It produces
two Letter pages, 18 layouts per page. Images and the count manifest stay in the
ignored preview directory; no production module code is changed.

For Beekapoo review PDFs, use one page unless requested otherwise. Keep source
module names below each panel; omit HP and parameter/input/output counts.

`BEEKAPOO_KNOBS_ONLY=15 scripts/test-rack.sh beekapoo --no-build` renders
15 labeled knobs across varied patch hashes, values and light/dark backgrounds.
Use `BEEKAPOO_KNOBS_ONLY=1` for the wider 96-knob sheet.

`BEEKAPOO_THEMES=1 scripts/test-rack.sh beekapoo --no-build` renders three
panels in Light and Dark, plus both browser themes. It checks saved overrides,
the shared default, live Rack preference changes, and unchanged parameter
values and positions. Preferences are written only to the preview's scratch
directory.

`BEEKAPOO_FONTS=1 scripts/test-rack.sh beekapoo --no-build` renders both
computerscare fonts with alphabets, numbers, punctuation, four glyph variants
and real label examples in light and dark. It checks equal advances, stable
cached selection, Unicode/whitespace preservation, and native name-field hit
testing. Font sources, profiles and regeneration instructions are under
`scripts/fonts/` and `res/fonts/computerscare/`.

`BEEKAPOO_CHOMP=1 scripts/test-rack.sh beekapoo --no-build` captures the
selection-logo animation in light and dark (idle and hover speed). It checks
header hit testing and stable placement across widths, selection with the
owner included, undo/redo and tooltip cleanup.

`BEEKAPOO_POLYPHONY=1 scripts/test-rack.sh beekapoo --no-build` validates
native input/output polyphony and Eject/Undo persistence, then
renders four different panel widths, alternating light and dark themes.

`BEEKAPOO_LABELS=1 scripts/test-rack.sh beekapoo --no-build` checks compact
input/output label fitting using library names and renders four widths,
alternating light and dark themes.

`BEEKAPOO_REGENERATE=1 scripts/test-rack.sh beekapoo --no-build` checks
exact exposed-control counts (including zero), exterior cable stacks,
generated/custom names, locks and Undo/Redo. Full Beekapoo checks also test
logo-based merging alongside Create Beekapoo, including feedback.

`BEEKAPOO_SECTION_CONTROLS=1 scripts/test-rack.sh beekapoo --no-build` checks
section re-roll/remove actions, locks, stacked cables, self-patches
and Undo/Redo, then renders the hover strips at four widths in light/dark.

`BEEKAPOO_COPY_CABLES=1 scripts/test-rack.sh beekapoo --no-build` checks
native duplication with and without cables, stacked inputs, panel loopbacks,
hidden bridge plugs, Undo/Redo and repair of old phantom connections.

`BEEKAPOO_COPY_MAPPINGS=1 scripts/test-rack.sh beekapoo` checks selection
paste and duplicate with a mapper inside or outside the container. It checks
the serialized slot, live ParamHandle, original binding and Undo/Redo.
Set `BEEKAPOO_MINDMELD_DIR` to a MindMeldModular plugin directory containing
`plugin.json` and `plugin.dylib` to use PatchMaster instead of the fixture.
The runner loads a test copy of the binary and uses the original assets.
It also pastes five PatchMasters twice and checks all 31 mappings to 13
stand-in modules, including target identity, slot, parameter and range.

`BEEKAPOO_CLEAR_EXPOSURES=1 scripts/test-rack.sh beekapoo` compares Everything
with clearing each category. It expects external and panel loopback cables
to keep their jacks, and internal wiring to survive without requiring an
exposed jack. It checks visible faces, saved port counts and Undo/Redo.

`BEEKAPOO_CONTEXT_CHECKS=1 scripts/test-rack.sh beekapoo --no-build`
checks graphics cleanup and recreation for all exposed jack sizes, then tests
window-before-scene shutdown with collapsed, expanded and editing subpatches,
including hovered and dragged resize handles on both sides.

`BEEKAPOO_FEEDBACK=1 scripts/test-rack.sh beekapoo --no-build` checks
four-module processor-only feedback patches, both required Logic/Compare inputs,
and the enabled Clock default using real Fundamental modules. It renders three
generated loops with their Beekapoo panels.

`BEEKAPOO_MODULE_SETS=1 scripts/test-rack.sh beekapoo --no-build` checks
module-set persistence, per-Beek selection, defaults, restricted generation and
growth, preview-only isolation, duplicate handling, missing models, click toggles, automatic
fitting, visible browser ports, local Undo/Redo, and picker interactions. It renders `module-sets.png` and
writes preferences only in the isolated runner's scratch directory.

The module-set checks also cover reserved engine ports without physical jacks,
repeated generation, and rollback after missing input/output widgets, including
already-staged stacked cables and loopbacks.

`BEEKAPOO_EVERYTHING_STRESS=250 scripts/test-rack.sh beekapoo --no-build`
repeatedly regenerates Everything using Fundamental plus installed Bogaudio,
Audible Instruments and Stoermelder binaries. The runner copies the latter three
into its ignored build directory and supplies a device-free MIDI driver. It does
not open hardware or a user patch. It renders `everything-tested-patch.png`.

`RACK_TEST_ASAN=1 BEEKAPOO_CABLE_FUZZ=256 scripts/test-rack.sh beekapoo`
runs seeded patch and menu sequences in a separate AddressSanitizer build
of the runner. The runner includes Beekapoo's source directly. Rack and
external plugin binaries retain their original build flags. To replay one
case set `BEEKAPOO_SEED` to the reported seed and `BEEKAPOO_CABLE_FUZZ=1`.
The normal Beekapoo suite also runs the first seed.

`BEEKAPOO_INPUT_ROUTES=1 scripts/test-rack.sh beekapoo --renderer glfw` checks
overlapping controls, the protected menu fallback, and input routing. It
compares plug and cable order after Shift-click deletion, menu deletion,
completed drops and cancelled drags on mixed stacks.

`BEEKAPOO_CABLE_STATE=1 scripts/test-rack.sh beekapoo --no-build` checks
merge/absorb wiring in both directions, native plug positions and visibility,
stacked polyphonic signals, Edit/Near/Far, Eject, Undo/Redo and reload.
It also checks input minus: unpatched-first removal, self-patch folding,
outside-source protection, locks and native 8vert gain preservation.
Optionally set `BEEKAPOO_MERGE_PATCH` to an extracted `patch.json` to inspect
the reported dangling-cable topology. Device modules are excluded; the source
patch is read only. This capture is written as `merged-panel.png`.

`BEEKAPOO_SHARED_INPUTS=1 scripts/test-rack.sh beekapoo --no-build`
checks Core/stoermelder conversion without custom relays, shared fan-out,
overlapping input destinations, duplicate stacks, four-channel signals,
self-patching, input-minus internalization, silence on unplug/bypass, destination
removal, native and portable save/load, duplication, both merge paths, Eject and
Undo/Redo. It renders a shared-input example and uses the real Fundamental 8vert for output sums and disconnected capture silence.

`BEEKAPOO_SEQUENCE=1 scripts/test-rack.sh beekapoo --no-build` checks native
live controls, initial Step 1/1, explicit Capture/Update/Recall without autosaving,
clock/scan/manual recall, unified locks and legacy migration, MIDI protection,
separate live/saved state on reload, delete/undo, duplicate isolation, clear-to-current,
header step selection and control geometry. It renders light/dark panels.

`BEEKAPOO_SERIALIZATION=1 scripts/test-rack.sh beekapoo --no-build --renderer glfw`
checks that ordinary patch saves and autosaves contain no embedded `contents`,
while portable commands retain the complete Subpatch. It exercises native patch
loading/recovery, old files with stale embedded snapshots, selected-Beek import,
export and module assets, single/multiple sequence steps, clipboard and native
preset menus, selection files, mapper isolation, self-patches, and undo/redo.
Clipboard/preset tests delete the source and clear its undo history before
restoring the copy. The previous clipboard text is restored when the test ends.
The suite runs its remaining groups after a failure and exits nonzero.

The focused suite and full Beek preview also run shared-input and cable-presentation
tests with `contents` removed at reload, covering fan-out, overlapping routes,
merges, signals, plug positions, and Eject. Focus these with
`BEEKAPOO_SHARED_INPUTS=1` or `BEEKAPOO_CABLE_STATE=1` respectively.

`BEEKAPOO_KEYBOARD=1 scripts/test-rack.sh beekapoo --no-build` checks native
momentary/toggle key actions, button-bank release, transport, repeat suppression,
text/browser/menu guards and mapping identity. It renders the actual shortcut
overlay on distinct light and dark panels.

## Rack Pro window lifecycle

Run `scripts/test-rack.sh window-reopen` on macOS with a built Rack source tree. The runner uses hidden GLFW windows and the local plugin build. It keeps the same scene, browser previews, and live panel widgets across three window replacements. It discovers models through plugin registration, so new models participate automatically. The checks include Portaloof effects, backdrop, freeze, and a Custom Blank crossfade. The final preview is in `build/integration/window-reopen/portaloof-reopened.png`.

Use Rack's framebuffer widgets and current window font cache where possible. For custom graphics, release framebuffer wrappers while their context is valid, invalidate every cached handle and capture flag, and forward the context event to children. Recreate resources on first draw. Preserve patch state and decoded data across window changes. Extend `window-reopen.cpp` for behavior that requires specific settings or inputs.
