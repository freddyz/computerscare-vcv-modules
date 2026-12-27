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
  auto* previousRoot = APP->event->rootWidget;
  DEFER({ APP->event->rootWidget = previousRoot; });
  APP->event->rootWidget = APP->scene;
  beekapoo::installRackHooks();
  int failures = 0;
  for (bool inside : {true, false})
    for (int command : {0, 1, 2, 3}) {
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
      if (command >= 2) {
        int mods = RACK_MOD_CTRL | (command == 3 ? GLFW_MOD_SHIFT : 0);
        APP->event->setSelectedWidget(nullptr);
        APP->event->setHoveredWidget(rack);
        require(
            APP->event->handleKey(Vec(40, 80), GLFW_KEY_D, 0, GLFW_PRESS, mods),
            "Duplicate shortcut was not handled");
        APP->event->handleKey(Vec(40, 80), GLFW_KEY_D, 0, GLFW_RELEASE, mods);
      } else if (command == 1)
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
                   command == 0   ? "paste"
                   : command == 1 ? "duplicate"
                   : command == 2 ? "Cmd+D"
                                  : "Cmd+Shift+D",
                   ok ? "OK" : "LOST", (long long)json_integer_value(id));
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
  if (!library) return;

  // Match the Buchla report's five controller layouts using stand-in DSP
  // targets. A spare parameter identifies each target across ID changes.
  rack->clear();
  APP->history->clear();
  struct Link {
    int slot, target, param;
  };
  const std::vector<std::vector<Link>> links = {
      {{0, 0, 2},
       {1, 1, 0},
       {4, 0, 0},
       {8, 0, 1},
       {12, 2, 7},
       {16, 2, 8},
       {20, 1, 2}},
      {{0, 3, 2},
       {1, 1, 1},
       {4, 3, 0},
       {8, 3, 1},
       {12, 4, 7},
       {16, 4, 8},
       {20, 3, 3}},
      {{0, 5, 0}, {4, 6, 1}, {5, 7, 1}},
      {{0, 8, 2},
       {1, 9, 1},
       {4, 8, 0},
       {8, 8, 1},
       {12, 10, 7},
       {16, 10, 8},
       {20, 8, 3}},
      {{0, 11, 2},
       {1, 9, 0},
       {4, 11, 0},
       {8, 11, 1},
       {12, 12, 7},
       {16, 12, 8},
       {20, 9, 2}}};
  std::vector<app::ModuleWidget*> targets, controllers;
  rack->deselectAll();
  for (int i = 0; i < 13; i++) {
    auto* w = add(gain, Vec(i * 150, 0));
    w->module->params[23].setValue(i / 16.f);
    targets.push_back(w);
    rack->select(w, true);
  }
  auto* host = static_cast<Host*>(add(modelBeekapooPreview, Vec(2100, 0)));
  host->collapse();
  host->step();
  rack->deselectAll();
  rack->select(host, true);
  for (size_t i = 0; i < links.size(); i++) {
    auto* w = add(mapper, Vec(300 * i, 380));
    auto* state = APP->engine->moduleToJson(w->module);
    DEFER({ json_decref(state); });
    for (auto link : links[i]) {
      auto* slot = json_array_get(beekapoo::mappingSlots(state), link.slot);
      require(slot, "Missing PatchMaster slot");
      json_object_set_new(slot, "moduleId",
                          json_integer(targets[link.target]->module->id));
      json_object_set_new(slot, "paramId", json_integer(link.param));
      json_object_set_new(slot, "rangeMin", json_real(.125));
      json_object_set_new(slot, "rangeMax", json_real(.875));
    }
    APP->engine->moduleFromJson(w->module, state);
    controllers.push_back(w);
    rack->select(w, true);
  }
  auto* selection = beekapoo::portableBeekapooSelection();
  DEFER({ json_decref(selection); });
  std::set<int64_t> previous;
  for (int pass = 0; pass < 3; pass++) {
    // In an empty rack the old IDs are unclaimed. The controller then
    // retains those IDs instead of clearing the slots during deserialization.
    if (pass == 2) {
      rack->clear();
      APP->history->clear();
      host = nullptr;
    }
    auto* fragment = json_deep_copy(selection);
    rack->pasteJsonAction(fragment);
    json_decref(fragment);
    APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
    Host* copy = nullptr;
    std::map<float, app::ModuleWidget*> pasted;
    for (auto* w : rack->getSelected()) {
      if (w->module->model == mapper) pasted[w->box.pos.x] = w;
      if (auto* h = dynamic_cast<Host*>(w)) copy = h;
    }
    require(copy && copy != host && pasted.size() == links.size(),
            "Expected five copied mappers and one host");
    copy->step();
    require(copy->members.size() == targets.size(),
            "All mapped modules copied");
    for (auto& m : copy->members)
      require(previous.insert(m.id).second, "Repeated paste reused a child");
    size_t i = 0;
    for (auto& item : pasted) {
      auto* state = APP->engine->moduleToJson(item.second->module);
      DEFER({ json_decref(state); });
      for (auto link : links[i]) {
        auto* slot = json_array_get(beekapoo::mappingSlots(state), link.slot);
        auto* target = APP->engine->getModule(
            json_integer_value(json_object_get(slot, "moduleId")));
        require(target && copy->contains(target) &&
                    target->params[23].getValue() == link.target / 16.f &&
                    json_integer_value(json_object_get(slot, "paramId")) ==
                        link.param &&
                    APP->engine->getParamHandle(target->id, link.param),
                "Wrong copied controller, slot or target");
        require(
            json_number_value(json_object_get(slot, "rangeMin")) == .125 &&
                json_number_value(json_object_get(slot, "rangeMax")) == .875,
            "Mapping range changed");
        if (host)
          require(APP->engine->getParamHandle(targets[link.target]->module->id,
                                              link.param),
                  "Lost source binding");
      }
      ++i;
    }
  }
  std::puts(
      "PatchMaster: repeated and fresh-patch pastes of 5 controllers, 31 "
      "mappings, 13 "
      "targets and ranges passed");
}
