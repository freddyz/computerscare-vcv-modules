#pragma once
#include "../Computerscare.hpp"
namespace cssettings {
struct Preferences {
  bool recent = false;
  bool toolbar = false, logo = false, shortcuts = false, minimal = false,
       folderMode = true;
  int versionKey = GLFW_KEY_S, branchKey = GLFW_KEY_B;
  bool enabled() const { return toolbar || logo || shortcuts; }
};
extern Preferences prefs;
void loadLegacyPreferences();
bool installed();
void installTools();
void showVersions();
const char* revealLabel();
void revealPatch(const std::string& path, bool directory = false);
void appendPreferences(ui::Menu*);
void addToggle(ui::Menu*, const std::string&, bool&);
}  // namespace cssettings
