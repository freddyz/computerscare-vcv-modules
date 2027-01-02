# Module previews

Run from the repository checkout:

```sh
scripts/preview-module.sh phlooper
# Oh Peas! with columns 1–3 summed, two pairs summed, and no patched outputs
scripts/preview-module.sh ohpeas-mix
```

This builds the plugin and, when needed, a small development runner, then renders the **real module widget** with Rack's OpenGL/NanoVG framebuffer renderer. It does not start the Rack application, open an audio device, load a patch, or change your Rack settings. By default it uses a windowless macOS CGL context, including Apple’s software renderer when GPU access is unavailable. Rack does not need to be running, and no desktop window or display-server connection is required. Use `--renderer glfw` to select the previous hidden-window backend for graphics comparisons.

The default output is `build/previews/phlooper/`, already excluded from Git by the repository's `build` rule. Seven PNGs show the empty module, four-loop playback, sixteen-loop playback, a zoomed region, overdubbing, muted playback with per-channel controls hidden, and a mute/solo background comparison. Audio is generated and recorded through the module's real processing code. The runner uses isolated scratch storage under the output directory.

```sh
# Render Vatch Persions and test patch saves, menu bar, toolbar and shortcuts.
scripts/preview-module.sh vatch-persions --controls

# Use any full module slug from plugin.json for its browser panel.
scripts/preview-module.sh computerscare-knolypobs --browser

# Include Rack rails and background for manual images (00-rack.png).
scripts/preview-module.sh blunch --browser --rack

# Render the Debug manual triptych with 1 HP between panels.
scripts/preview-module.sh debug-modes

# Render Blunch using its actual browser widget.
scripts/preview-module.sh blunch

# Render only the exact null-module browser preview.
scripts/preview-module.sh --browser

# Skip the plugin build; reuse the runner when its dependencies are unchanged.
scripts/preview-module.sh --no-build

# Increase resolution or save elsewhere.
scripts/preview-module.sh --scale 3 --output /tmp/phlooper-previews
```

`RACK_SOURCE_DIR` can select a built Rack source checkout containing `libRack.dylib`, `include/`, `dep/include/`, and `res/`. Otherwise the script uses `RACK_DIR`, or `~/dev/VCV-Rack/Rack`. If `RACK_DIR` points at the SDK, it looks for the adjacent `Rack` source checkout because the SDK does not include system artwork/fonts. The current runner supports macOS.

The `--browser` option renders only `00-browser.png`, using the exact null-module widget created by Rack’s module browser. Its loop count and region controls are randomized once per widget, with a randomly shifted and stretched speech waveform shared across rows, plus random input/output meter levels and Time/Length/Speed and transport choices. Per-loop controls are hidden in browser previews. It does not construct a DSP module.

Edit `../rack/playback.hpp` to change the preview scenarios. The runner includes the module implementation so fixtures can use its real parameters and processing without adding preview-only behavior to the shipped plugin. The plugin, runner, and Rack library must have matching architectures and compatible Rack versions. This tool deliberately uses Rack's internal rendering APIs and may need adjustment when upgrading Rack.

To replace the baked waveform, generate a local synthetic voice recording and convert it to 16-bit PCM first:

```sh
say -v Samantha -o /tmp/browser-speech.aiff 'A little space. Then another phrase, with a few quiet words. Stop.'
afconvert -f WAVE -d LEI16 /tmp/browser-speech.aiff /tmp/browser-speech.wav
python3 scripts/preview/generate-browser-waveform.py /tmp/browser-speech.wav
```

Only the small extrema table is included in the plugin. Audio files and preview images remain local.

The window helper derives preview-only window construction and teardown from the matching Rack source tree. It keeps Rack’s private layout and NanoVG/font loading intact, creates an offscreen CGL context by default, and services deferred UI callbacks through the Core Foundation run loop. The optional GLFW backend retains a hidden native window. It writes generated code only under ignored `build/previews/`, and never edits the Rack checkout.

Regenerate screenshots whenever requested; do not serve older captures. The compiled runner remains cached for fast renders.

For jack-style comparisons, browser previews also support `mely-porge`, `voly-pector`, and `laundry-soup`.

Group and menu captures use a hidden GLFW window for native window dimensions. Use `scripts/preview-module.sh groups` to render the current family, basic polyphonic utilities, advanced polyphonic utilities, and visualization modules. The family is checked against all non-hidden entries in `plugin.json`. The utility groups use real offline patches and Rack cables. Portaloof processes a fresh capture of the displayed modules. No audio device or existing patch is opened. Generated files stay in `build/previews/groups/`; put instructional images in `doc/manual/images/`.

Edit manuals in `doc/manual/`. Put GitHub-only module shots in `doc/manual/images/panels/` and use a standalone Markdown image on its own line. Both `vcv docs` and `make dist` omit these images. Rack supplies its own panel above the manual. The root `manual/` directory is generated during packaging.

For interaction tests, window recreation, stress cases and benchmarks see
[Rack integration tests](../../tests/integration/README.md). For example,
`scripts/preview-module.sh beekapoo` needs only this plugin and Rack.
`scripts/test-rack.sh beekapoo` also loads Fundamental and exercises the subpatch.

## Printable context menus

Capture each real module panel beside its actual main context menu, with light
menu backgrounds for printing:

```sh
scripts/print-context-menus.py                              # all modules
scripts/print-context-menus.py beekapoo                     # one module
scripts/print-context-menus.py phlooper blunch voly-pector   # a subset
scripts/print-context-menus.py --list                       # accepted module names
```

Use `--output output/pdf/selected-menus.pdf` to choose a filename and
`--no-build` to reuse the built plugin. Full slugs and quoted display names also
work. `--captures DIR` selects the scratch PNG directory; `--assemble-only`
rebuilds the PDF from those captures without rerunning Rack. The capture set must
match the requested modules.

The default output is `output/pdf/computerscare-context-menus.pdf`. All includes
the hidden legacy Toly Pools, marked as such. Shared Rack commands appear once,
and submenu arrows remain collapsed. Captures use fresh default module instances
and do not invoke menu actions or touch the live patch. Light colors apply only
to the isolated renderer.

Requires the macOS preview dependencies above, plus Python `reportlab` and
`Pillow`. If those are absent from the selected Python, the script can use an
installed Codex bundled Python runtime; otherwise it reports the install command.
