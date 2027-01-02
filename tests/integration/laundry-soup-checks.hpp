#pragma once
void checkLaundrySoup() {
  using L = ComputerscareLaundrySoup;
  auto require = [](bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
  };
  L m;
  L::ProcessArgs args{};
  args.sampleRate = 48000;
  args.sampleTime = 1.f / args.sampleRate;
  for (int i = 0; i < numFields; ++i) {
    m.upcomingFormula[i] = i == 0 ? "1;31" : "1";
    m.setAbsoluteSequenceFromQueue(i);
    m.resetOneOfThem(i);
    m.outputs[L::TRG_OUTPUT + i].channels = 1;
    m.outputs[L::FIRST_STEP_OUTPUT + i].channels = 1;
  }
  auto& clock = m.inputs[L::GLOBAL_CLOCK_INPUT];
  auto& local = m.inputs[L::CLOCK_INPUT + 1];
  clock.channels = local.channels = 1;
  auto sample = [&](bool high) {
    clock.setVoltage(high ? 10 : 0);
    m.process(args);
  };
  {
    L fresh;
    APP->engine->addModule(&fresh);
    DEFER({ APP->engine->removeModule(&fresh); });
    require(fresh.holdOnError, "New Laundry modules hold on error");
    for (int i = 0; i < numFields; ++i) {
      auto text = fresh.formulas[i].read().text;
      require(
          i == numFields - 1 ? !text.empty() : text == std::to_string(i + 1),
          "Default text must exist before the first sample");
    }
    fresh.process(args);
    require(fresh.laundryPoly[2].maxSteps == 3,
            "New pattern ready for first clock");
    auto change = [&](const std::string& value) {
      fresh.formulas[2].load(value);
      fresh.checkTextField(2);
    };
    change("31;2");
    fresh.checkIfShouldChange(2);
    fresh.incrementInternalStep(2);
    change("7");
    change("?");
    fresh.checkIfShouldChange(2);
    require(fresh.inError[2] && !fresh.shouldChange[2] &&
                fresh.currentFormula[2] == "31;2" &&
                fresh.laundryPoly[2].lss[0].readHead == 0 &&
                fresh.channelCount[2] == 2,
            "Invalid edit must keep playback, phase and polyphony");
    fresh.channelCountEnum[2] = 5;
    auto* state = fresh.dataToJson();
    L restored;
    restored.dataFromJson(state);
    json_decref(state);
    require(restored.channelCount[2] == 5,
            "Restore forced width before the first clock");
    restored.checkTextField(2);
    require(restored.holdOnError && restored.inError[2] &&
                restored.formulas[2].read().text == "?" &&
                restored.currentFormula[2] == "31;2" &&
                restored.laundryPoly[2].maxSteps == 4,
            "Reload must keep the invalid text and last valid pattern");
    change("4");
    fresh.checkIfShouldChange(2);
    require(!fresh.inError[2] && fresh.laundryPoly[2].maxSteps == 4 &&
                fresh.currentFormula[2] == "4",
            "A corrected formula resumes normal edits");
  }
  auto& out = m.outputs[L::TRG_OUTPUT];
  auto& eoc = m.outputs[L::FIRST_STEP_OUTPUT];
  sample(false);
  sample(true);
  sample(true);
  require(out.getVoltage() == 10 && eoc.getVoltage() == 10,
          "Default follows clock");
  sample(false);
  sample(false);
  require(out.getVoltage() == 0, "Default falls with clock");
  LaundryRows all{0, numFields};
  ComputerscareLaundrySoupWidget panel(nullptr);
  panel.laundry = &m;
  ui::Menu menu;
  panel.appendContextMenu(&menu);
  auto item = [](ui::Menu* parent, const std::string& name) {
    for (auto* child : parent->children)
      if (auto* entry = dynamic_cast<ui::MenuItem*>(child))
        if (entry->text == name) return entry;
    throw std::runtime_error("Missing Laundry Soup menu item: " + name);
  };
  auto choose = [&](const char* section, const char* row, const char* option) {
    std::unique_ptr<ui::Menu> rows(item(&menu, section)->createChildMenu());
    std::unique_ptr<ui::Menu> options(item(rows.get(), row)->createChildMenu());
    event::Action event;
    item(options.get(), option)->onAction(event);
  };
  choose("Set Channel Polyphony", "Channel 4", "4");
  require(m.channelCountEnum[3] == 4 && m.channelCountEnum[2] == -1,
          "Polyphony targets one channel");
  choose("Set Channel Polyphony", "All Channels", "Automatic");
  require(all.matches(m.channelCountEnum, -1), "Restore automatic polyphony");
  std::unique_ptr<ui::Menu> modes(
      item(&menu, "Output Mode")->createChildMenu());
  auto* heading = dynamic_cast<ui::MenuLabel*>(modes->children.front());
  require(heading && heading->text == "Set all channels:",
          "Missing all-channel heading");
  auto checked = [&](const char* name) {
    auto* choice = item(modes.get(), name);
    choice->step();
    return !choice->rightText.empty();
  };
  require(checked("Follow Clock"), "Default mode checked for all channels");
  event::Action click;
  item(modes.get(), "Gate Toggle")->onAction(click);
  require(checked("Gate Toggle") && !checked("Follow Clock"),
          "Direct choice changes all channels");
  m.params[L::MANUAL_RESET_PARAM].setValue(1);
  sample(false);
  m.params[L::MANUAL_RESET_PARAM].setValue(0);
  sample(false);
  for (int i = 0; i < 8; ++i) {
    sample(true);
    sample(false);
    sample(false);
    require(out.getVoltage() == (i % 2 == 0 ? 10 : 0),
            "Pattern 1 toggles across cycles");
    require(out.getVoltage(1) == (i % 4 == 3 ? 0 : 10),
            "31 holds three clocks high and one low");
    require(m.outputs[L::TRG_OUTPUT + 1].getVoltage() == 0,
            "Local clock overrides global");
    require(m.outputs[L::TRG_OUTPUT + 5].getVoltage() == out.getVoltage(),
            "Mode applies to all rows");
  }
  local.setVoltage(10);
  sample(false);
  require(m.outputs[L::TRG_OUTPUT + 1].getVoltage() == 10, "Local hit toggles");
  m.params[L::INDIVIDUAL_RESET_PARAM + 1].setValue(1);
  sample(false);
  require(m.outputs[L::TRG_OUTPUT + 1].getVoltage() == 0,
          "Row reset clears toggle");
  choose("Output Mode", "Channel 1", "Invert");
  sample(true);
  sample(true);
  require(out.getVoltage() == 0 && eoc.getVoltage() == 10,
          "Invert affects only main output");
  choose("Output Mode", "Channel 3", "Follow Clock");
  require(!checked("Follow Clock") && !checked("Gate Toggle") &&
              !checked("Trigger (1 ms)") && !checked("Invert"),
          "Mixed channels show no global checkmarks");
  sample(false);
  sample(false);
  require(out.getVoltage() == 0 &&
              m.outputs[L::TRG_OUTPUT + 2].getVoltage() == 0 &&
              m.outputs[L::TRG_OUTPUT + 5].getVoltage() == 10,
          "Changing one row must not reset other toggles or invert other rows");
  auto* saved = m.dataToJson();
  m.outputMode[0] = L::TRIGGER;
  m.invert[0] = false;
  sample(false);
  int length = 0;
  for (int i = 0; i < 120; i++) {
    sample(i < 2);
    if (out.getVoltage() > 0) length++;
  }
  require(length == 48 || length == 49, "Trigger lasts 1 ms at 48 kHz");
  m.dataFromJson(saved);
  require(m.outputMode[0] == L::TOGGLE && m.invert[0] && !m.invert[1] &&
              m.outputMode[2] == L::FOLLOW_CLOCK,
          "Output mode and polarity restored");
  json_object_del(saved, "outputMode");
  json_object_del(saved, "invert");
  m.dataFromJson(saved);
  json_decref(saved);
  require(all.matches(m.outputMode, L::FOLLOW_CLOCK) &&
              all.matches(m.invert, false),
          "Old patches follow clock");
  for (bool nested : {false, true}) {
    L legacy;
    auto* state = json_pack("{s:[s,s]}", "sequences", "?", "");
    if (nested) state = json_pack("{s:o}", "data", state);
    legacy.dataFromJson(state);
    json_decref(state);
    APP->engine->addModule(&legacy);
    DEFER({ APP->engine->removeModule(&legacy); });
    legacy.checkTextField(0);
    legacy.checkIfShouldChange(0);
    require(!legacy.holdOnError && !legacy.inError[0] &&
                legacy.laundryPoly[0].maxSteps == 1 &&
                legacy.laundryPoly[0].lss[0].pulseSequence[0] == 1 &&
                legacy.formulas[1].read().text.empty() &&
                legacy.formulas[5].read().text.empty(),
            "Legacy /1 fallback and blank rows must survive");
    auto* roundTrip = legacy.dataToJson();
    require(json_is_false(json_object_get(roundTrip, "holdOnError")),
            "Saving an old patch keeps legacy timing");
    json_decref(roundTrip);
    panel.laundry = &legacy;
    ui::Menu options;
    panel.appendContextMenu(&options);
    event::Action click;
    std::unique_ptr<ui::Menu> compatibility(
        item(&options, "Compatibility")->createChildMenu());
    item(compatibility.get(), "Keep last valid pattern on error")
        ->onAction(click);
    legacy.checkTextField(0);
    require(legacy.holdOnError && legacy.inError[0],
            "Opt-in must recheck existing text");
    panel.laundry = &m;
  }
  std::puts(
      "Laundry Soup output modes, polyphony, reset, EOC and legacy loading "
      "passed");
}
