#pragma once
#include <jansson.h>

#include <limits>
#include <stdexcept>

#include "Beekapoo/generation/BeekapooPatchCatalog.hpp"

// Rack-independent parser shared by bundled definitions and user overrides.
namespace beekapoo_definitions {
using namespace beekapoo_patch;
using Key = std::pair<std::string, std::string>;
using Table = std::map<Key, Spec>;
inline void fail(const std::string& where, const std::string& message) {
  throw std::runtime_error(where + ": " + message);
}
inline void fields(json_t* object, std::initializer_list<const char*> allowed,
                   const std::string& where) {
  if (!json_is_object(object)) fail(where, "expected an object");
  const char* key;
  json_t* value;
  json_object_foreach(object, key, value) {
    if ((std::string(key) == "label" || std::string(key) == "description") &&
        !json_is_string(value))
      fail(where + "/" + key, "expected a string");
    bool found = false;
    for (auto* name : allowed) found |= key == std::string(name);
    if (!found) fail(where + "/" + key, "unknown field");
  }
}
inline int id(const std::string& key, const std::string& where) {
  if (key.empty() || key.size() > 6 || (key.size() > 1 && key[0] == '0') ||
      key.find_first_not_of("0123456789") != std::string::npos)
    fail(where, "expected a nonnegative numeric ID");
  return std::stoi(key);
}
inline std::set<int> ids(json_t* object, const std::string& where) {
  std::set<int> result;
  if (!object) return result;
  if (!json_is_object(object)) fail(where, "expected an object keyed by ID");
  const char* key;
  json_t* value;
  json_object_foreach(object, key, value) { result.insert(id(key, where)); }
  return result;
}
inline std::vector<Requirement> groups(json_t* array,
                                       const std::set<int>& known,
                                       const std::string& where) {
  std::vector<Requirement> result;
  if (!array) return result;
  if (!json_is_array(array))
    fail(where, "expected AND groups of OR alternatives");
  size_t i, j;
  json_t *group, *entry;
  json_array_foreach(array, i, group) {
    if (!json_is_array(group) || !json_array_size(group))
      fail(where, "empty or invalid group");
    Requirement requirement;
    std::set<int> seen;
    json_array_foreach(group, j, entry) {
      if (!json_is_integer(entry) ||
          !known.count(int(json_integer_value(entry))) ||
          json_integer_value(entry) < 0 || json_integer_value(entry) > 999999)
        fail(where, "unknown port ID");
      int port = int(json_integer_value(entry));
      if (!seen.insert(port).second) fail(where, "duplicate port ID");
      requirement.anyOf.push_back(port);
    }
    result.push_back(requirement);
  }
  return result;
}
inline std::vector<int> references(json_t* array, const std::set<int>& known,
                                   const std::string& where) {
  if (!array) return {};
  if (!json_is_array(array)) fail(where, "expected an array of IDs");
  std::vector<int> result;
  std::set<int> seen;
  size_t i;
  json_t* value;
  json_array_foreach(array, i, value) {
    auto n = json_integer_value(value);
    if (!json_is_integer(value) || n < 0 || n > 999999 ||
        !known.count(int(n)) || !seen.insert(int(n)).second)
      fail(where, "unknown or duplicate ID");
    result.push_back(int(n));
  }
  return result;
}
inline float number(json_t* value, const std::string& where) {
  double n = json_number_value(value);
  if (!json_is_number(value) || !std::isfinite(n) ||
      std::abs(n) > std::numeric_limits<float>::max())
    fail(where, "expected a finite number");
  return float(n);
}
inline Control condition(int param, json_t* rule, const std::set<int>& ins,
                         const std::set<int>& outs, const std::string& where) {
  return {param,
          groups(json_object_get(rule, "requiresInputs"), ins,
                 where + "/requiresInputs"),
          groups(json_object_get(rule, "requiresOutputs"), outs,
                 where + "/requiresOutputs")};
}
inline int preference(json_t* rule, const char* key, const std::string& where) {
  auto* value = json_object_get(rule, key);
  if (!value) return 1;
  if (!json_is_integer(value) || json_integer_value(value) < 0 ||
      json_integer_value(value) > 1000)
    fail(where + "/" + key, "expected an integer from 0 to 1000");
  return int(json_integer_value(value));
}
inline Table parse(json_t* root) {
  fields(root, {"version", "manufacturer", "modules"}, "definition");
  auto* version = json_object_get(root, "version");
  if (!json_is_integer(version) ||
      (json_integer_value(version) != 1 && json_integer_value(version) != 2))
    fail("version", "expected 1 or 2");
  auto* manufacturer = json_string_value(json_object_get(root, "manufacturer"));
  if (!manufacturer || !*manufacturer)
    fail("manufacturer", "expected plugin slug");
  auto* modules = json_object_get(root, "modules");
  if (!json_is_object(modules))
    fail("modules", "expected entries keyed by module slug");
  Table result;
  const char* slug;
  json_t* module;
  json_object_foreach(modules, slug, module) {
    std::string where = std::string(manufacturer) + "/" + slug;
    if (!*slug) fail(where, "empty module slug");
    fields(module,
           {"description", "inputs", "outputs", "preferredOutputs",
            "parameters", "initialData", "channels", "initialMasks",
            "randomGeneration", "preferDifferentSources"},
           where);
    Spec spec;
    spec.slug = slug;
    if (auto* randomGeneration = json_object_get(module, "randomGeneration")) {
      if (!json_is_boolean(randomGeneration))
        fail(where + "/randomGeneration", "expected a boolean");
      spec.randomGeneration = json_is_true(randomGeneration);
    }
    auto* inputs = json_object_get(module, "inputs");
    auto* outputs = json_object_get(module, "outputs");
    auto ins = ids(inputs, where + "/inputs"),
         outs = ids(outputs, where + "/outputs");
    for (const auto& group :
         groups(json_object_get(module, "preferDifferentSources"), ins,
                where + "/preferDifferentSources")) {
      if (group.anyOf.size() < 2)
        fail(where + "/preferDifferentSources", "expected at least two inputs");
      spec.preferDifferentSources.push_back(group.anyOf);
    }
    std::set<int> required;
    const char* key;
    json_t* rule;
    auto* preferred = json_object_get(module, "preferredOutputs");
    std::set<int> priorities;
    if (preferred) {
      if (!json_is_array(preferred))
        fail(where, "preferredOutputs must be an array");
      size_t i;
      json_t* entry;
      json_array_foreach(preferred, i, entry) {
        auto n = json_integer_value(entry);
        if (!json_is_integer(entry) || n < 0 || n > 999999 ||
            !outs.count(int(n)) || !priorities.insert(int(n)).second)
          fail(where, "invalid preferred output ID");
      }
    }
    json_object_foreach(outputs, key, rule) {
      fields(rule,
             {"label", "requiresInputs", "exposeParameters", "exposeWeight",
              "modulationWeight"},
             where + "/outputs/" + key);
      auto requirements = groups(json_object_get(rule, "requiresInputs"), ins,
                                 where + "/outputs/" + key);
      // Reserve mandatory jacks, not every member of an OR group. An unused
      // alternative can still be exposed.
      for (const auto& group : requirements)
        if (group.anyOf.size() == 1) required.insert(group.anyOf.front());
      spec.outputs.push_back(
          {id(key, where), requirements,
           priorities.count(id(key, where)) ? 1 : 0,
           references(json_object_get(rule, "exposeParameters"),
                      ids(json_object_get(module, "parameters"), where), where),
           preference(rule, "exposeWeight", where),
           preference(rule, "modulationWeight", where)});
    }
    json_object_foreach(inputs, key, rule) {
      fields(rule,
             {"label", "requiresInputs", "requiresOutputs", "feedbackWeight"},
             where + "/inputs/" + key);
      auto control =
          condition(id(key, where), rule, ins, outs, where + "/inputs/" + key);
      control.feedbackWeight = preference(rule, "feedbackWeight", where);
      spec.inputRules.push_back(control);
      if (!required.count(control.id)) spec.modulationInputs.push_back(control);
    }
    // Reject cyclic prerequisite graphs, including self-references.
    std::set<int> visited, active;
    std::function<void(int)> visit = [&](int input) {
      if (active.count(input)) fail(where, "circular input requirements");
      if (visited.count(input)) return;
      active.insert(input);
      for (const auto& control : spec.inputRules)
        if (control.id == input)
          for (const auto& group : control.prerequisites)
            for (int dep : group.anyOf) visit(dep);
      active.erase(input);
      visited.insert(input);
    };
    for (int input : ins) visit(input);
    auto* parameters = json_object_get(module, "parameters");
    ids(parameters, where + "/parameters");
    spec.explicitParameters = parameters != nullptr;
    json_object_foreach(parameters, key, rule) {
      std::string path = where + "/parameters/" + key;
      fields(rule, {"label", "expose", "initial"}, path);
      int param = id(key, path);
      auto* expose = json_object_get(rule, "expose");
      if (json_is_true(expose))
        spec.parameters.push_back({param});
      else if (expose && !json_is_false(expose)) {
        fields(expose, {"requiresInputs", "requiresOutputs"}, path + "/expose");
        spec.parameters.push_back(
            condition(param, expose, ins, outs, path + "/expose"));
      }
      auto* initial = json_object_get(rule, "initial");
      if (!initial) continue;
      fields(
          initial,
          {"value", "ranges", "choices", "requiresInputs", "requiresOutputs"},
          path + "/initial");
      auto* value = json_object_get(initial, "value");
      auto* ranges = json_object_get(initial, "ranges");
      auto* choices = json_object_get(initial, "choices");
      if (int(value != nullptr) + int(ranges != nullptr) +
              int(choices != nullptr) !=
          1)
        fail(path, "initial requires exactly one of value, ranges, choices");
      Range range(param, 0, 0);
      auto when = condition(param, initial, ins, outs, path + "/initial");
      range.requiresInputs = when.prerequisites;
      range.requiresOutputs = when.affectedOutputs;
      if (value) range.choices.push_back(number(value, path));
      if (choices) {
        if (!json_is_array(choices) || !json_array_size(choices))
          fail(path, "choices must be nonempty");
        size_t n;
        json_t* choice;
        json_array_foreach(choices, n, choice) {
          range.choices.push_back(number(choice, path));
        }
      }
      if (ranges) {
        if (!json_is_array(ranges) || !json_array_size(ranges))
          fail(path, "ranges must be nonempty");
        size_t n;
        json_t* band;
        json_array_foreach(ranges, n, band) {
          if (!json_is_array(band) || json_array_size(band) != 2)
            fail(path, "range must be [low, high]");
          float low = number(json_array_get(band, 0), path),
                high = number(json_array_get(band, 1), path);
          if (low > high) fail(path, "range is reversed");
          range.ranges.push_back({low, high});
        }
      }
      spec.initial.push_back(range);
    }
    if (auto* channels = json_object_get(module, "channels")) {
      if (!json_is_array(channels) || json_array_size(channels) < 2)
        fail(where, "channels requires at least two rows");
      std::set<int> usedInputs, usedOutputs, usedParams;
      auto unique = [&](const std::vector<int>& values, std::set<int>& used) {
        for (int value : values)
          if (!used.insert(value).second)
            fail(where, "ID belongs to multiple channels");
      };
      size_t i;
      json_t* channel;
      json_array_foreach(channels, i, channel) {
        fields(channel, {"inputs", "outputs", "parameters"},
               where + "/channels");
        Channel row;
        row.inputs = references(json_object_get(channel, "inputs"), ins, where);
        row.outputs =
            references(json_object_get(channel, "outputs"), outs, where);
        row.parameters = references(json_object_get(channel, "parameters"),
                                    ids(parameters, where), where);
        if (row.inputs.empty() && row.outputs.empty() && row.parameters.empty())
          fail(where, "empty channel");
        if (!spec.channels.empty()) {
          const auto& first = spec.channels.front();
          if (first.inputs.size() != row.inputs.size() ||
              first.outputs.size() != row.outputs.size() ||
              first.parameters.size() != row.parameters.size())
            fail(where, "channel rows must have matching shapes");
        }
        unique(row.inputs, usedInputs);
        unique(row.outputs, usedOutputs);
        unique(row.parameters, usedParams);
        spec.channels.push_back(row);
      }
    }
    if (auto* masks = json_object_get(module, "initialMasks")) {
      if (!json_is_object(masks)) fail(where, "initialMasks must be an object");
      json_object_foreach(masks, key, rule) {
        fields(rule, {"size", "enabled"}, where + "/initialMasks");
        auto* size = json_object_get(rule, "size");
        auto* enabled = json_object_get(rule, "enabled");
        if (!*key || !json_is_integer(size) || json_integer_value(size) < 1 ||
            json_integer_value(size) > 4096 || !json_is_array(enabled) ||
            json_array_size(enabled) != 2)
          fail(where, "invalid boolean mask dimensions");
        auto* lo = json_array_get(enabled, 0);
        auto* hi = json_array_get(enabled, 1);
        if (!json_is_integer(lo) || !json_is_integer(hi) ||
            json_integer_value(lo) < 0 ||
            json_integer_value(hi) > json_integer_value(size) ||
            json_integer_value(lo) > json_integer_value(hi))
          fail(where, "invalid enabled count");
        spec.initialMasks.push_back({key, int(json_integer_value(size)),
                                     int(json_integer_value(lo)),
                                     int(json_integer_value(hi))});
      }
    }
    if (auto* data = json_object_get(module, "initialData")) {
      if (!json_is_object(data)) fail(where, "initialData must be an object");
      char* text = json_dumps(data, JSON_COMPACT);
      spec.initialData = text;
      free(text);
    }
    auto byId = [](const Control& a, const Control& b) { return a.id < b.id; };
    std::sort(spec.inputRules.begin(), spec.inputRules.end(), byId);
    std::sort(spec.modulationInputs.begin(), spec.modulationInputs.end(), byId);
    std::sort(spec.parameters.begin(), spec.parameters.end(), byId);
    std::sort(spec.outputs.begin(), spec.outputs.end(),
              [](const beekapoo_patch::Output& a,
                 const beekapoo_patch::Output& b) { return a.port < b.port; });
    result[{manufacturer, slug}] = std::move(spec);
  }
  return result;
}
using Records = std::map<Key, std::string>;
inline Table load(const std::string& path, Records* records = nullptr) {
  json_error_t error;
  auto* root = json_load_file(path.c_str(), JSON_REJECT_DUPLICATES, &error);
  if (!root)
    fail(path,
         std::string(error.text) + " at line " + std::to_string(error.line));
  try {
    auto result = parse(root);
    if (records)
      for (const auto& entry : result) {
        auto* rule = json_object_get(json_object_get(root, "modules"),
                                     entry.first.second.c_str());
        char* text = json_dumps(rule, JSON_COMPACT | JSON_SORT_KEYS);
        (*records)[entry.first] = text;
        free(text);
      }
    json_decref(root);
    return result;
  } catch (...) {
    json_decref(root);
    throw;
  }
}
}  // namespace beekapoo_definitions
