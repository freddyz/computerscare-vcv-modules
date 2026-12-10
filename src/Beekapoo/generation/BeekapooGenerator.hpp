#pragma once
#include "Beekapoo/generation/BeekapooNames.hpp"
namespace generated {
using beekapoo_patch::moduleCount;
inline float moduleWidth(plugin::Model* model) {
  return panelPortsFor(model).width;
}
// Build a portable group without touching the rack. Each processor gets its
// required inputs, without assigning signal types. Spare inputs stay available
// on the front, rather than breaking a required connection to expose a jack.
inline json_t* plan(int requestedCount = 0,
                    const beekapoo_patch::ExposureCounts* exact = nullptr,
                    const std::string& setId = moduleSets().defaultId,
                    std::string* error = nullptr) {
  Catalog catalog(setId, false, 24);
  if (!catalog.error.empty()) {
    if (error) *error = catalog.error;
    return nullptr;
  }
  auto& specs = catalog.specs;
  beekapoo_patch::Plan graph;
  std::set<int> checked;
  // Validate selected models against their actual jacks. Retry only when a
  // newly inspected model invalidates the plan; each retry makes progress.
  for (size_t attempt = 0; attempt <= specs.size(); ++attempt) {
    graph = beekapoo_patch::Planner(random::u32(), specs)
                .make(requestedCount, exact);
    if (graph.modules.empty()) break;
    bool inspected = false;
    for (int type : graph.modules)
      if (checked.insert(type).second) {
        specs[type] = panelSpecFor(catalog.models[type]);
        inspected = true;
      }
    bool valid = beekapoo_patch::Planner(0, specs).validate(graph).empty();
    // Empty inputRules means unrestricted in the standalone planner. A panel
    // with no inputs must still reject a cable to a reserved engine slot.
    for (const auto& cable : graph.cables) {
      const auto& inputs = specs[graph.modules[cable.to.node]].inputRules;
      valid &= std::any_of(inputs.begin(), inputs.end(),
                           [&](const beekapoo_patch::Control& input) {
                             return input.id == cable.to.port;
                           });
    }
    if (valid) break;
    graph = {};
    if (!inspected) break;
  }
  if (graph.modules.empty() && error)
    *error = "This set cannot supply a connected patch with these controls";
  if (graph.modules.empty()) return nullptr;
  const auto& selected = graph.modules;
  int count = int(selected.size());
  auto* root = json_pack("{s:[],s:[],s:[]}", "members", "ports", "parameters");
  auto* nodes = json_array();
  auto* cables = json_array();
  json_object_set_new(
      root, "contents",
      json_pack("{s:o,s:o}", "modules", nodes, "cables", cables));
  std::vector<std::unique_ptr<engine::Module>> modules;
  double nextX = 0;
  for (int i = 0; i < count; ++i) {
    const auto& spec = specs[selected[i]];
    modules.emplace_back(catalog.models[selected[i]]->createModule());
    auto* m = modules.back().get();
    // A generation recipe is not a saved live module. Some plugins require
    // their real widget/onAdd lifecycle before dataToJson() is safe (Jooper).
    // Leave private defaults to the actual instance created by importContents.
    auto* node = json_pack("{s:s,s:s,s:s,s:[]}", "plugin",
                           m->model->plugin->slug.c_str(), "model",
                           m->model->slug.c_str(), "version",
                           m->model->plugin->version.c_str(), "params");
    if (!spec.initialData.empty() || !spec.initialMasks.empty()) {
      auto* data = json_object();
      if (!spec.initialData.empty()) {
        auto* fixed = json_loads(spec.initialData.c_str(), 0, nullptr);
        json_object_update(data, fixed);
        json_decref(fixed);
      }
      for (const auto& mask : spec.initialMasks) {
        std::vector<int> indices;
        for (int n = 0; n < mask.size; ++n) indices.push_back(n);
        for (int n = mask.size - 1; n > 0; --n)
          std::swap(indices[n], indices[random::u32() % (n + 1)]);
        int count = mask.minEnabled +
                    random::u32() % (mask.maxEnabled - mask.minEnabled + 1);
        auto* values = json_array();
        for (int n = 0; n < mask.size; ++n)
          json_array_append_new(values, json_false());
        for (int n = 0; n < count; ++n)
          json_array_set_new(values, indices[n], json_true());
        json_object_set_new(data, mask.key.c_str(), values);
      }
      json_object_set_new(node, "data", data);
    }
    auto inputConnected = [&](int port) {
      for (const auto& cable : graph.cables)
        if (cable.to.node == i && cable.to.port == port) return true;
      // Exposed CV must already be effective when the user first patches it.
      for (const auto& input : graph.inputs)
        if (input.node == i && input.port == port) return true;
      return false;
    };
    auto outputUsed = [&](int port) {
      for (const auto& cable : graph.cables)
        if (cable.from.node == i && cable.from.port == port) return true;
      for (const auto& output : graph.outputs)
        if (output.node == i && output.port == port) return true;
      return false;
    };
    for (const auto& range : spec.initial)
      if (beekapoo_patch::controlUseful(
              {range.param, range.requiresInputs, range.requiresOutputs},
              inputConnected, outputUsed))
        if (auto* q = m->getParamQuantity(range.param))
          json_array_append_new(
              json_object_get(node, "params"),
              json_pack("{s:i,s:f}", "id", range.param, "value",
                        double(clamp(range.sample(random::uniform()),
                                     q->getMinValue(), q->getMaxValue()))));
    json_object_set_new(node, "sourceId", json_integer(i + 1));
    json_array_append_new(nodes, node);
    json_array_append_new(
        json_object_get(root, "members"),
        json_pack("{s:i,s:f,s:f}", "id", i + 1, "x", nextX, "y", 0.));
    nextX += moduleWidth(m->model);
  }
  for (const auto& c : graph.cables)
    json_array_append_new(
        cables,
        json_pack("{s:i,s:i,s:i,s:i,s:i}", "id",
                  int(json_array_size(cables)) + 1, "outputModuleId",
                  c.from.node + 1, "outputId", c.from.port, "inputModuleId",
                  c.to.node + 1, "inputId", c.to.port));
  auto expose = [&](beekapoo_patch::Endpoint e, bool input) {
    json_array_append_new(json_object_get(root, "ports"),
                          json_pack("{s:i,s:i,s:b}", "module", e.node + 1,
                                    "port", e.port, "input", input));
  };
  for (auto e : graph.inputs) expose(e, true);
  for (auto e : graph.outputs) expose(e, false);
  for (auto e : graph.parameters)
    json_array_append_new(
        json_object_get(root, "parameters"),
        json_pack("{s:i,s:i}", "module", e.node + 1, "param", e.port));
  std::vector<std::string> styleModules;
  std::vector<StyleCable> styleCables;
  for (const auto& m : modules)
    styleModules.push_back(moduleStyleName(m->model));
  for (size_t i = 0; i < json_array_size(cables); ++i) {
    auto* c = json_array_get(cables, i);
    styleCables.emplace_back(
        int(json_integer_value(json_object_get(c, "outputModuleId"))) - 1,
        int(json_integer_value(json_object_get(c, "outputId"))),
        int(json_integer_value(json_object_get(c, "inputModuleId"))) - 1,
        int(json_integer_value(json_object_get(c, "inputId"))));
  }
  auto identity = patchIdentity(styleModules, styleCables);
  // Fingerprint the available recipes, including user replacements and models
  // using fallback rules. File formatting and location do not affect the hash.
  std::vector<std::string> recipes;
  for (auto* model : catalog.models) {
    auto key = std::make_pair(model->plugin->slug, model->slug);
    auto found = definitionRecords().find(key);
    recipes.push_back(identityRecord(
        {key.first, key.second,
         found == definitionRecords().end() ? "fallback" : found->second}));
  }
  std::sort(recipes.begin(), recipes.end());
  GenerationRecord generation;
  generation.version = generatorVersion;
  generation.rulesHash = generationHash(identityHash(identityRecord(recipes)));
  generation.originalTopologyHash = generationHash(identity.wiring);
  json_object_set_new(root, "generation", generation.toJson());
  for (size_t i = 0; i < json_array_size(cables); ++i)
    json_object_set_new(
        json_array_get(cables, i), "color",
        json_string(
            color::toHexString(generatedCableColor(identity, i)).c_str()));
  return root;
}
}  // namespace generated

