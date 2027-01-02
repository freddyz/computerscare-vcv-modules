#pragma once
#include <chrono>
void checkFatherAndSon() {
  using F = ComputerscarePatchSequencer;
  auto require = [](bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
  };
  auto* m = static_cast<F*>(modelFatherSonPreview->createModule());
  APP->engine->addModule(m);
  std::unique_ptr<app::ModuleWidget> panel(
      modelFatherSonPreview->createModuleWidget(m));
  auto item = [](ui::Menu* menu, std::string name) -> ui::MenuItem* {
    for (auto* child : menu->children)
      if (auto* entry = dynamic_cast<ui::MenuItem*>(child))
        if (entry->text == name) return entry;
    throw std::runtime_error("Missing menu item " + name);
  };
  F::ProcessArgs args{};
  args.sampleRate = 48000;
  args.sampleTime = 1.f / args.sampleRate;
  m->params[F::STEPS_PARAM].setValue(5);
  m->process(args);
  // Hit all four outer corners of every cell through Rack's event dispatch.
  for (int row = 0; row < 10; ++row)
    for (int col = 0; col < 10; ++col) {
      auto* button = panel->getParam(F::SWITCHES + row + 10 * col);
      for (float dx : {.25f, 25.75f})
        for (float dy : {.25f, 25.75f}) {
          widget::EventContext hit;
          event::Button e;
          e.context = &hit;
          e.pos = Vec(33 + 26 * col + dx, 70 + 26 * row + dy);
          e.action = GLFW_PRESS;
          e.button = GLFW_MOUSE_BUTTON_LEFT;
          e.mods = 0;
          panel->onButton(e);
          require(hit.target == button, "Wrong matrix corner target");
        }
    }
  auto select = [&](float x, int count, int step) {
    widget::EventContext hit;
    event::Button e;
    e.context = &hit;
    e.pos = Vec(x, 50);
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.action = GLFW_PRESS;
    e.mods = 0;
    panel->onButton(e);
    auto* overlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    require(overlay, "Display click did not open selector");
    auto* menu = dynamic_cast<ui::Menu*>(overlay->children.front());
    require(menu && (int)menu->children.size() == count + 1,
            "Wrong step count");
    event::Action click;
    item(menu, std::to_string(step))->onAction(click);
    APP->scene->removeChild(overlay);
    delete overlay;
    m->process(args);
  };
  select(119, 5, 4);
  select(271, 16, 16);
  require(m->address == 3 && m->editAddress == 15, "Step selection");
  ui::Menu context;
  panel->appendContextMenu(&context);
  {
    std::unique_ptr<ui::Menu> ops(
        item(&context, "Column operation")->createChildMenu());
    auto it = ops->children.begin();
    require(ops->children.size() == 13,
            "Expected ten operations in two sections");
    auto* voltage = dynamic_cast<ui::MenuLabel*>(*it);
    std::advance(it, 5);
    require(voltage && voltage->text == "Voltage" &&
                dynamic_cast<ui::MenuSeparator*>(*it),
            "Voltage operations need a separate section");
    auto* logic = dynamic_cast<ui::MenuLabel*>(*++it);
    require(logic && logic->text == "Boolean", "Missing Boolean section");
  }
  auto choose = [&](std::string group, std::string label) {
    std::unique_ptr<ui::Menu> menu(item(&context, group)->createChildMenu());
    event::Action click;
    item(menu.get(), label)->onAction(click);
  };
  auto reset = [&](int target) {
    for (auto& matrix : m->switch_states)
      for (auto& row : matrix)
        for (bool& cell : row) cell = true;
    APP->engine->resetModule(m);
    for (int i = 0; i < F::maxSteps; ++i)
      for (auto& row : m->switch_states[i])
        for (bool cell : row)
          require(cell == (target >= 0 && i != target), "Wrong matrix cleared");
    require(m->params[F::STEPS_PARAM].getValue() == 5 && m->address == 3 &&
                m->editAddress == 15,
            "Initialize changed length or positions");
  };
  auto visibleDots = [&] {
    panel->step();
    int dots = 0;
    for (auto* child : panel->children)
      if (dynamic_cast<FatherSonClassicDot*>(child) && child->visible) ++dots;
    return dots;
  };
  require(m->theme == F::FAVRE && visibleDots() == 0,
          "Fresh panel should use Favre");
  auto* themeData = m->dataToJson();
  choose("Themes", "Classic");
  require(m->theme == F::CLASSIC && visibleDots() == 200, "Classic theme menu");
  m->dataFromJson(themeData);
  require(m->theme == F::FAVRE && visibleDots() == 0, "Saved Favre theme lost");
  json_object_del(themeData, "theme");
  m->dataFromJson(themeData);
  json_decref(themeData);
  require(m->theme == F::CLASSIC, "Old patch should retain Classic");
  choose("Themes", "Favre");
  require(m->theme == F::FAVRE, "Favre theme menu");
  reset(15);
  choose("Which step to initialize", "Active step");
  choose("Which step to randomize", "All steps");
  choose("Output column randomization method", "One or more");
  choose("Randomization options", "Only randomize active connections");
  require(!m->onlyRandomizeActive && m->randomizationStepEnum == F::ALL_STEPS &&
              m->randomizationOutputBoundsEnum == 3,
          "Randomization options");
  auto* data = m->dataToJson();
  choose("Which step to initialize", "All steps");
  reset(-1);
  m->dataFromJson(data);
  reset(3);
  json_object_del(data, "initializationStepEnum");
  m->dataFromJson(data);
  json_decref(data);
  reset(-1);

  auto& scan = m->inputs[F::SCAN_INPUT];
  auto& clock = m->inputs[F::TRG_INPUT];
  auto& rst = m->inputs[F::RESET_INPUT];
  scan.channels = clock.channels = rst.channels = 1;
  auto run = [&](float volts, bool tick = false, bool reset = false) {
    scan.setVoltage(volts);
    clock.setVoltage(tick ? 10.f : 0.f);
    rst.setVoltage(reset ? 10.f : 0.f);
    m->process(args);
    return m->address + 1;
  };
  require(!m->clockedScan, "Scan must default to continuous");
  for (int n = 1; n <= 16; n++) {
    m->params[F::STEPS_PARAM].setValue(n);
    for (int i = 0; i < n; i++) {
      float v = 10.f * (i + 0.5f) / n;
      require(run(v) == i + 1 && run(v - 10) == i + 1, "Bipolar scan bin");
    }
    require(run(0) == 1 && run(10) == n && run(12) == n, "Scan endpoints");
  }
  m->params[F::STEPS_PARAM].setValue(4);
  require(run(2.5f, true, true) == 2 && run(-0.1f) == 4,
          "Continuous CV priority");
  event::Action click;
  item(&context, "Clocked scan")->onAction(click);
  require(run(0) == 4 && run(5, true) == 3 && run(0, true) == 3,
          "Sample only on rising edge");
  run(0);
  require(run(9, true, true) == 1 && run(9) == 1 && run(9, true) == 4,
          "Reset wins until next clock");
  m->params[F::MANUAL_CLOCK_PARAM].setValue(1);
  require(run(3) == 2 && m->editAddress == 15, "Manual scan clock");
  m->params[F::MANUAL_CLOCK_PARAM].setValue(0);
  scan.channels = 0;
  require(run(0) == 2 && run(0, true) == 3,
          "Unpatched scan preserves normal clock");
  auto* saved = m->dataToJson();
  m->clockedScan = false;
  m->dataFromJson(saved);
  require(m->clockedScan, "Clocked scan setting lost");
  json_object_del(saved, "clockedScan");
  m->dataFromJson(saved);
  require(!m->clockedScan, "Old patch enabled clocked scan");
  json_decref(saved);
  require(m->combination == F::SUM, "Default sum");
  auto& out = m->outputs[F::OUTPUTS];
  out.channels = 1;
  auto* in = &m->inputs[F::INPUT_JACKS];
  for (int i = 0; i < 3; ++i) {
    in[i].channels = 1;
    m->switch_states[m->address][i][0] = true;
  }
  const char* names[] = {"Sum", "Max", "Min",  "Average", "AND",
                         "OR",  "XOR", "NAND", "NOR",     "XNOR"};
  // Expected bits indexed by the three high/low input bits, A-166 table 1.
  const int truth[] = {0x80, 0xfe, 0x7e, 0x7f, 0x01, 0x81};
  for (int mode = F::LOGIC_AND; mode <= F::LOGIC_XNOR; ++mode) {
    choose("Column operation", names[mode]);
    for (int bits = 0; bits < 8; ++bits) {
      for (int i = 0; i < 3; ++i)
        in[i].setVoltage((bits & (1 << i)) ? 1.f : .999f);
      m->process(args);
      require(
          out.getVoltage() == ((truth[mode - F::LOGIC_AND] >> bits) & 1) * 10.f,
          "A-166 truth table");
    }
    in[1].channels = in[2].channels = 0;
    for (float v : {-3.f, 2.f}) {
      in[0].setVoltage(v);
      m->process(args);
      require(out.getVoltage() ==
                  ((v >= 1.f) != (mode >= F::LOGIC_NAND) ? 10.f : 0.f),
              "Single gate conversion");
    }
    in[0].channels = 0;
    m->process(args);
    require(out.getVoltage() == 0, "Empty column must stay silent");
    in[0].channels = in[1].channels = in[2].channels = 1;
  }
  auto* settings = m->dataToJson();
  m->combination = F::SUM;
  m->dataFromJson(settings);
  require(m->combination == F::LOGIC_XNOR, "Column operation persistence");
  json_object_del(settings, "combination");
  m->dataFromJson(settings);
  require(m->combination == F::SUM, "Legacy sum");
  json_decref(settings);
  in[0].channels = 2;
  in[0].setVoltage(-4);
  in[0].setVoltage(6, 1);
  in[1].setVoltage(-2);
  in[2].channels = 0;
  const float expected[] = {-6, -2, -4, -3};
  for (int mode = 0; mode <= F::AVERAGE; mode++) {
    choose("Column operation", names[mode]);
    m->process(args);
    require(out.getChannels() == 2 && out.getVoltage() == expected[mode] &&
                out.getVoltage(1) == 6,
            "Mixed width reduction");
  }
  m->switch_states[0][1][0] = true;
  scan.channels = 1;
  run(0);
  require(out.getChannels() == 1 && out.getVoltage() == -2, "Scan to mono");
  run(5);
  require(out.getChannels() == 2 && out.getVoltage(1) == 6,
          "Scan to poly on next sample");
  m->channelCountEnum = 4;
  run(5);
  require(out.getChannels() == 4 && out.getVoltage(3) == 0,
          "Fixed width zero fill");
  m->channelCountEnum = -1;
  for (int i = 0; i < 10; i++) {
    in[i].channels = 16;
    m->outputs[F::OUTPUTS + i].channels = 16;
    for (int c = 0; c < 16; c++) in[i].setVoltage(float(c - i), c);
    for (int j = 0; j < 10; ++j) m->switch_states[m->address][i][j] = true;
  }
  for (int mode = 0; mode <= F::LOGIC_XNOR; mode++) {
    m->combination = mode;
    auto start = std::chrono::steady_clock::now();
    constexpr int frames = 48000;
    for (int f = 0; f < frames; f++) {
      in[0].setVoltage(float(f % 8));
      m->process(args);
    }
    double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start)
                    .count();
    printf("%s: %.2f ms per 48k frames (100 routes, 16 voices)\n", names[mode],
           ms);
    const float dense[] = {105, 15, 6, 10.5, 10, 10, 0, 0, 0, 10};
    for (int j = 0; j < 10; j++)
      require(m->outputs[F::OUTPUTS + j].getVoltage(15) == dense[mode],
              "Full matrix reduction");
  }
}
