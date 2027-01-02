#pragma once
void checkOhPeas() {
  using P = ComputerscareOhPeas;
  auto require = [](bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
  };
  P m;
  P::ProcessArgs args{};
  args.sampleRate = 48000;
  args.sampleTime = 1.f / args.sampleRate;
  auto& out = m.outputs;
  auto& in = m.inputs;
  auto close = [](float a, float b) { return std::abs(a - b) < 1e-5f; };
  for (int i = 0; i < 4; i++) {
    in[i].channels = 1;
    in[i].setVoltage(float(1 << i));
  }
  out[3].channels = 1;
  m.process(args);
  require(out[3].getVoltage() == 8 && !m.mixMode, "New modules must not mix");
  PeasMixBlocks blocks;
  auto groups = [&] {
    std::vector<std::pair<int, int>> spans;
    blocks.forEachMix([&](int a, int b) { spans.emplace_back(a, b); });
    return spans;
  };
  require(groups().empty(), "No browser mix indicator");
  blocks.peas = &m;
  require(groups().empty(), "Mix indicator must follow Mix Mode");
  m.mixMode = true;
  auto* saved = m.dataToJson();
  m.mixMode = false;
  m.dataFromJson(saved);
  require(m.mixMode, "Mix Mode didn't survive reload");
  // All cable combinations, including quantized-only stops and both jacks.
  for (int mask = 0; mask < 256; mask++) {
    for (int j = 0; j < 8; j++) out[j].channels = (mask >> j) & 1;
    m.process(args);
    std::vector<std::pair<int, int>> expected;
    int start = 0;
    for (int col = 0; col < 4; ++col) {
      if (!(mask & (0x11 << col))) continue;
      if (start < col) expected.emplace_back(start, col);
      start = col + 1;
    }
    require(groups() == expected, "Highlight only connected multi-column sums");
    int sum = 0;
    for (int i = 0; i < 4; i++) {
      sum += 1 << i;
      if (out[i].isConnected())
        require(close(out[i].getVoltage(), sum), "Wrong raw mix");
      if (out[4 + i].isConnected())
        require(close(out[4 + i].getVoltage(), sum), "Wrong quantized mix");
      if (out[i].isConnected() || out[4 + i].isConnected()) sum = 0;
    }
  }
  for (auto& o : out) o.channels = 0;
  out[3].channels = out[7].channels = 1;
  in[0].setVoltage(.06f);
  in[1].setVoltage(.06f);
  in[2].setVoltage(0);
  in[3].setVoltage(0);
  m.params[P::GLOBAL_TRANSPOSE].setValue(.25f);
  m.process(args);
  float q = m.quant.quantizeEven(.12f, 3);
  require(close(out[7].getVoltage(), q) &&
              !close(q, 2 * m.quant.quantizeEven(.06f, 3)),
          "Quantize and transpose the sum once");
  in[0].setVoltage(1);
  m.params[P::SCALE_VAL].setValue(-2);
  in[1].channels = 16;
  for (int i = 0; i < 16; i++) in[1].setVoltage(.1f * i, i);
  in[2].channels = 2;
  in[2].setVoltage(-3, 0);
  in[2].setVoltage(1, 1);
  m.unipolarGainMode[2] = true;
  in[3].channels = 0;
  m.params[P::OFFSET_VAL + 3].setValue(.5f);
  m.process(args);
  require(out[3].getChannels() == 16 && out[7].getChannels() == 16,
          "Both jacks use widest main input");
  for (int i = 0; i < 16; i++) {
    float expected = -1.5f + .1f * i + (i == 1 ? 1.f : 0.f);
    require(close(out[3].getVoltage(i), expected) &&
                close(out[7].getVoltage(i), m.quant.quantizeEven(expected, 3)),
            "Mono, offset-only, short poly and unipolar mix");
  }
  json_object_del(saved, "mixMode");
  m.dataFromJson(saved);
  json_decref(saved);
  m.process(args);
  require(!m.mixMode && out[3].getChannels() == 1 &&
              close(out[3].getVoltage(), .5f),
          "Legacy patches restore independent columns");
  auto* live = new P;
  APP->engine->addModule(live);
  ComputerscareOhPeasWidget panel(live);
  ui::Menu menu;
  panel.appendContextMenu(&menu);
  auto item = [](ui::Menu* parent, const std::string& name) {
    for (auto* child : parent->children)
      if (auto* entry = dynamic_cast<ui::MenuItem*>(child))
        if (entry->text == name) return entry;
    throw std::runtime_error("Missing Oh Peas menu item: " + name);
  };
  auto choose = [&](ui::Menu* root, std::initializer_list<const char*> path) {
    std::vector<std::unique_ptr<ui::Menu>> menus;
    auto* parent = root;
    for (auto it = path.begin(); it != path.end(); ++it) {
      auto* option = item(parent, *it);
      if (it + 1 == path.end()) {
        event::Action click;
        option->onAction(click);
      } else {
        menus.emplace_back(option->createChildMenu());
        parent = menus.back().get();
      }
    }
  };
  auto defaults = live->ranges();
  for (int id = P::SCALE_TRIM; id < P::NUM_PARAMS; id++) {
    ui::Menu options;
    panel.getParam(id)->appendContextMenu(&options);
    choose(&options, {"Range", "÷10"});
    auto expected = defaults;
    expected[id - P::SCALE_TRIM] = 10;
    require(live->ranges() == expected, "Single knob changed another range");
    auto* knob = live->getParamQuantity(id);
    require(knob->getDescription() == "Scale: ÷10", "Knob tooltip scale");
    APP->history->undo();
    require(knob->getDescription() == "Scale: ×1",
            "Undo restores tooltip scale");
    require(live->ranges() == defaults, "Single knob range undo");
  }
  choose(&menu, {"Set Knob", "Range", "÷20"});
  choose(&menu, {"Set Channel", "Channel 3", "÷5"});
  auto custom = live->ranges();
  for (int i = 0; i < 16; i++)
    require(custom[i] == (i % 4 == 2   ? 5
                          : i / 4 == 1 ? 20
                                       : 1),
            "Row and column intersection");
  auto* qty = live->getParamQuantity(P::SCALE_VAL);
  require(close(qty->getDisplayValue(), .05f),
          "Range tooltip shows effective gain");
  qty->setDisplayValue(.025f);
  require(close(live->params[P::SCALE_VAL].getValue(), .5f),
          "Typed gain uses effective units");
  choose(&menu, {"Range Presets", "Gate → Pitch"});
  auto gate = live->ranges();
  APP->history->undo();
  require(live->ranges() == custom, "One undo restores mixed ranges");
  APP->history->redo();
  require(live->ranges() == gate &&
              close(live->params[P::SCALE_VAL].getValue(), .5f),
          "Redo preserves knob position");
  live->outputs[0].channels = 1;
  live->inputs[0].channels = 1;
  live->inputs[0].setVoltage(10);
  live->params[P::SCALE_VAL].setValue(2);
  live->process(args);
  require(close(live->outputs[0].getVoltage(), 1),
          "Gate → Pitch maps 10V to one octave");
  live->inputs[P::SCALE_CV].channels = live->inputs[P::OFFSET_CV].channels = 1;
  live->inputs[P::SCALE_CV].setVoltage(2);
  live->inputs[P::OFFSET_CV].setVoltage(3);
  live->params[P::SCALE_TRIM].setValue(.5f);
  live->params[P::OFFSET_TRIM].setValue(-1);
  live->params[P::OFFSET_VAL].setValue(4);
  live->process(args);
  require(close(live->outputs[0].getVoltage(), 2.1f),
          "Both CV trims and offset scale independently");
  auto* patch = live->dataToJson();
  choose(&menu, {"Range Presets", "Standard"});
  live->dataFromJson(patch);
  require(live->ranges() == gate, "Saved knob ranges restored");
  json_object_del(patch, "rangeDivisors");
  live->dataFromJson(patch);
  json_decref(patch);
  live->process(args);
  require(
      live->ranges() == defaults && close(live->outputs[0].getVoltage(), 31),
      "Legacy patch uses original arithmetic");
  auto* field = panel.textFieldTemp;
  APP->event->setSelectedWidget(field);
  field->step();
  field->selectAll();
  field->step();
  field->insertText("43");
  auto key = [&](bool redo) {
    widget::EventContext ctx;
    event::HoverKey e;
    e.context = &ctx;
    e.key = GLFW_KEY_Z;
    e.mods = RACK_MOD_CTRL | (redo ? GLFW_MOD_SHIFT : 0);
    e.action = GLFW_PRESS;
    APP->scene->onHoverKey(e);
    field->step();
  };
  key(false);
  require(field->cursor == 6 && field->selection == 0 &&
              field->text == "221222" &&
              live->formulas[0].read().text == field->text,
          "Undo typed formula");
  key(true);
  require(field->cursor == 2 && field->selection == 2 && field->text == "43" &&
              live->formulas[0].read().text == "43",
          "Redo typed formula");
  APP->event->setSelectedWidget(nullptr);
  field->cursor = 0;
  field->selection = 1;
  choose(&menu, {"Scale Presets", "Minor Triad"});
  require(field->text == "34", "Preset updates field");
  APP->history->undo();
  field->step();
  require(field->cursor == 0 && field->selection == 1 && field->text == "43",
          "Undo preset restores typed formula");
  std::puts(
      "Oh Peas: individual ranges, rows, channels, preset history, CV scaling, "
      "text undo and compatibility passed");
  std::puts(
      "Oh Peas: all 256 cable combinations, quantization, polyphony and legacy "
      "loading passed");
}
