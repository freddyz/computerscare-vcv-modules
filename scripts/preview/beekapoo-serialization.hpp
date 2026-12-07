#pragma once
// Regression tests for reference-only saves and explicit portable commands.
// Lean files are made by removing ONLY contents from native Rack saves;
// portable operations use the actual user commands, with no injected payload.
template<class Add, class Require>
void testBeekSerialization(const std::string& output, float scale, Add add,
                           Require require, plugin::Model* gainModel,
                           plugin::Model* mapperModel) {
  using Owner = beekapoo::Beekapoo;
  using Module = beekapoo::Module;
  auto* rack = APP->scene->rack;
  const char* clipboard = glfwGetClipboardString(APP->window->win);
  const std::string previousClipboard = clipboard ? clipboard : "";
  DEFER({ glfwSetClipboardString(APP->window->win, previousClipboard.c_str()); });
  auto ids = [](const std::vector<int64_t>& list) { return std::set<int64_t>(list.begin(), list.end()); };
  auto clear = [&] { rack->clear(); APP->history->clear(); };
  auto settle = [&] {
    APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
    for (int i = 0; i < 3; ++i) rack->step();
  };
  auto owners = [&] {
    std::vector<Owner*> result;
    for (auto* w : rack->getModules())
      if (auto* o = dynamic_cast<Owner*>(w)) result.push_back(o);
    return result;
  };
  auto connect = [&](app::PortWidget* from, app::PortWidget* to) {
    auto* c = new engine::Cable;
    c->outputModule = from->module; c->outputId = from->portId;
    c->inputModule = to->module; c->inputId = to->portId;
    APP->engine->addCable(c);
    auto* w = new app::CableWidget; w->setCable(c);
    w->color = nvgRGB(91, 143, 211); rack->addCable(w);
  };
  auto fixture = [&](const std::string& title, bool multiple) {
    auto* voice = add(gainModel, Vec());
    auto* mapper = add(mapperModel, Vec(90, 0));
    voice->module->params[0].setValue(.37f);
    voice->module->params[6].setValue(.77f);
    mapper->module->params[0].setValue(.37f);
    APP->engine->updateParamHandle(
        &static_cast<beekapoofixture::Mapper*>(mapper->module)->handle,
        voice->module->id, 0);
    auto* owner = static_cast<Owner*>(add(modelBeekapooPreview, Vec(300, 0)));
    rack->deselectAll(); rack->select(voice, true); rack->select(mapper, true);
    owner->collapse(); owner->rename(title);
    for (int p : {0, 6}) owner->exposeParameter(voice->module->id, p);
    owner->expose(voice, voice->getInput(1));
    owner->expose(voice, voice->getOutput(0));
    owner->toggleRandomLock(voice->module->id, 6);
    owner->setControlLabels({{voice->module->id, 0, 6}}, "Held value");
    owner->setControlLabels({{voice->module->id, 1, 1}}, "Feedback");
    if (multiple) {
      owner->appendSequenceStep();
      voice->module->params[7].setValue(.62f);
      owner->sequenceButtons[4]->action();
      // Saved step and live sound deliberately differ.
      voice->module->params[7].setValue(1.43f);
    }
    // Self-patched exposed endpoints, including two stacked cables.
    connect(voice->getOutput(0), owner->findPort(owner->ports.front()));
    connect(voice->getOutput(0), owner->findPort(owner->ports.front()));
    settle(); owner->saveGroup();
    return owner;
  };
  auto verify = [&](Owner* owner, bool multiple) {
    if (owner) {
      auto* saved = owner->module->dataToJson();
      require(!json_object_get(saved,"contents") && !owner->getModule<Module>()->pendingContents,
              "Portable commands release their payload and do not affect later ordinary saves");
      json_decref(saved);
    }
    require(owner && owner->members.size() == 2,
            "Serialization restores exactly one voice and one mapper per Beek");
    engine::Module* voice = nullptr;
    beekapoofixture::Mapper* mapper = nullptr;
    for (const auto& member : owner->members) {
      auto* m = APP->engine->getModule(member.id);
      require(m && owner->find(member.id), "Every restored member has an engine module and widget");
      if (auto* map = dynamic_cast<beekapoofixture::Mapper*>(m)) mapper = map;
      else voice = m;
    }
    require(voice && mapper && mapper->handle.module == voice,
            "Portable mapper binds to its own restored voice, never the original");
    require(voice->params[0].getValue() == .37f && voice->params[6].getValue() == .77f,
            "Live parameter values survive serialization exactly");
    require(owner->randomLocked(voice->id, 6) && owner->customLabels.size() == 2,
            "Locks and custom labels survive with remapped member references");
    require(owner->parameters.size() == 2 && owner->ports.size() == 2,
            "Exposure mappings survive serialization");
    require(owner->parameters.front().knob->getParamQuantity() ==
                voice->paramQuantities[owner->parameters.front().paramId],
            "Restored front knob uses the original native quantity, not a copied parameter");
    require(owner->sequence.steps.size() == size_t(multiple ? 2 : 1),
            "Single live mode and multi-step bank retain their step counts");
    if (multiple) {
      require(voice->params[7].getValue() == 1.43f,
              "Loading does not overwrite unsaved live values with a sequence snapshot");
      bool saved = false;
      for (const auto& value : owner->sequence.steps.at(1))
        if (value.module == voice->id && value.param == 7)
          saved = value.getValue() == .62f;
      require(saved, "Saved sequence values remain distinct from live values");
    }
    int selfCables = 0;
    for (auto* cw : rack->getCompleteCables())
      if (cw->cable->outputModule == voice &&
          (cw->cable->inputModule == voice || cw->cable->inputModule == owner->module))
        ++selfCables;
    if (selfCables != 2) {
      std::fprintf(stderr,"Serialization self-patches: owner=%lld title=%s count=%d voice=%lld\n",(long long)owner->module->id,owner->getModule<Module>()->getPatchName().c_str(),selfCables,(long long)voice->id);
      auto* debug=APP->engine->toJson();rack->mergeJson(debug);
      json_dump_file(debug,(output+"/serialization-failure.json").c_str(),JSON_INDENT(2));json_decref(debug);
    }
    require(selfCables == 2, "Both stacked self-patches survive serialization");
    APP->engine->stepBlock(64);
    for (int ch = 0; ch < 4; ++ch)
      require(std::abs(voice->inputs[1].getVoltage(ch) - 2.f * .37f * (ch + 1)) < .0001f,
              "Restored stacked self-patches carry the original four-channel signal");
    checkBeekCablePresentation(require);
  };

  clear();
  auto* first = fixture("Serialization first", false);
  auto* second = fixture("Serialization second", true);
  const auto firstId = first->module->id, secondId = second->module->id;
  // Cross-Beek panel wiring must survive the native save/load path too.
  first->expose(first->find(first->members.front().id),
                first->find(first->members.front().id)->getOutput(2));
  second->expose(second->find(second->members.front().id),
                 second->find(second->members.front().id)->getInput(2));
  connect(first->findPort(first->ports.back()), second->findPort(second->ports.back()));
  // The verifier expects the two original exposed ports after this separate
  // cross-container assertion, so retain a baseline for all saved metadata.
  settle(); first->saveGroup(); second->saveGroup();
  const auto moduleIds = APP->engine->getModuleIds();
  const auto cableIds = APP->engine->getCableIds();
  auto* expected = APP->engine->toJson(); rack->mergeJson(expected);
  {
    auto* nodes = json_object_get(expected, "modules");
    for (size_t i = 0; i < json_array_size(nodes); ++i) {
      auto* node = json_array_get(nodes, i);
      if (beekapoo::isBeekPatchModule(node))
        require(!json_object_get(json_object_get(node, "data"), "contents"),
                "Migration contract: ordinary Rack serialization must omit contents");
    }
  }
  omitBeekContents(expected);
  DEFER({ json_decref(expected); });
  auto verifyReload = [&] {
    settle();
    // Rack sorts cables by input-module pointer, which changes after reload.
    const auto restoredCables = APP->engine->getCableIds();
    require(APP->engine->getModuleIds() == moduleIds &&
                restoredCables.size() == cableIds.size() && ids(restoredCables) == ids(cableIds),
            "Lean patch load reuses saved identities without duplicating modules or cables");
    auto* actual = APP->engine->toJson(); rack->mergeJson(actual);
    DEFER({ json_decref(actual); });
    auto* nodes = json_object_get(expected, "modules");
    for (size_t i = 0; i < json_array_size(nodes); ++i) {
      auto* before = json_array_get(nodes, i);
      auto id = json_integer_value(json_object_get(before, "id"));
      auto* m = APP->engine->getModule(id); require(m, "Native module survives lean restore");
      auto* after = m->toJson(); DEFER({ json_decref(after); });
      require(json_equal(json_object_get(before, "params"), json_object_get(after, "params")),
              "Every native parameter survives lean patch restore, including unexposed controls");
      if (!beekapoo::isBeekPatchModule(before)) continue;
      require(!json_object_get(json_object_get(after,"data"),"contents"),
              "Ordinary saves never retain an incoming portable or legacy snapshot");
      auto* a = json_object_get(json_object_get(before, "data"), "group");
      auto* b = json_object_get(json_object_get(after, "data"), "group");
      for (const char* key : {"members", "parameters", "ports", "randomLocks", "customLabels", "sequence"})
        require(json_equal(json_object_get(a, key), json_object_get(b, key)),
                "Lean load preserves membership, exposures, locks, labels and sequence state");
    }
    require(owners().size() == 2, "Native loader restores both Beeks exactly once");
    checkBeekCablePresentation(require);
  };
  // Actual Rack archive and recovery entry points, with only contents omitted.
  auto archive = output + "/serialization-lean.vcv";
  APP->patch->save(archive); omitBeekArchiveContents(archive);
  APP->patch->load(archive); verifyReload();
  // Older files may contain stale duplicate values. Native child state wins,
  // and the next ordinary save drops the old embedded snapshot completely.
  auto* legacy = APP->engine->toJson(); rack->mergeJson(legacy);
  auto* legacyNodes = json_object_get(legacy, "modules");
  for (size_t i = 0; i < json_array_size(legacyNodes); ++i) {
    auto* node = json_array_get(legacyNodes, i);
    if (!beekapoo::isBeekPatchModule(node)) continue;
    auto* owner = dynamic_cast<Owner*>(rack->getModule(json_integer_value(json_object_get(node,"id"))));
    auto* portable = owner->portableJson();
    auto* payload = json_object_get(json_object_get(portable,"data"),"contents");
    auto* children = json_object_get(payload,"modules");
    for (size_t j = 0; j < json_array_size(children); ++j)
      json_object_set_new(json_array_get(json_object_get(json_array_get(children,j),"params"),0),"value",json_real(1.91));
    json_object_set(json_object_get(node,"data"),"contents",payload);
    json_decref(portable);
  }
  APP->patch->fromJson(legacy); json_decref(legacy); verifyReload();
  APP->patch->saveAutosave();
  auto autosave = system::join(APP->patch->autosavePath, "patch.json");
  auto* recovery = json_load_file(autosave.c_str(), 0, nullptr);
  require(recovery, "Autosave fixture exists"); omitBeekContents(recovery);
  require(!json_dump_file(recovery, autosave.c_str(), JSON_INDENT(2)), "Write lean recovery fixture");
  json_decref(recovery);
  APP->patch->loadAutosave(); verifyReload();
  // Import just one Beek from the lean multi-Beek file into an existing one.
  auto* receiver = static_cast<Owner*>(add(modelBeekapooPreview, Vec(900, 0)));
  require(receiver->loadBeek(archive, secondId), "Import selected Beek without embedded contents");
  require(receiver->members.size() == 2 && receiver->sequence.steps.size() == 2,
          "Selected import preserves its sequence and excludes the other Beek");
  for (const auto& member : receiver->members)
    require(std::find(moduleIds.begin(), moduleIds.end(), member.id) == moduleIds.end(),
            "Import assigns fresh member IDs without stealing the live source");
  APP->history->undo(); receiver->step();
  require(receiver->members.empty(), "Undo selected import restores the empty receiver");
  APP->history->redo(); receiver->step();
  require(receiver->members.size() == 2, "Redo selected import restores all children");
  require(rack->getModule(firstId) && rack->getModule(secondId), "Import leaves existing Beeks untouched");
  clear();

  // Native selection paste/duplicate may create a widget before its first
  // step. A recovery save at that boundary must not lose the incoming package.
  auto* pendingSource = fixture("Pending copy", true);
  pendingSource->duplicateAction(false);
  auto* inFlight = APP->engine->toJson(); rack->mergeJson(inFlight);
  APP->patch->fromJson(inFlight); json_decref(inFlight); settle();
  require(owners().size() == 2 && APP->engine->getModuleIds().size() == 6,
          "Recovery during an unfinished duplicate preserves both complete groups");
  for (Owner* group : owners()) verify(group, true);
  clear();
  Owner* same = fixture("Same owner preset", true);
  auto originalChild = same->members.front().id;
  auto samePath = output + "/same-owner.vcvm";
  same->save(samePath);
  APP->engine->getModule(originalChild)->params[7].setValue(1.81f);
  same->loadAction(samePath);
  require(!same->getModule<Module>()->restorePending && !APP->engine->getModule(originalChild),
          "Same-owner native preset commits its replacement before another save");
  settle(); verify(same, true);
  APP->history->undo(); settle();
  require(APP->engine->getModule(originalChild) &&
          APP->engine->getModule(originalChild)->params[7].getValue() == 1.81f,
          "Same-owner native preset Undo restores the original live parameters");
  APP->history->redo(); settle(); verify(same, true); clear();

  // Exercise Rack's real lazily-built preset submenu, not only the public
  // Beek command methods. Preset file actions call base ModuleWidget methods.
  auto presetMenuAction = [&](Owner* owner, const std::string& label, char shortcut) {
    owner->createContextMenu();
    ui::MenuOverlay* overlay = nullptr;
    for (auto* child : APP->scene->children)
      if (auto* candidate = dynamic_cast<ui::MenuOverlay*>(child)) overlay = candidate;
    require(overlay, "Native module menu opened");
    bool invoked = false;
    std::function<void(ui::Menu*, int)> visit = [&](ui::Menu* menu, int depth) {
      for (auto* child : menu->children) {
        auto* item = dynamic_cast<ui::MenuItem*>(child);
        if (!item || invoked) continue;
        bool matches = shortcut ? !item->rightText.empty() && item->rightText.back() == shortcut
                                : item->text == label;
        if (matches) {
          widget::Widget::ActionEvent event; item->onAction(event); invoked = true;
        } else if (depth < 3) {
          std::unique_ptr<ui::Menu> nested(item->createChildMenu());
          if (nested) visit(nested.get(), depth + 1);
        }
      }
    };
    for (auto* child : overlay->children)
      if (auto* menu = dynamic_cast<ui::Menu*>(child)) visit(menu, 0);
    APP->scene->removeChild(overlay); delete overlay;
    require(invoked, "Native preset command found and invoked");
  };
  auto selectionMenuCopy = [&] {
    ui::Menu menu; rack->appendSelectionContextMenu(&menu);
    auto* hooks = findBeekRackHooks(); require(hooks, "Selection hooks installed");
    hooks->wrapMenus(&menu);
    int portableItems = 0; bool copied = false;
    for (auto* child : menu.children)
      if (auto* item = dynamic_cast<beekapoo::GroupPortableMenuItem*>(child)) {
        ++portableItems;
        if (!item->rightText.empty() && item->rightText.back() == 'C') {
          widget::Widget::ActionEvent event; item->onAction(event); copied = true;
        }
      }
    require(portableItems == 2 && copied, "Native selection Copy and Save are portable commands");
  };
  // No test supplies contents to these operations. The source is deleted and
  // its history discarded before paste/load, so a cached live pointer cannot pass.
  auto keyboard = [&](widget::Widget* target, int code) {
    APP->event->setSelectedWidget(nullptr);
    widget::EventContext context; widget::Widget::HoverKeyEvent event;
    event.context = &context; event.key = code; event.action = GLFW_PRESS; event.mods = RACK_MOD_CTRL;
    target->onHoverKey(event);
    require(event.isConsumed(), "Portable keyboard command is handled before Rack's reference-only default");
  };
  std::vector<std::string> failures;
  for (int operation = 0; operation < 9; ++operation) {
    try {
    std::printf("Serialization portable command %d\n", operation); std::fflush(stdout);
    auto* source = fixture("Portable source", true);
    verify(source, true);
    auto oldIds = APP->engine->getModuleIds();
    std::string path = output + "/serialization-copy" + (operation == 4 ? ".vcvm" : ".vcvs");
    if (operation == 0) source->duplicateAction(false);
    if (operation == 1) {
      rack->deselectAll(); rack->select(source, true);
      beekapoo::duplicateBeekapooSelection(false);
    }
    if (operation == 2) presetMenuAction(source, "", 'C');
    if (operation == 7) { rack->deselectAll(); keyboard(source, GLFW_KEY_C); }
    if (operation == 8) {
      rack->deselectAll(); rack->select(source, true);
      APP->event->setHoveredWidget(rack);
      keyboard(findBeekRackHooks(), GLFW_KEY_C);
      APP->event->setHoveredWidget(nullptr);
    }
    if (operation == 3) { rack->deselectAll(); rack->select(source, true); selectionMenuCopy(); }
    if (operation == 4) source->save(path);
    if (operation == 6) {
      auto dir = system::join(source->model->getUserPresetDirectory(), "Serialization-regression");
      system::createDirectories(dir);
      path = system::join(dir, "Portable regression.vcvm");
      source->save(path);
    }
    if (operation == 5) { rack->deselectAll(); rack->select(source, true); beekapoo::saveBeekapooSelection(path); }
    Owner* restored = nullptr;
    if (operation >= 2) {
      source->deleteGroupAction(); settle(); APP->history->clear();
      require(APP->engine->getModuleIds().empty() && APP->engine->getCableIds().empty(),
              "Copy/preset source and all children are gone before paste/load");
      if (operation == 2 || operation == 4 || operation == 6 || operation == 7) {
        restored = static_cast<Owner*>(add(modelBeekapooPreview, Vec(300, 0)));
        if (operation == 2) require(restored->pasteClipboardAction(), "Native module clipboard paste succeeds");
        else if (operation == 7) keyboard(restored, GLFW_KEY_V);
        else if (operation == 6) presetMenuAction(restored, "Portable regression", 0);
        else restored->loadAction(path);
        require(!restored->getModule<Module>()->restorePending,
                "Native preset/paste completes before returning, so an immediate save is safe");
      } else if (operation == 3 || operation == 8) rack->pasteClipboardAction();
      else rack->loadSelection(path);
    }
    settle();
    if (!restored)
      for (auto* owner : owners()) if (operation >= 2 || owner != source) restored = owner;
    verify(restored, true);
    const auto restoredId = restored->module->id;
    for (const auto& member : restored->members)
      require(std::find(oldIds.begin(), oldIds.end(), member.id) == oldIds.end(),
              "Every portable command creates independent member identities");
    if (operation < 2) verify(source, true);
    auto completeIds = APP->engine->getModuleIds();
    auto completeCables = APP->engine->getCableIds();
    APP->history->undo(); settle();
    require(APP->engine->getModuleIds().size() < completeIds.size(),
            "Undo removes imported children, not just their wrapper");
    APP->history->redo(); settle();
    require(ids(APP->engine->getModuleIds()) == ids(completeIds) && ids(APP->engine->getCableIds()) == ids(completeCables),
            "Redo restores exactly the same complete module/cable identities");
    restored = dynamic_cast<Owner*>(rack->getModule(restoredId)); verify(restored, true);
    if (operation == 0) {
      restored->requestedWidth = 300; restored->layoutControls();
      auto* parent = restored->parent; auto pos = restored->box.pos;
      parent->removeChild(restored); restored->box.pos = Vec();
      capture(restored, output + "/serialization-restored.png", scale, false);
      restored->box.pos = pos; parent->addChild(restored);
    }
    } catch (const std::exception& e) {
      failures.push_back("Portable command " + std::to_string(operation) + ": " + e.what());
      std::fprintf(stderr, "%s\n", failures.back().c_str());
    }
    clear();
  }
  // A selection containing two wrappers must remain two independent groups,
  // even when neither original survives and the clipboard is the only source.
  auto* a = fixture("Two-copy A", false);
  auto* b = fixture("Two-copy B", true);
  const auto originals = ids(APP->engine->getModuleIds());
  rack->deselectAll(); rack->select(a, true); rack->select(b, true);
  beekapoo::copyBeekapooSelection();
  beekapoo::deleteSelectionIncludingContents(); settle(); APP->history->clear();
  require(APP->engine->getModuleIds().empty(), "Delete both source Beeks before selection paste");
  rack->pasteClipboardAction(); settle();
  auto checkPair = [&] {
    auto groups = owners();
    require(groups.size() == 2 && APP->engine->getModuleIds().size() == 6,
            "Multi-Beek clipboard recreates exactly two independent groups");
    std::set<int64_t> claimed;
    for (Owner* group : groups) {
      verify(group, group->getModule<Module>()->getPatchName() == "Two-copy B");
      for (const auto& member : group->members)
        require(!originals.count(member.id) && claimed.insert(member.id).second,
                "Copied Beeks never share a child or claim a deleted original");
    }
  };
  checkPair(); APP->history->undo(); settle();
  require(APP->engine->getModuleIds().empty() && APP->engine->getCableIds().empty(),
          "Multi-Beek paste undo removes every copied child and cable");
  APP->history->redo(); settle(); checkPair(); clear();
  if (!failures.empty()) {
    std::string message = "Serialization regressions:";
    for (const auto& failure : failures) message += "\n" + failure;
    throw std::runtime_error(message);
  }
  std::puts("Serialization: lean native/recovery saves, multi-Beek import, native copy/preset/selection after source deletion, mapper isolation, stacked self-patches, live values, snapshots and Undo/Redo passed");
}
