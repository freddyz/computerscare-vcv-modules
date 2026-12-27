#pragma once

// The runner creates its scene before it registers the fixture plugin.
// Build a real Rack browser containing the registered model for this test.
template <class Add,class Require>
void testBeekEditBrowser(Add add,Require require) {
  auto* scene=APP->scene;
  auto* original=scene->browser;
  auto* model=modelBeekapooPreview;
  auto name=model->name;
  model->name="Beekapoo";
  app::browserInit();
  auto* browser=app::browserCreate();
  browser->hide();
  scene->addChild(browser);
  scene->browser=browser;
  DEFER({
    scene->rack->clear();
    APP->history->clear();
    scene->browser=original;
    scene->removeChild(browser);
    delete browser;
    model->name=name;
  });
  auto* group=static_cast<beekapoo::Beekapoo*>(add(model, RACK_OFFSET));
  auto* search=browser->getFirstDescendantOfType<ui::TextField>();
  require(search && !model->hidden,"Browser fixture needs a visible Beekapoo");
  search->setText("Beekapoo");
  group->editSubpatch();
  auto count=scene->rack->getModules().size();
  auto history=APP->history->actionIndex;
  for(int pass=0;pass<2;++pass) {
    browser->show();
    if(pass) {
      search->setText("");
      search->setText("Beekapoo");
    }
    widget::Widget::ActionEvent enter;
    search->onAction(enter);
    require(browser->visible && scene->rack->getModules().size()==count &&
            APP->history->actionIndex==history, "Edit blocks cached and fresh Beekapoo searches before placement");
    browser->hide();
    require(!model->hidden,"Closing the browser releases the edit filter");
  }
  group->editSubpatch();
  browser->show();
  widget::Widget::ActionEvent enter;
  search->onAction(enter);
  require(!browser->visible && scene->rack->getModules().size()==count+1,
          "Done restores Beekapoo in the current browser search");
  std::puts("Edit browser filtering and restoration passed");
}


template <class Require>
void testBeekSelectionAvailability(Require require) {
  auto* model = modelBeekapooPreview;
  const auto& plugin = model->plugin->slug;
  auto whitelist = settings::moduleWhitelist;
  auto infos = settings::moduleInfos;
  bool hidden = model->hidden;
  auto& showCreate = beekapoo::preferences().showCreateBeekapoo;
  bool savedShowCreate = showCreate;
  DEFER({
    settings::moduleWhitelist.swap(whitelist);
    settings::moduleInfos.swap(infos);
    model->hidden = hidden;
    showCreate = savedShowCreate;
  });
  auto check = [&](bool available) {
    testBeekEditMenu("", 1.f, false, require, available);
    ui::Menu menu;
    APP->scene->rack->appendSelectionContextMenu(&menu);
    auto before = menu.children.size();
    findBeekRackHooks()->wrapMenus(&menu);
    require(menu.children.size() == before + (available ? 2 : 0),
            "Unavailable Beekapoo must leave no selection menu separator");
    if (available)
      require(dynamic_cast<beekapoo::CreateBeekapooMenuItem*>(menu.children.back()),
              "Available Beekapoo must appear in the selection menu");
  };
  settings::moduleWhitelist.erase(plugin);
  showCreate = false;
  check(false);
  showCreate = true;
  check(true);
  auto& entry = settings::moduleWhitelist[plugin];
  entry.moduleSlugs.insert("computerscare-blunch");
  check(false);
  entry.moduleSlugs.insert(model->slug);
  check(true);
  entry.moduleSlugs.clear();
  check(false);
  entry.subscribed = true;
  check(true);
  settings::moduleInfos[plugin][model->slug].enabled = false;
  check(false);
  settings::moduleInfos[plugin][model->slug].enabled = true;
  model->hidden = true;
  check(false);
  std::puts("Beekapoo browser availability in Edit and selection menus passed");
}

