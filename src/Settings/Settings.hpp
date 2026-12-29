#pragma once
#include "../Computerscare.hpp"
#include "../PatchSaveNaming.hpp"
namespace cssettings {
// The cross-build SDK predates Rack's key command helpers. Prefer the
// printed letter on Latin layouts and the physical key otherwise.
template <class Event>
inline bool matchesLetter(const Event& e, int letter, int modifiers) {
  if ((e.mods & RACK_MOD_MASK) != modifiers) return false;
  if (e.keyName.size() == 1)
    return e.keyName[0] == letter || e.keyName[0] == letter + ('a' - 'A');
  return e.key == letter;
}
struct ModifierChoice {
  const char* id;
  int mask;
  const char* label;
};
// Persist semantic names, since Rack's primary modifier varies by platform.
constexpr ModifierChoice modifierChoices[] = {
#ifdef ARCH_MAC
    {"primary-alt", RACK_MOD_CTRL | GLFW_MOD_ALT, "⌘⌥"},
    {"primary-shift", RACK_MOD_CTRL | GLFW_MOD_SHIFT, "⌘⇧"},
    {"alt-shift", GLFW_MOD_ALT | GLFW_MOD_SHIFT, "⌥⇧"},
    {"primary-alt-shift", RACK_MOD_CTRL | GLFW_MOD_ALT | GLFW_MOD_SHIFT, "⌘⌥⇧"},
    {"control-command", GLFW_MOD_CONTROL | GLFW_MOD_SUPER, "⌃⌘"},
    {"control-option", GLFW_MOD_CONTROL | GLFW_MOD_ALT, "⌃⌥"},
#else
    {"primary-alt", RACK_MOD_CTRL | GLFW_MOD_ALT, "Ctrl+Alt"},
    {"primary-shift", RACK_MOD_CTRL | GLFW_MOD_SHIFT, "Ctrl+Shift"},
    {"alt-shift", GLFW_MOD_ALT | GLFW_MOD_SHIFT, "Alt+Shift"},
    {"primary-alt-shift", RACK_MOD_CTRL | GLFW_MOD_ALT | GLFW_MOD_SHIFT,
     "Ctrl+Alt+Shift"},
#endif
};
inline std::string shortcutName(ModifierChoice mods, int letter) {
  std::string name = mods.label;
#ifndef ARCH_MAC
  name += "+";
#endif
  return name + char(letter);
}
inline const char* rackConflict(int mask, int key) {
  if (mask == (RACK_MOD_CTRL | GLFW_MOD_SHIFT)) {
    switch (key) {
      case GLFW_KEY_A:
        return "Deselect all";
      case GLFW_KEY_D:
        return "Duplicate with cables";
      case GLFW_KEY_O:
        return "Revert";
      case GLFW_KEY_S:
        return "Save as";
      case GLFW_KEY_Z:
        return "Redo";
    }
  }
  return nullptr;
}
enum Shortcut {
  SaveVersion,
  SaveBranch,
  NamedBranch,
  Snapshot,
  Browse,
  ShortcutCount
};
using ShortcutKeys = std::array<int, ShortcutCount>;
constexpr ShortcutKeys defaultKeys = {
    {GLFW_KEY_S, GLFW_KEY_B, GLFW_KEY_N, GLFW_KEY_P, GLFW_KEY_V}};
struct Preferences {
  bool recent = false;
  bool confirmations = true;
  bool toolbar = false, logo = false, shortcuts = false, minimal = false;
  computerscare::patch_saves::Options naming;
  ShortcutKeys keys = defaultKeys;
  ModifierChoice modifiers = modifierChoices[0];
  std::string conflict(ModifierChoice choice) const {
    for (int k : keys)
      if (auto* action = rackConflict(choice.mask, k))
        return shortcutName(choice, k) + " (Rack: " + action + ")";
    return {};
  }
  std::string binding(int index) const {
    return shortcutName(modifiers, keys[index]);
  }
  std::string hint(Shortcut command, const char* fallback = "") const {
    return shortcuts ? binding(command) : fallback;
  }
  bool enabled() const { return toolbar || logo || shortcuts; }
};
extern Preferences prefs;
void loadLegacyPreferences();
bool installed();
void installTools();
void showVersions();
void showBranchEditor(bool vocabulary);
void appendVersionPreferences(ui::Menu*);
const char* revealLabel();
void revealPatch(const std::string& path, bool directory = false);
void appendPreferences(ui::Menu*);
void addToggle(ui::Menu*, const std::string&, bool&);
}  // namespace cssettings
