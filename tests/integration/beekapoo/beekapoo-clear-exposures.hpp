#pragma once

template <class Add, class Require>
void testBeekClearExposures(plugin::Model* gain, Add add, Require require) {
  auto* rack = APP->scene->rack;
  auto connect = [&](app::ModuleWidget* a, int output, app::ModuleWidget* b,
                     int input) {
    auto* c = new engine::Cable;
    c->outputModule = a->module;
    c->outputId = output;
    c->inputModule = b->module;
    c->inputId = input;
    APP->engine->addCable(c);
    auto* wire = new app::CableWidget;
    wire->setCable(c);
    rack->addCable(wire);
    return c->id;
  };
  enum Wiring { Empty, Internal, Loopback, InternalOnly };
  for (auto wiring : {Empty, Internal, Loopback, InternalOnly})
    for (bool separate : {false, true}) {
      rack->clear();
      APP->history->clear();
      auto* a = add(gain, Vec());
      auto* b = add(gain, Vec(200, 0));
      auto* outside = add(gain, Vec(600, 0));
      auto* owner = static_cast<beekapoo::Beekapoo*>(
          add(modelBeekapooPreview, Vec(1000, 0)));
      auto hidden = (wiring == Internal || wiring == InternalOnly)
                        ? connect(a, 1, b, 1)
                        : -1;
      rack->deselectAll();
      rack->select(a, true);
      rack->select(b, true);
      owner->collapse();
      owner->clearExposure(3);
      owner->exposeParameter(a->module->id, 0);
      for (int i = 0; i < 3; ++i) {
        owner->expose(a, a->getOutput(i));
        owner->expose(b, b->getInput(i));
      }
      if (wiring == Loopback) {
        hidden = connect(a, 1, b, 1);
        owner->panelCableIds.insert(hidden);
      }
      auto in = wiring == InternalOnly ? -1 : connect(outside, 0, b, 0);
      auto out = wiring == InternalOnly ? -1 : connect(a, 0, outside, 0);
      owner->step();
      owner->saveGroup();
      require(owner->ports.size() == 6 && !owner->parameters.empty(),
              "Missing initial exposures");
      if (separate)
        for (int k : {0, 1, 2}) owner->clearExposure(k);
      else
        owner->clearExposure(3);
      auto verify = [&] {
        owner->step();
        auto* group = owner->getModule<beekapoo::Module>()->group;
        size_t faces = 0;
        for (auto* w : owner->controls->children)
          if (w->visible && dynamic_cast<beekapoo::PortFace*>(w)) ++faces;
        require(owner->parameters.empty() && faces == owner->ports.size() &&
                    json_array_size(json_object_get(group, "ports")) == faces,
                "Panel and saved ports disagree");
        require((wiring == InternalOnly ||
                 (rack->getCable(in) && rack->getCable(out))) &&
                    (wiring == Empty || rack->getCable(hidden)),
                "Clear deleted a cable");
        for (auto& p : owner->ports)
          require(!owner->canClearExposure(p), "Clear left a removable port");
        return faces;
      };
      auto count = verify();
      size_t expected = wiring == InternalOnly ? 0 : wiring == Loopback ? 4 : 2;
      require(count == expected, "Only panel connections should retain jacks");
      for (int i = 0; i < (separate ? 3 : 1); i++) APP->history->undo();
      owner->step();
      require(owner->ports.size() == 6 && !owner->parameters.empty(),
              "Undo lost exposures");
      for (int i = 0; i < (separate ? 3 : 1); i++) APP->history->redo();
      require(verify() == count, "Redo changed exposures");

      auto* state = owner->getModule<beekapoo::Module>();
      auto* saved = state->dataToJson();
      state->dataFromJson(saved);
      json_decref(saved);
      require(verify() == count, "Reload changed exposures");
    }
  std::puts(
      "Clear exposures: bulk and separate, internal, boundary, loopback, "
      "Undo/Redo and reload passed");
}
