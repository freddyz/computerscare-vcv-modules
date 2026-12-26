#pragma once

// Rack translates the whole selection after rounding each position to grid.
// Relative grid positions distinguish multiple controllers of the same model.
inline Vec mappingGrid(Vec pos) {
  return ((pos - RACK_OFFSET) / RACK_GRID_SIZE).round();
}
inline json_t* mappingSlots(json_t* state) {
  return json_object_get(json_object_get(state, "data"), "maps");
}

// Rack drops a pasted ParamHandle when the original already owns its target.
// Save just the links across each container boundary, never the controller's
// settings. The temporary contents only exist during selection serialization.
inline void captureSelectionMappings() {
  const auto& selected = APP->scene->rack->getSelected();
  std::map<int64_t, Beekapoo*> owners;
  for (auto* w : selected)
    if (auto* owner = dynamic_cast<Beekapoo*>(w))
      if (owner->getModule<Module>()->copyContents)
        for (auto& member : owner->members) owners[member.id] = owner;
  if (owners.empty()) return;
  for (auto* w : selected) {
    if (dynamic_cast<Beekapoo*>(w) || owners.count(w->module->id)) continue;
    auto* state = APP->engine->moduleToJson(w->module);
    DEFER({ json_decref(state); });
    auto* slots = mappingSlots(state);
    std::map<Beekapoo*, json_t*> links;
    size_t i;
    json_t* slot;
    json_array_foreach(slots, i, slot) {
      json_int_t target;
      int param;
      if (json_unpack(slot, "{s:I,s:i}", "moduleId", &target, "paramId",
                      &param) ||
          param < 0 || !owners.count(target) ||
          !APP->engine->getParamHandle(target, param))
        continue;
      auto* owner = owners.at(target);
      auto*& list = links[owner];
      if (!list) {
        auto* contents = owner->getModule<Module>()->copyContents;
        auto* controllers = json_object_get(contents, "selectionMappings");
        if (!controllers) {
          controllers = json_array();
          json_object_set_new(contents, "selectionMappings", controllers);
        }
        Vec offset = mappingGrid(w->box.pos) - mappingGrid(owner->box.pos);
        auto* model = w->module->model;
        list = json_array();
        json_array_append_new(
            controllers,
            json_pack("{s:s,s:s,s:i,s:i,s:o}", "plugin",
                      model->plugin->slug.c_str(), "model", model->slug.c_str(),
                      "x", int(offset.x), "y", int(offset.y), "links", list));
      }
      json_array_append_new(list,
                            json_pack("[I,I,i]", json_int_t(i), target, param));
    }
  }
}

// Restrict lookup to sibling adds in this paste. Never bind by global model
// search or selection order, both of which can pick up the original mapper.
inline void restoreSelectionMappings(history::ComplexAction* batch,
                                     history::ModuleAdd* owner,
                                     json_t* contents,
                                     const std::map<int64_t, int64_t>& ids) {
  auto* controllers = json_object_get(contents, "selectionMappings");
  size_t i;
  json_t* item;
  json_array_foreach(controllers, i, item) {
    const char *pluginSlug, *modelSlug;
    int x, y;
    json_t* links;
    if (json_unpack(item, "{s:s,s:s,s:i,s:i,s:o}", "plugin", &pluginSlug,
                    "model", &modelSlug, "x", &x, "y", &y, "links", &links))
      continue;
    history::ModuleAdd* match = nullptr;
    for (auto* action : batch->actions) {
      auto* add = dynamic_cast<history::ModuleAdd*>(action);
      if (!add || !add->model || add == owner ||
          dynamic_cast<history::ModuleRemove*>(add) ||
          add->model->slug != modelSlug ||
          add->model->plugin->slug != pluginSlug ||
          mappingGrid(add->pos) - mappingGrid(owner->pos) != Vec(x, y))
        continue;
      if (match) {
        match = nullptr;
        break;
      }
      match = add;
    }
    if (!match) continue;
    auto* mapper = APP->engine->getModule(match->moduleId);
    if (!mapper || mapper->model != match->model) continue;
    auto* state = APP->engine->moduleToJson(mapper);
    DEFER({ json_decref(state); });
    auto* slots = mappingSlots(state);
    bool changed = false;
    size_t j;
    json_t* link;
    json_array_foreach(links, j, link) {
      json_int_t index, old;
      int param;
      if (json_unpack(link, "[I,I,i]", &index, &old, &param) || index < 0 ||
          param < 0 || !ids.count(old))
        continue;
      auto* target = APP->engine->getModule(ids.at(old));
      auto* slot = json_array_get(slots, index);
      json_int_t current;
      int currentParam;
      if (!target || target->id == owner->moduleId ||
          size_t(param) >= target->params.size() ||
          json_unpack(slot, "{s:I,s:i}", "moduleId", &current, "paramId",
                      &currentParam) ||
          (current != -1 && (current != old || currentParam != param)) ||
          APP->engine->getParamHandle(target->id, param))
        continue;
      json_object_set_new(slot, "moduleId", json_integer(target->id));
      json_object_set_new(slot, "paramId", json_integer(param));
      changed = true;
    }
    if (!changed) continue;
    // Let the controller rebuild its own handles under Rack's engine lock.
    // Keep the original add position and record the actual result for Redo.
    try {
      APP->engine->moduleFromJson(mapper, state);
      auto* updated = APP->engine->moduleToJson(mapper);
      json_decref(match->moduleJ);
      match->moduleJ = updated;
    } catch (const std::exception& e) {
      // A controller rejecting its own snapshot must not abort the subpatch
      // import or prevent the child add actions from reaching Rack history.
      WARN("Beekapoo: could not restore %s mappings: %s", modelSlug, e.what());
    }
  }
}
