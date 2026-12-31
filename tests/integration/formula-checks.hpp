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
void checkFormulas() {
  checkRowFormula<ComputerscareLaundrySoup, LaundryTF2>("1234", '5');
  checkRowFormula<ComputerscareILoveCookies, CookiesTF2>("abcd", 'e');
  std::puts(
      "Laundry Soup and I Love Cookies: legacy saves, selections, backspace, "
      "undo, redo, pending and committed patterns passed");
}
