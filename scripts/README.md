# vcv

Source the CLI in zsh after completion is initialized. Existing profiles that source `vcvmon.zsh` already load it. Start a new shell or reload with:

```zsh
source ~/dev/vcv/computerscare-vcv-modules/scripts/vcvmon.zsh
vcv help
```

Commands work from any directory. The repository defaults to the checkout containing the script. Tab completion covers commands, plugin slugs, presets and local version tags.

## Installed Rack (macOS)

| Command            | Package                                                                      |
| ------------------ | ---------------------------------------------------------------------------- |
| `vcv dist`         | Build the current working tree with the Rack SDK                             |
| `vcv dist 2.4.3`   | Download the specified computerscare release (also accepts `v2.4.3`)         |
| `vcv dist latest`  | Resolve GitHub's latest published release, print its version and download it |
| `vcv dist library` | Install the GitHub release matching the current VCV Library version          |

Each command prepares the package, asks installed Rack to quit, stages the package in its plugin directory, opens Rack through macOS and checks that the process starts. Rack extracts the package on startup and replaces computerscare without a backup. Other installed plugins stay in place. There is no watcher or toolbar in this session. If Rack is waiting on a dialog, dismiss it and retry.

Release installs require `gh` with GitHub API access, `jq` and a compatible Mac Rack 2 package. They verify the GitHub SHA-256 digest when published and check the archive and manifest before quitting Rack. They skip the SDK build. `library` reads the public Rack 2 manifest and stops if the matching GitHub release is unavailable. Rack 1 ZIPs are incompatible. `vcvmon dist` forwards to the same one-shot command.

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

Plugin management uses Python 3.11+ and its standard library. It looks for compiled checkouts in `~/dev/vcv/plugins/` (the `plugins/` folder beside the Rack source directory), then falls back to the installed Mac library. Enabling creates a link in dev Rack's `plugins/` through `.vcv-links/` in the Rack checkout. Existing directories and manual links are fixed. Turning plugins off leaves checkouts, builds and the installed library alone. Changes take effect on the next launch or `vcv rebuild`.

Optional `~/.config/vcv/plugins.toml` entries use plugin slugs. New checkouts default to `~/dev/vcv/plugins/<slug>/`. Set `path` for an existing checkout, `git` for a repository to clone on explicit build, and `subdir` for plugins inside larger repositories. Only build code you trust. The build runs the plugin's Makefile with `RACK_DIR` set to your Rack source checkout. Any additional project-specific dependencies must already be available.

```toml
[plugins]
MyPlugin = { path = "~/dev/MyPlugin" }
```

Optional `~/.config/vcv/presets.toml` sets replace the managed plugin list. Apply one with `vcv preset synthesis`. A missing plugin leaves the current set intact.

```toml
[presets]
synthesis = ["Bogaudio"]
```

## Parallel worktrees

The five worktree names stay fixed when branches change. The primary checkout is `main` (blue). The others are folders under `~/dev/vcv/computerscare-worktrees/` named `alpha` (gold), `bravo` (coral), `charlie` (green) and `delta` (purple). Use `vcv worktrees` to see each branch and path. An asterisk marks the active checkout.

Load the CLI from the primary checkout in each terminal. Quit an older watcher with Q before starting the updated one.

```zsh
source ~/dev/vcv/computerscare-vcv-modules/scripts/vcvmon.zsh
vcv worktrees
vcv dev use alpha
vcv dev
```

With the watcher stopped, `vcv dev use` selects the next launch only. The default is `main`. While running, use another terminal to switch immediately, for example `vcv dev use bravo` or `vcv dev use main`. Save first. Rack restarts on a successful build and retains the watcher pause state. A failed build leaves the previous Rack running. Check `vcv status` for the active checkout. Hover over the colored computerscare logo to see the loaded worktree and branch even when minimized.

Each slot has a visible Rack profile under `~/dev/vcv/vcv-rack-data/<slot>/`, including `main`. Run `vcv data` or `vcv patches` to open its profile or patches folder in Finder. Add a slot to choose another folder, e.g. `vcv patches alpha`. With no slot the commands use the active watcher, then the next launch selection, then main.

Keep the plugin link in `Rack/plugins` pointing to the primary checkout. The watcher mirrors the enabled plugins in each profile and substitutes the selected computerscare checkout. Set `VCV_ROOT` before sourcing the CLI to change the default `~/dev/vcv` root. The installed Rack Pro profile is independent.

Run `npm ci` once per checkout. `vcv build`, `check`, `preview`, `docs` and local `dist` follow the current registered checkout, including subdirectories. Elsewhere they use the configured checkout. Run one build at a time per checkout. Distribution installs into the shared Rack Pro profile and changes the running app.

For standalone UI fixtures use [the preview runner](preview/README.md). In a runner with a Rack scene, include `scripts/rack/patch.hpp` and use `testpatch::add(model, position)`, `testpatch::connect(outputPort, inputPort)` and `testpatch::clear()`. The helpers register both engine objects and widgets. Clearing also resets history.

