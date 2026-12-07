#pragma once
#include <algorithm>
#include <cstdint>
#include <random>
#include <set>

namespace beekapoo {
struct ExposureDefaults {
  bool inputs = true;
  bool outputs = true;
  int minimumInputs = 0;
  int minimumOutputs = 0;
  std::set<int64_t> excludedModules;
};
struct ExposureCounts {
  int inputs, parameters, outputs;
};
// Targets, not limits: existing boundary connections must always remain
// exposed.
inline ExposureCounts defaultExposureCounts(int modules, std::mt19937& rng) {
  if (modules <= 0) return {0, 0, 0};
  auto between = [&](int low, int high) {
    return std::uniform_int_distribution<int>(low, high)(rng);
  };
  return {between(1, 3), between(3, std::min(16, 3 + modules)), between(1, 3)};
}
}  // namespace beekapoo
