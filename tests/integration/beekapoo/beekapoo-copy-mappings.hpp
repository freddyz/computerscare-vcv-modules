#pragma once

template <class Add, class Require>
void testBeekCopyMappings(plugin::Model* gain, plugin::Model* mapper, Add add,
                          Require require) {
  auto* rack = APP->scene->rack;
  using Host = beekapoo::Beekapoo;
  // Use the existing ParamHandle fixture by default, or an isolated copy of
  // the user's MindMeld binary to exercise PatchMaster's actual serializer.
  void* library = nullptr;
  DEFER({
    if (library) dlclose(library);
  });
  plugin::Plugin mindmeld;
  if (auto* path = std::getenv("BEEKAPOO_MINDMELD_DIR")) {
    mindmeld.path = path;
    auto binary = asset::plugin(pluginInstance,
                                "build/integration/mindmeld-preview.dylib");
    library = dlopen(binary.c_str(), RTLD_NOW | RTLD_LOCAL | RTLD_FIRST);
    if (!library) throw std::runtime_error(dlerror());
    auto init =
        reinterpret_cast<void (*)(plugin::Plugin*)>(dlsym(library, "init"));
    auto* manifest =
        json_load_file((mindmeld.path + "/plugin.json").c_str(), 0, nullptr);
    require(init && manifest, "MindMeld plugin and manifest required");
    DEFER({ json_decref(manifest); });
    mindmeld.fromJson(manifest);
    init(&mindmeld);
    mindmeld.modulesFromJson(json_object_get(manifest, "modules"));
    plugin::plugins.push_back(&mindmeld);
  }
  DEFER({
    rack->clear();
    APP->history->clear();
    if (library) plugin::plugins.pop_back();
  });
  if (library) mapper = plugin::getModel("MindMeldModular", "PatchMaster");
  require(mapper, "Missing mapper model");
  int failures = 0;
  for (bool inside : {true, false})
    for (bool duplicate : {false, true}) {
      rack->clear();
      APP->history->clear();
      auto* target = add(gain, Vec());
      auto* controller = add(mapper, Vec(500, 0));
      const auto controllerId = controller->module->id;
      auto* host = static_cast<Host*>(add(modelBeekapooPreview, Vec(1000, 0)));
      auto* json = APP->engine->moduleToJson(controller->module);
      auto* slot = json_array_get(
          json_object_get(json_object_get(json, "data"), "maps"), 0);
      require(slot, "Expected a mapping slot");
      json_object_set_new(slot, "moduleId", json_integer(target->module->id));
      json_object_set_new(slot, "paramId", json_integer(0));
      APP->engine->moduleFromJson(controller->module, json);
      json_decref(json);
      auto* original = APP->engine->getParamHandle(target->module->id, 0);
      require(original && original->module == target->module,
              "Source binding missing");
      rack->deselectAll();
      rack->select(target, true);
      if (inside) rack->select(controller, true);
      host->collapse();
      host->step();
      rack->deselectAll();
      rack->select(host, true);
      if (!inside) rack->select(controller, true);
      if (duplicate)
        beekapoo::duplicateBeekapooSelection(false);
      else {
        auto* selection = beekapoo::portableBeekapooSelection();
        rack->pasteJsonAction(selection);
        json_decref(selection);
      }
      APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
      Host* copy = nullptr;
      for (auto* w : rack->getModules())
        if (w != host && dynamic_cast<Host*>(w)) copy = static_cast<Host*>(w);
      require(copy, "Copy missing");
      copy->step();
      engine::Module* child = nullptr;
      engine::Module* mapped = nullptr;
      for (auto& member : copy->members) {
        auto* module = member.widget->module;
        if (module->model == gain) child = module;
        if (inside && module->model == mapper) mapped = module;
      }
      if (!inside)
        for (auto* w : rack->getModules())
          if (w->module->id != controllerId && w->module->model == mapper)
            mapped = w->module;
      require(child && child != target->module && mapped, "Copy incomplete");
      require(mapped->id != controllerId, "Expected an independent mapper");
      auto* state = APP->engine->moduleToJson(mapped);
      auto* first = json_array_get(
          json_object_get(json_object_get(state, "data"), "maps"), 0);
      auto* id = json_object_get(first, "moduleId");
      auto* handle = APP->engine->getParamHandle(child->id, 0);
      bool ok = json_is_integer(id) && json_integer_value(id) == child->id &&
                handle && handle->module == child;
      std::fprintf(stderr, "%s %s %s mapping: %s (slot %lld)\n",
                   mapper->slug.c_str(), inside ? "internal" : "external",
                   duplicate ? "duplicate" : "paste", ok ? "OK" : "LOST",
                   (long long)json_integer_value(id));
      json_decref(state);
      require(APP->engine->getParamHandle(target->module->id, 0) == original &&
                  original->module == target->module,
              "Copy stole original mapping");
      if (!ok)
        ++failures;
      else {
        auto childId = child->id;
        auto mappedId = mapped->id;
        APP->history->undo();
        require(
            !APP->engine->getModule(childId) &&
                !APP->engine->getModule(mappedId) &&
                APP->engine->getParamHandle(target->module->id, 0) == original,
            "Undo must remove only the copy");
        APP->history->redo();
        auto* restored = APP->engine->getParamHandle(childId, 0);
        require(restored && restored->module &&
                    restored->module == APP->engine->getModule(childId) &&
                    APP->engine->getModule(mappedId),
                "Redo lost copied binding");
      }
    }
  require(!failures, "Copied mapper must point to the copied member");
}
