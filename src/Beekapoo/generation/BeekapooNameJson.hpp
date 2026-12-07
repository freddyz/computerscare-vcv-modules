#pragma once
#include <jansson.h>

#include <cmath>

#include "BeekapooNameGenerator.hpp"

namespace beekapoo_names {
inline blunch::random_program::Catalogue catalogueFromJson(json_t* data) {
  blunch::random_program::Catalogue catalogue;
  const char* key;
  json_t* value;
  json_object_foreach(json_object_get(data, "words"), key, value) {
    for (size_t i = 0; i < json_array_size(value); ++i) {
      auto* word = json_string_value(json_array_get(value, i));
      if (word && *word) catalogue.definitions[key].emplace_back(1., word);
    }
  }
  json_object_foreach(json_object_get(data, "definitions"), key, value) {
    if (auto* text = json_string_value(value))
      catalogue.definitions[key].emplace_back(1., text);
  }
  auto* patterns = json_object_get(data, "patterns");
  for (size_t i = 0; i < json_array_size(patterns); ++i) {
    auto* pattern = json_array_get(patterns, i);
    auto* text = json_string_value(json_object_get(pattern, "template"));
    double weight = json_number_value(json_object_get(pattern, "weight"));
    if (text && std::isfinite(weight) && weight > 0)
      catalogue.definitions["name"].emplace_back(weight, text);
  }
  return catalogue;
}
inline std::vector<std::string> nameStrings(json_t* values) {
  if (!json_is_array(values))
    throw std::runtime_error("Expected naming string array");
  std::vector<std::string> result;
  for (size_t i = 0; i < json_array_size(values); ++i) {
    const char* value = json_string_value(json_array_get(values, i));
    if (!value || !*value) throw std::runtime_error("Invalid naming string");
    result.emplace_back(value);
  }
  return result;
}
inline uint64_t nameInteger(json_t* value) {
  if (!json_is_integer(value) || json_integer_value(value) < 0)
    throw std::runtime_error("Invalid naming integer");
  return uint64_t(json_integer_value(value));
}
inline NamePart parseNamePart(json_t* part, json_t* templates, unsigned depth,
                              unsigned& budget) {
  if (depth > 16 || !budget)
    throw std::runtime_error("Naming template cycle or expansion limit");
  --budget;
  NamePart parsed;
  if (json_is_string(part))
    parsed.literal = json_string_value(part);
  else if (json_is_object(part)) {
    unsigned kinds = unsigned(json_object_get(part, "template") != nullptr) +
                     unsigned(json_object_get(part, "sequence") != nullptr) +
                     unsigned(json_object_get(part, "choice") != nullptr) +
                     unsigned(json_is_true(json_object_get(part, "word"))) +
                     unsigned(json_object_get(part, "values") != nullptr) +
                     unsigned(json_object_get(part, "alphabet") != nullptr) +
                     unsigned(json_object_get(part, "min") != nullptr);
    if (kinds != 1) throw std::runtime_error("Ambiguous naming part");
    if (json_object_get(part, "template")) {
      const char* ref = json_string_value(json_object_get(part, "template"));
      auto* definition = ref ? json_object_get(templates, ref) : nullptr;
      if (!definition) throw std::runtime_error("Unknown naming template");
      parsed = parseNamePart(definition, templates, depth + 1, budget);
    } else if (json_object_get(part, "sequence") ||
               json_object_get(part, "choice")) {
      parsed.choice = json_object_get(part, "choice") != nullptr;
      auto* children =
          json_object_get(part, parsed.choice ? "choice" : "sequence");
      if (!json_is_array(children) || !json_array_size(children) ||
          json_array_size(children) > 32)
        throw std::runtime_error("Invalid nested naming template");
      for (size_t i = 0; i < json_array_size(children); ++i)
        parsed.children.push_back(parseNamePart(json_array_get(children, i),
                                                templates, depth + 1, budget));
      if (auto* limit = json_object_get(part, "limit")) {
        parsed.limit = nameInteger(limit);
        if (!parsed.limit)
          throw std::runtime_error("Empty naming template range");
      }
    } else if (json_is_true(json_object_get(part, "word")))
      parsed.word = true;
    else if (json_object_get(part, "values")) {
      parsed.values = nameStrings(json_object_get(part, "values"));
      if (parsed.values.empty())
        throw std::runtime_error("Empty naming choices");
    } else if (json_object_get(part, "alphabet")) {
      const char* alphabet =
          json_string_value(json_object_get(part, "alphabet"));
      if (!alphabet || !*alphabet)
        throw std::runtime_error("Empty naming alphabet");
      parsed.alphabet = alphabet;
      uint64_t length = nameInteger(json_object_get(part, "length"));
      if (!length || length > 16)
        throw std::runtime_error("Invalid letter count");
      parsed.length = unsigned(length);
    } else {
      parsed.number = true;
      parsed.minimum = nameInteger(json_object_get(part, "min"));
      parsed.maximum = nameInteger(json_object_get(part, "max"));
      if (parsed.maximum < parsed.minimum)
        throw std::runtime_error("Reversed naming range");
    }
  } else
    throw std::runtime_error("Invalid naming part");
  return parsed;
}
inline Configuration configurationFromJson(json_t* data) {
  Configuration result;
  result.catalogue = catalogueFromJson(data);
  auto* indexed = json_object_get(data, "indexed");
  if (nameInteger(json_object_get(indexed, "version")) != 1)
    throw std::runtime_error("Unsupported naming version");
  auto& config = result.indexed;
  const char* key;
  json_t* value;
  json_object_foreach(json_object_get(data, "words"), key, value) {
    auto words = nameStrings(value);
    config.words.insert(config.words.end(), words.begin(), words.end());
  }
  auto extra = nameStrings(json_object_get(indexed, "extraWords"));
  config.words.insert(config.words.end(), extra.begin(), extra.end());
  config.blockedWords = nameStrings(json_object_get(indexed, "blockedWords"));
  config.blockedFragments =
      nameStrings(json_object_get(indexed, "blockedFragments"));
  uint64_t percent = nameInteger(json_object_get(indexed, "mutationPercent"));
  if (percent > 100) throw std::runtime_error("Invalid mutation probability");
  config.mutationPercent = unsigned(percent);
  auto* replacements = json_object_get(indexed, "mutationReplacements");
  if (!json_is_object(replacements))
    throw std::runtime_error("Expected mutation rules");
  json_object_foreach(replacements, key, value) {
    Mutation mutation;
    mutation.from = key;
    mutation.replacements = nameStrings(value);
    if (mutation.from.empty() || mutation.replacements.empty())
      throw std::runtime_error("Empty mutation rule");
    config.mutations.push_back(mutation);
  }
  auto* formats = json_object_get(indexed, "formats");
  if (!json_is_array(formats))
    throw std::runtime_error("Expected naming formats");
  for (size_t i = 0; i < json_array_size(formats); ++i) {
    auto* entry = json_array_get(formats, i);
    NameFormat format;
    const char* id = json_string_value(json_object_get(entry, "id"));
    if (!id) throw std::runtime_error("Missing naming format id");
    format.id = id;
    format.limit = nameInteger(json_object_get(entry, "limit"));
    auto* parts = json_object_get(entry, "parts");
    if (!json_is_array(parts) || json_array_size(parts) > 32)
      throw std::runtime_error("Invalid naming parts");
    for (size_t j = 0; j < json_array_size(parts); ++j) {
      auto* part = json_array_get(parts, j);
      unsigned budget = 4096;
      NamePart parsed =
          parseNamePart(part, json_object_get(indexed, "templates"), 0, budget);
      format.parts.push_back(parsed);
    }
    config.formats.push_back(format);
  }
  prepareIndexedNames(config);
  return result;
}
}  // namespace beekapoo_names
