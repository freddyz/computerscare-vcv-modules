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
    click.pos += session->box.pos;
    APP->scene->onButton(click);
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
  // Like a custom voltage-range jack, this menu has a label followed by
  // an action that has nothing to do with cables.
  {
    struct RangePort : app::PortWidget {
      int presses = 0, changes = 0;
      Vec local;
      void onButton(const ButtonEvent& e) override {
        ++presses;
        local = e.pos;
        auto* menu = createMenu();
        menu->addChild(createMenuLabel("CV"));
        menu->addChild(
            createMenuItem("Output voltage", "", [this] { ++changes; }));
        e.consume(this);
      }
    };
    auto* original = source->getInput(0);
    auto* jack = createInput<RangePort>(Vec(), source->module, 0);
    jack->box = original->box;
    original->parent->addChild(jack);
    auto* menu = nativeMenu({id, 1, 0});
    auto checkRange = [&](ui::Menu* m, int count) {
      auto* voltage =
          dynamic_cast<ui::MenuItem*>(*std::next(m->children.begin()));
      require(voltage && voltage->text == "Output voltage",
              "Custom jack action remains available");
      voltage->onAction(action);
      require(jack->changes == count && jack->presses == count,
              "Custom voltage action must run once without becoming cable "
              "deletion");
      require((jack->local - jack->box.size * .5f).norm() < .1f,
              "Custom jack receives local coordinates");
      closeMenu(m);
    };
    checkRange(menu, 1);
    PortFace face;
    face.owner = owner;
    face.source = jack;
    face.box.size = Vec(40, 40);
    widget::EventContext ctx;
    event::Button click;
    click.context = &ctx;
    click.action = GLFW_PRESS;
    click.button = GLFW_MOUSE_BUTTON_RIGHT;
    click.pos = Vec(20, 20);
    face.onButton(click);
    auto* overlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    require(overlay, "Front jack opens original custom menu");
    checkRange(dynamic_cast<ui::Menu*>(overlay->children.front()), 2);
    jack->parent->removeChild(jack);
    delete jack;
  }
  // Variable-width modules can retain whole stages of live child controls
  // behind a hidden panel. Put such a stage first in the lookup order.
  {
    auto* first = owner->members.front().widget.get();
    auto* next = first == source ? other : source;
    auto* stage = new widget::Widget;
    stage->box.size = first->box.size;
    first->addChildBottom(stage);
    auto* nested = new widget::Widget;
    nested->box.size = stage->box.size;
    stage->addChild(nested);
    auto* knob = createParam<app::ParamWidget>(Vec(), first->module, 0);
    auto* jack = createInput<app::PortWidget>(Vec(), first->module, 1);
    nested->addChild(knob);
    nested->addChild(jack);
    auto check = [&](app::ModuleWidget* target) {
      auto* expected = target->getParam(2);
      auto* input = target->getInput(0);
      Vec offset = target->box.pos - first->box.pos;
      knob->box = Rect(offset + expected->getRelativeOffset(Vec(), target),
                       expected->box.size);
      jack->box = Rect(offset + input->getRelativeOffset(Vec(), target),
                       input->box.size);
      for (auto* control : std::vector<widget::Widget*>{expected, input}) {
        widget::EventContext ctx;
        event::Button click;
        click.context = &ctx;
        click.pos = control->getAbsoluteOffset(control->box.size.div(2)) -
                    session->box.pos;
        click.button = GLFW_MOUSE_BUTTON_RIGHT;
        click.action = GLFW_PRESS;
        click.mods = 0;
        click.pos += session->box.pos;
        APP->scene->onButton(click);
        require(ctx.target == control,
                "Hidden or clipped control intercepted the native menu");
        auto* overlay =
            dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
        require(overlay, "Missing native control menu");
        APP->scene->removeChild(overlay);
        delete overlay;
      }
    };
    stage->hide();
    check(first);
    check(next);
    stage->show();
    stage->box.size.x = nested->box.size.x =
        first->box.size.x + next->box.size.x + 500;
    check(next);
    first->removeChild(stage);
    delete stage;
  }
  for (int mode = 0; mode < 3; ++mode) {
    session->exposeMode = mode == 1;
    session->randomLockMode = mode == 2;
    for (LabelKey key :
         std::vector<LabelKey>{{id, 0, 2}, {id, 1, 0}, {id, 2, 0}}) {
      auto* menu = nativeMenu(key);
      for (auto* child : menu->children) {
        if (auto* label = dynamic_cast<ui::MenuLabel*>(child))
          require(label->text != "Beekapoo", "Source menus remain native");
      }
      closeMenu(menu);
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
    };
    widget::Widget row;
    float x = 8;
    for (auto* target : std::vector<widget::Widget*>{owner, source, other}) {
      auto* proxy = new Borrowed;
      proxy->target = target;
      proxy->box = Rect(Vec(x, 8), target->box.size);
      row.addChild(proxy);
      x += target->box.size.x + 16;
    }
    row.box.size = Vec(x, 396);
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
  session->exposeMode = true;
  APP->event->setHoveredWidget(original);
  require(owner->mappingHoverEnabled(true) && !owner->mappingHoverEnabled(),
          "Expose mode highlights only from source to panel");
  renderHover("/expose-minus.png");
  auto* unexposed = source->getParam(5);
  require(unexposed && !owner->mappingExposed({id, 0, 5}),
          "Plus example is unexposed");
  APP->event->setHoveredWidget(unexposed);
  renderHover("/expose-plus.png");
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
  session->finish(true);
  owner->step();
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
