#pragma once

// Adapt installed Rack models to the standalone planner. Detailed rules win;
// other models use conservative port-name/tag guesses, cached on the UI thread.
namespace generated {
inline bool hasTag(plugin::Model* model, const char* name) {
  int id = tag::findId(name);
  return std::find(model->tagIds.begin(), model->tagIds.end(), id) !=
         model->tagIds.end();
}
inline std::string unavailableReason(plugin::Model* model) {
  if (!model) return "Not installed";
  if (model->hidden) return "Hidden module";
  if (model->plugin == pluginInstance &&
      (model->slug.find("beekapoo") != std::string::npos ||
       model->slug.find("peekaboo") != std::string::npos ||
       model->slug.find("patch-abstractor") != std::string::npos))
    return "Subpatch containers cannot generate themselves";
  if (hasTag(model, "Expander")) return "Needs an adjacent module";
  return "";
}
// Definitions are read on the UI thread once per Rack launch. A user file
// replaces whole module entries, never edits the shipped defaults in place.
inline const beekapoo_definitions::Table& definitions() {
  static const auto table = [] {
    beekapoo_definitions::Table result;
    for (const auto& dir :
         {asset::plugin(pluginInstance, "res/Beekapoo/patch-rules"),
          asset::user("computerscare-beekapoo-definitions")}) {
      if (!system::isDirectory(dir)) continue;
      auto files = system::getEntries(dir);
      std::sort(files.begin(), files.end());
      for (const auto& path : files) {
        if (system::getExtension(path) != ".json") continue;
        try {
          auto entries = beekapoo_definitions::load(path);
          for (auto& entry : entries)
            result[entry.first] = std::move(entry.second);
        } catch (const std::exception& e) {
          WARN("Beek definitions: %s", e.what());
        }
      }
    }
    return result;
  }();
  return table;
}
inline bool knownRules(plugin::Model* model) {
  return model && definitions().count({model->plugin->slug, model->slug});
}
// Reject stale numeric IDs and out-of-range recipes instead of applying them
// to an unrelated parameter after a module update.
inline bool validDefinition(const beekapoo_patch::Spec& spec,
                            engine::Module* m) {
  for (const auto& input : spec.inputRules)
    if (input.id < 0 || input.id >= int(m->inputs.size())) return false;
  for (const auto& output : spec.outputs)
    if (output.port < 0 || output.port >= int(m->outputs.size())) return false;
  for (const auto& param : spec.parameters)
    if (param.id < 0 || param.id >= int(m->params.size()) ||
        !m->getParamQuantity(param.id))
      return false;
  for (const auto& r : spec.initial) {
    if (r.param < 0 || r.param >= int(m->params.size())) return false;
    auto* q = m->getParamQuantity(r.param);
    if (!q || !q->isBounded()) return false;
    auto valid = [&](float v) {
      return v >= q->getMinValue() && v <= q->getMaxValue();
    };
    for (float v : r.choices)
      if (!valid(v)) return false;
    for (auto band : r.ranges)
      if (!valid(band.first) || !valid(band.second)) return false;
  }
  return true;
}
inline bool containsAny(const std::string& text,
                        std::initializer_list<const char*> words) {
  for (auto* word : words)
    if (text.find(word) != std::string::npos) return true;
  return false;
}
inline beekapoo_patch::Spec describeModel(plugin::Model* model,
                                          engine::Module* m,
                                          const beekapoo_patch::Spec* rules) {
  using namespace beekapoo_patch;
  Spec spec;
  std::vector<Requirement> requirements;
  if (rules) {
    spec = *rules;
  } else {
    bool source = m->inputs.empty() || hasTag(model, "Oscillator") ||
                  hasTag(model, "Noise") ||
                  hasTag(model, "Low-frequency oscillator") ||
                  hasTag(model, "Random") || hasTag(model, "Clock generator") ||
                  hasTag(model, "Synth voice");
    bool envelope = hasTag(model, "Envelope generator");
    int signalInput = -1, gateInput = -1;
    for (int i = 0; i < int(m->inputs.size()); ++i) {
      auto* info = m->getInputInfo(i);
      auto name = info ? string::lowercase(info->name) : "";
      if (gateInput < 0 &&
          containsAny(name, {"gate", "trigger", "trig", "clock"}))
        gateInput = i;
      if (signalInput < 0 &&
          (name == "in" || name == "input" || name == "left" || name == "l" ||
           containsAny(name, {"audio", "signal", "input 1", "channel 1"})))
        signalInput = i;
    }
    if (envelope && gateInput >= 0)
      requirements.push_back({{gateInput}});
    else if (!source && !m->inputs.empty()) {
      if (signalInput < 0) signalInput = 0;
      requirements.push_back({{signalInput}});
    }
    for (int i = 0; i < int(m->outputs.size()); ++i) {
      auto* info = m->getOutputInfo(i);
      auto name = info ? string::lowercase(info->name) : "";
      int priority =
          name == "mix" || name == "sum" || name == "out" || name == "output"
              ? 1
              : 0;
      spec.outputs.push_back({i, requirements, priority});
    }
    for (int i = 0; i < int(m->inputs.size()); ++i) {
      bool required = false;
      for (const auto& r : requirements)
        required |=
            std::find(r.anyOf.begin(), r.anyOf.end(), i) != r.anyOf.end();
      if (!required) spec.modulationInputs.push_back({i, requirements, {}});
    }
    spec.inputRules = spec.modulationInputs;
    // The inferred main input itself has no prerequisites.
    for (const auto& r : requirements)
      for (int id : r.anyOf) spec.inputRules.push_back({id});
  }
  spec.slug = model->slug;
  if (!spec.explicitParameters)
    for (int i = 0; i < int(m->params.size()); ++i)
      if (auto* q = m->getParamQuantity(i)) {
        auto name = string::lowercase(q->name);
        if (q->isBounded() && q->getMaxValue() > q->getMinValue() &&
            !containsAny(
                name, {"trigger", "reset", "randomize", "initialize", "clear"}))
          spec.parameters.push_back({i, requirements, {}});
      }
  return spec;
}
inline const beekapoo_patch::Spec& specFor(plugin::Model* model,
                                           engine::Module* existing = nullptr,
                                           bool growth = false) {
  using namespace beekapoo_patch;
  if (growth && model->plugin->slug == "Fundamental")
    for (const auto& spec : beekapoo_growth::library())
      if (spec.slug == model->slug) return spec;
  static std::map<ModuleKey, Spec> cache, growthCache;
  auto& selectedCache = growth ? growthCache : cache;
  ModuleKey key{model->plugin->slug, model->slug};
  auto found = selectedCache.find(key);
  if (found != selectedCache.end()) return found->second;
  std::unique_ptr<engine::Module> temporary;
  if (!existing) {
    temporary.reset(model->createModule());
    existing = temporary.get();
  }
  const Spec* rules = nullptr;
  if (!growth) {
    auto entry = definitions().find({key.plugin, key.model});
    if (entry != definitions().end()) {
      if (validDefinition(entry->second, existing))
        rules = &entry->second;
      else
        WARN(
            "Beek definitions: invalid IDs or values for %s/%s; using fallback",
            key.plugin.c_str(), key.model.c_str());
    }
  }
  return selectedCache
      .emplace(std::move(key), describeModel(model, existing, rules))
      .first->second;
}
struct Catalog {
  std::vector<beekapoo_patch::Spec> specs;
  std::vector<plugin::Model*> models;
  std::string error;
  explicit Catalog(const std::string& id, bool growth = false) {
    auto* set = moduleSets().find(id);
    if (!set) {
      error = "Module set is missing; choose one in Edit > Module sets";
      return;
    }
    for (const auto& key : set->modules) {
      auto definition = definitions().find({key.plugin, key.model});
      if (definition != definitions().end() &&
          !definition->second.randomGeneration)
        continue;
      auto* model = plugin::getModel(key.plugin, key.model);
      if (!unavailableReason(model).empty()) continue;
      const auto& spec = specFor(model, nullptr, growth);
      if (spec.outputs.empty()) continue;
      specs.push_back(spec);
      models.push_back(model);
    }
    if (models.empty()) error = "No available modules in this set";
  }
};
}  // namespace generated
