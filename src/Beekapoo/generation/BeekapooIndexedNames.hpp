#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "Beekapoo/panel/BeekapooIdentity.hpp"

namespace beekapoo_names {
struct NamePart {
  bool word = false;
  bool choice = false;
  std::vector<NamePart> children;
  uint64_t limit = 0;
  std::string literal, alphabet;
  unsigned length = 0;
  uint64_t minimum = 0, maximum = 0;
  bool number = false;
  std::vector<std::string> values;
};
struct NameFormat {
  std::string id;
  std::vector<NamePart> parts;
  uint64_t limit = 0, capacity = 0, size = 0, stride = 1, offset = 0;
};
struct Mutation {
  std::string from;
  std::vector<std::string> replacements;
};
struct IndexedNames {
  std::vector<std::string> words, blockedWords, blockedFragments;
  std::vector<Mutation> mutations;
  std::vector<NameFormat> formats;
  unsigned mutationPercent = 0;
  uint64_t size = 0;
};
inline uint64_t checkedProduct(uint64_t a, uint64_t b) {
  if (!b || a > std::numeric_limits<uint64_t>::max() / b)
    throw std::runtime_error("Invalid or overflowing naming range");
  return a * b;
}
inline uint64_t partSize(const IndexedNames& config, const NamePart& part) {
  if (!part.children.empty()) {
    uint64_t size = part.choice ? 0 : 1;
    for (const auto& child : part.children) {
      uint64_t n = partSize(config, child);
      if (part.choice) {
        if (n > UINT64_MAX - size)
          throw std::runtime_error("Naming choice overflow");
        size += n;
      } else
        size = checkedProduct(size, n);
    }
    return part.limit ? std::min(size, part.limit) : size;
  }
  if (part.word) return config.words.size();
  if (!part.values.empty()) return part.values.size();
  if (!part.alphabet.empty()) {
    uint64_t n = 1;
    for (unsigned i = 0; i < part.length; ++i)
      n = checkedProduct(n, part.alphabet.size());
    return n;
  }
  if (part.number) return part.maximum - part.minimum + 1;
  return 1;
}
inline uint64_t gcd(uint64_t a, uint64_t b) {
  while (b) {
    uint64_t r = a % b;
    a = b;
    b = r;
  }
  return a;
}
inline uint64_t addModulo(uint64_t a, uint64_t b, uint64_t modulus) {
  return a >= modulus - b ? a - (modulus - b) : a + b;
}
// Portable modular multiplication: no compiler-specific 128-bit integer.
inline uint64_t multiplyModulo(uint64_t a, uint64_t b, uint64_t modulus) {
  uint64_t result = 0;
  a %= modulus;
  while (b) {
    if (b & 1) result = addModulo(result, a, modulus);
    b >>= 1;
    if (b) a = addModulo(a, a, modulus);
  }
  return result;
}
inline bool allowedName(const IndexedNames& config, const std::string& name);
inline void prepareIndexedNames(IndexedNames& config) {
  // Reject unsafe roots before a mutation can disguise their spelling.
  config.words.erase(std::remove_if(config.words.begin(), config.words.end(),
                                    [&](const std::string& word) {
                                      return !allowedName(config, word);
                                    }),
                     config.words.end());
  std::sort(config.words.begin(), config.words.end());
  config.words.erase(std::unique(config.words.begin(), config.words.end()),
                     config.words.end());
  if (config.words.empty() || config.formats.empty() ||
      config.mutationPercent > 100)
    throw std::runtime_error("Empty or invalid indexed naming configuration");
  config.size = 0;
  std::vector<std::string> ids;
  for (auto& format : config.formats) {
    if (format.id.empty() || format.parts.empty() || !format.limit ||
        std::find(ids.begin(), ids.end(), format.id) != ids.end())
      throw std::runtime_error("Invalid naming format");
    ids.push_back(format.id);
    format.capacity = 1;
    for (const auto& part : format.parts)
      format.capacity = checkedProduct(format.capacity, partSize(config, part));
    format.size = std::min(format.limit, format.capacity);
    if (format.size > std::numeric_limits<uint64_t>::max() - config.size)
      throw std::runtime_error("Naming catalogue overflow");
    config.size += format.size;
    uint64_t salt = beekapoo::identityHash(format.id);
    format.stride = beekapoo::mixIdentity(salt, 1) % format.capacity;
    while (gcd(format.stride, format.capacity) != 1)
      format.stride = (format.stride + 1) % format.capacity;
    format.offset = beekapoo::mixIdentity(salt, 2) % format.capacity;
  }
}
inline std::string mutateWord(const IndexedNames& config, std::string word,
                              uint64_t seed) {
  if (seed % 100 >= config.mutationPercent) return word;
  struct Match {
    size_t rule, position;
  };
  std::vector<Match> matches;
  for (size_t r = 0; r < config.mutations.size(); ++r) {
    const auto& rule = config.mutations[r];
    if (rule.from.empty() || rule.replacements.empty()) continue;
    for (size_t at = word.find(rule.from); at != std::string::npos;
         at = word.find(rule.from, at + rule.from.size()))
      matches.push_back({r, at});
  }
  if (matches.empty()) return word;
  auto match = matches[beekapoo::mixIdentity(seed, 3) % matches.size()];
  const auto& rule = config.mutations[match.rule];
  word.replace(match.position, rule.from.size(),
               rule.replacements[beekapoo::mixIdentity(seed, 4) %
                                 rule.replacements.size()]);
  return word;
}
// Nested templates use the same finite rank space as the outer format.
inline std::string renderNamePart(const IndexedNames& config,
                                  const NamePart& part, uint64_t digit,
                                  uint64_t seed) {
  if (!part.children.empty()) {
    if (part.limit) {
      auto unlimited = part;
      unlimited.limit = 0;
      uint64_t capacity = partSize(config, unlimited);
      uint64_t stride =
          beekapoo::mixIdentity(0x74656d706c617465ull, capacity) % capacity;
      while (gcd(stride, capacity) != 1) stride = (stride + 1) % capacity;
      digit = addModulo(multiplyModulo(digit, stride, capacity), capacity / 3,
                        capacity);
    }
    std::string result;
    for (size_t i = 0; i < part.children.size(); ++i) {
      const auto& child = part.children[i];
      uint64_t radix = partSize(config, child);
      if (part.choice && digit >= radix) {
        digit -= radix;
        continue;
      }
      result += renderNamePart(config, child, digit % radix,
                               beekapoo::mixIdentity(seed, i));
      if (part.choice) break;
      digit /= radix;
    }
    return result;
  }
  if (part.word) return mutateWord(config, config.words[digit], seed);
  if (!part.values.empty()) return part.values[digit];
  if (!part.alphabet.empty()) {
    std::string letters(part.length, ' ');
    for (size_t j = part.length; j > 0; --j) {
      letters[j - 1] = part.alphabet[digit % part.alphabet.size()];
      digit /= part.alphabet.size();
    }
    return letters;
  }
  if (part.number) return std::to_string(part.minimum + digit);
  return part.literal;
}
inline std::string indexedNameAt(const IndexedNames& config, uint64_t index,
                                 uint64_t mutationStyle = 0) {
  if (!config.size || index >= config.size)
    throw std::runtime_error("Name index out of range");
  uint64_t original = index;
  for (const auto& format : config.formats) {
    if (index >= format.size) {
      index -= format.size;
      continue;
    }
    uint64_t rank =
        addModulo(multiplyModulo(index, format.stride, format.capacity),
                  format.offset, format.capacity);
    std::string result;
    for (size_t i = 0; i < format.parts.size(); ++i) {
      const auto& part = format.parts[i];
      uint64_t radix = partSize(config, part), digit = rank % radix;
      rank /= radix;
      result += renderNamePart(
          config, part, digit,
          beekapoo::mixIdentity(original,
                                beekapoo::mixIdentity(mutationStyle, i)));
    }
    return result;
  }
  throw std::runtime_error("Invalid naming catalogue");
}
inline bool allowedName(const IndexedNames& config, const std::string& name) {
  if (name.empty() || name.size() > 96) return false;
  std::string joined, token;
  auto blockedToken = [&]() {
    return std::find(config.blockedWords.begin(), config.blockedWords.end(),
                     token) != config.blockedWords.end();
  };
  for (unsigned char c : name) {
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c >= 'a' && c <= 'z') {
      joined += char(c);
      token += char(c);
    } else {
      if (c == '\n' || c == '\r' || blockedToken()) return false;
      token.clear();
    }
  }
  if (blockedToken()) return false;
  for (const auto& fragment : config.blockedFragments)
    if (!fragment.empty() && joined.find(fragment) != std::string::npos)
      return false;
  return true;
}
inline uint64_t namingStyle(const beekapoo::PatchIdentity& identity) {
  return beekapoo::mixIdentity(
      beekapoo::mixIdentity(identity.manufacturerTypes, identity.manufacturers),
      beekapoo::mixIdentity(identity.types, identity.modules));
}
inline std::string indexedName(const IndexedNames& config,
                               const beekapoo::PatchIdentity& identity) {
  if (!config.size) throw std::runtime_error("Empty naming catalogue");
  uint64_t style = namingStyle(identity);
  uint64_t seed = beekapoo::mixIdentity(identity.wiring, style);
  for (unsigned attempt = 0; attempt < 64; ++attempt) {
    uint64_t index = beekapoo::mixIdentity(seed, attempt) % config.size;
    auto result = indexedNameAt(config, index, style);
    if (allowedName(config, result)) return result;
  }
  // Bounded rejection. Preserve the full fingerprint rather than one shared
  // fallback.
  return "Beek " + std::to_string(seed);
}
}  // namespace beekapoo_names
