#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <map>
#include <random>
#include <vector>

namespace beekapoo_selection {
// Select a module before selecting one of its controls. Large candidate pools
// get a limited bonus; existing and newly selected controls reduce that bonus.
// Candidates must be distinct and already filtered for eligibility and locks.
template <class T, class Key, class Random>
std::vector<T> parameters(const std::vector<T>& candidates, size_t count,
                          std::map<int64_t, size_t> exposed, Key moduleKey,
                          Random& random) {
  std::map<int64_t, std::vector<T>> groups;
  for (const auto& candidate : candidates)
    groups[moduleKey(candidate)].push_back(candidate);
  std::map<int64_t, double> bonuses;
  for (const auto& group : groups)
    bonuses[group.first] =
        std::sqrt(double(std::min(size_t(16), group.second.size())));
  std::vector<T> result;
  count = std::min(count, candidates.size());
  while (result.size() < count) {
    std::vector<double> weights;
    for (const auto& group : groups)
      weights.push_back(group.second.empty() ? 0.
                                             : bonuses[group.first] /
                                                   (1. + exposed[group.first]));
    auto group = groups.begin();
    std::advance(group, std::discrete_distribution<size_t>(
                            weights.begin(), weights.end())(random));
    auto& pool = group->second;
    size_t index =
        std::uniform_int_distribution<size_t>(0, pool.size() - 1)(random);
    result.push_back(pool[index]);
    pool.erase(pool.begin() + index);
    ++exposed[group->first];
  }
  return result;
}
}  // namespace beekapoo_selection
