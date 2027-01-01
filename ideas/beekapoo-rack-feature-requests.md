# VCV Rack feature requests

## 1. Serialization context

Expose the reason for serialization and deserialization to plugins. Distinguish patch save and load, clipboard copy and paste, duplication, preset save and load, and undo and redo. Include options such as Duplicate with cables where relevant. Existing callbacks should keep their default behavior when a plugin does not use the context.

Beekapoo could save member references in patches, package members for portable copies and keep panel-only undo entries small. Sample players could decide when to bundle audio files.

## 2. Reference remapping for copied modules

Expose the old-to-new module and cable ID maps for duplication, paste and selection import. Allocate module IDs before loading plugin data and distinguish references outside the copied group. MIDI Map, parameter sequencers and Beekapoo could reconnect to the copies without accidentally controlling the originals.

Notify plugins when a patch or selection has finished loading so mappers and group modules can resolve references once all modules and cables exist.

## 3. Expander adjacency for hidden module groups

Let a module group retain its own logical Rack grid while its member widgets are hidden or moved out of view. Derive member expander neighbors from the logical positions. Explicit edits to those positions update the neighbors. Hiding, showing, or translating the group preserves them. Ordinary Rack modules keep their existing position-based behavior.

## 4. Cable interaction and deletion

Let plugins exclude individual cables from native dragging, cloning and deletion independently of visibility. Beekapoo could protect internal wiring on stacked jacks without temporarily removing plugs from Rack’s widget lists. Routing and patch management modules could also use an undoable delete-by-ID action to remove a specific cable even if the stack changes.

## 5. Native menu commands

Give commands stable, untranslated IDs and let plugins request a standard jack menu without custom extensions. Beekapoo and workflow tools could identify actions across languages and menu layouts, and keep custom disconnect commands away from private wiring.

## 6. Group operations and mirrored jacks

Let modules declare which companions and internal cables travel with a selection. Subpatches and expander chains could then use Rack’s native copy and undo operations. Separate display ports from engine endpoints so mirrored panels can draw and handle cables at an exposed jack while preserving the original connection.

## References

- [Rack module API](https://vcvrack.com/docs-v2/structrack_1_1engine_1_1Module)
- [Rack duplication implementation](https://github.com/VCVRack/Rack/blob/v2/src/app/ModuleWidget.cpp)
- [Rack placement and expander implementation](https://github.com/VCVRack/Rack/blob/v2/src/app/RackWidget.cpp)
