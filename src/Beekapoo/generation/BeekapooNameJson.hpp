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
}  // namespace beekapoo_names
