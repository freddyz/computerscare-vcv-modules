#pragma once

#include <algorithm>
#include <array>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

namespace computerscare {
namespace patch_saves {
// Shared naming policy: edit this list to change branch suffixes.
inline const std::array<const char*, 150>& words() {
  static const std::array<const char*, 150> values = {
      {"pig",    "shrew", "fox",    "otter",  "moth",  "hare",   "wren",
       "badger", "mole",  "finch",  "lynx",   "newt",  "stoat",  "owl",
       "yak",    "toad",  "deer",   "bear",   "wolf",  "boar",   "elk",
       "moose",  "mink",  "vole",   "rat",    "mouse", "bat",    "seal",
       "whale",  "shark", "trout",  "carp",   "pike",  "perch",  "bass",
       "crab",   "goat",  "slug",   "snail",  "ant",   "bee",    "wasp",
       "gnat",   "flea",  "horse",  "dove",   "crow",  "rook",   "swan",
       "duck",   "oak",   "ash",    "elm",    "fir",   "pine",   "yew",
       "birch",  "beech", "alder",  "cedar",  "maple", "hazel",  "holly",
       "willow", "aspen", "poplar", "spruce", "larch", "rowan",  "palm",
       "olive",  "apple", "pear",   "plum",   "peach", "cherry", "lemon",
       "lime",   "fig",   "date",   "fern",   "moss",  "reed",   "rush",
       "sedge",  "grass", "clover", "mint",   "sage",  "thyme",  "basil",
       "dill",   "cress", "flax",   "hemp",   "aloe",  "iris",   "rose",
       "lily",   "aster", "cow",    "dog",    "cat",   "hen",    "ram",
       "ewe",    "ox",    "ape",    "gnu",    "emu",   "ibis",   "gull",
       "tern",   "lark",  "teal",   "pond",   "egret", "gecko",  "heron",
       "orca",   "bay",   "cape",   "cove",   "dune",  "fen",    "glen",
       "gulf",   "hill",  "isle",   "lake",   "mesa",  "moor",   "peak",
       "reef",   "vale",  "cup",    "mug",    "bowl",  "fork",   "spoon",
       "pan",    "pot",   "jar",    "lid",    "mop",   "rug",    "lamp",
       "soap",   "comb",  "wick"}};
  return values;
}
struct NumberedStem {
  std::string base, digits;
};
inline NumberedStem splitNumber(const std::string& stem) {
  size_t end = stem.size();
  while (end && stem[end - 1] >= '0' && stem[end - 1] <= '9') --end;
  return {stem.substr(0, end), stem.substr(end)};
}
inline std::string normalizedNumber(const std::string& digits) {
  size_t first = digits.find_first_not_of('0');
  return first == std::string::npos ? "0" : digits.substr(first);
}
inline bool greaterNumber(const std::string& a, const std::string& b) {
  return a.size() != b.size() ? a.size() > b.size() : a > b;
}
inline std::string incrementNumber(std::string digits) {
  for (size_t i = digits.size(); i > 0; --i) {
    if (digits[i - 1] != '9') {
      ++digits[i - 1];
      return digits;
    }
    digits[i - 1] = '0';
  }
  return "1" + digits;
}
inline std::string foldedFilename(std::string name) {
  for (char& c : name)
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  return name;
}
inline bool patchFile(const std::string& name) {
  return name.size() > 4 &&
         foldedFilename(name.substr(name.size() - 4)) == ".vcv";
}
inline bool branchWord(const std::string& word) {
  return !word.empty() &&
         word.find_first_not_of(
             "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") ==
             std::string::npos;
}
inline std::vector<std::string> parseWords(const std::string& text) {
  std::istringstream input(text);
  std::string word;
  std::vector<std::string> values;
  std::unordered_set<std::string> seen;
  while (input >> word) {
    if (!branchWord(word) || word.size() > 48)
      throw std::invalid_argument("Use letters only, up to 48 per word.");
    if (seen.insert(foldedFilename(word)).second) values.push_back(word);
  }
  if (values.empty()) throw std::invalid_argument("Enter at least one word.");
  return values;
}
enum SaveLocation { Project, Alongside, Versions };
struct Options {
  int location = Versions;
  std::string separator;
  int digits = 1;
  bool prompt = false, useCustom = false;
  std::vector<std::string> custom;
  const std::vector<std::string>& vocabulary() const {
    static const std::vector<std::string> defaults(words().begin(),
                                                   words().end());
    return useCustom && !custom.empty() ? custom : defaults;
  }
};
inline const std::array<std::string, 6>& separators() {
  static const std::array<std::string, 6> values = {
      {"", " ", "_", "-", "-v", "_v"}};
  return values;
}
// Keep an existing explicit separator. A preferred separator protects digits
// in the project name (e.g. Buchla281 -> Buchla281-v001).
inline std::string versionSeparator(const NumberedStem& n) {
  if (!n.digits.empty())
    for (auto& sep : separators())
      if (!sep.empty() && n.base.size() > sep.size() &&
          n.base.compare(n.base.size() - sep.size(), sep.size(), sep) == 0)
        return sep;
  return {};
}
inline std::string nextFilename(const std::string& stem,
                                const std::vector<std::string>& existing,
                                const Options& options = {}) {
  auto source = splitNumber(stem);
  if (versionSeparator(source).empty() && !options.separator.empty())
    source = {stem + options.separator, ""};
  std::string highest = normalizedNumber(source.digits);
  size_t width = std::max(source.digits.size(), size_t(options.digits));
  auto prefix = foldedFilename(source.base);
  for (const auto& file : existing) {
    if (!patchFile(file)) continue;
    auto candidate = splitNumber(file.substr(0, file.size() - 4));
    if (foldedFilename(candidate.base) != prefix) continue;
    auto number = normalizedNumber(candidate.digits);
    if (greaterNumber(number, highest)) highest = number;
    if (candidate.digits.size() > number.size())
      width = std::max(width, candidate.digits.size());
  }
  std::string next = incrementNumber(highest);
  if (next.size() < width) next.insert(0, width - next.size(), '0');
  return source.base + next + ".vcv";
}
// A numbered parent is recognizable even if its file is gone. For an
// unnumbered parent require evidence, so "my-project" can stand alone.
using PatchStems = std::unordered_set<std::string>;
inline std::string branchBase(const std::string& stem,
                              const PatchStems& known = {}) {
  auto dash = stem.rfind('-');
  if (dash == std::string::npos || !dash || dash + 1 == stem.size())
    return stem;
  for (size_t i = dash + 1; i < stem.size(); ++i) {
    char c = stem[i];
    if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z')) return stem;
  }
  auto parent = stem.substr(0, dash);
  return (parent.back() >= '0' && parent.back() <= '9') || known.count(parent)
             ? parent
             : stem;
}
// Enumerate single words, then pairs, then triples using the dictionary size.
// Rotate by start so each save can begin with a different word.
template <class Words>
inline std::string branchSuffix(unsigned attempt, unsigned start,
                                const Words& names) {
  std::string suffix;
  for (;;) {
    suffix =
        std::string(names[(attempt % names.size() + start) % names.size()]) +
        suffix;
    if (attempt < names.size()) return suffix;
    attempt = attempt / unsigned(names.size()) - 1;
  }
}
inline std::string branchSuffix(unsigned attempt, unsigned start = 0) {
  return branchSuffix(attempt, start, words());
}
inline std::string branchFilename(const std::string& stem, unsigned attempt,
                                  unsigned start = 0) {
  return branchBase(stem) + "-" + branchSuffix(attempt, start) + ".vcv";
}
class BranchCandidates {
  std::string prefix;
  std::unordered_set<std::string> occupied;
  unsigned attempt = 0, start;

