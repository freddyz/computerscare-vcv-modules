#pragma once
// Real source widgets and quantities: menus stay native, exposures cycle
// values.
template <class Add, class Require>
void testBeekModeControls(const std::string& output, float scale, Add add,
                          Require require) {
  auto* rack = APP->scene->rack;
  for (auto* model : {modelSlolyPreview, modelPhlooperPreview,
                      modelBlunchPreview, modelComputerscareDebug})
    if (!plugin::getModel("computerscare", model->slug))
      pluginInstance->addModel(model);
  auto* sloly = add(modelSlolyPreview, Vec());
  auto* phlooper = add(modelPhlooperPreview, Vec(90, 0));
  auto* blunch = add(modelBlunchPreview, Vec(450, 0));
  auto* debug = add(modelComputerscareDebug, Vec(750, 0));
  auto* sm = static_cast<ComputerscareSlolyPit*>(sloly->module);
  using P = ComputerscarePhlooper;
  using B = ComputerscareBlunch;
  // Migration must prefer the old routing mode over the unrelated 0/1 button.
  auto* saved = sm->toJson();
  auto* data = json_object_get(saved, "data");
  json_object_del(data, "routingModeParam");
  auto* routes = json_array();
  for (int i = 0; i < 16; ++i)
    json_array_append_new(routes, json_pack("[ii]", 15 - i, i));
  json_object_set_new(data, "routing", routes);
  json_object_set_new(data, "customRoutingInitialized", json_true());
  for (int mode = 0; mode < 4; ++mode)
    for (int oldButton : {0, 1}) {
      json_object_set_new(data, "routingMode", json_integer(mode));
      json_object_set_new(json_array_get(json_object_get(saved, "params"), 0),
                          "value", json_real(oldButton));
      sm->fromJson(saved);
      require(sm->params[0].getValue() == mode && sm->routingMode == mode,
              "Legacy routing mode must survive regardless of saved "
              "menu-button value");
      require(sm->routing[0] == std::vector<int>({15, 0}),
              "Legacy Custom routing must survive migration");
      auto* migrated = sm->toJson();
      sm->fromJson(migrated);
      json_decref(migrated);
      require(sm->params[0].getValue() == mode && sm->routingMode == mode,
              "New routing mode must round-trip");
    }
  json_decref(saved);
  sm->customRoutingInitialized = false;
  sm->setRoutingMode(ComputerscareSlolyPit::ROUTING_DYNAMIC_BELOW);
  sm->inputs[0].channels = 4;
  sm->outputs[1].channels = 1;
  sm->outputs[3].channels = 1;
  auto expected = sm->getRoutingForMode(sm->routingMode, 4);
  sm->params[0].setValue(3);
  // Save while the mode change is pending; restore and process must still
  // initialize Custom.
  saved = sm->toJson();
  sm->fromJson(saved);
  json_decref(saved);
  APP->engine->stepBlock(1);
  require(sm->routingMode == 3 && sm->customRoutingInitialized &&
              sm->routing == expected,
          "Parameter entry into Custom must initialize from the preceding "
          "mode, including pending-change save/load");
  sm->setRoutingMode(0);
  sm->params[0].setValue(3);
  APP->engine->stepBlock(1);
  require(sm->routing == expected,
          "Returning to Custom must preserve edited routes");
  sm->setRoutingMode(1);
  auto* owner =
      static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(950, 0)));
  rack->deselectAll();
  for (auto* w : {sloly, phlooper, blunch, debug}) rack->select(w, true);
  owner->collapse();
  struct Control {
    app::ModuleWidget* widget;
    int id;
  };
  std::vector<Control> controls = {{sloly, 0},
                                   {phlooper, P::LOOP_MUTE},
                                   {phlooper, P::LOOP_SOLO},
                                   {phlooper, P::LOOP_PAUSE},
                                   {phlooper, P::LOOP_DIRECTION},
                                   {phlooper, P::COUNT},
                                   {phlooper, P::MODE},
                                   {phlooper, P::EXPANSION},
                                   {phlooper, P::SPEED_OFFSET_CURVE},
                                   {blunch, B::AUTO_ADVANCE_PARAM},
                                   {blunch, B::AUTO_BLOCK_ADVANCE_PARAM},
                                   {blunch, B::WAIT_MODE_PARAM}};
  for (int id : {6, 7, 9, 13}) controls.push_back({debug, id});
  for (auto c : controls) {
    auto* q = c.widget->module->getParamQuantity(c.id);
    require(q && q->getRange() > 0, "Mode test needs a real nonzero quantity");
    q->setImmediateValue(q->getMinValue());
    owner->exposeParameter(c.widget->module->id, c.id);
    auto* button =
        dynamic_cast<beekapoo::ExposedSwitch*>(owner->parameters.back().knob);
    require(button && !button->momentary,
            "Mode/transport exposure must be a latching switch");
    require(button->getParamQuantity() == q,
            "Exposure must operate the original parameter");
    beekapoo::ExposedSwitch::Face* face = nullptr;
    for (auto* child : button->children)
      if (auto* f = dynamic_cast<beekapoo::ExposedSwitch::Face*>(child))
        face = f;
    require(face, "Exposed control needs its actual face");
    const int count = int(q->getRange()) + 1;
    for (int next = 1; next <= count; ++next) {
      float before = q->getValue();
      event::DragStart press;
      press.button = GLFW_MOUSE_BUTTON_LEFT;
      event::DragEnd release;
      release.button = GLFW_MOUSE_BUTTON_LEFT;
      button->onDragStart(press);
      button->onDragEnd(release);
      button->step();
      c.widget->step();
      float expectedValue = q->getMinValue() + next % count;
      require(q->getValue() == expectedValue,
              "Exposed click must cycle every value and wrap once");
      require(face->isPressed() == (count == 2 && next % count != 0),
              "Binary faces must latch; multiple-option faces stay raised "
              "after release");
      APP->history->undo();
      require(q->getValue() == before, "Undo must restore source mode");
      APP->history->redo();
      require(q->getValue() == expectedValue, "Redo must restore source mode");
    }
    q->setImmediateValue(q->getMinValue() + 1);
    auto* savedParams = c.widget->module->paramsToJson();
    q->setImmediateValue(q->getMinValue());
    c.widget->module->paramsFromJson(savedParams);
    json_decref(savedParams);
    require(q->getValue() == q->getMinValue() + 1,
            "Mode save/load must preserve IDs and values");
    std::printf("Mode passed: %s / %s (%d values)\n",
                c.widget->model->slug.c_str(), q->getLabel().c_str(), count);
  }
  require(phlooper->getParam(P::COUNT) && phlooper->getParam(P::MODE) &&
              phlooper->getParam(P::EXPANSION),
          "Phlooper dropdowns must be discoverable parameter widgets");
  owner->exposeParameter(phlooper->module->id, P::ERASE);
  auto* erase =
      dynamic_cast<beekapoo::ExposedSwitch*>(owner->parameters.back().knob);
  require(erase && erase->momentary,
          "Real momentary controls must remain momentary");
  event::DragStart press;
  press.button = GLFW_MOUSE_BUTTON_LEFT;
  event::DragEnd release;
  release.button = GLFW_MOUSE_BUTTON_LEFT;
  erase->onDragStart(press);
  phlooper->step();
  require(erase->getParamQuantity()->getValue() == 1, "Momentary press");
  erase->onDragEnd(release);
  phlooper->step();
  phlooper->step();
  require(erase->getParamQuantity()->getValue() == 0, "Momentary release");
  owner->requestedWidth = 540;
  owner->getModule<beekapoo::Module>()->panelTheme.store(1);
  owner->layoutControls();
  auto* parent = owner->parent;
  auto pos = owner->box.pos;
  parent->removeChild(owner);
  owner->box.pos = Vec();
  capture(owner, output + "/exposed-modes.png", scale, false);
  owner->box.pos = pos;
  parent->addChild(owner);
  rack->clear();
  APP->history->clear();
  std::puts(
      "Mode controls: legacy/new saves, Custom initialization, parameter "
      "identity, all-value cycling, wraparound, Undo/Redo, binary depression "
      "and momentary release passed");
}
