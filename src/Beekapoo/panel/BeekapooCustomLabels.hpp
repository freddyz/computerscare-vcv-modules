#pragma once
#include <jansson.h>

#include <climits>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>

namespace beekapoo {
constexpr int moduleHeadingLabel = 3;

struct LabelKey {
  int64_t module;
  int kind;  // Parameter, input, output, or module heading.
  int index;
  bool operator<(const LabelKey& b) const {
    return std::tie(module, kind, index) < std::tie(b.module, b.kind, b.index);
  }
};
using CustomLabels = std::map<LabelKey, std::string>;
inline json_t* customLabelsJson(const CustomLabels& labels) {
  auto* result = json_array();
  for (const auto& item : labels)
    json_array_append_new(
        result,
        json_pack("{s:I,s:i,s:i,s:s}", "module", json_int_t(item.first.module),
                  "kind", item.first.kind, "index", item.first.index, "name",
                  item.second.c_str()));
  return result;
}
inline CustomLabels readCustomLabels(json_t* array) {
  CustomLabels result;
  for (size_t i = 0; i < json_array_size(array); ++i) {
    auto* item = json_array_get(array, i);
    auto* id = json_object_get(item, "module");
    auto* kind = json_object_get(item, "kind");
    auto* index = json_object_get(item, "index");
    auto* name = json_string_value(json_object_get(item, "name"));
    if (json_is_integer(id) && json_is_integer(kind) &&
        json_is_integer(index) && name && *name &&
        json_integer_value(kind) >= 0 &&
        json_integer_value(kind) <= moduleHeadingLabel &&
        json_integer_value(index) >= 0 && json_integer_value(index) <= INT_MAX)
      result[{json_integer_value(id), int(json_integer_value(kind)),
              int(json_integer_value(index))}] = name;
  }
  return result;
}
}  // namespace beekapoo
