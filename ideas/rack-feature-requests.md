# VCV Rack feature requests

## 1. Serialization context

Expose the reason for serialization and deserialization to plugins. Distinguish patch save and load, clipboard copy and paste, duplication, preset save and load, and undo and redo. Include options such as Duplicate with cables where relevant. Existing callbacks should keep their default behavior when a plugin does not use the context.

Beekapoo could save member references during an ordinary patch save, package the members for a portable copy, and keep panel-only undo entries small.

## 2. Reference remapping for copied modules

Expose the old-to-new module ID map when Rack duplicates, pastes, or imports a group. Allocate destination IDs before loading plugin data so a plugin can remap its references before it binds to any module. Identify references outside the copied group separately. Provide a completion callback for plugins that need the restored modules and wiring to exist before resolving their references.

This would help parameter mappers and other modules that store references to peers.

## 3. Expander adjacency for hidden module groups

Let a module group retain its own logical Rack grid while its member widgets are hidden or moved out of view. Derive member expander neighbors from the logical positions. Explicit edits to those positions update the neighbors. Hiding, showing, or translating the group preserves them. Ordinary Rack modules keep their existing position-based behavior.

## References

- [Rack module API](https://vcvrack.com/docs-v2/structrack_1_1engine_1_1Module)
- [Rack duplication implementation](https://github.com/VCVRack/Rack/blob/v2/src/app/ModuleWidget.cpp)
- [Rack placement and expander implementation](https://github.com/VCVRack/Rack/blob/v2/src/app/RackWidget.cpp)
