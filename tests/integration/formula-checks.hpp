#pragma once
template <class M, class Field>
void checkRowFormula(const std::string& pattern, char replacement) {
  auto require = [](bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
  };
  auto m = std::unique_ptr<M>(new M);
  APP->engine->addModule(m.get());
  DEFER({ APP->engine->removeModule(m.get()); });
  const int row = 3;
  for (bool nested : {true, false}) {
    auto* sequences = json_array();
    for (int i = 0; i < 6; i++)
      json_array_append_new(sequences, json_string(pattern.c_str()));
    auto* data = json_pack("{s:o}", "sequences", sequences);
    if (nested) data = json_pack("{s:o}", "data", data);
    m->dataFromJson(data);
    auto* saved = m->dataToJson();
    require(json_equal(sequences, json_object_get(saved, "sequences")),
            "Old formula array must round-trip");
    json_decref(saved);
    json_decref(data);
  }
  m->checkTextField(row);
  m->checkIfShouldChange(row);
  Field field(row);
  field.module = m.get();
  field.step();
  require(field.text == pattern && m->currentFormula[row] == pattern,
          "Loaded pattern");
  APP->event->setSelectedWidget(&field);
  DEFER({ APP->event->setSelectedWidget(nullptr); });
  widget::EventContext context;
  field.cursor = 1;
  field.selection = 3;
  widget::Widget::SelectTextEvent e;
  e.context = &context;
  e.codepoint = replacement;
  field.onSelectText(e);
  auto edited = pattern.substr(0, 1) + replacement + pattern.substr(3);
  require(field.text == edited && field.cursor == 2 && field.selection == 2,
          "Replace reversed selection");
  m->checkTextField(row);
  require(m->shouldChange[row] && m->upcomingFormula[row] == edited,
          "Edit queued");
  APP->history->undo();
  field.step();
  require(field.text == pattern && field.cursor == 1 && field.selection == 3,
          "Undo restores selection direction");
  m->checkIfShouldChange(row);
  require(!m->shouldChange[row] && m->currentFormula[row] == pattern,
          "Undo cancels pending pattern at cycle boundary");
  APP->history->redo();
  field.step();
  require(field.text == edited && field.cursor == 2 && field.selection == 2,
          "Redo restores insertion point");
  m->checkTextField(row);
  m->checkIfShouldChange(row);
  require(m->currentFormula[row] == edited, "Redo applies at boundary");
  widget::Widget::SelectKeyEvent del;
  widget::EventContext keyContext;
  del.context = &keyContext;
  del.key = GLFW_KEY_BACKSPACE;
  del.action = GLFW_PRESS;
  del.mods = 0;
  field.onSelectKey(del);
  require(field.cursor == 1 && field.text.size() == edited.size() - 1,
          "Backspace in middle");
  APP->history->undo();
  field.step();
  require(field.cursor == 2 && field.selection == 2 && field.text == edited,
          "Undo backspace restores caret");
  APP->history->undo();
  field.step();
  m->checkTextField(row);
  m->checkIfShouldChange(row);
  require(m->currentFormula[row] == pattern &&
              m->formulas[0].read().text == pattern,
          "Undo after pattern applied");
}
template <class M>
void checkStepTarget(ModuleWidget& widget, FormulaStepDisplay<M>* display) {
  auto* button = widget.getParam(M::INDIVIDUAL_RESET_PARAM + display->index);
  auto bounds = display->backgroundBounds();
  if (!button || !button->box.pos.isEqual(display->box.pos.plus(bounds.pos)) ||
      !button->box.size.isEqual(bounds.size) ||
      display->value.find('\n') == std::string::npos)
    throw std::runtime_error("Step counter and reset target must match");
}

void checkCookieDefaults() {
  using C = ComputerscareILoveCookies;
  auto require = [](bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
  };
  C::ProcessArgs args{48000.f, 1.f / 48000, 0};
  C fresh;
  APP->engine->addModule(&fresh);
  DEFER({ APP->engine->removeModule(&fresh); });
  auto* saved = fresh.dataToJson();
  DEFER({ json_decref(saved); });
  fresh.process(args);
  const char* examples[] = {"abc", "ABAC", "{ABC}@6", "[ab,ABc]@8"};
  ComputerscareILoveCookiesWidget browser(nullptr);
  ComputerscareLaundrySoupWidget laundryBrowser(nullptr);
  for (int i = 0; i < 6; ++i) {
    checkStepTarget(browser, browser.cookiesSmallDisplays[i]);
    checkStepTarget(laundryBrowser, laundryBrowser.laundrySmallDisplays[i]);
    const auto& preview = browser.cookiesTextFields[i]->text;
    require(i < 4 ? preview == examples[i] : !preview.empty(),
            "Cookies browser starter formulas");
    require(!browser.currentWorkingStepDisplays[i]->value.empty(),
            "Cookies browser step displays");
    auto text = fresh.formulas[i].read().text;
    require(i < 4 ? text == examples[i] : !text.empty(),
            "New Cookies defaults");
    require(!fresh.inError[i] && fresh.currentFormula[i] == text,
            "Cookie defaults must play immediately");
  }
  fresh.params[C::MANUAL_CLOCK_PARAM].setValue(1.f);
  fresh.process(args);
  require(fresh.newABS[0].readHead == 0 && fresh.activeKnobIndex[0] == 0,
          "First clock must play a");
  for (auto* data :
       {json_incref(saved), json_object(),
        json_pack("{s:[s,s]}", "sequences", "", "x"),
        json_pack("{s:{s:[s,s]}}", "data", "sequences", "", "x")}) {
    C copy;
    copy.dataFromJson(data);
    APP->engine->addModule(&copy);
    DEFER({
      APP->engine->removeModule(&copy);
      json_decref(data);
    });
    copy.checkCounter = copy.checkCounterLimit + 1;
    copy.process(args);
    auto* rows = json_object_get(data, "sequences");
    if (!rows)
      rows = json_object_get(json_object_get(data, "data"), "sequences");
    for (int i = 0; i < 6; ++i) {
      auto* str = json_string_value(json_array_get(rows, i));
      require(copy.formulas[i].read().text == (str ? str : ""),
              "Restoring Cookies must not seed or reroll any rows");
    }
  }
}
void checkFormulas() {
  checkCookieDefaults();
  checkRowFormula<ComputerscareLaundrySoup, LaundryTF2>("1234", '5');
  checkRowFormula<ComputerscareILoveCookies, CookiesTF2>("abcd", 'e');
  std::puts(
      "Laundry Soup and I Love Cookies: legacy saves, selections, backspace, "
      "undo, redo, pending and committed patterns passed");
}
