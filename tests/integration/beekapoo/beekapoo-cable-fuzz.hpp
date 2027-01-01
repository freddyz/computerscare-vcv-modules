#pragma once
#include <random>

template <class Add, class Require>
void testBeekCableFuzz(plugin::Model* model, Add add, Require require,
                       int count) {
  using Owner = beekapoo::Beekapoo;
  auto* rack = APP->scene->rack;
  APP->scene->box.size = Vec(1400, 900);
  int checks = 0;
  // Model the user's wiring separately. A dropped cable could otherwise
  // disappear from both the engine and UI and pass a consistency check.
  std::set<int64_t> musical;
  auto checkWires = [&] {
    for (auto id : musical)
      require(APP->engine->getCable(id), "Lost a musical cable");
  };
  auto settle = [&] {
    for (int i = 0; i < 3; ++i) rack->step();
    APP->engine->stepBlock(32);
    checkBeekCableIntegrity(require);
    ++checks;
  };
  auto wire = [&](app::PortWidget* out, app::PortWidget* in) {
    auto* c = new engine::Cable;
    c->outputModule = out->module;
    c->outputId = out->portId;
    c->inputModule = in->module;
    c->inputId = in->portId;
    APP->engine->addCable(c);
    auto* cw = new app::CableWidget;
    cw->setCable(c);
    rack->addCable(cw);
    musical.insert(c->id);
    return c->id;
  };
  auto menu = [&](widget::Widget* face, bool edit, bool remove) {
    auto plugs = rack->getPlugContainer()->children;
    auto cables = rack->getCableContainer()->children;
    widget::EventContext context;
    event::Button click;
    click.context = &context;
    click.action = GLFW_PRESS;
    click.mods = 0;
    click.button = GLFW_MOUSE_BUTTON_RIGHT;
    click.pos = face->box.size * .5f;
    if (edit) {
      // The fixture spaces jacks 14 px apart. Input 8 covers the center of 7.
      click.pos = face->getAbsoluteOffset(face->box.size.mult(Vec(.5f, .25f)));
      APP->scene->onButton(click);
      require(context.target == face, "Routed edit click reached wrong jack");
    } else
      face->onButton(click);
    require(plugs == rack->getPlugContainer()->children &&
                cables == rack->getCableContainer()->children,
            "Opening menu reordered plugs or cables");
    auto* overlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    require(overlay, "Missing protected menu");
    auto* native = dynamic_cast<ui::Menu*>(overlay->children.front());
    require(native, "Expected Rack menu");
    beekapoo::VisiblePortDeleteItem* action = nullptr;
    for (auto* child : native->children) {
      if (auto* item = dynamic_cast<ui::MenuItem*>(child))
        require(item->text != "Disconnect",
                "Unsafe late Disconnect on protected jack");
      if (auto* item = dynamic_cast<beekapoo::VisiblePortDeleteItem*>(child))
        action = item;
    }
    require(action && action->disabled != remove,
            "Wrong top cable in protected menu");
    if (remove) {
      event::Action e;
      action->onAction(e);
    }
    APP->scene->removeChild(overlay);
    delete overlay;
    settle();
  };
  require(count > 0, "Expected positive fuzz count");
  int first = std::getenv("BEEKAPOO_SEED")
                  ? std::stoi(std::getenv("BEEKAPOO_SEED"))
                  : 1;
  for (int trial = 0; trial < count; ++trial) {
    unsigned seed = unsigned(first) + trial;
    std::mt19937 rng(seed);
    std::fprintf(stderr, "Beek cable seed %u\n", seed);
    rack->clear();
    APP->history->clear();
    musical.clear();
    int64_t owners[2], children[2];
    auto owner = [&](int n) {
      auto* o = dynamic_cast<Owner*>(rack->getModule(owners[n]));
      require(o, "Owner missing after transition");
      return o;
    };
    auto* outside = add(model, Vec(1800, 0));
    auto outsideId = outside->module->id;
    for (int n = 0; n < 2; ++n) {
      auto* src = add(model, Vec(n * 750, 0));
      auto* dest = add(model, Vec(n * 750 + 120, 0));
      auto* o =
          static_cast<Owner*>(add(modelBeekapooPreview, Vec(n * 750 + 300, 0)));
      owners[n] = o->module->id;
      children[n] = dest->module->id;
      if (!n) {
        wire(src->getOutput(0), dest->getInput(7));
        wire(src->getOutput(7), dest->getInput(7));
      }
      rack->deselectAll();
      rack->select(src, true);
      rack->select(dest, true);
      o->collapse();
      o->clearExposureMappings(3);
      o->expose(dest, dest->getInput(7));
      if (n)
        routeBeekInput(o, o->ports.front());
      else
        o->expose(src, src->getOutput(7));
      o->layoutControls();
      o->saveGroup();
      settle();
      if (!n)
        for (auto& p : o->ports) {
          menu(p.face, false, false);
          checkWires();
        }
    }
    auto* routed = owner(1);
    auto exterior =
        wire(outside->getOutput(0), routed->findPort(routed->ports.front()));
    settle();
    routed->editSubpatch();
    APP->scene->step();
    routed->focusEditedMembers();
    APP->scene->step();
    settle();
    auto* target = routed->find(children[1])->getInput(7);
    menu(target, true, true);
    require(!APP->engine->getCable(exterior),
            "Routed delete must remove exterior cable");
    menu(target, true, false);
    APP->history->undo();
    settle();
    require(APP->engine->getCable(exterior), "Routed delete undo lost cable");
    static_cast<beekapoo::RackEditSession*>(routed->editSession.get())
        ->finish(true);
    settle();

    // Randomized operation order, stack depths, source jacks and merge
    // direction.
    std::vector<int> actions = {0, 0, 1, 1, 2, 3, 4, 5};
    std::shuffle(actions.begin(), actions.end(), rng);
    for (int op : actions) {
      int n = rng() % 2;
      auto* o = owner(n);
      if (op == 0) {
        auto* input = o->findPort(o->ports.front());
        int depth = 1 + rng() % 4;
        for (int i = 0; i < depth; i++) {
          wire(rack->getModule(outsideId)->getOutput(rng() % 8), input);
          settle();
        }
      } else if (op == 1) {
        beekapoo::LabelKey key{children[n], 1, int(8 + rng() % 8)};
        o->toggleMapping(key);
        settle();
        require(o->mappingExposed(key), "Expose did not create a mapping");
        o->toggleMapping(key);
        settle();
        require(!o->mappingExposed(key), "Unexpose left a mapping");
      } else if (op == 2) {
        o->editSubpatch();
        settle();
        static_cast<beekapoo::RackEditSession*>(o->editSession.get())
            ->finish(true);
        settle();
      } else if (op == 3) {
        auto* saved = APP->engine->toJson();
        rack->mergeJson(saved);
        omitBeekContents(saved);
        rack->clear();
        APP->history->clear();
        APP->engine->fromJson(saved);
        rack->fromJson(saved);
        json_decref(saved);
        settle();
      } else if (op == 4) {
        auto size = APP->engine->getNumCables();
        owner(1)->disconnectPanelAction();
        settle();
        require(APP->engine->getNumCables() < size,
                "Panel disconnect had no effect");
        APP->history->undo();
        settle();
        require(APP->engine->getNumCables() == size,
                "Panel disconnect undo lost wiring");
      } else {
        o->ejectAction();
        settle();
        APP->history->undo();
        settle();
      }
      checkWires();
    }
    rack->deselectAll();
    rack->select(owner(0), true);
    rack->select(owner(1), true);
    owner(rng() % 2)->mergeSelection();
    settle();
    checkWires();
    require(rack->getSelected().size() == 1, "Merge did not produce one owner");
    APP->history->undo();
    settle();
    checkWires();
    owner(0);
    owner(1);
    APP->history->redo();
    settle();
    checkWires();
  }
  rack->clear();
  APP->history->clear();
  std::printf("Beek cable fuzz passed: %d seeds, %d integrity checks\n", count,
              checks);
}
