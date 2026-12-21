# vcv

Source the CLI in zsh after completion is initialized. Existing profiles that source `vcvmon.zsh` already load it. Start a new shell or reload with:

```zsh
source ~/dev/computerscare-vcv-modules/scripts/vcvmon.zsh
vcv help
```

Commands work from any directory. The repository defaults to the checkout containing the script. Tab completion covers commands, plugin slugs, presets and local version tags.

## Installed Rack (macOS)

| Command           | Package                                                                      |
| ----------------- | ---------------------------------------------------------------------------- |
| `vcv dist`        | Build the current working tree with the Rack SDK                             |
| `vcv dist 2.4.3`  | Download the specified computerscare release (also accepts `v2.4.3`)         |
| `vcv dist latest` | Resolve GitHub's latest published release, print its version and download it |

Each command prepares the package, asks installed Rack to quit, stages the package in its plugin directory, opens Rack and returns. Rack extracts the package on startup and replaces computerscare without a backup. Other installed plugins stay in place. There is no watcher or toolbar in this session. If Rack is waiting on a dialog, dismiss it and retry.

Release installs require `gh` with GitHub API access, `jq` and a compatible Mac Rack 2 package. They verify the GitHub SHA-256 digest when published and check the archive and manifest before quitting Rack. They skip the SDK build. Rack 1 ZIPs are incompatible. `vcvmon dist` forwards to the same one-shot command.

## Development plugins

```zsh
vcv plugins                   # list fixed, on and off plugins
vcv plugins on Bogaudio
vcv plugins off Bogaudio
vcv plugins build MyPlugin    # explicitly clone if configured, then make
vcv plugins on MyPlugin
vcv plugins reset             # remove only CLI-managed links
vcv preset                    # list named sets
vcv preset minimal            # fixed plugins only
```

Plugin management uses Python 3.11+ and its standard library. It looks for compiled checkouts in `~/dev/VCV-Rack/plugins/` (the `plugins/` folder beside the Rack source directory), then falls back to the installed Mac library. Enabling creates a link in dev Rack's `plugins/` through `.vcv-links/` in the Rack checkout. Existing directories and manual links are fixed. Turning plugins off leaves checkouts, builds and the installed library alone. Changes take effect on the next launch or `vcv rebuild`.

Optional `~/.config/vcv/plugins.toml` entries use plugin slugs. New checkouts default to `~/dev/VCV-Rack/plugins/<slug>/`. Set `path` for an existing checkout, `git` for a repository to clone on explicit build, and `subdir` for plugins inside larger repositories. Only build code you trust. The build runs the plugin's Makefile with `RACK_DIR` set to your Rack source checkout. Any additional project-specific dependencies must already be available.

```toml
[plugins]
MyPlugin = { path = "~/dev/MyPlugin" }
```

Optional `~/.config/vcv/presets.toml` sets replace the managed plugin list. Apply one with `vcv preset synthesis`. A missing plugin leaves the current set intact.

```toml
[presets]
synthesis = ["Bogaudio"]
```

## Development watcher

`vcv dev` (also `vcvmon`) builds source plugins and Rack, launches dev Rack and watches computerscare. Use `vcv pause`, `vcv resume`, `vcv rebuild`, `vcv status` or `vcv logs` from another terminal. Logs append to `vcvmon.log` in the Rack checkout unless `VCVMON_DEV_LOG` is set. `vcv build`, `vcv check` and `vcv preview blunch` run the corresponding project scripts.

Space pauses/resumes automatic rebuilds, R rebuilds without changing the pause state, and Q quits the watcher and its Rack session. A failed build leaves the current Rack session running. Edits made during a build are picked up on the next scan.

Rack sessions launched by the watcher show a small **vcvmon** toolbar in the upper right after Rack's UI starts, including with an empty patch. It shows Watching, Paused, Changes queued, Building, or Build failed. **Pause/Resume** controls automatic rebuilding; **Rebuild** builds and restarts Rack. The controls do not affect audio transport. Normal Rack launches do not show the toolbar.

Unpausing with queued changes rebuilds and restarts Rack. The toolbar is recreated in the new UI; Beekapoo also checks its attachment directly, so its custom panel does not depend on a browser preview to restore the toolbar. Missing, hidden, or detached toolbars are repaired automatically when computerscare UI steps.

