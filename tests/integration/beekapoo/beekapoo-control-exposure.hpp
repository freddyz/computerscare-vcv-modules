#pragma once
// Exercise the original Rack menus and the exposed control menus, rather than
// substituting menu callbacks for the native click path.
template <class Add, class Require>
void testBeekControlExposure(const std::string& output, float scale, Add add,
                             Require require) {
  using namespace beekapoo;
  auto* rack = APP->scene->rack;
  auto* model = plugin::getModel("Fundamental", "VCO");
  auto* source = add(model, Vec());
  auto* other = add(model, Vec(150, 0));
  auto* outside = add(model, Vec(600, 0));
  auto* owner = static_cast<Beekapoo*>(add(modelBeekapooPreview, Vec(900, 0)));
  auto id = source->module->id;
  rack->deselectAll();
  rack->select(source, true);
  rack->select(other, true);
  owner->collapse();
  owner->clearExposureMappings(3);
  owner->exposeParameter(id, 2);
  owner->expose(source, source->getInput(0));
  owner->expose(source, source->getOutput(0));
  owner->requestedWidth = 240;
  owner->layoutControls();
  owner->saveGroup();
  auto menuItem = [&](ui::Menu* menu, const char* text) {
    ui::MenuItem* result = nullptr;
    bool inSection = false;
    for (auto* w : menu->children) {
      if (auto* label = dynamic_cast<ui::MenuLabel*>(w))
        if (label->text == "Beekapoo") inSection = true;
      if (auto* item = dynamic_cast<ui::MenuItem*>(w))
        if (item->text == text) {
          require(inSection, "Exposure action belongs under Beekapoo");
          result = item;
        }
    }
    require(result, "Expected exposure action must exist");
    return result;
  };
  widget::Widget::ActionEvent action;
  {
    ui::Menu menu;
    owner->parameters.front().knob->appendContextMenu(&menu);
    auto* remove = menuItem(&menu, "Unexpose");
    require(!remove->disabled, "Unpatched parameter can be unexposed");
    remove->onAction(action);
    require(!owner->mappingExposed({id, 0, 2}),
            "Unexpose removes only the mapping");
    APP->history->undo();
    owner->step();
    require(owner->mappingExposed({id, 0, 2}), "Undo restores the exposure");
    APP->history->redo();
    owner->step();
    require(!owner->mappingExposed({id, 0, 2}), "Redo removes it again");
  }
  owner->toggleMapping({id, 0, 2});
  owner->editSubpatch();
  auto* session = static_cast<RackEditSession*>(owner->editSession.get());
  session->step();
  auto nativeMenu = [&](LabelKey key) {
    Vec point;
    bool found = false;
    session->forControls([&](Rect r, app::PortWidget* port,
                             app::ParamWidget* param) {
      bool match = key.kind == 0 ? param && param->module->id == key.module &&
                                       param->paramId == key.index
                                 : port && port->module->id == key.module &&
                                       port->portId == key.index &&
                                       (port->type == engine::Port::INPUT) ==
                                           (key.kind == 1);
      if (match) {
        point = r.getCenter();
        found = true;
      }
    });
    require(found, "Original control must be available in Edit");
    widget::EventContext context;
    widget::Widget::ButtonEvent click;
    click.context = &context;
    click.pos = point;
    click.button = GLFW_MOUSE_BUTTON_RIGHT;
    click.action = GLFW_PRESS;
    click.mods = 0;
    session->onButton(click);
    require(click.isConsumed(), "Native menu click is consumed");
    auto* overlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    auto* menu =
        overlay ? dynamic_cast<ui::Menu*>(overlay->children.front()) : nullptr;
    require(menu, "Original control keeps its native menu");
    return menu;
  };
  auto closeMenu = [&](ui::Menu* menu) {
    auto* overlay = menu->parent;
    APP->scene->removeChild(overlay);
    delete overlay;
  };
  for (int mode = 0; mode < 3; ++mode) {
    session->exposeMode = mode == 1;
    session->randomLockMode = mode == 2;
    for (LabelKey key :
         std::vector<LabelKey>{{id, 0, 2}, {id, 1, 0}, {id, 2, 0}}) {
      auto* menu = nativeMenu(key);
      auto* remove = menuItem(menu, "Unexpose");
      require(!remove->disabled,
              "Unpatched original exposes Unexpose in every edit mode");
      if (mode == 0) {
        remove->onAction(action);
        require(!owner->mappingExposed(key), "Native Unexpose removes mapping");
      }
      closeMenu(menu);
      if (mode == 0) {
        menu = nativeMenu(key);
        auto* expose = menuItem(menu, "Expose");
        require(!expose->disabled,
                "Original menu offers Expose after Unexpose");
        expose->onAction(action);
        closeMenu(menu);
        require(owner->mappingExposed(key), "Native Expose restores mapping");
      }
    }
  }
  session->exposeMode = session->randomLockMode = false;
  require(owner->mappingHoverEnabled(),
          "Linked hover is available in Adjust mode");
  session->exposeMode = true;
  require(!owner->mappingHoverEnabled(), "Expose mode disables linked hover");
  require(owner->mappingHoverEnabled(true),
          "Expose mode allows source-to-panel highlights");
  session->exposeMode = false;
  session->randomLockMode = true;
  require(!owner->mappingHoverEnabled(), "Lock mode disables linked hover");
  session->randomLockMode = false;
  source = owner->find(id);
  auto* front = owner->parameters.front().knob;
  auto* original = source->getParam(2);
  auto renderHover = [&](const std::string& file) {
    struct Borrowed : widget::Widget {
      WeakPtr<widget::Widget> target;
      void draw(const DrawArgs& args) override {
        if (target) target->draw(args);
      }
      void drawLayer(const DrawArgs& args, int layer) override {
        if (target) target->drawLayer(args, layer);
      }
    };
    widget::Widget row;
    float x = 8;
    for (auto* target : std::vector<widget::Widget*>{owner, source, other}) {
      auto* proxy = new Borrowed;
      proxy->target = target;
      proxy->box = Rect(Vec(x, 24), target->box.size);
      row.addChild(proxy);
      x += target->box.size.x + 16;
    }
    row.box.size = Vec(x, 428);
    capture(&row, output + file, scale, false);
  };
  APP->event->setHoveredWidget(original);
  require(owner->mappingHovered({id, 0, 2}) &&
              !owner->mappingHovered({other->module->id, 0, 2}),
          "Original hover resolves only its matching exposed control");
  require(owner->mappingHovered({id, 0, 2}, false) &&
              !owner->mappingHovered({id, 0, 2}, true),
          "Original hover highlights only the front counterpart");
  renderHover("/hover-original.png");
  APP->event->setHoveredWidget(
      front->children.empty() ? front : front->children.front());
  require(owner->mappingHovered({id, 0, 2}),
          "Nested front-panel hover resolves the original");
  require(owner->mappingHovered({id, 0, 2}, true) &&
              !owner->mappingHovered({id, 0, 2}, false),
          "Front hover highlights only the original counterpart");
  renderHover("/hover-front.png");
  RackEditHighlight* layer = nullptr;
  for (auto& candidate : session->highlights)
    if (candidate && candidate->sourceModule.get() == source) layer = candidate.get();
  require(layer && layer->arrowTarget.get() == original, "Arrow follows the hovered source");
  auto seed = layer->arrowSeed;
  renderHover("/hover-held.png");
  require(layer->arrowSeed == seed, "Arrow stays still across frames");
  APP->event->setHoveredWidget(nullptr);
  renderHover("/hover-cleared.png");
  require(!layer->arrowTarget, "Leaving the target ends the highlight");
  bool wasGrouped = owner->arrangeByModule;
  owner->arrangeByModule = true;
  owner->toggleArrange();
  {
    auto* state = owner->getModule<beekapoo::Module>();
    auto previousWidth=owner->requestedWidth;
    auto originalHidden=state->hideControls.load();
    auto* parent=owner->parent;
    auto origin=owner->box.pos;
    parent->removeChild(owner);
    owner->box.pos=Vec();
    for(int hp : {3,5,8,14}) {
      for(bool hidden : {false,true}) {
        owner->requestedWidth=hp*15;
        state->hideControls.store(hidden);
        owner->layoutControls();
        auto done = owner->modeDoneBox();
        auto eye = owner->arrangeEditBox();
        require(!eye.intersects(done) && owner->titleFrame->box.contains(eye) &&
                !eye.intersects(owner->getInput(beekapoo::Module::ACTIONS_INPUT)->box),
                "Arrange eye stays clear of Done and Actions");
        auto jack = owner->getInput(beekapoo::Module::ACTIONS_INPUT)->box;
        require(!done.intersects(jack) && owner->titleFrame->box.contains(done),"Done stays clear of Actions input");
        capture(owner,output+"/mode-panel-"+std::to_string(hp)+(hidden?"-hidden":"")+".png",scale,false);
      }
    }
    owner->box.pos=origin;
    parent->addChild(owner);
    owner->requestedWidth=previousWidth;
    state->hideControls.store(originalHidden);
    owner->layoutControls();
  }
  for (auto& slot : owner->arrangeSlots) {
    if (slot.key.module != id) continue;
    bool block = slot.key.kind == PanelKey::Block;
    owner->aimArrangement(block ? slot.box.pos + Vec(4, 4) : slot.box.getCenter());
    renderHover(block ? "/arrange-hover-module.png" :
                slot.key.kind == PanelKey::Param ? "/arrange-hover-param.png" : "/arrange-hover-port.png");
    widget::Widget* expected = source;
    if (!block) {
      if (slot.key.kind == PanelKey::Param) expected = original;
      else if (slot.key.kind == PanelKey::Input || slot.key.kind == PanelKey::CommonInput)
        expected = source->getInput(slot.key.index);
      else expected = source->getOutput(slot.key.index);
    }
    require(layer->arrowTarget.get() == expected, "Arrange hover links to the exact source");
  }
  for (auto& caption : owner->controlLabels) {
    owner->aimArrangement(caption.renameBounds().getCenter());
    require(owner->highlightsSource(caption.targets.front()), "Caption hover targets its source");
  }
  owner->aimArrangement(Vec(-1,-1));
  for (int kind : {0, 1, 2, moduleHeadingLabel}) {
    int index = kind == 0 ? 2 : 0;
    owner->editControlLabel({id,kind,index},false);
    auto* editor = dynamic_cast<BeekNameEditor*>(owner->nameEditor.get());
    require(editor && editor->targets({id,kind,index}) &&
                !editor->targets({other->module->id,kind,index}),
            "Rename targets only the matching source instance");
    const char* files[] = {"/rename-source-param.png", "/rename-source-input.png",
                           "/rename-source-output.png", "/rename-source-module.png"};
    require(owner->highlightsSource({id,kind,index}), "Highlight active rename source");
    renderHover(files[kind]);
    if(kind==moduleHeadingLabel) {
      editor->panel->box.pos = Vec(-2000,-2000);
      widget::EventContext ctx;
      widget::Widget::ButtonEvent press;
      press.context=&ctx;
      press.action=GLFW_PRESS;
      press.button=GLFW_MOUSE_BUTTON_LEFT;
      press.pos=original->getRelativeOffset(original->box.size*.5f,APP->scene);
      editor->onButton(press);
      require(!editor->closed && editor->targets({id,0,2}) &&
              press.getTarget()==editor->field, "Switch to original parameter in Edit mode");
    }
    editor->close(false);
    require(!owner->nameEditor, "Closing clears the source highlight");
  }
  owner->toggleArrange();
  owner->arrangeByModule = wasGrouped;
  owner->layoutControls();
  session->exposeMode = true;
  APP->event->setHoveredWidget(original);
  require(owner->mappingHoverEnabled(true) && !owner->mappingHoverEnabled(),
          "Expose mode highlights only from source to panel");
  renderHover("/expose-minus.png");
  require(!layer->arrowTarget, "Direct source hover shows minus without an arrow");
  auto* unexposed = source->getParam(5);
  require(unexposed && !owner->mappingExposed({id, 0, 5}),
          "Plus example is unexposed");
  APP->event->setHoveredWidget(unexposed);
  renderHover("/expose-plus.png");
  require(!layer->arrowTarget, "Direct source hover shows plus without an arrow");
  auto clickSource = [&](LabelKey key) {
    Vec point;
    bool found = false;
    session->forControls([&](Rect r, app::PortWidget* port,
                             app::ParamWidget* param) {
      if (key.kind == 0
              ? param && param->module->id == key.module &&
                    param->paramId == key.index
              : port && port->module->id == key.module &&
                    port->portId == key.index &&
                    (port->type == engine::Port::INPUT) == (key.kind == 1)) {
        point = r.getCenter();
        found = true;
      }
    });
    require(found, "Expose click target exists");
    widget::EventContext context;
    widget::Widget::ButtonEvent click;
    click.context = &context;
    click.pos = point;
    click.button = GLFW_MOUSE_BUTTON_LEFT;
    click.action = GLFW_PRESS;
    click.mods = 0;
    session->onButton(click);
    require(click.isConsumed(), "Expose click is handled");
  };
  clickSource({id, 0, 5});
  require(owner->mappingExposed({id, 0, 5}), "Plus click exposes the control");
  clickSource({id, 0, 5});
  require(!owner->mappingExposed({id, 0, 5}),
          "Minus click unexposes the control");
  session->exposeMode = false;
  APP->event->setHoveredWidget(nullptr);
  require(!owner->mappingHovered({id, 0, 2}),
          "Leaving either control clears linked hover");
  for (bool input : {true, false}) {
    auto key = LabelKey{id, input ? 1 : 2, 0};
    auto* sourcePort = input ? source->getInput(0) : source->getOutput(0);
    PortFace* face = nullptr;
    for (auto& p : owner->ports)
      if (p.id == id && p.input == input && p.portId == 0) face = p.face;
    require(face, "Port face exists");
    APP->event->setHoveredWidget(sourcePort);
    require(owner->mappingHovered(key), "Original port hover resolves mapping");
    APP->event->setHoveredWidget(face);
    require(owner->mappingHovered(key), "Exposed port hover resolves mapping");
    APP->event->setHoveredWidget(nullptr);
    auto* cable = new engine::Cable;
    cable->inputModule = input ? source->module : outside->module;
    cable->inputId = 0;
    cable->outputModule = input ? outside->module : source->module;
    cable->outputId = 0;
    APP->engine->addCable(cable);
    auto* cw = new app::CableWidget;
    cw->setCable(cable);
    rack->addCable(cw);
    auto* menu = nativeMenu(key);
    require(menuItem(menu, "Unexpose")->disabled,
            "Wired jacks disable native Unexpose");
    closeMenu(menu);
    ui::Menu direct;
    owner->appendLabelMenu(&direct, key);
    require(menuItem(&direct, "Unexpose")->disabled,
            "Wired jacks disable front-panel Unexpose");
    session->exposeMode = true;
    clickSource(key);
    require(owner->mappingExposed(key) && rack->getCable(cable->id),
            "Expose-mode click cannot unexpose a patched jack");
    if (input) {
      APP->event->setHoveredWidget(sourcePort);
      renderHover("/expose-patched-port.png");
      APP->event->setHoveredWidget(nullptr);
    }
    session->exposeMode = false;
    owner->toggleMapping(key);
    require(owner->mappingExposed(key) && rack->getCable(cable->id),
            "Execution rechecks patching and preserves the cable");
    rack->removeCable(cw);
    delete cw;
  }
  APP->event->setHoveredWidget(nullptr);
  using Mode = Beekapoo::PanelMode;
  auto panelDone = [&] {
    widget::EventContext context;
    widget::Widget::ButtonEvent click;
    click.context = &context;
    click.button = GLFW_MOUSE_BUTTON_LEFT;
    click.action = GLFW_PRESS;
    click.pos = owner->modeDoneBox().getCenter();
    owner->onButton(click);
    require(click.isConsumed(), "Panel Done consumes the click");
  };
  auto renderMode = [&](const char* name, Mode mode) {
    require(owner->panelMode() == mode, "Header matches the active mode");
    auto* parent = owner->parent;
    auto pos = owner->box.pos;
    auto width = owner->requestedWidth;
    parent->removeChild(owner);
    owner->box.pos = Vec();
    for (int hp : {5, 8}) {
      owner->requestedWidth = hp * 15;
      owner->layoutControls();
      auto jack = owner->getInput(beekapoo::Module::ACTIONS_INPUT)->box;
      require(!owner->modeHeaderAt(jack.getCenter()) &&
              owner->modeHeaderAt(owner->modeDoneBox().getCenter()) == (mode != Mode::Normal),
              "Only active headers intercept Done and all leave Actions available");
      capture(owner, output + "/mode-" + name + "-" + std::to_string(hp) + ".png", scale, false);
    }
    owner->box.pos = pos;
    parent->addChild(owner);
    owner->requestedWidth = width;
    owner->layoutControls();
  };
  renderMode("edit", Mode::Normal);
  session->exposeButton->action();
  renderMode("expose", Mode::Expose);
  panelDone();
  require(owner->editSession.get() == session && owner->panelMode() == Mode::Normal,
          "Expose Done returns to the same edit session");
  session->randomLockButton->action();
  renderMode("subpatch-lock", Mode::SubpatchLock);
  panelDone();
  require(owner->editSession.get() == session && owner->panelMode() == Mode::Normal,
          "Subpatch Lock Done returns to Edit");
  session->exposeButton->action();
  session->done->action();
  require(owner->panelMode() == Mode::Normal, "Toolbar Done also returns to Edit");
  session->done->action();
  require(!owner->editSession, "Toolbar Done exits Edit");
  owner->step();
  owner->setFrontLockMode(true);
  renderMode("front-lock", Mode::FrontLock);
  panelDone();
  require(owner->panelMode() == Mode::Normal, "Front Lock Done returns to normal");
  require(!owner->mappingHoverEnabled(), "Leaving Edit disables linked hover");
  APP->event->setHoveredWidget(owner->parameters.front().knob);
  // No graphics are changed outside Edit; compare the captures as a visual
  // check.
  auto* parent = owner->parent;
  auto pos = owner->box.pos;
  parent->removeChild(owner);
  owner->box.pos = Vec();
  capture(owner, output + "/normal-panel-no-hover-highlight.png", scale, false);
  owner->box.pos = pos;
  parent->addChild(owner);
  APP->event->setHoveredWidget(nullptr);
  rack->clear();
  APP->history->clear();
  std::puts(
      "Control exposure: native/front menus, all edit modes, patched-jack "
      "protection, Undo/Redo, reciprocal hover identities and leaving Edit "
      "passed");
}
