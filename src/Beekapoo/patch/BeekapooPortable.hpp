#pragma once
// Capture only for an explicit portable command, never a patch save or UI tick.
json_t* Beekapoo::portableContents(bool external) {
  if (members.empty()) return nullptr;
  auto* result = json_object();
  auto* modules = json_array();
  for (auto& member : members)
    if (auto* w = find(member.id)) {
      auto* item = w->toJson();
      json_object_set_new(item, "sourceId", json_integer(member.id));
      json_array_append_new(modules, item);
    }
  json_object_set_new(result, "modules", modules);
  auto* cables = json_array();
  for (auto* cw : homeRack->getCompleteCables()) {
    if (inputBridge(cw->cable)) continue;
    bool input = contains(cw->cable->inputModule),
         output = contains(cw->cable->outputModule);
    const Port* proxy = nullptr;
    if (cw->cable->inputModule == module)
      for (const auto& p : ports)
        if (p.route >= 0 && cw->cable->inputId == Module::inputBase + p.route) {
          proxy = &p;
          input = true;
          break;
        }
    // Like Rack's selection duplicate, external incoming connections are
    // copied only by Duplicate with cables. Internal wiring always belongs
    // to the encapsulated instrument, even in a cable-free panel duplicate.
    if (!(input && output) && !(external && input)) continue;
    auto* item = cw->cable->toJson();
    if (proxy) {
      json_object_set_new(item, "routed", json_true());
      if (proxy->shared.key >= 0)
        json_object_set_new(item, "sharedInput",
                            json_integer(proxy->shared.key));
      json_object_set_new(item, "inputModuleId", json_integer(proxy->id));
      json_object_set_new(item, "inputId", json_integer(proxy->portId));
    }
    cw->mergeJson(item);
    json_array_append_new(cables, item);
  }
  json_object_set_new(result, "cables", cables);
  return result;
}
#include "Beekapoo/patch/BeekapooSelectionMappings.hpp"
// Locate the native add action so undo/redo treats the hidden contents as part
// of that same duplicate/paste operation, rather than leaving orphan modules.
inline bool attachContainedHistory(history::Action* action, int64_t id,
                                   std::vector<history::Action*>& additions,
                                   json_t* current, json_t* contents,
                                   const std::map<int64_t, int64_t>& ids) {
  auto* batch = dynamic_cast<history::ComplexAction*>(action);
  if (!batch) return false;
  for (size_t i = 0; i < batch->actions.size(); ++i) {
    auto* add = dynamic_cast<history::ModuleAdd*>(batch->actions[i]);
    if (add && !dynamic_cast<history::ModuleRemove*>(add) &&
        add->moduleId == id) {
      restoreSelectionMappings(batch, add, contents, ids);
      json_decref(add->moduleJ);
      add->moduleJ = json_incref(current);
      batch->actions.insert(batch->actions.begin() + i, additions.begin(),
                            additions.end());
      additions.clear();
      return true;
    }
    if (attachContainedHistory(batch->actions[i], id, additions, current,
                               contents, ids))
      return true;
  }
  return false;
}
// Presets change an existing container rather than adding a new one. Its
// children must be swapped before applying either side of the host state.
struct ContainedPresetHistory : history::Action {
  history::ModuleChange* change;
  history::ComplexAction removed, added;
  explicit ContainedPresetHistory(history::ModuleChange* action)
      : change(action) {
    name = action->name;
  }
  ~ContainedPresetHistory() override { delete change; }
  Beekapoo* owner() const {
    return dynamic_cast<Beekapoo*>(
        APP->scene->rack->getModule(change->moduleId));
  }
  void undo() override {
    if (auto* group = owner()) group->endAbstraction();
    added.undo();
    removed.undo();
    change->undo();
    if (auto* group = owner()) group->step();
  }
  void redo() override {
    if (auto* group = owner()) group->endAbstraction();
    removed.redo();
    added.redo();
    change->redo();
    if (auto* group = owner()) group->step();
  }
};
history::ModuleChange* incomingGroupPreset(int64_t owner, json_t* root) {
  if (!json_object_get(root, "contents")) return nullptr;
  auto* state = APP->history;
  if (state->actionIndex <= 0 ||
      size_t(state->actionIndex) > state->actions.size())
    return nullptr;
  auto* candidate = dynamic_cast<history::ModuleChange*>(
      state->actions[state->actionIndex - 1]);
  // Native Load serializes the destination again (with its ID), whereas
  // Paste records the ID-stripped source. Both must join child history.
  auto* m = dynamic_cast<Module*>(APP->engine->getModule(owner));
  if (!candidate || dynamic_cast<GroupHistory*>(candidate) ||
      candidate->moduleId != owner ||
      (json_object_get(candidate->newModuleJ, "id") &&
       json_integer_value(json_object_get(root, "owner")) == owner &&
       !(m && m->restoreAsPreset)))
    return nullptr;
  auto* data = json_object_get(candidate->newModuleJ, "data");
  if (!json_equal(json_object_get(data, "contents"),
                  json_object_get(root, "contents")))
    return nullptr;
  auto* group = json_deep_copy(root);
  json_object_del(group, "contents");
  bool matches = json_equal(group, json_object_get(data, "group"));
  json_decref(group);
  return matches ? candidate : nullptr;
}
bool Beekapoo::importContents(json_t* root, const std::string& storageRoot,
                              int64_t sourceOwner,
                              history::ModuleChange* replacement,
                              const ExposureDefaults* importDefaults) {
  CableMutation mutation;
  const Vec panelPosition = box.pos;
  auto* scroll = APP->scene->rackScroll;
  const Vec viewOffset = scroll->getGridOffset();
  const float viewZoom = scroll->getZoom();
  auto* contents = json_object_get(root, "contents");
  auto* list = json_object_get(contents, "modules");
  std::map<int64_t, int64_t> ids, cableIds;
  std::set<int64_t> importedRouted;
  std::map<int64_t, std::set<int64_t>> sharedIncoming;
  std::vector<app::ModuleWidget*> created;
  std::vector<WeakPtr<app::CableWidget>> wires;
  std::vector<std::unique_ptr<engine::Module>> staged;
  std::vector<std::string> stagedStorage;
  std::vector<history::Action*> history;
  auto* state = APP->history;
  int presetIndex = state->actionIndex - 1;
  history::ModuleChange* preset =
      replacement ? replacement : incomingGroupPreset(module->id, root);
  std::set<int64_t> previous;
  if (preset)
    for (auto& member : members) previous.insert(member.id);
  struct BoundaryEnd {
    int ordinal = -1;
    int64_t moduleId = -1;
    int port = -1;
  };
  struct Boundary {
    BoundaryEnd input, output;
    NVGcolor color;
  };
  auto orderedPanelPorts = [&] {
    std::array<std::vector<const Port*>, 2> result;
    for (const auto& p : ports) result[p.input].push_back(&p);
    // Generated patches use the generator's slot order. File imports match
    // jacks in panel reading order, which may differ from exposure order.
    if (!replacement)
      for (auto& direction : result)
        std::stable_sort(direction.begin(), direction.end(),
                         [](const Port* a, const Port* b) {
                           Vec x = a->face->box.getCenter();
                           Vec y = b->face->box.getCenter();
                           return x.y == y.y ? x.x < y.x : x.y < y.y;
                         });
    return result;
  };
  std::vector<Boundary> boundaries;
  if (preset) {
    // Capture logical panel slots on both ends. A self-patch is external
    // panel wiring even though both native endpoints are contained modules.
    // Also recognize a drag completed just before replacement, before a UI
    // tick.
    reconcileCablePresentation();
    auto slots = orderedPanelPorts();
    auto endpoint = [&](engine::Module* target, int port, bool input) {
      BoundaryEnd result;
      result.moduleId = target->id;
      result.port = port;
      int ordinal = 0;
      for (auto* p : slots[input]) {
        auto* native = findPort(*p);
        if (native && native->module == target && native->portId == port) {
          result.ordinal = ordinal;
          break;
        }
        ++ordinal;
      }
      return result;
    };
    for (auto* cw : homeRack->getCompleteCables()) {
      auto* c = cw->cable;
      if (cableRole(c) != CableRole::Panel) continue;
      auto in = endpoint(c->inputModule, c->inputId, true);
      auto out = endpoint(c->outputModule, c->outputId, false);
      if (in.ordinal >= 0 || out.ordinal >= 0)
        boundaries.push_back({in, out, cw->color});
    }
  }
  auto* remapped = json_deep_copy(root);
  DEFER({ json_decref(remapped); });
  json_object_del(remapped, "contents");
  saveGroup();
  auto* previousState = preset ? json_incref(preset->oldModuleJ) : toJson();
  DEFER({ json_decref(previousState); });
  bool committing = false;
  // A CableWidget takes ownership only after setCable() resolves both jacks.
  // Keep engine registration guarded until then: missing widget ports must
  // never leave an engine cable behind during rollback.
  auto makeCable = [&](engine::Module* input, int in, engine::Module* output,
                       int out) {
    auto* inputWidget = homeRack->getModule(input->id);
    auto* outputWidget = homeRack->getModule(output->id);
    if (!inputWidget || !inputWidget->getInput(in))
      throw Exception("No input jack %d on %s/%s", in,
                      input->model->plugin->slug.c_str(),
                      input->model->slug.c_str());
    if (!outputWidget || !outputWidget->getOutput(out))
      throw Exception("No output jack %d on %s/%s", out,
                      output->model->plugin->slug.c_str(),
                      output->model->slug.c_str());
    auto cable = std::unique_ptr<engine::Cable>(new engine::Cable);
    cable->inputModule = input;
    cable->inputId = in;
    cable->outputModule = output;
    cable->outputId = out;
    auto cw = std::unique_ptr<app::CableWidget>(new app::CableWidget);
    APP->engine->addCable(cable.get());
    try {
      cw->setCable(cable.get());
    } catch (...) {
      APP->engine->removeCable(cable.get());
      throw;
    }
    cable.release();  // cw now removes the engine cable on any later failure.
    return cw;
  };
  try {
    if (!json_is_array(list) || !json_array_size(list))
      throw Exception("No contained modules in preset");
    std::set<int64_t> sourceIds;
    if (sourceOwner >= 0) ids[sourceOwner] = module->id;
    // Validate dependencies and identities before creating any children.
    for (size_t i = 0; i < json_array_size(list); ++i) {
      auto* item = json_array_get(list, i);
      if (!plugin::modelFromJson(item))
        throw Exception("A contained module is not installed");
      auto* id = json_object_get(item, "sourceId");
      if (!json_is_integer(id) || json_integer_value(id) < 0 ||
          json_integer_value(id) == sourceOwner ||
          !sourceIds.insert(json_integer_value(id)).second)
        throw Exception("Invalid contained module identity");
    }
    // Allocate every native ID before applying any saved module data. Mapper
    // modules must never briefly bind to the original group's parameters.
    std::set<int64_t> membership;
    auto* savedMembers = json_object_get(root, "members");
    for (size_t i = 0; i < json_array_size(savedMembers); ++i) {
      auto* id = json_object_get(json_array_get(savedMembers, i), "id");
      if (!json_is_integer(id) ||
          !membership.insert(json_integer_value(id)).second)
        throw Exception("Invalid contained module membership");
    }
    if (membership != sourceIds)
      throw Exception("Contained module membership does not match the patch");
    for (size_t i = 0; i < json_array_size(list); ++i) {
      auto* item = json_array_get(list, i);
      auto* model = plugin::modelFromJson(item);
      int64_t old = json_integer_value(json_object_get(item, "sourceId"));
      auto* m = model->createModule();
      staged.emplace_back(m);
      do {
        m->id = random::u64() % (1ull << 53);
      } while (APP->engine->getModule(m->id) ||
               system::exists(m->getPatchStorageDirectory()) ||
               std::any_of(ids.begin(), ids.end(),
                           [m](const std::pair<const int64_t, int64_t>& item) {
                             return item.second == m->id;
                           }));
      ids[old] = m->id;
      std::string sourceStorage;
      if (!storageRoot.empty())
        sourceStorage = system::join(storageRoot, std::to_string(old));
      else if (auto* source = APP->engine->getModule(old))
        if (source->model == m->model)
          sourceStorage = source->getPatchStorageDirectory();
      if (!sourceStorage.empty() && system::isDirectory(sourceStorage)) {
        auto target = m->getPatchStorageDirectory();
        stagedStorage.push_back(target);
        system::createDirectories(system::getDirectory(target));
        if (!system::copy(sourceStorage, target))
          throw Exception("Could not restore contained module assets");
      }
    }
    for (size_t i = 0; i < staged.size(); ++i) {
      auto* copy = json_deep_copy(json_array_get(list, i));
      DEFER({ json_decref(copy); });
      json_object_del(copy, "id");
      json_object_del(copy, "leftModuleId");
      json_object_del(copy, "rightModuleId");
      // With Rack's paste ID map, each mapper could rebind its own references.
      // Rack MIDI Map, stoermelder's MapModuleBase and PatchMaster all use
      // data.maps entries with explicit moduleId/paramId pairs. Only remap
      // this known schema and targets inside the copied subpatch.
      auto* maps = json_object_get(json_object_get(copy, "data"), "maps");
      for (size_t j = 0; j < json_array_size(maps); ++j) {
        auto* entry = json_array_get(maps, j);
        auto* target = json_object_get(entry, "moduleId");
        if (json_is_integer(target) &&
            json_is_integer(json_object_get(entry, "paramId"))) {
          auto found = ids.find(json_integer_value(target));
          if (found != ids.end())
            json_object_set_new(entry, "moduleId", json_integer(found->second));
          else if (!storageRoot.empty())
            json_object_set_new(entry, "moduleId", json_integer(-1));
        }
      }
      // Like Rack's patch loader, restore state and storage before onAdd.
      // In particular Phlooper reads its WAV files during onAdd, not later.
      auto* m = staged[i].get();
      APP->engine->moduleFromJson(m, copy);
      APP->engine->addModule(m);
      std::unique_ptr<app::ModuleWidget> widget(
          m->model->createModuleWidget(m));
      staged[i].release();
      auto* w = widget.get();
      w->box.pos = parkingPosition();
      homeRack->addModule(w);
      widget.release();
      created.push_back(w);
      auto* action = new history::ModuleAdd;
      action->setModule(w);
      history.push_back(action);
    }
    for (const char* key : {"members", "subpatchPositions", "ports",
                            "parameters", "randomLocks", "customLabels"}) {
      auto* entries = json_object_get(remapped, key);
      const char* field = (std::string(key) == "members" ||
                           std::string(key) == "subpatchPositions")
                              ? "id"
                              : "module";
      for (size_t i = 0; i < json_array_size(entries); ++i) {
        auto* entry = json_array_get(entries, i);
        auto old = json_integer_value(json_object_get(entry, field));
        if (!ids.count(old))
          throw Exception("Invalid contained module reference");
        json_object_set_new(entry, field, json_integer(ids.at(old)));
      }
    }
    remapSequence(json_object_get(remapped, "sequence"), ids);
    auto* sharedPorts = json_object_get(remapped, "ports");
    for (size_t i = 0; i < json_array_size(sharedPorts); ++i) {
      auto* p = json_array_get(sharedPorts, i);
      auto* targets = json_object_get(p, "targets");
      for (size_t j = 0; j < json_array_size(targets); ++j) {
        auto* to = json_array_get(targets, j);
        auto old = json_integer_value(json_object_get(to, "module"));
        if (!ids.count(old))
          throw Exception("Invalid shared input destination");
        json_object_set_new(to, "module", json_integer(ids.at(old)));
        json_object_set_new(to, "bridge", json_integer(-1));
      }
    }
    auto* cables = json_object_get(contents, "cables");
    if (cables && !json_is_array(cables))
      throw Exception("Invalid contained cable list");
    for (size_t i = 0; i < json_array_size(cables); ++i) {
      auto* item = json_array_get(cables, i);
      validateBeekCableFields(item);
      auto oldIn = json_integer_value(json_object_get(item, "inputModuleId"));
      auto oldOut = json_integer_value(json_object_get(item, "outputModuleId"));
      auto* savedOwner = json_object_get(root, "owner");
      auto* input =
          ids.count(oldIn) ? APP->engine->getModule(ids.at(oldIn)) : nullptr;
      auto* output = APP->engine->getModule(ids.count(oldOut) ? ids.at(oldOut)
                                            : storageRoot.empty() ? oldOut
                                                                  : -1);
      int in = json_integer_value(json_object_get(item, "inputId")),
          out = json_integer_value(json_object_get(item, "outputId"));
      if (json_is_integer(savedOwner) &&
          oldOut == json_integer_value(savedOwner)) {
        // Only skip a real private bridge: restore() recreates it from its
        // exposed-input mapping. A damaged endpoint must not disappear here.
        bool bridge = false;
        for (size_t j = 0; j < json_array_size(sharedPorts); ++j) {
          auto* p = json_array_get(sharedPorts, j);
          auto* route = json_object_get(p, "route");
          if (!json_is_true(json_object_get(p, "input")) ||
              !json_is_integer(route) || json_integer_value(route) != out ||
              out >= Module::routeCapacity)
            continue;
          auto matches = [&](json_t* target) {
            return input &&
                   input->id ==
                       json_integer_value(json_object_get(target, "module")) &&
                   in == json_integer_value(json_object_get(target, "port"));
          };
          bridge |= matches(p);
          auto* targets = json_object_get(p, "targets");
          for (size_t k = 0; k < json_array_size(targets); ++k)
            bridge |= matches(json_array_get(targets, k));
        }
        if (!bridge || !input || in >= int(input->inputs.size()))
          throw Exception("Invalid contained input bridge endpoint");
        continue;
      }
      // Stage incoming wrapper routes at their new child destination. The
      // old group is still alive here; attaching to its owner would let
      // restore/endAbstraction rewire these new cables into the old children.
      json_t* routedPort = nullptr;
      if (input == module && in >= Module::inputBase) {
        for (size_t j = 0; j < json_array_size(sharedPorts); ++j) {
          auto* p = json_array_get(sharedPorts, j);
          auto* route = json_object_get(p, "route");
          if (json_is_true(json_object_get(p, "input")) &&
              json_is_integer(route) &&
              json_integer_value(route) == in - Module::inputBase) {
            routedPort = p;
            input = APP->engine->getModule(
                json_integer_value(json_object_get(p, "module")));
            in = json_integer_value(json_object_get(p, "port"));
            break;
          }
        }
      }
      if (!input || !output || in < 0 || out < 0 ||
          in >= int(input->inputs.size()) || out >= int(output->outputs.size()))
        throw Exception("Invalid cable endpoint: input %lld:%d, output %lld:%d",
                        (long long)oldIn, in, (long long)oldOut, out);
      if (input == module && in >= Module::inputBase &&
          in < Module::inputBase + Module::routeCapacity)
        ensureInputEndpoints(in - Module::inputBase);
      auto pending = makeCable(input, in, output, out);
      pending->fromJson(item);
      auto* cw = pending.get();
      auto* cable = cw->cable;
      wires.push_back(cw);
      homeRack->addCable(cw);
      pending.release();
      cableIds[json_integer_value(json_object_get(item, "id"))] = cable->id;
      if (routedPort || json_is_true(json_object_get(item, "routed")))
        importedRouted.insert(cable->id);
      if (auto* key = json_object_get(routedPort, "shared"))
        sharedIncoming[json_integer_value(key)].insert(cable->id);
      if (auto* key = json_object_get(item, "sharedInput"))
        sharedIncoming[json_integer_value(key)].insert(cable->id);
      auto* action = new history::CableAdd;
      action->setCable(cw);
      history.push_back(action);
    }
    for (size_t i = 0; i < json_array_size(sharedPorts); ++i) {
      auto* p = json_array_get(sharedPorts, i);
      auto* key = json_object_get(p, "shared");
      if (!key) continue;
      auto* incoming = json_array();
      std::set<int64_t> mapped = sharedIncoming[json_integer_value(key)];
      auto* saved = json_object_get(p, "incoming");
      for (size_t j = 0; j < json_array_size(saved); ++j) {
        auto old = json_integer_value(json_array_get(saved, j));
        if (cableIds.count(old)) mapped.insert(cableIds.at(old));
      }
      for (auto id : mapped) json_array_append_new(incoming, json_integer(id));
      json_object_set_new(p, "incoming", incoming);
      json_object_set_new(p, "shared",
                          json_integer(random::u64() % (1ull << 53)));
    }
    for (const char* key : {"panelCables", "internalCables", "routedCables"}) {
      auto* saved = json_object_get(remapped, key);
      auto* mapped = json_array();
      for (size_t i = 0; i < json_array_size(saved); ++i) {
        auto old = json_integer_value(json_array_get(saved, i));
        if (cableIds.count(old))
          json_array_append_new(mapped, json_integer(cableIds.at(old)));
      }
      json_object_set_new(remapped, key, mapped);
    }
    // Contents are captured directly from native cables, including a patch
    // made immediately before Duplicate, before the next widget step.
    auto* routed = json_object_get(remapped, "routedCables");
    for (auto id : importedRouted)
      json_array_append_new(routed, json_integer(id));
    json_object_del(remapped, "editing");
    json_object_set_new(remapped, "owner", json_integer(module->id));
    json_object_set_new(remapped, "expanded", json_false());
    if (replacement)
      if (auto* editing = editSessionState()) {
        // Keep the real panel fixed while replacing its edited contents.
        json_object_set_new(editing, "undockedPanelPosition",
                            json_pack("[f,f]", double(panelPosition.x),
                                      double(panelPosition.y)));
        json_object_set_new(remapped, "editing", editing);
        json_object_set_new(remapped, "expanded", json_true());
        json_object_set_new(remapped, "hasEditPlacement", json_true());
      }
    committing = true;
    restore(remapped);
    restoreSelectionCables(contents, ids);
    if (importDefaults) {
      ExposureDefaults defaults = *importDefaults;
      defaults.excludedModules.clear();
      for (auto id : importDefaults->excludedModules)
        if (ids.count(id)) defaults.excludedModules.insert(ids.at(id));
      for (const auto& boundary : boundaries) {
        defaults.minimumInputs =
            std::max(defaults.minimumInputs, boundary.input.ordinal + 1);
        defaults.minimumOutputs =
            std::max(defaults.minimumOutputs, boundary.output.ordinal + 1);
      }
      exposeSelectionDefaults(defaults);
    } else if (json_is_true(json_object_get(remapped, "exposeUnpatched"))) {
      auto* subset = json_object_get(root, "exposeUnpatchedModules");
      std::set<int64_t> unwrapped;
      for (size_t i = 0; i < json_array_size(subset); ++i) {
        auto found = ids.find(json_integer_value(json_array_get(subset, i)));
        if (found != ids.end()) unwrapped.insert(found->second);
      }
      for (const auto& member : members)
        if (!json_is_array(subset) || unwrapped.count(member.id))
          if (auto* w = find(member.id))
            for (auto* port : w->getPorts())
              if (homeRack->getCompleteCablesOnPort(port).empty())
                expose(w, port);
      saveGroup();
    }
    auto* current = module->toJson();
    DEFER({ json_decref(current); });
    if (preset) {
      auto* transaction = new ContainedPresetHistory(preset);
      // Successful restore released the former group. Remove those originals
      // with native history actions so Undo restores their IDs and cables.
      for (auto* cw : homeRack->getCompleteCables())
        if (previous.count(cw->cable->inputModule->id) ||
            previous.count(cw->cable->outputModule->id)) {
          auto* action = new history::CableRemove;
          action->setCable(cw);
          transaction->removed.push(action);
          homeRack->removeCable(cw);
          delete cw;
        }
      for (auto id : previous)
        if (auto* w = homeRack->getModule(id)) {
          auto* action = new history::ModuleRemove;
          action->setModule(w);
          transaction->removed.push(action);
          homeRack->removeModule(w);
          delete w;
        }
      auto slots = orderedPanelPorts();
      auto resolveBoundary = [&](const BoundaryEnd& end,
                                 bool input) -> app::PortWidget* {
        if (end.ordinal >= 0) {
          const auto& direction = slots[input];
          return size_t(end.ordinal) < direction.size()
                     ? findPort(*direction[end.ordinal])
                     : nullptr;
        }
        auto* outside = homeRack->getModule(end.moduleId);
        return outside ? (input ? outside->getInput(end.port)
                                : outside->getOutput(end.port))
                       : nullptr;
      };
      std::set<int64_t> reusedSelfPatches;
      for (const auto& boundary : boundaries) {
        auto* input = resolveBoundary(boundary.input, true);
        auto* output = resolveBoundary(boundary.output, false);
        if (!input || !output) continue;
        // A recalled preset may already contain these same panel self-patches.
        // Match one saved cable per existing cable, preserving stacked counts
        // instead of doubling the signal on every recall.
        bool restoredSelfPatch = false;
        if (boundary.input.ordinal >= 0 && boundary.output.ordinal >= 0)
          for (auto& wire : wires)
            if (auto* cw = wire.get()) {
              auto* c = cw->cable;
              if (panelCableIds.count(c->id) &&
                  !reusedSelfPatches.count(c->id) &&
                  c->inputModule == input->module &&
                  c->inputId == input->portId &&
                  c->outputModule == output->module &&
                  c->outputId == output->portId) {
                reusedSelfPatches.insert(c->id);
                restoredSelfPatch = true;
                break;
              }
            }
        if (restoredSelfPatch) continue;
        auto pending = makeCable(input->module, input->portId, output->module,
                                 output->portId);
        auto* cw = pending.get();
        auto* cable = cw->cable;
        cw->color = boundary.color;
        // This cable already satisfies one boundary entry. Do not reuse it
        // for another entry in the same stack: only imported preset cables
        // may satisfy an as-yet-unmatched boundary.
        reusedSelfPatches.insert(cable->id);
        wires.push_back(cw);
        homeRack->addCable(cw);
        pending.release();
        panelCableIds.insert(cable->id);
        knownCableIds.insert(cable->id);
        auto* addition = new history::CableAdd;
        addition->setCable(cw);
        history.push_back(addition);
      }
      if (replacement && editSession) moveEditedMembers(false, false, true);
      if (replacement)
        restoreRegenerationView(panelPosition, viewOffset, viewZoom);
      positionHiddenMembers();
      if (!boundaries.empty() || (replacement && editSession)) {
        saveGroup();
        auto* updated = module->toJson();
        json_decref(current);
        current = updated;
      }
      transaction->added.actions.swap(history);
      json_decref(preset->newModuleJ);
      preset->newModuleJ = json_incref(current);
      if (replacement)
        state->push(transaction);
      else
        state->actions[presetIndex] = transaction;
    } else if (state->actionIndex > 0 &&
               size_t(state->actionIndex) <= state->actions.size()) {
      attachContainedHistory(state->actions[state->actionIndex - 1], module->id,
                             history, current, contents, ids);
    }
    for (auto* action : history) delete action;
    return true;
  } catch (const std::exception& e) {
    WARN("Beekapoo import: %s", e.what());
    if (committing) endAbstraction();
    for (auto& wire : wires)
      if (auto* cw = wire.get()) {
        homeRack->removeCable(cw);
        delete cw;
      }
    for (auto* w : created) {
      homeRack->removeModule(w);
      delete w;
    }
    for (auto& m : staged)
      if (m && APP->engine->getModule(m->id) == m.get())
        APP->engine->removeModule(m.get());
    for (const auto& path : stagedStorage) system::removeRecursively(path);
    for (auto* action : history) delete action;
    // Restore both the host and its original group immediately. A failed
    // replacement must not release its members or leave changed host knobs.
    fromJson(previousState);
    if (auto* saved = getModule<Module>()->takeRestore()) {
      if (json_integer_value(json_object_get(saved, "owner")) == module->id)
        restore(saved);
      else
        endAbstraction();
      json_decref(saved);
    }
    // Ask Rack to refresh expander neighbors at the restored positions.
    // A request at an existing position either refreshes them or does nothing.
    if (!homeRack->requestModulePos(this, box.pos))
      for (auto* w : homeRack->getModules())
        if (w != this && homeRack->requestModulePos(w, w->box.pos)) break;
    status = "Could not restore contained modules: " + std::string(e.what());
    if (preset && !replacement) {
      json_decref(preset->newModuleJ);
      preset->newModuleJ = json_incref(previousState);
      state->actions[presetIndex] = new ContainedPresetHistory(preset);
    }
    return false;
  }
}
#include "Beekapoo/patch/BeekapooCopy.hpp"
#include "Beekapoo/patch/BeekapooPortableCommands.hpp"
void Beekapoo::duplicateAction(bool cables) {
  if (!module) return;
  ScopedGroupCopyPolicy scope({this}, cables);
  app::ModuleWidget::cloneAction(cables);
}