The toolbar uses `VCVMON_CONTROL`, set by the watcher, and small `.status` and `.command` files alongside `VCVMON_PAUSE` (default `/tmp/vcvmon.pause`). Removing the pause file from another terminal also rebuilds queued changes. The terminal keys and toolbar stay in sync. Restart the watcher after updating this script to enable the toolbar in the newly launched Rack session.

For diagnosis, Rack’s log records `vcvmon toolbar attached`, `waiting for Rack UI`, or `inactive: VCVMON_CONTROL is not set` (the last message is dev mode only). A stale heartbeat displays Offline; it does not hide the toolbar.

Defaults can be overridden before running:

```zsh
VCVMON_RACK="$HOME/dev/VCV-Rack/Rack"
VCVMON_SDK="$HOME/dev/VCV-Rack/Rack-SDK"
VCVMON_APP="/Applications/VCV Rack 2 Pro.app"
VCVMON_USER_DIR="$HOME/Library/Application Support/Rack2"
```

For an older Rack installation or a custom user folder, set `VCVMON_USER_DIR` to that folder. Dist mode currently targets macOS and chooses the native CPU architecture.

Run the isolated watcher tests with `zsh tests/vcvmon_test.zsh`, `zsh tests/vcv_cli_test.zsh` and `python3 tests/vcvmon_process_test.py`. These use a temporary fake Rack app and plugin folder and do not touch the installed app.

The toolbar has **Save version**, **Save branch**, and **Options**. Both save actions switch to the new patch and add it to Recent Files.

- **Save version** increments only the trailing number: `horse.vcv` → `horse1.vcv`; `horse2-pig.vcv` → `horse2-pig1.vcv` → `horse2-pig2.vcv`. It uses the highest existing sibling number plus one.
- **Save branch** appends a short animal, plant, tree, geography, or household word: `horse2.vcv` → `horse2-elm.vcv`. From a root branch it creates a sibling: `horse2-pig.vcv` → `horse2-elm.vcv`. Numbered branches keep their full name: `horse2-pig1.vcv` → `horse2-pig1-elm.vcv`. Existing filenames are indexed in one folder scan. If all 150 single words are taken, names concatenate words, such as `horse2-horseflax.vcv`, then longer combinations if needed.
- **Save in patch folder** defaults on. Opening `patchxyz.vcv` and using either action creates `patchxyz/` beside it. All subsequent saves stay in that single folder. Opening `test1.vcv` starts a `test1/` folder; its next numbered save is `test1/test2.vcv`. The original file stays untouched.
- A small `.computerscare-patch-folder.json` marker keeps a folder recognizable after moving or reopening it. Saves within it do not create nested folders. Parent-name associations are no longer needed.
- Turn folder mode off in **Options** to save beside the current file. This preference survives Rack restarts. An unnamed patch first prompts for its initial save; canceling cancels the operation.

## Development checks

Helpers for development. The split is between things that work in a sandboxed
environment without the VCV Rack SDK (so an AI agent or a fresh CI runner
can use them) and things that need the SDK installed.

### In a sandbox / agent loop

```sh
scripts/sandbox-check.sh
```

Fast (~5s), no network, no SDK. Catches the kinds of regressions that break
an agent loop:

- `plugin.json` is invalid JSON
- A module slug in `plugin.json` has no matching `createModel<>("slug")`
- A `p->addModel(modelFoo)` refers to an undefined `Model*`
- An `asset::plugin(pluginInstance, "res/foo.svg")` reference points to a
  file that no longer exists
- An SVG or `.vcvm` preset doesn't parse
- A C++ file fails the preprocessor (mismatched `#if`, stray characters,
  bad relative `#include`)

What it does **not** catch: type errors, undefined symbols, link errors.
Those require a real build against the SDK.

Set `CHECK_FMT=1` to also fail on `clang-format` violations (off by default,
since most of the legacy code isn't formatted yet).

### Getting the SDK locally

```sh
scripts/fetch-rack-sdk.sh
export RACK_DIR=$HOME/Rack-SDK
```

The script tries `vcvrack.com` first (canonical SDK with prebuilt deps);
if that's blocked (common in sandboxes), it falls back to cloning the
`VCVRack/Rack@v2` source tree from GitHub. The GitHub fallback is
**headers-only** — `dep/include` is empty because the dep submodules
(nanovg, glfw, glew, …) aren't bundled in the source tarball, so an
actual `make` will fail. Use it for IDE indexing or syntax checks; for
real builds, get the official SDK.

Run `scripts/dev.sh check` to format, build and run tests with the SDK. Use `scripts/dev.sh sandbox` for the SDK-free checks.
