#include <cassert>
#include <fstream>
#include <iostream>
#include <string>
#include <set>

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
  auto config = testBeekNameConfiguration();
  std::vector<std::string> modules = {"VCV\x1fVCO\x1f" "Fundamental/VCO", "VCV\x1fVCO\x1f" "Fundamental/VCO",
                                     "VCV\x1fVCF\x1f" "Fundamental/VCF", "VCV\x1fVCF\x1f" "Fundamental/VCF"};
  std::vector<beekapoo::StyleCable> cables = {{0,0,2,0},{1,0,3,0},{2,0,0,1}};
  auto identity = beekapoo::patchIdentity(modules, cables);
  std::string error;
  auto generated = beekapoo_names::name(config, identity, &error);
  assert(error.empty() && generated == beekapoo_names::name(config, identity));
  std::reverse(cables.begin(), cables.end());
  assert(generated == beekapoo_names::name(config, beekapoo::patchIdentity(modules, cables)));
  // Reorder instances and remap both cable ends: no IDs or positions enter names.
  std::swap(modules[0], modules[2]);
  for (auto& cable : cables) {
    if (cable.from == 0 || cable.from == 2) cable.from = 2 - cable.from;
    if (cable.to == 0 || cable.to == 2) cable.to = 2 - cable.to;
  }
  assert(generated == beekapoo_names::name(config, beekapoo::patchIdentity(modules, cables)));
  auto& indexed = config.indexed;
  assert(indexed.words.size() > 20000 && indexed.formats.size() >= 16);
  for (const char* word : {"benign", "hog", "sow", "pig", "oink", "porcine", "canter", "foal"})
    assert(std::find(indexed.words.begin(), indexed.words.end(), word) != indexed.words.end());
  for (const char* word : {"bigot", "bigoted", "bigotry", "bigots", "cockle", "impales"})
    assert(!beekapoo_names::allowedName(indexed, word));
  // A choice of sequences enumerates each nested recipe without collisions.
  auto nested = indexed;
  nested.words = {"oak", "elm"}; nested.mutationPercent = 0;
  beekapoo_names::NamePart word; word.word = true;
  beekapoo_names::NamePart suffix; suffix.values = {"A", "B"};
  beekapoo_names::NamePart sequence; sequence.children = {word, suffix};
  beekapoo_names::NamePart choice; choice.choice = true; choice.children = {word, sequence};
  beekapoo_names::NameFormat nestedFormat;
  nestedFormat.id = "nested-test"; nestedFormat.parts = {choice}; nestedFormat.limit = 100;
  nested.formats = {nestedFormat}; beekapoo_names::prepareIndexedNames(nested);
  assert(nested.size == 6);
  std::set<std::string> expansions;
  for (uint64_t i=0; i<nested.size; ++i) expansions.insert(beekapoo_names::indexedNameAt(nested,i));
  assert((expansions == std::set<std::string>{"oak","elm","oakA","oakB","elmA","elmB"}));
  nested.formats[0].parts[0].limit = 3;
  beekapoo_names::prepareIndexedNames(nested); expansions.clear();
  for (uint64_t i=0; i<nested.size; ++i) expansions.insert(beekapoo_names::indexedNameAt(nested,i));
  assert(nested.size == 3 && expansions.size() == 3);
  uint64_t start = 0;
  for (const auto& format : indexed.formats) {
    assert(format.size > 0 && format.size <= format.capacity);
    assert(beekapoo_names::gcd(format.stride, format.capacity) == 1);
    auto first = beekapoo_names::indexedNameAt(indexed, start);
    auto last = beekapoo_names::indexedNameAt(indexed, start + format.size - 1);
    assert(!first.empty() && !last.empty());
    assert(first.find('/') == std::string::npos && last.find('/') == std::string::npos);
    start += format.size;
  }
  assert(start == indexed.size);
  // Syllabic names are encoded from letters; no people-name dictionary required.
  auto phonetic = indexed;
  auto syllable = std::find_if(phonetic.formats.begin(), phonetic.formats.end(),
      [](const beekapoo_names::NameFormat& f) { return f.id == "syllable-pair"; });
  assert(syllable != phonetic.formats.end());
  auto syllableFormat = *syllable;
  phonetic.formats = {syllableFormat};
  beekapoo_names::prepareIndexedNames(phonetic);
  for (uint64_t i = 0; i < 100; ++i) {
    auto value = beekapoo_names::indexedNameAt(phonetic, i);
    assert(value.size() == 10 && value[5] == ' ');
    const std::string vowels = "aeiou", consonants = "bcdfghjklmnprstvwxyz";
    assert(value[0] >= 'A' && value[0] <= 'Z' && value[6] >= 'A' && value[6] <= 'Z');
    for (size_t pos : {size_t(1),size_t(3),size_t(7),size_t(8)}) assert(vowels.find(value[pos]) != std::string::npos);
    for (size_t pos : {size_t(2),size_t(4),size_t(9)}) assert(consonants.find(value[pos]) != std::string::npos);
  }
  // Imported blocked roots must not slip through after letter mutation.
  auto rootFilter = indexed;
  rootFilter.words = {"safe", "badword"};
  rootFilter.blockedFragments = {"badword"};
  beekapoo_names::prepareIndexedNames(rootFilter);
  assert(rootFilter.words.size() == 1 && rootFilter.words[0] == "safe");

  // The single-word range has one recipe per word, not an inflated branch weight.
  assert(indexed.formats.front().size == indexed.words.size());
  assert(indexed.formats.front().size * 1000 < indexed.size);
  auto plain = indexed;
  plain.mutationPercent = 0;
  std::set<std::string> bare;
  for (size_t i = 0; i < plain.words.size(); ++i)
    bare.insert(beekapoo_names::indexedNameAt(plain, i));
  assert(bare.size() == plain.words.size());
  // Modular permutation must not overflow or merge indices.
  assert(beekapoo_names::multiplyModulo(UINT64_MAX - 1, UINT64_MAX - 1, UINT64_MAX) == 1);
  for (uint64_t modulus = 1; modulus < 40; ++modulus)
    for (uint64_t a = 0; a < 40; ++a)
      for (uint64_t b = 0; b < 40; ++b)
        assert(beekapoo_names::multiplyModulo(a, b, modulus) == (a*b)%modulus);
  bool threw = false;
  try { beekapoo_names::indexedNameAt(indexed, indexed.size); }
  catch (const std::exception&) { threw = true; }
  assert(threw);
  auto filtered = indexed;
  filtered.blockedWords = {"pond"};
  filtered.blockedFragments = {"badword"};
  assert(!beekapoo_names::allowedName(filtered, "POND4"));
  assert(!beekapoo_names::allowedName(filtered, "baD-WoRd"));
  assert(beekapoo_names::allowedName(filtered, "pondweed"));
  assert(!beekapoo_names::allowedName(indexed, "FU-CK"));
  assert(beekapoo_names::allowedName(indexed, "class"));
  // Mutation is computed and can create a forbidden word: filter the final spelling.
  filtered.words = {"pond"};
  filtered.blockedWords.clear();
  filtered.formats.resize(1);
  filtered.mutationPercent = 100;
  filtered.mutations.clear();
  beekapoo_names::Mutation mutation;
  mutation.from = "pond"; mutation.replacements = {"badword"};
  filtered.mutations.push_back(mutation);
  beekapoo_names::prepareIndexedNames(filtered);
  assert(beekapoo_names::indexedNameAt(filtered, 0) == "badword");
  auto fallback = beekapoo_names::indexedName(filtered, identity);
  assert(fallback.find("Beek ") == 0);
  assert(fallback == beekapoo_names::indexedName(filtered, identity));
  auto other = identity; other.wiring ^= 1234;
  assert(fallback != beekapoo_names::indexedName(filtered, other));
  for (uint64_t seed = 0; seed < 20000; ++seed) {
    auto changed = identity;
    changed.wiring = beekapoo::mixIdentity(seed, 5);
    auto result = beekapoo_names::name(config, changed, &error);
    assert(error.empty() && beekapoo_names::allowedName(indexed, result));
    assert(result == beekapoo_names::name(config, changed));
  }
  other = identity;
  identity.wiring = 1; other.wiring = 1ull << 32;
  assert(beekapoo_names::name(config, identity) != beekapoo_names::name(config, other));
  config.indexed.size = 0;
  assert(beekapoo_names::name(config, identity, &error) == "Beek 1" && !error.empty());
  std::cout << "Beek names: baseline, indexed boundaries, permutations, topology ordering, mutations and filtering passed\n";
}
