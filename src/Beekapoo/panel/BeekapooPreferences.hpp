#pragma once

#include "Beekapoo/panel/BeekapooTheme.hpp"

namespace beekapoo {
// UI-only preferences belong to the Rack user, not a patch or module instance.
struct Preferences {
  int defaultTheme = 0, savedDefaultTheme = 0;
  bool startEmpty = false, savedStartEmpty = false;
  bool disablePanelShortcuts = false, savedDisablePanelShortcuts = false;
  bool showCreateBeekapoo = true, savedShowCreateBeekapoo = true;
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
    json_decref(root);
  }

  void save() {
    if (defaultTheme == savedDefaultTheme && startEmpty == savedStartEmpty &&
        disablePanelShortcuts == savedDisablePanelShortcuts &&
        showCreateBeekapoo == savedShowCreateBeekapoo)
      return;
    auto* root = json_pack("{s:i,s:b,s:b,s:b}", "defaultTheme", defaultTheme,
                           "startEmpty", startEmpty, "disablePanelShortcuts",
                           disablePanelShortcuts, "showCreateBeekapoo",
                           showCreateBeekapoo);
    std::string temporary = path + ".tmp";
    int result = json_dump_file(root, temporary.c_str(), JSON_INDENT(2));
    json_decref(root);
    if (result == 0 && system::rename(temporary, path)) {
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
