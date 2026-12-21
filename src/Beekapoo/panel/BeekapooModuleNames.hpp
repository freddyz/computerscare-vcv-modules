#pragma once
#include <jansson.h>

#include <map>
#include <string>

namespace beekapoo {
// Display names only. Keys are plugin/model slugs, never labels or
// fingerprints.
struct ModuleNames {
  std::map<std::pair<std::string, std::string>, std::string> names;
  explicit ModuleNames(json_t* root) {
    if (!json_is_object(root)) return;
    const char* brand;
    json_t* modules;
    json_object_foreach(root, brand, modules) {
      if (!json_is_object(modules)) continue;
      const char* model;
      json_t* label;
      json_object_foreach(modules, model, label) {
        const char* text = json_string_value(label);
        if (text && *text) names[{brand, model}] = text;
      }
    }
  }
  std::string lookup(const std::string& brand, const std::string& model,
                     const std::string& fallback) const {
    auto it = names.find({brand, model});
    return it == names.end() ? fallback : it->second;
  }
};
}  // namespace beekapoo
