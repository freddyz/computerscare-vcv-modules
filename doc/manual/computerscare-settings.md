![Settings panel](images/panels/computerscare-settings.webp)

Add **Settings** from the module browser. Click **Version** or **Branch** to save the current patch under a new name and keep working in that file. The original stays untouched. For an unnamed patch, Rack asks for the initial filename first.

- **Version** increments the last number. If `take009.vcv` already exists, the next version is `take010.vcv`.
- **Branch** adds a short word. From `take2.vcv` you might get `take2-fox.vcv`. Click **Version** to continue as `take2-fox1.vcv`, or **Branch** again to try a different direction alongside `take2-fox.vcv`.
- **Shift-click Branch** or choose **Save named branch…** to type a word or try another suggestion.
- **Save snapshot** writes the next numbered copy and keeps the current patch open, including its undo history and unsaved changes.

## Versioning preferences

By default, saving a version of `take.vcv` creates `take/take1.vcv`. Settings reuses a matching project folder. If you rename it, keep at least two related patches together so Settings can recognize the folder. Open **… → Versioning** to preview the next filenames and destination.

- **Save location** offers **Patch folder**, **Alongside current patch**, or a shared **Versions subfolder**. Switching locations leaves existing files in place. Settings looks in the current folder, the original folder and nearby patch and Versions folders for related files.
- **Version separator** and **Minimum digits** set the number format. Choose `-v` and three digits to get `Buchla281-v001.vcv`. Existing separators and wider padding carry forward.
- **Branch names** lets you choose built-in words, edit your own list, or turn on **Always ask**. Use 1–48 letters (A–Z) per word. Settings combines words when all single names are taken.

## Global controls

Click **…** or right-click Settings to preview both filenames and change preferences. These settings apply across patches, even after you remove the module.

- **Keyboard shortcuts** lets you enable shortcuts and change each letter. The defaults are **S** for Version, **B** for Branch, **N** for Named branch, **P** for Snapshot and **V** for Browse versions.
- **Keyboard shortcuts → Modifier keys** applies to all five shortcuts. The default is **Cmd+Option** on Mac or **Ctrl+Alt** on Windows and Linux. If a choice conflicts with Rack, change the indicated letter first. For example, reassign Version from **S** before choosing **Cmd+Shift** or **Ctrl+Shift**, which Rack uses with **S** for Save As.
- **Interface → Show save confirmations** briefly shows a badge in the upper left after a version, branch or snapshot is saved.
- **Interface** controls the toolbar and the computerscare logo beside Help. Click the camera to save a snapshot. Use the double chevrons to expand or collapse the toolbar.
- **Beekapoo** controls whether **Create Beekapoo** appears in Rack’s selection menu. See [Beekapoo](computerscare-beekapoo.md).

The toolbar, logo and shortcuts start off. To restore hidden controls, add Settings again.

## Browse versions

Click **Versions** in the toolbar or **Browse versions…** in Settings or the logo menu.

**Tree** groups related files by name. For example, `patchx3-dog5` appears under `patchx3` → `patchx3-dog`. The numbers show save order within a branch. They can't tell you which earlier file you edited. Missing intermediate files appear as groups you can expand.

You can use your own branch words. `take2-blue` belongs to `take2` even if that file is missing. For an unnumbered name like `take-blue`, Settings looks for `take.vcv` or a containing folder named `take`.

**Recent** defaults to most recently modified first. Click **Created** or **Modified** to sort by date. Click again to reverse the order. In Tree, each branch sorts separately. Click **Patch** to restore the default order. Use the search field to find a filename across branches. **Created** and **Modified** come from the filesystem, so copying a file can change its creation date. A dash means the date is unavailable.

Double-click a file or select it and click **Load**. Rack prompts before discarding unsaved changes. Use ↑ and ↓ to select, ← and → to collapse or expand, Enter to load, and Esc to close. **Cmd+F** or **Ctrl+F** focuses search.

**Show in Finder** (Mac) or **Show in Explorer** (Windows) reveals the selected patch. **Open Containing Folder** (Linux) opens its directory.

Browsing and previewing create no files.
