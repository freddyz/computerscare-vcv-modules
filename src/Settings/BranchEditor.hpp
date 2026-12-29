#pragma once
#include "../ComputerscareTypeface.hpp"
#include "../Phlooper/Block.hpp"
#include "PatchSaves.hpp"

namespace cssettings {
struct BranchEditor : ui::MenuOverlay {
  struct Field : ui::TextField {
    BranchEditor* owner = nullptr;
    void onSelectKey(const SelectKeyEvent& e) override {
      bool enter = e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER;
      if (e.key == GLFW_KEY_ESCAPE ||
          (enter && (!multiline || (e.mods & RACK_MOD_CTRL)))) {
        e.consume(this);
        if (e.action == GLFW_PRESS) {
          if (enter)
            owner->submit();
          else
            owner->requestDelete();
        }
      } else
        ui::TextField::onSelectKey(e);
    }
  };
  struct Button : computerscare::type::Button {
    std::function<void()> action;
    void onAction(const ActionEvent&) override { action(); }
  };
  bool vocabulary, focus = true;
  widget::OpaqueWidget* panel = new widget::OpaqueWidget;
  Field* field = new Field;
  ui::Label* message = new ui::Label;
  ui::ScrollWidget* scroll = nullptr;
  std::string last;
  int cursor = -1;
  std::string source = APP->patch->path;
  explicit BranchEditor(bool edit) : vocabulary(edit) {
    bgColor = nvgRGBA(0, 0, 0, 135);
    float h = edit ? 446 : 200;
    panel->box.size = Vec(540, h);
    addChild(panel);
    auto* frame = new phlooper::WarpedBlock;
    frame->configure(panel->box.zeroPos(), 5, 1.4f, 1053,
                     nvgRGB(184, 198, 190));
    panel->addChild(frame);
    auto* title = new ui::Label;
    title->box = Rect(Vec(16, 10), Vec(370, 26));
    title->fontSize = 19;
    title->text = edit ? "Custom branch words" : "Save named branch";
    title->color = nvgRGB(25, 27, 25);
    panel->addChild(title);
    // Scale Rack's native text field and its mouse coordinates together.
    auto* zoom = new widget::ZoomWidget;
    zoom->setZoom(edit ? 1.4f : 2.f);
    zoom->box = Rect(Vec(20, 46), Vec(500, edit ? 300 : 50));
    panel->addChild(zoom);
    auto size = zoom->box.size.div(zoom->getZoom());
    field->owner = this;
    field->multiline = edit;
    if (edit) {
      scroll = new ui::ScrollWidget;
      scroll->box.size = size;
      zoom->addChild(scroll);
      scroll->container->addChild(field);
      std::string text;
      for (auto& word : prefs.naming.custom) text += word + "\n";
      field->setText(text);
      field->placeholder = "One word per line";
    } else {
      field->box.size = size;
      zoom->addChild(field);
      field->placeholder = "Branch name";
      suggest();
    }
    message->box = Rect(Vec(16, h - 90), Vec(506, 40));
    message->fontSize = 13;
    message->text = "One word per line. Use letters only.";
    panel->addChild(message);
    auto button = [&](float x, const char* name, std::function<void()> fn) {
      auto* b = new Button;
      b->box = Rect(Vec(x, h - 48), Vec(110, 27));
      b->text = name;
      b->action = fn;
      panel->addChild(b);
    };
    if (!edit) button(20, "Suggest", [this] { suggest(); });
    button(290, "Cancel", [this] { requestDelete(); });
    button(410, edit ? "Use words" : "Save branch", [this] { submit(); });
  }
  void suggest() {
    try {
      auto files = VersionFolders(source, prefs.naming.location).names();
      if (!field->text.empty()) {
        try {
          files.push_back(BranchCandidates(system::getStem(source), files)
                              .named(field->text));
        } catch (const std::invalid_argument&) {
        }
      }
      auto name =
          BranchCandidates(system::getStem(source), files, random::u32())
              .next(prefs.naming);
      auto stem = system::getStem(name);
      field->setText(stem.substr(stem.rfind('-') + 1));
    } catch (const std::exception& e) {
      status(e.what(), true);
    }
    field->selectAll();
    focus = true;
  }
  void status(std::string text, bool error) {
    message->color = error ? nvgRGB(135, 14, 14) : nvgRGB(20, 35, 28);
    message->text =
        text.size() > 50 ? "..." + text.substr(text.size() - 47) : text;
  }
  void step() override {
    if (!parent || requestedDelete) return;
    box = parent->box.zeroPos();
    panel->box.pos = (box.size - panel->box.size) * .5f;
    if (focus) {
      APP->event->setSelectedWidget(field);
      focus = false;
    }
    if (scroll) {
      field->box.size =
          Vec(scroll->box.size.x - 14,
              std::max(scroll->box.size.y,
                       32.f + 20.f * std::count(field->text.begin(),
                                                field->text.end(), '\n')));
      if (cursor != field->cursor) {
        cursor = field->cursor;
        auto prefix = field->text.substr(0, cursor);
        scroll->scrollTo(
            Rect(Vec(0, 16.f * std::count(prefix.begin(), prefix.end(), '\n')),
                 Vec(1, 28)));
      }
    }
    if (last != field->text) {
      last = field->text;
      try {
        if (vocabulary)
          status(std::to_string(parseWords(last).size()) +
                     " unique words. One word per line.",
                 false);
        else if (last.empty())
          status("Enter a branch name.", true);
        else
          status(system::getFilename(saves().saveTargets(source, last).branch),
                 false);
      } catch (const std::exception& e) {
        status(e.what(), true);
      }
    }
    widget::Widget::step();
  }
  void submit() {
    if (requestedDelete) return;
    try {
      if (vocabulary) {
        prefs.naming.custom = parseWords(field->text);
        prefs.naming.useCustom = true;
      } else {
        if (field->text.empty())
          throw std::invalid_argument("Enter a branch name.");
        if (source != APP->patch->path)
          throw std::runtime_error(
              "The current patch changed. Reopen this dialog.");
        saves().writePatch(true, false, field->text);
      }
      requestDelete();
    } catch (const std::exception& e) {
      status(e.what(), true);
      focus = true;
    }
  }
};
}  // namespace cssettings