template <class Add, class Require>
void testBeekSelectionDefaults(const std::string& output, float scale, Add add,
                               Require require, plugin::Model* gainModel) {
  auto* rack = APP->scene->rack;
  auto& prefs = beekapoo::preferences();
  struct Restore {
    bool& value;
    bool saved;
    ~Restore() { value = saved; }
  } restore{prefs.startEmpty, prefs.startEmpty};
  for (int scenario = 0; scenario < 4; ++scenario) {
    rack->clear();
    APP->history->clear();
    prefs.startEmpty = scenario != 0;
    bool connected = scenario != 1;
    auto* a = add(gainModel, Vec(0, 0));
    auto* b = add(gainModel, Vec(90, 0));
    auto* outside = add(gainModel, Vec(600, 0));
    auto aId = a->module->id, bId = b->module->id;
    auto outsideId = outside->module->id;
    a->module->params[0].setValue(1.25f);
    b->module->params[0].setValue(.5f);
    std::vector<int64_t> cables;
    auto wire = [&](app::PortWidget* from, app::PortWidget* to) {
      auto* cable = new engine::Cable;
      cable->outputModule = from->module;
      cable->outputId = from->portId;
      cable->inputModule = to->module;
      cable->inputId = to->portId;
      APP->engine->addCable(cable);
      auto* widget = new app::CableWidget;
      widget->setCable(cable);
      rack->addCable(widget);
      cables.push_back(cable->id);
    };
    wire(a->getOutput(0), b->getInput(0));
    if (connected) {
      wire(outside->getOutput(1), a->getInput(0));
      wire(b->getOutput(0), outside->getInput(0));
      for (int ch = 0; ch < 4; ++ch)
        outside->module->outputs[1].setVoltage(float(ch + 1), ch);
      outside->module->outputs[1].setChannels(4);
    }
    rack->deselectAll();
    rack->select(a, true);
    if (scenario == 3) {
      auto* old = static_cast<beekapoo::Beekapoo*>(
          add(modelBeekapooPreview, Vec(300, 0)));
      old->collapse();
      old->exposeParameter(aId, 0);
      old->expose(old->find(aId), old->find(aId)->getInput(2));
      old->expose(old->find(aId), old->find(aId)->getOutput(2));
      old->saveGroup();
      rack->deselectAll();
      rack->select(old, true);
    }
    rack->select(b, true);
    if (scenario == 0) testBeekSelectionAvailability(require);
    beekapoo::createSelectedGroup();
    beekapoo::Beekapoo* owner = nullptr;
    for (auto* w : rack->getSelected())
      if (auto* group = dynamic_cast<beekapoo::Beekapoo*>(w)) owner = group;
    require(owner && owner->members.size() == 2,
            "Create must contain both selected modules");
    require(owner->box.size.x == 8 * RACK_GRID_WIDTH &&
                owner->getModule<beekapoo::Module>()->panelWidth.load() ==
                    8 * RACK_GRID_WIDTH,
            "Create from selection starts at 8 HP without a resize");
    require(!owner->getModule<beekapoo::Module>()->getPatchName().empty() &&
                owner->headerArtworkArea.size.y > 0,
            "The generated title has visible space immediately after creation");
    require(owner->managementButtons[0]->visible &&
                owner->managementButtons[0]->icon == 3 &&
                owner->managementButtons[0]->label() == "2",
            "Create from selection shows Edit with the module count");
    if (scenario < 2) {
      auto* parent = owner->parent;
      auto pos = owner->box.pos;
      parent->removeChild(owner); owner->box.pos = Vec();
      capture(owner, output + (scenario ? "/created-empty.png" : "/created-default.png"), scale, false);
      owner->box.pos = pos; parent->addChild(owner);
    }
    auto ownerId = owner->module->id;
    auto verify = [&] {
      owner = dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(ownerId));
      require(owner, "Created owner must exist");
      owner->step();
      require(owner->box.size.x == 8 * RACK_GRID_WIDTH &&
                  owner->headerArtworkArea.size.y > 0,
              "Initial width and visible title survive stepping, Undo/Redo and reload");
      require(APP->engine->getModule(aId)->params[0].getValue() == 1.25f &&
                  APP->engine->getModule(bId)->params[0].getValue() == .5f,
              "Changing initial exposure must not change source parameters");
      for (auto id : cables)
        require(rack->getCable(id), "Create must retain every cable identity");
      if (prefs.startEmpty) {
        require(owner->parameters.empty(),
                "Empty-start selection has no exposed parameters");
        // In scenario 3 the old owner's output now feeds another member.
        // The cable stays live, but its old panel jack is no longer needed.
        require(owner->ports.size() == size_t(connected ? 2 : 0),
                "Empty-start selection retains only boundary ports");
        for (const auto& p : owner->ports)
          require(p.id == (p.input ? aId : bId) && p.portId == 0 &&
                      !owner->canClearExposure(p),
                  "Every retained jack must face the outside module");
      } else {
        require(!owner->parameters.empty() && owner->ports.size() >= 2,
                "Disabled preference retains randomized default exposures");
      }
      APP->engine->stepBlock(8);
      if (connected) {
        auto* sink = APP->engine->getModule(outsideId);
        for (int ch = 0; ch < 4; ++ch)
          require(
              std::abs(sink->inputs[0].getVoltage(ch) - .625f * (ch + 1)) <
                  .0001f,
              "Boundary and internal connections must retain their signals");
      }
    };
    verify();
    auto portCount = owner->ports.size(), paramCount = owner->parameters.size();
    APP->history->undo();
    require(!rack->getModule(ownerId),
            "One Undo removes the newly created Beek");
    APP->history->redo();
    verify();
    require(owner->ports.size() == portCount &&
                owner->parameters.size() == paramCount,
            "Redo restores the chosen exposures without rerolling");
    auto* patch = APP->engine->toJson();
    rack->mergeJson(patch);
    rack->clear();
    APP->engine->fromJson(patch);
    rack->fromJson(patch);
    json_decref(patch);
    // The fixture's unprocessed output is a source signal, not saved state.
    auto* source = APP->engine->getModule(outsideId);
    source->outputs[1].setChannels(4);
    for (int ch = 0; ch < 4; ++ch)
      source->outputs[1].setVoltage(float(ch + 1), ch);
    verify();
    if (scenario == 2) {
      owner->requestedWidth = 150;
      owner->layoutControls();
      auto* parent = owner->parent;
      auto pos = owner->box.pos;
      parent->removeChild(owner);
      owner->box.pos = Vec();
      capture(owner, output + "/selection-patched-only.png", scale, false);
      owner->box.pos = pos;
      parent->addChild(owner);
    }
  }
  rack->clear();
  APP->history->clear();
  auto saved = prefs;
  DEFER({ prefs = saved; });
  prefs.startEmpty = true;
  prefs.arrangement = 1;
  prefs.hideControls = prefs.lockExposure = true;
  auto* empty = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec()));
  empty->step();
  require(empty->arrangeByModule && !empty->groupPortsByModule &&
          empty->controlsHidden && empty->exposureLocked(), "New empty Beek inherits user defaults");
  auto emptyId = empty->module->id;
  prefs.arrangement = 2;
  auto* child = add(gainModel,Vec(450,0));
  rack->deselectAll();
  rack->select(child,true);
  rack->select(add(gainModel,Vec(600,0)),true);
  beekapoo::createSelectedGroup();
  beekapoo::Beekapoo* created = nullptr;
  for(auto* selected : rack->getSelected())
    if(auto* group=dynamic_cast<beekapoo::Beekapoo*>(selected)) created=group;
  require(created && created->arrangeByModule && created->groupPortsByModule &&
          created->controlsHidden && created->exposureLocked(),"Selection uses all three defaults");
  auto createdId = created->module->id;
  created->arrangeByModule = created->groupPortsByModule = false;
  created->getModule<beekapoo::Module>()->hideControls.store(false);
  created->getModule<beekapoo::Module>()->lockExposure.store(false);
  created->layoutControls();
  created->saveGroup();
  auto* patch=APP->engine->toJson();
  rack->mergeJson(patch);
  rack->clear();
  APP->engine->fromJson(patch);
  rack->fromJson(patch);
  json_decref(patch);
  empty=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(emptyId));
  created=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(createdId));
  require(empty && created,"Restore both panels");
  empty->step();
  created->step();
  require(empty->arrangeByModule && !empty->groupPortsByModule &&
          empty->controlsHidden && empty->exposureLocked(),"Empty Beek keeps its original defaults");
  require(!created->arrangeByModule && !created->controlsHidden && !created->exposureLocked(),
          "Saved overrides take precedence over current user defaults");
  rack->clear();
  APP->history->clear();
  std::puts(
      "Selection defaults: preference on/off, connected/unconnected "
      "selections, existing Beek, signals, Undo/Redo and patch reload passed");
}
