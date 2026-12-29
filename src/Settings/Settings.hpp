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
inline std::string shortcutName(int letter) {
#ifdef ARCH_MAC
  return std::string("⌘⌥") + char(letter);
#else
  return std::string("Ctrl+Alt+") + char(letter);
#endif
}
struct Preferences {
  bool recent = false;
  bool toolbar = false, logo = false, shortcuts = false, minimal = false;
  computerscare::patch_saves::Options naming;
  int versionKey = GLFW_KEY_S, branchKey = GLFW_KEY_B;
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