## Development watcher

`vcv dev` (also `vcvmon`) builds source plugins and Rack, launches dev Rack and watches computerscare. `vcv dev --once` builds and opens dev Rack without watching. `vcv open` launches the existing dev build immediately. Both return to the shell and leave Rack running. Use `vcv pause`, `vcv resume`, `vcv rebuild`, `vcv status` or `vcv logs` from another terminal. Logs append to `vcvmon.log` in the Rack checkout unless `VCVMON_DEV_LOG` is set. `vcv build`, `vcv check` and `vcv preview blunch` run the corresponding project scripts.

Run `npm ci` once with Node 22 or newer. `vcv docs` serves the manual index on localhost and opens a browser. Use `vcv docs blunch` to open a module directly, or add `--no-open` to print the URL without launching a browser. Save a page or image in `manual/` to reload the preview. Missing local links, heading targets and images appear in red. External URLs are not checked. Press Ctrl+C to stop.

The preview approximates VCV Library typography and heading IDs. Run `node --test tests/docs-preview.test.mjs` to check the preview server.

Space pauses/resumes automatic rebuilds, R rebuilds without changing the pause state, and Q quits the watcher and its Rack session. A failed build leaves the current Rack session running. Edits made during a build are picked up on the next scan.

Rack sessions launched by the watcher show a small **vcvmon** toolbar in the upper right after Rack's UI starts, including with an empty patch. It shows Watching, Paused, Changes queued, Building, or Build failed. **Pause/Resume** controls automatic rebuilding; **Rebuild** builds and restarts Rack. The controls do not affect audio transport. Normal Rack launches do not show the toolbar.

Unpausing with queued changes rebuilds and restarts Rack. The toolbar is recreated in the new UI; Beekapoo also checks its attachment directly, so its custom panel does not depend on a browser preview to restore the toolbar. Missing, hidden, or detached toolbars are repaired automatically when computerscare UI steps.

The toolbar uses `VCVMON_CONTROL`, set by the watcher, and small `.status` and `.command` files alongside `VCVMON_PAUSE` (default `/tmp/vcvmon.pause`). Removing the pause file from another terminal also rebuilds queued changes. The terminal keys and toolbar stay in sync. Restart the watcher after updating this script to enable the toolbar in the newly launched Rack session.

For diagnosis, Rack’s log records `vcvmon toolbar attached`, `waiting for Rack UI`, or `inactive: VCVMON_CONTROL is not set` (the last message is dev mode only). A stale heartbeat displays Offline; it does not hide the toolbar.

Defaults can be overridden before running:

```zsh
VCVMON_RACK="$HOME/dev/vcv/Rack"
VCVMON_SDK="$HOME/dev/vcv/Rack-SDK"
VCVMON_APP="/Applications/VCV Rack 2 Pro.app"
VCVMON_USER_DIR="$HOME/Library/Application Support/Rack2"
```

For an older Rack installation or a custom user folder, set `VCVMON_USER_DIR` to that folder. Dist mode currently targets macOS and chooses the native CPU architecture.

Run the isolated watcher tests with `zsh tests/vcv_worktrees_test.zsh`, `zsh tests/vcvmon_test.zsh`, `zsh tests/vcv_cli_test.zsh` and `python3 tests/vcvmon_process_test.py`. These use a temporary fake Rack app and plugin folder and do not touch the installed app.

The toolbar has **Save version**, **Save branch**, and **Options**. Both save actions switch to the new patch and add it to Recent Files.

- **Save version** increments only the trailing number: `horse.vcv` → `horse1.vcv`; `horse2-pig.vcv` → `horse2-pig1.vcv` → `horse2-pig2.vcv`. It uses the highest existing sibling number plus one.
- **Save branch** appends a short animal, plant, tree, geography, or household word: `horse2.vcv` → `horse2-elm.vcv`. From a root branch it creates a sibling: `horse2-pig.vcv` → `horse2-elm.vcv`. Numbered branches keep their full name: `horse2-pig1.vcv` → `horse2-pig1-elm.vcv`. Existing filenames are indexed in one folder scan. If all 150 single words are taken, names concatenate words, such as `horse2-horseflax.vcv`, then longer combinations if needed.
- **Save in patch folder** defaults on. Opening `patchxyz.vcv` and using either action creates `patchxyz/` beside it. All subsequent saves stay in that single folder. Opening `test1.vcv` starts a `test1/` folder; its next numbered save is `test1/test2.vcv`. The original file stays untouched.
- A small `.computerscare-patch-folder.json` marker keeps a folder recognizable after moving or reopening it. Saves within it do not create nested folders. Parent-name associations are no longer needed.
- Turn folder mode off in **Options** to save beside the current file. This preference survives Rack restarts. An unnamed patch first prompts for its initial save; canceling cancels the operation.
