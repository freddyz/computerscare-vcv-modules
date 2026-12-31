![Vatch Persions panel](images/panels/computerscare-vatch-persions.webp)

Save numbered versions of a patch, branch off in different directions and browse your patch history.

Say you've got a patch called `take.vcv` and you're about to hit Randomize on the whole thing. Click **Version** first. Now you're working on `take1.vcv` and you can always go back to `take.vcv`.

## Saving patches

**Version** and **Branch** both switch you to the new file. If you haven't named the patch yet, Rack will ask you for a filename first.

- **Version** increments the last number. If `take009.vcv` already exists, the next version is `take010.vcv`.
- **Branch** adds a short word. From `take2.vcv` you might get `take2-fox.vcv`. Click **Version** to continue as `take2-fox1.vcv`, or **Branch** again to try a different direction alongside `take2-fox.vcv`.
- **Shift-click Branch** or choose **Save named branch…** to type a word or try another suggestion.
- **Copy** saves the next numbered copy and leaves you in the current patch, undo history and all.

## Versioning preferences

Open **Options → Versioning** to see the next filenames and where they'll go. Under **Save location**, choose one of these:

- **Versions subfolder** (default) saves `take1.vcv` in a folder called `Versions` next to `take.vcv`. If you're already in `Versions`, it keeps saving there.
- **Same folder** saves right beside the open patch. No new folders.
- **Project folder** saves `take1.vcv` in `take/`. If you're already in the project folder, it stays there.

Changing this setting leaves your files where they are. If you've got `take4.vcv` in one folder and `take7.vcv` in another, the next version is `take8.vcv` as long as Vatch Persions can see both. Pick another word if a branch name is taken.

- **Version separator** and **Minimum digits** set the number format. Choose `-v` and three digits to get `Buchla281-v001.vcv`. Existing separators and wider padding carry forward.
- **Branch names** lets you choose built-in words, edit your own list, or turn on **Always ask**. Use 1–48 letters (A–Z) per word. Vatch Persions combines words when all single names are taken.

## Global controls

Click **Toolbar** to put the save buttons in Rack. Click **Menu** to show or hide the computerscare logo beside Help. You can remove Vatch Persions from the patch and keep using the toolbar. Click **Options** or right-click the module for the rest of the options. These settings apply to all patches.

- **Keyboard shortcuts** lets you enable shortcuts and change each letter. The defaults are **S** for Version, **B** for Branch, **N** for Named branch, **P** for Save Copy and **V** for Browse versions.
- **Keyboard shortcuts → Modifier keys** applies to all five shortcuts. The default is **Cmd+Option** on Mac or **Ctrl+Alt** on Windows and Linux. If a choice conflicts with Rack, change the indicated letter first. For example, reassign Version from **S** before choosing **Cmd+Shift** or **Ctrl+Shift**, which Rack uses with **S** for Save As.
- **Interface → Show save confirmations** briefly shows a badge in the upper left after a version, branch or copy is saved.
- **Interface** controls the toolbar and the computerscare logo beside Help. Use the double chevrons to expand or collapse the toolbar.
- **Beekapoo** controls whether **Create Beekapoo** appears in Rack’s selection menu. See [Beekapoo](computerscare-beekapoo.md).

The toolbar, logo and shortcuts start off. To restore hidden controls, add Vatch Persions again.

## Browse versions

Click **Browse** on the panel, **Versions** in the toolbar or **Browse versions…** in the logo menu.

**Tree** groups related files by name. For example, `patchx3-dog5` appears under `patchx3` → `patchx3-dog`. The numbers show save order within a branch. They can't tell you which earlier file you edited. Missing intermediate files appear as groups you can expand.

You can use your own branch words. `take2-blue` belongs to `take2` even if that file is missing. For an unnumbered name like `take-blue`, Vatch Persions looks for `take.vcv` or a containing folder named `take`.

**Recent** defaults to most recently modified first. Click **Created** or **Modified** to sort by date. Click again to reverse the order. In Tree, each branch sorts separately. Click **Patch** to restore the default order. Use the search field to find a filename across branches. **Created** and **Modified** come from the filesystem, so copying a file can change its creation date. A dash means the date is unavailable.

Double-click a file or select it and click **Load**. Rack prompts before discarding unsaved changes. Use ↑ and ↓ to select, ← and → to collapse or expand, Enter to load, and Esc to close. **Cmd+F** or **Ctrl+F** focuses search.

**Show in Finder** (Mac) or **Show in Explorer** (Windows) reveals the selected patch. **Open Containing Folder** (Linux) opens its directory.

Browsing and previewing create no files.
