#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace blunch {
namespace random_program {

struct Choice {
  double weight;
  std::string text;
  Choice(double weight, const std::string& text) : weight(weight), text(text) {}
};

// Independent of Rack and the clock grammar; usable by other program
// generators.
struct Catalogue {
  std::map<std::string, std::vector<Choice>> definitions;
  std::string startup, randomize;
};

// Throws std::runtime_error on invalid expressions or expansion limits.
std::string expandTemplate(const Catalogue& catalogue, const std::string& text,
                           unsigned int entropy);
// Separate stream for consumers with a full-width fingerprint. The original
// entry point retains its exact output for existing Blunch recipes.
std::string expandTemplate64(const Catalogue& catalogue,
                             const std::string& text, uint64_t entropy);

}  // namespace random_program
}  // namespace blunch
