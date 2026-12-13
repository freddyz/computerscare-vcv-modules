#pragma once
#include <jansson.h>

#include <iomanip>
#include <sstream>

#include "Beekapoo/panel/BeekapooIdentity.hpp"

namespace beekapoo {
// Increment when the planner or initialization algorithm changes. JSON recipe
// edits are identified separately by rulesHash. This record is internal only.
constexpr int generatorVersion = 3;
inline std::string generationHash(uint64_t value) {
  std::ostringstream out;
  out << std::hex << std::setfill('0') << std::setw(16) << value;
  return out.str();
}
struct GenerationRecord {
  int version = 0;
  std::string rulesHash, originalTopologyHash;
  json_t* toJson() const {
    if (version <= 0) return nullptr;
    return json_pack("{s:i,s:s,s:s}", "version", version, "rulesHash",
                     rulesHash.c_str(), "originalTopologyHash",
                     originalTopologyHash.c_str());
  }
  static GenerationRecord fromJson(json_t* root) {
    GenerationRecord result;
    auto* version = json_object_get(root, "version");
    auto* rules = json_string_value(json_object_get(root, "rulesHash"));
    auto* topology =
        json_string_value(json_object_get(root, "originalTopologyHash"));
    if (json_is_integer(version) && json_integer_value(version) > 0 &&
        json_integer_value(version) <= INT32_MAX && rules && topology) {
      result.version = int(json_integer_value(version));
      result.rulesHash = rules;
      result.originalTopologyHash = topology;
    }
    return result;
  }
};
}  // namespace beekapoo