// Only structural edits rename generated titles. Native knobs, external
// cables, exposure, layout and theme do not change this identity. Identical
// topology always restores the same generated name, including after reload.
void Beekapoo::refreshGeneratedName() {
  if (cableMutationDepth()) {
    namedTopologyReady = false;
    return;
  }
  if (!module) return;
  refreshAppearance();
  if ((!namedTopologyReady || namedTopology != appearance.wiring) &&
      !members.empty()) {
    auto* m = getModule<Module>();
    if (!m->hasCustomPatchName())
      m->setPatchName(generated::topologyName(appearance));
  }
  namedTopology = appearance.wiring;
  namedTopologyReady = true;
}

bool Beekapoo::generateDefaultPatch(int requestedCount) {
  if (!module || !members.empty()) return false;
  auto* root =
      generated::plan(requestedCount, nullptr,
                      getModule<Module>()->getGenerationSet(), &status);
  if (!root) {
    generationError = status;
    return false;
  }
  generationError.clear();
  DEFER({ json_decref(root); });
  auto* m = getModule<Module>();
  auto previous = m->getPatchName();
  bool result = importContents(root);
  namedTopologyReady = false;
  refreshGeneratedName();
  if (!result) m->setPatchName(previous);
  return result;
}
bool Beekapoo::regeneratePatch() {
  if (!module) return false;
  ScopedSubviewRack mainScope(homeRack);
  auto* scroll = APP->scene->rackScroll;
  const Vec panelPosition = box.pos, offset = scroll->getGridOffset();
  const float zoom = scroll->getZoom();
  DEFER({ restoreRegenerationView(panelPosition, offset, zoom); });
  if (!randomLocks.empty()) {
    // Keep native identities and every locked connection intact. Locks turn
    // replacement into an in-place variation of the unlocked graph.
    auto* batch = new TopologyHistory(module->id);
    batch->name = "regenerate unlocked Subpatch";
    parameterAction(4, true, batch);
    int growth = 1 + random::u32() % 3;
    for (int i = 0; i < growth; ++i) growPatch(batch);
    if (batch->isEmpty()) {
      delete batch;
      status = "All Subpatch modules are locked";
      return false;
    }
    APP->history->push(batch);
    regeneratedUntil = system::getTime() + .18;
    status = "Unlocked Subpatch regenerated";
    return true;
  }
  beekapoo_patch::ExposureCounts counts{0, 0, int(parameters.size())};
  for (const auto& p : ports) ++(p.input ? counts.inputs : counts.outputs);
  auto* root = generated::plan(
      0, &counts, getModule<Module>()->getGenerationSet(), &status);
  if (!root) {
    generationError = status;
    return false;
  }
  generationError.clear();
  DEFER({ json_decref(root); });
  if (editSession) {
    Vec origin(INFINITY, INFINITY);
    for (const auto& member : members)
      if (auto* w = member.widget.get()) {
        origin.x = std::min(origin.x, w->box.pos.x);
        origin.y = std::min(origin.y, w->box.pos.y);
      }
    if (!origin.isFinite())
      origin = box.getTopRight() + Vec(RACK_GRID_WIDTH, 0);
    auto* layout = json_object_get(root, "members");
    for (size_t i = 0; i < json_array_size(layout); ++i) {
      auto* item = json_array_get(layout, i);
      auto x = json_number_value(json_object_get(item, "x")) + origin.x;
      auto y = json_number_value(json_object_get(item, "y")) + origin.y;
      json_object_set_new(item, "x", json_real(x));
      json_object_set_new(item, "y", json_real(y));
    }
  }
  json_object_set_new(root, "arrangeByModule", json_boolean(arrangeByModule));
  json_object_set_new(root, "groupPortsByModule",
                      json_boolean(groupPortsByModule));
  if (reconcileCablePresentation()) saveGroup();
  auto* change = new computerscare::ModuleChange;
  change->name = "generate new Subpatch";
  change->moduleId = module->id;
  change->oldModuleJ = toJson();
  auto previous = getModule<Module>()->getPatchName();
  if (!importContents(root, "", -1, change)) {
    getModule<Module>()->setPatchName(previous);
    delete change;
    return false;
  }
  namedTopologyReady = false;
  refreshGeneratedName();
  regeneratedUntil = system::getTime() + .18;
  return true;
}
void Beekapoo::generateOnBrowserAdd() {
  auto* m = getModule<Module>();
  if (!m || !m->freshDefault || homeRack->getModule(m->id) != this) return;
  m->freshDefault = false;
  if (preferences().startEmpty || !members.empty() || expanded ||
      m->restorePending)
    return;
  // Only the browser's native add action, never a null-module thumbnail,
  // direct fixture construction, patch restore, selection grouping or paste.
  auto* history = APP->history;
  if (history->actionIndex <= 0) return;
  std::function<bool(history::Action*)> added = [&](history::Action* action) {
    if (auto* add = dynamic_cast<history::ModuleAdd*>(action))
      return !dynamic_cast<history::ModuleRemove*>(add) &&
             add->moduleId == m->id;
    if (auto* batch = dynamic_cast<history::ComplexAction*>(action))
      for (auto* child : batch->actions)
        if (added(child)) return true;
    return false;
  };
  if (added(history->actions[history->actionIndex - 1])) generateDefaultPatch();
}
void Beekapoo::renameMenu(ui::Menu* menu) {
  menu->addChild(createMenuItem("Rename…", "", [this] { editName(); }));
}

void Beekapoo::useFingerprintName() {
  if (!module) return;
  refreshAppearance();
  rename(generated::topologyName(appearance), false);
}
