#pragma once
#include "Computerscare.hpp"

namespace computerscare {
namespace shortcuts {
inline bool helpKey(int key, int mods, bool typing = false) {
  mods &= RACK_MOD_MASK;
  return (key == GLFW_KEY_F2 && mods == 0) ||
         (key == GLFW_KEY_GRAVE_ACCENT &&
          (mods == 0 || (!typing && mods == GLFW_MOD_SHIFT)));
}
// Match letter keys, not letters in key names such as Space or Enter.
// Prefer a word's initial, then its first internal match. Return one byte
// index.
inline size_t descriptionLetter(const std::string& keys,
                                const std::string& description) {
  auto lower = [](char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : c;
  };
  auto letter = [&](char c) {
    c = lower(c);
    return c >= 'a' && c <= 'z';
  };
  size_t start = 0;
  while (start < keys.size()) {
    auto end = keys.find(" / ", start);
    auto key = keys.substr(start, end == std::string::npos ? end : end - start);
    bool stripped;
    do {
      stripped = false;
      for (const auto* prefix :
           {"Ctrl/Cmd+", "Ctrl+", "Cmd+", "Mod+", "Shift+", "Alt+", "⇧", "⌘"}) {
        std::string modifier(prefix);
        if (key.compare(0, modifier.size(), modifier) == 0) {
          key.erase(0, modifier.size());
          stripped = true;
          break;
        }
      }
    } while (stripped);
    if (key.size() == 1 && letter(key[0])) {
      for (bool initial : {true, false})
        for (size_t i = 0; i < description.size(); ++i)
          if (lower(description[i]) == lower(key[0]) &&
              (!initial || i == 0 || !letter(description[i - 1])))
            return i;
    }
    if (end == std::string::npos) break;
    start = end + 3;
  }
  return std::string::npos;
}
// Track both keys independently: releasing one must not hide the other.
struct HelpKeys {
  bool grave = false, f2 = false;
  bool event(int key, int mods, int action) {
    if (key != GLFW_KEY_GRAVE_ACCENT && key != GLFW_KEY_F2) return false;
    if (action != GLFW_RELEASE && !helpKey(key, mods)) return false;
    (key == GLFW_KEY_F2 ? f2 : grave) = action != GLFW_RELEASE;
    return true;
  }
  bool any() const { return grave || f2; }
  void clear() { grave = f2 = false; }
};
}  // namespace shortcuts
}  // namespace computerscare
