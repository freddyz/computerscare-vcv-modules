#pragma once

#include "Beekapoo/panel/BeekapooTheme.hpp"

namespace beekapoo {
// UI-only preferences belong to the Rack user, not a patch or module instance.
struct Preferences {
  int defaultTheme = 0, savedDefaultTheme = 0;
  bool startEmpty = false, savedStartEmpty = false;
  bool disablePanelShortcuts = false, savedDisablePanelShortcuts = false;
  bool showCreateBeekapoo = true, savedShowCreateBeekapoo = true;
  int arrangement = 0, savedArrangement = 0;
  bool hideControls = false, savedHideControls = false;
  bool lockExposure = false, savedLockExposure = false;
  std::string path;

  explicit Preferences(std::string path) : path(std::move(path)) {
    json_error_t error;
    auto* root = json_load_file(this->path.c_str(), 0, &error);
    auto* theme = json_object_get(root, "defaultTheme");
    if (json_is_integer(theme))
      defaultTheme = validPanelTheme(json_integer_value(theme));
    savedDefaultTheme = defaultTheme;
    savedStartEmpty = startEmpty =
        json_is_true(json_object_get(root, "startEmpty"));
    savedDisablePanelShortcuts = disablePanelShortcuts =
        json_is_true(json_object_get(root, "disablePanelShortcuts"));
    savedShowCreateBeekapoo = showCreateBeekapoo =
        !json_is_false(json_object_get(root, "showCreateBeekapoo"));
    auto mode = json_integer_value(json_object_get(root, "arrangement"));
    savedArrangement = arrangement = mode >= 0 && mode <= 2 ? int(mode) : 0;
    savedHideControls = hideControls =
        json_is_true(json_object_get(root, "hideControls"));
    savedLockExposure = lockExposure =
        json_is_true(json_object_get(root, "lockExposure"));
    json_decref(root);
  }

  void save() {
    if (defaultTheme == savedDefaultTheme && startEmpty == savedStartEmpty &&
        disablePanelShortcuts == savedDisablePanelShortcuts &&
        showCreateBeekapoo == savedShowCreateBeekapoo &&
        arrangement == savedArrangement && hideControls == savedHideControls &&
        lockExposure == savedLockExposure)
      return;
    auto* root = json_pack("{s:i,s:b,s:b,s:b}", "defaultTheme", defaultTheme,
                           "startEmpty", startEmpty, "disablePanelShortcuts",
                           disablePanelShortcuts, "showCreateBeekapoo",
                           showCreateBeekapoo);
    json_object_set_new(root, "arrangement", json_integer(arrangement));
    json_object_set_new(root, "hideControls", json_boolean(hideControls));
    json_object_set_new(root, "lockExposure", json_boolean(lockExposure));
    std::string temporary = path + ".tmp";
    int result = json_dump_file(root, temporary.c_str(), JSON_INDENT(2));
    json_decref(root);
    if (result == 0 && system::rename(temporary, path)) {
      savedArrangement = arrangement;
      savedHideControls = hideControls;
      savedLockExposure = lockExposure;
      savedDefaultTheme = defaultTheme;
      savedStartEmpty = startEmpty;
      savedDisablePanelShortcuts = disablePanelShortcuts;
      savedShowCreateBeekapoo = showCreateBeekapoo;
    } else {
      system::remove(temporary);
      WARN("Could not save Beekapoo preferences: %s", path.c_str());
    }
  }
};

inline Preferences& preferences() {
  static Preferences value(asset::user("computerscare-beekapoo.json"));
  return value;
}

}  // namespace beekapoo
