# 2.4.8

- **Father and Son** — Scan, step menus, per-step initialization, themes and column operations.
- **Oh Peas!, Laundry Soup, I Love Cookies** — Undo formula edits.
- **Laundry Soup** — Add Gate Toggle, Trigger and Invert per channel. Compatibility mode for formula errors.
- **Oh Peas!** — Mix Mode with highlighted groups and knob ranges.
- **I Love Cookies** — Visual cleanup.
- **Beekapoo** — Protect hidden wiring and preserve cable order when dragging or deleting.
- **Beekapoo** — Remove Beekapoo commands from original param and jack menus in Edit mode. Hide plugin-added commands on jacks with hidden wiring.
- Add module manuals to the VCV Library.

# 2.4.7

- **Beekapoo** — Preserve PatchMaster mappings on copy and duplicate. Fix clearing internally wired jacks.
- Separate previews from integration tests.

# 2.4.6

- **Portaloof, Custom Blank** — Fix browser crash and missing images after reopening Rack.
- Improve resize cursor stability.
- **Beekapoo** — Improve stability when editing and regenerating subpatches.

# 2.4.5

- **Beekapoo** — Default to 8 HP. Put Edit first in the three-dot menu.
- **Beekapoo** — Fixed missing titles on browser add.
- **Phlooper** — Grouped recording menu actions.
- **Blunch** — Raised logo.

# 2.4.4

- Hide **Create Beekapoo** when unavailable.
- Opt out of **Create Beekapoo** in Plugin settings.

# 2.4.3

New modules:

- **Beekapoo:** Patch Modulizer.  Turn a patch into a module.
- **Phlooper:** Phasing looper.  Plays the same sample at slightly different speeds.
- **Blunch:** Clock generator with text-based "live coding" input.  Sequence complicated clocks.  Fully polyphonic.

Voly Pector:

- Mod-click to edit multiple bands or channels together.

Debug:

- Add all visualization options to the context menu.

Development:

- Build and test the new modules together, including the shared text editor and sequencer language/runtime tests.
- Add cached offscreen module previews for panel development, including Blunch interaction checks. Generated screenshots stay outside source control.

# 2.3.11

VolyPector:

- 16 polyphonic signals, with a compact UI. Edit by signal, or by channel. Triggered randomization/wiggle per channel or signal.

Knoly Pobs:

- Fix saved bipolar main knob values loading as 0 when they were negative

Sloly Pit:

- Add blank routes and randomization defaults

Debug:

- Note name / midi note number mode to display, eg: "Db3" or "F#5 - 43"

Development:

- Add portable vcvmon watcher script
- Static analysis checker scripts, and CI integration

# 2.3.2

Sloly Pit:

- Polyphonic splitter/router, split a poly signal into multiple poly signals

Mely Porge:

- Polyphonic merge / insert / vca utility / comparison utility

Portaloof:

- Draw all sources at full alpha
- Drag/Mouse wheel control
- Blend modes

Debug:

- Add "bars" graphic as optional additional visualization
- Additional visualization settings

Custom Blank:

- gifs continue animating during crossfade
- Slideshow keyboard toggle

Knoly Pobs:

- Add unipolar/bipolar main knob range option

Father & Son:

- Performance improvements

Horse a Doodle Doo:

- "Ch1 triggers all sequences" mode: now emits exact same gates for all channels
- Performance improvements

# 2.2.5

Portaloof: Visual Tranformation Module

Oh Peas!

- Add VCA mode (Unipolar Gain), configurable per-channel

Custom Blank:

- Allow drag & drop image file from filesystem
- show resize handles at module boundaries when hovering pointer
- fix bug when switching gif and animation enabled
- Crossfade for slideshow / image switching

Foly Pace & Stoly Fick Pigure

- Fix bug where randomizing "froze" the module

# 2.1.16

- Code re-org, update build

# 2.1.11

- Horse a Doodle Doo don't randomize the menu params on module randomize

# 2.1.7

- Update build to use plugin build toolchain github actions image
- Toly Pools v2 adds CV values to knob values as is the standard
- Fix Toly Pools v2 crash when disconnecting input cable

# 2.1.1

Toly Pools

- Make a new module with new slug, Toly Pools v2 with better rotation options and behavior
- New Toly Pools v2 has Auto output channels mode by default, and positive/negative rotation
- Deprecate the old Toly Pools. It will still work in old patches, but won't show up in browser

# 2.1.0

Father & Son Patch Sequencer

- changed font to one with license suitable for cardinal

# 2.0.x and before

- a bunch of stuff

# 1.2.0

Laundry Soup

- Fix regression which made patches load incorrectly
- Add right-click options for polyphony
- Move JSON loading to module

Father & Son Patch Sequencer

- Add right-click options for polyphony
