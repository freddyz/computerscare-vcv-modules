#include <cassert>
#include <fstream>
#include <iostream>
#include <string>

#include "Beekapoo/generation/BeekapooNameGenerator.hpp"

int main() {
  auto catalogue = testBeekNameCatalogue();
  std::ifstream baseline("tests/fixtures/beekapoo-names-before.tsv");
  assert(baseline);
  unsigned seed;
  std::string expected;
  int count = 0;
  while (baseline >> seed) {
    baseline.get();
    std::getline(baseline, expected);
    assert(beekapoo_names::name(catalogue, seed) == expected);
    ++count;
  }
  assert(count == 40);
  for (unsigned i = 0; i < 10000; ++i) {
    auto old = blunch::random_program::expandTemplate(catalogue, "(ref name)", i);
    assert(beekapoo_names::name(catalogue, i) == old);
    uint64_t hash = uint64_t(i) * 0x9e3779b97f4a7c15ull;
    assert(beekapoo_names::topologyName(catalogue, hash) ==
           beekapoo_names::name(catalogue, unsigned(hash ^ (hash >> 32))));
  }
  for (const auto& invalid : {std::string(), std::string(97, 'x'), std::string("a\nb"), std::string("(ref missing)")}) {
    blunch::random_program::Catalogue broken;
    broken.definitions["name"].emplace_back(1., invalid);
    assert(beekapoo_names::name(broken, 1042) == "Beek 42");
  }
  std::cout << "Beek names: 40 frozen outputs, 10000 seed comparisons, topology folding and fallbacks passed\n";
}
