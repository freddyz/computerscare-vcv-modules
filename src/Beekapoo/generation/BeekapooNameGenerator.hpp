#pragma once
#include <cstdint>
#include <exception>
#include <stdexcept>
#include <string>

#include "Beekapoo/panel/BeekapooIdentity.hpp"
#include "BeekapooIndexedNames.hpp"
#include "Blunch/BlunchRandomProgram.hpp"

namespace beekapoo_names {
struct Configuration {
  blunch::random_program::Catalogue catalogue;
  IndexedNames indexed;
};
inline std::string name(const Configuration& config,
                        const beekapoo::PatchIdentity& identity,
                        std::string* error = nullptr) {
  if (error) error->clear();
  try {
    return indexedName(config.indexed, identity);
  } catch (const std::exception& e) {
    if (error) *error = e.what();
  }
  return "Beek " + std::to_string(identity.wiring);
}
inline unsigned topologySeed(uint64_t hash) {
  return unsigned(hash ^ (hash >> 32));
}
inline std::string fallback(unsigned entropy) {
  return "Beek " + std::to_string(entropy % 1000);
}
// Pure generation: no Rack, file access, global RNG, or logging.
inline std::string name(const blunch::random_program::Catalogue& catalogue,
                        unsigned entropy, std::string* error = nullptr) {
  if (error) error->clear();
  try {
    auto result = blunch::random_program::expandTemplate(catalogue,
                                                         "(ref name)", entropy);
    if (!result.empty() && result.size() <= 96 &&
        result.find('\n') == std::string::npos)
      return result;
  } catch (const std::exception& e) {
    if (error) *error = e.what();
  }
  return fallback(entropy);
}
inline std::string topologyName(
    const blunch::random_program::Catalogue& catalogue, uint64_t hash) {
  return name(catalogue, topologySeed(hash));
}
}  // namespace beekapoo_names