 public:
  BranchCandidates(const std::string& stem,
                   const std::vector<std::string>& existing, unsigned start = 0)
      : start(start) {
    PatchStems known;
    occupied.reserve(existing.size() + 1);
    for (const auto& name : existing) {
      auto folded = foldedFilename(name);
      occupied.insert(folded);
      if (name.size() > 4 && folded.compare(name.size() - 4, 4, ".vcv") == 0)
        known.insert(name.substr(0, name.size() - 4));
    }
    prefix = branchBase(stem, known) + "-";
    // The current root may still be outside the newly created save folder.
    occupied.insert(foldedFilename(stem + ".vcv"));
  }
  std::string named(const std::string& word) const {
    if (!branchWord(word) || word.size() > 48)
      throw std::invalid_argument("Enter a word of 1 to 48 letters.");
    auto name = prefix + word + ".vcv";
    if (name.size() > 255)
      throw std::invalid_argument("Branch filename too long.");
    if (occupied.count(foldedFilename(name)))
      throw std::invalid_argument("That branch already exists.");
    return name;
  }
  std::string next(const Options& options = {}) {
    for (;;) {
      std::string name = prefix +
                         branchSuffix(attempt++, start, options.vocabulary()) +
                         ".vcv";
      if (name.size() > 255) return {};
      if (!occupied.count(foldedFilename(name))) return name;
    }
  }
};
}  // namespace patch_saves
}  // namespace computerscare
