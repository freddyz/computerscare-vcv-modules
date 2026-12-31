#pragma once
#include <atomic>
#include <mutex>

#include "Computerscare.hpp"

namespace computerscare {
struct FormulaSnapshot {
  std::string text;
  int cursor, selection;
};

// Cursor and selection belong to the editing session, never the patch JSON.
struct FormulaText {
  std::mutex mutex;
  FormulaSnapshot state{"", 0, 0};
  std::atomic<bool> pending{false};
  std::atomic<unsigned> revision{1};

  FormulaSnapshot read() {
    std::lock_guard<std::mutex> guard(mutex);
    return state;
  }
  void write(const FormulaSnapshot& next, bool updateField = true) {
    std::lock_guard<std::mutex> guard(mutex);
    state = next;
    if (updateField) ++revision;
    pending = true;
  }
  void load(const std::string& value) {
    write({value, int(value.size()), int(value.size())});
  }
  // Only initialize untouched rows on a new Laundry Soup module.
  void initialize(const std::string& value) {
    std::unique_lock<std::mutex> guard(mutex, std::try_to_lock);
    if (!guard || pending) return;
    state = {value, int(value.size()), int(value.size())};
    ++revision;
    pending = true;
  }
  bool take(std::string& value) {
    if (!pending.load()) return false;
    std::unique_lock<std::mutex> guard(mutex, std::try_to_lock);
    if (!guard) return false;
    value = state.text;
    pending = false;
    return true;
  }
};

template <class Module>
struct FormulaEdit : history::ModuleAction {
  int row;
  FormulaSnapshot before, after;
  void apply(const FormulaSnapshot& state) {
    if (auto* m = dynamic_cast<Module*>(APP->engine->getModule(moduleId)))
      m->formulas[row].write(state);
  }
  void undo() override { apply(before); }
  void redo() override { apply(after); }
};

template <class Module>
struct FormulaField : ComputerscareTextField {
  Module* module = nullptr;
  int rowIndex;
  unsigned seen = 0;
  int oldCursor = 0, oldSelection = 0;
  explicit FormulaField(int row = 0) : rowIndex(row) {}
  void remember() {
    oldCursor = cursor;
    oldSelection = selection;
  }
  void sync() {
    if (!module) return;
    auto& source = module->formulas[rowIndex];
    auto revision = source.revision.load();
    if (seen != revision) {
      seen = revision;
      auto value = source.read();
      text = value.text;
      cursor = value.cursor;
      selection = value.selection;
    }
    remember();
  }
  void step() override {
    sync();
    ComputerscareTextField::step();
  }
  // Rack changes the selection before onChange, notably on backspace.
  void onSelectKey(const SelectKeyEvent& e) override {
    sync();
    ComputerscareTextField::onSelectKey(e);
    remember();
  }
  void onSelectText(const SelectTextEvent& e) override {
    sync();
    ComputerscareTextField::onSelectText(e);
    remember();
  }
  void onButton(const ButtonEvent& e) override {
    sync();
    ComputerscareTextField::onButton(e);
    remember();
  }
  void onChange(const ChangeEvent& e) override {
    ComputerscareTextField::onChange(e);
    if (!module) return;
    auto& source = module->formulas[rowIndex];
    auto before = source.read();
    if (before.text == text) return;
    auto* change = new FormulaEdit<Module>;
    change->name = "edit formula";
    change->moduleId = module->id;
    change->row = rowIndex;
    int size = before.text.size();
    change->before = {before.text, std::min(oldCursor, size),
                      std::min(oldSelection, size)};
    change->after = {text, cursor, selection};
    seen = source.revision.load();
    source.write(change->after, false);
    remember();
    APP->history->push(change);
  }
  void replaceFormula(const std::string& value) {
    sync();
    selectAll();
    insertText(value);
  }
};
}  // namespace computerscare
