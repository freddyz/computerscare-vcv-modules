# Settings

Add **Settings** from the module browser. Click **Version** or **Branch** to save the current patch under a new name and keep working in that file. The original stays untouched. For an unnamed patch, Rack asks for the initial filename first.

- **Version** increments the last number. If `take009.vcv` already exists, the next version is `take010.vcv`.
- **Branch** adds a short word. From `take2.vcv` you might get `take2-fox.vcv`. Click **Version** to continue as `take2-fox1.vcv`, or **Branch** again to try a different direction alongside `take2-fox.vcv`.
- **Shift-click Branch** or choose **Save named branch…** to type a word or try another suggestion.
- **Save snapshot** writes the next numbered copy and keeps the current patch open, including its undo history and unsaved changes.

## Versioning preferences

By default, saving a version of `take.vcv` creates `take/take1.vcv`. Further saves stay in that folder. Open **… → Versioning preferences** to preview the next filenames and destination.

- **Save location** offers **Patch folder**, **Alongside current patch**, or a shared **Versions subfolder**. Switching locations leaves existing files in place. Settings looks in the current folder, the original folder and nearby patch and Versions folders for related files.
- **Version separator** and **Minimum digits** set the number format. Choose `-v` and three digits to get `Buchla281-v001.vcv`. Existing separators and wider padding carry forward.
- **Branch names** lets you choose built-in words, edit your own list, or turn on **Always ask**. Use 1–48 letters (A–Z) per word. Settings combines words when all single names are taken.

## Global controls

Click **…** or right-click Settings to preview both filenames and change preferences. These settings apply across patches, even after you remove the module.

- **Toolbar** shows the save controls in the upper right. Hover over either save button to preview its filename. Use the double chevrons to expand or collapse the toolbar.
- **Show computerscare logo in menu bar** adds a shortcut to this menu beside Help.
- **Enable save shortcuts** turns on **Cmd+Option+S** for Version and **Cmd+Option+B** for Branch on Mac. Use **Ctrl+Alt** on Windows and Linux. Choose a different letter for either action in its shortcut submenu.
- **Create Beekapoo in Rack menus** controls the selection menu entry shared with [Beekapoo](beekapoo.md).

The toolbar, logo and shortcuts start off. To restore hidden controls, add Settings again.

## Browse versions

Click **Versions** in the toolbar or **Browse versions…** in Settings or the logo menu. With shortcuts enabled, press **Cmd+Option+V** on Mac or **Ctrl+Alt+V** on Windows and Linux.

**Tree** groups related files by name. For example, `patchx3-dog5` appears under `patchx3` → `patchx3-dog`. The numbers show save order within a branch. They can't tell you which earlier file you edited. Missing intermediate files appear as groups you can expand.

You can use your own branch words. `take2-blue` belongs to `take2` even if that file is missing. For an unnumbered name like `take-blue`, Settings looks for `take.vcv` or a patch folder that names it as the original.

**Recent** lists the same files by modification time, newest first. Use the search field to find a filename across branches. **Created** and **Modified** come from the filesystem, so copying a file can change its creation date. A dash means the date is unavailable.

Double-click a file or select it and click **Load**. Rack prompts before discarding unsaved changes. Use ↑ and ↓ to select, ← and → to collapse or expand, Enter to load, and Esc to close. **Cmd+F** or **Ctrl+F** focuses search.

**Show in Finder** (Mac) or **Show in Explorer** (Windows) reveals the selected patch. **Open Containing Folder** (Linux) opens its directory.

Browsing and previewing create no files.
