// Included inside Beekapoo. Native live controls and immutable playback
// snapshots.
struct SequenceEditHistory : history::Action {
  int64_t owner = -1;
  json_t *before = nullptr, *after = nullptr;
  ~SequenceEditHistory() {
    json_decref(before);
    json_decref(after);
  }
  void apply(json_t* value) {
    if (auto* w = dynamic_cast<Beekapoo*>(APP->scene->rack->getModule(owner))) {
      auto* m = w->getModule<Module>();
      int playing = m->playingStep.load();
      w->loadSequence(value);
      m->playingStep.store(
          clamp(playing, 0, std::max(0, int(w->sequence.steps.size()) - 1)));
      w->saveGroup();
      w->layoutControls();
    }
  }
  void undo() override { apply(before); }
  void redo() override { apply(after); }
};
SequenceEditHistory* beginSequenceEdit(const char* name) {
  auto* action = new SequenceEditHistory;
  action->name = name;
  action->owner = module->id;
  action->before = sequenceJson();
  return action;
}
void finishSequenceEdit(SequenceEditHistory* action) {
  action->after = sequenceJson();
  APP->history->push(action);
}
SequenceBank sequence;
std::vector<ActionButton*> sequenceButtons;
ActionButton* stepSelector = nullptr;
bool sequenceModified = false;
unsigned sequenceStatusFrames = 0;
bool twoRowControls = false;

bool sequenceEligible(int64_t id, int param) {
  auto* w = find(id);
  if (!w || !contains(w->module) || param < 0 ||
      param >= int(w->module->paramQuantities.size()))
    return false;
  auto* q = w->module->getParamQuantity(param);
  auto* sw = dynamic_cast<app::Switch*>(w->getParam(param));
  return q && q->isBounded() && !(sw && sw->momentary);
}
StepValues captureSequenceValues() {
  StepValues values;
  for (const auto& member : members)
    if (auto* w = find(member.id))
      for (auto* q : w->module->paramQuantities)
        if (q && sequenceEligible(member.id, q->paramId) &&
            std::isfinite(q->getValue()))
          values.emplace_back(member.id, q->paramId, q->getValue());
  return values;
}
json_t* sequenceJson() {
  auto* root = json_object();
  saveSequenceSteps(root, sequence.steps);
  auto* m = getModule<Module>();
  json_object_set_new(root, "clockEnabled",
                      json_boolean(m && m->clockEnabled.load()));
  json_object_set_new(root, "scanEnabled",
                      json_boolean(m && m->scanEnabled.load()));
  json_object_set_new(root, "clockedScan",
                      json_boolean(m && m->clockedScan.load()));
  json_object_set_new(root, "playing",
                      json_integer(m ? m->playingStep.load() : 0));
  return root;
}
void publishSequence() {
  if (sequence.steps.size() <= 1) sequenceModified = false;
  if (sequence.steps.empty() && !members.empty()) {
    sequence.steps.push_back(captureSequenceValues());
    if (auto* m = getModule<Module>()) m->playingStep.store(0);
  }
  for (auto& values : sequence.steps)
    values.erase(std::remove_if(values.begin(), values.end(),
                                [&](const StepValue& v) {
                                  return !sequenceEligible(v.module, v.param);
                                }),
                 values.end());
  sequence.locks = randomLocks;
  if (auto* m = getModule<Module>()) m->publishSequence(sequence);
}
void loadSequence(json_t* root) {
  sequence.steps.clear();
  auto* steps = json_object_get(root, "steps");
  for (size_t i = 0; i < json_array_size(steps); ++i)
    sequence.steps.push_back(stepValuesFromJson(json_array_get(steps, i)));
  if (auto* m = getModule<Module>()) {
    m->clockEnabled.store(
        !json_is_false(json_object_get(root, "clockEnabled")));
    m->scanEnabled.store(json_is_true(json_object_get(root, "scanEnabled")));
    m->clockedScan.store(json_is_true(json_object_get(root, "clockedScan")));
    int playing = json_integer_value(json_object_get(root, "playing"));
    m->playingStep.store(
        playing >= 0 && playing < int(sequence.steps.size()) ? playing : 0);
    m->requestedStep.store(-1);
  }
  publishSequence();
  refreshSequenceModified();
}
void selectSequenceStep(int index) {
  if (sequence.steps.size() <= 1 || index < 0 ||
      index >= int(sequence.steps.size()))
    return;
  if (auto* m = getModule<Module>()) m->requestedStep.store(index);
}
void appendSequenceStep() {
  auto* m = getModule<Module>();
  if (!m || members.empty()) return;
  auto* action = beginSequenceEdit("capture new parameter step");
  auto values = captureSequenceValues();
  // Before sequencing, the live patch is the only sound the user is editing.
  if (sequence.steps.size() == 1) sequence.steps.front() = values;
  sequence.steps.push_back(std::move(values));
  sequenceModified = false;
  // These values are already sounding; select without recalling anything.
  m->playingStep.store(int(sequence.steps.size()) - 1);
  m->requestedStep.store(-1);
  saveGroup();
  layoutControls();
  finishSequenceEdit(action);
}
void updateSequenceStep() {
  if (sequence.steps.size() <= 1) return;
  auto* m = getModule<Module>();
  int step = m ? m->playingStep.load() : -1;
  if (step < 0 || step >= int(sequence.steps.size())) return;
  auto* action = beginSequenceEdit("update parameter step");
  sequence.steps[step] = captureSequenceValues();
  sequenceModified = false;
  saveGroup();
  finishSequenceEdit(action);
}
void recallSequenceStep() {
  if (auto* m = getModule<Module>()) selectSequenceStep(m->playingStep.load());
}
void deleteSequenceStep(int index = -1) {
  auto* m = getModule<Module>();
  if (!m || sequence.steps.size() <= 1) return;
  if (index < 0) index = m->playingStep.load();
  if (index < 0 || index >= int(sequence.steps.size())) return;
  auto* action = beginSequenceEdit("delete parameter step");
  sequence.steps.erase(sequence.steps.begin() + index);
  int playing = m->playingStep.load();
  bool removedPlaying = playing == index;
  if (playing > index) --playing;
  playing = clamp(playing, 0, int(sequence.steps.size()) - 1);
  m->playingStep.store(playing);
  m->requestedStep.store(removedPlaying ? playing : -1);
  saveGroup();
  layoutControls();
  finishSequenceEdit(action);
}
void clearSequenceSteps() {
  auto* m = getModule<Module>();
  if (!m || sequence.steps.size() <= 1) return;
  auto* action = beginSequenceEdit("remove all sequence steps");
  // Keep the sound actually playing, including manual edits and held locks.
  sequence.steps.assign(1, captureSequenceValues());
  m->playingStep.store(0);
  m->requestedStep.store(-1);
  m->manualClocks.store(0);
  m->manualResets.store(0);
  saveGroup();
  layoutControls();
  finishSequenceEdit(action);
}
// Compare on the UI thread only. Stored values are immutable during playback.
// Protected controls deliberately stay independent of the selected snapshot.
void refreshSequenceModified() {
  auto* m = getModule<Module>();
  if (!m || sequence.steps.size() <= 1) {
    sequenceModified = false;
    return;
  }
  auto epoch = m->sequenceRecallEpoch.load();
  if (epoch & 1u) return;
  int step = m->playingStep.load();
  bool modified = false;
  if (step >= 0 && step < int(sequence.steps.size()))
    for (const auto& entry : sequence.steps[step]) {
      if (randomLocked(entry.module, entry.param) ||
          APP->engine->getParamHandle(entry.module, entry.param))
        continue;
      auto* w = find(entry.module);
      auto* q = w ? w->module->getParamQuantity(entry.param) : nullptr;
      if (q && std::abs(q->getValue() - entry.getValue()) > .00001f) {
        modified = true;
        break;
      }
    }
  if (epoch == m->sequenceRecallEpoch.load() && step == m->playingStep.load())
    sequenceModified = modified;
}
std::string sequenceStatus() {
  auto* m = getModule<Module>();
  int play = m ? m->playingStep.load() : 0;
  return std::to_string(std::max(0, play) + 1) + "/" +
         std::to_string(std::max(1, int(sequence.steps.size()))) +
         (sequence.steps.size() > 1 && sequenceModified ? " •" : "");
}
void showStepSelector() {
  if (sequence.steps.size() <= 1) return;
  refreshSequenceModified();
  struct StepItem : ui::MenuItem {
    WeakPtr<Beekapoo> owner;
    int index = 0;
    void step() override {
      bool active = owner && owner->module &&
                    owner->getModule<Module>()->playingStep.load() == index;
      text = std::to_string(index + 1) +
             (active && owner->sequenceModified ? " •" : "");
      ui::MenuItem::step();
    }
  };
  auto* menu = createMenu();
  WeakPtr<Beekapoo> live = this;
  for (int i = 0; i < int(sequence.steps.size()); ++i) {
    auto* item = static_cast<StepItem*>(createCheckMenuItem<StepItem>(
        std::to_string(i + 1), "",
        [live, i] {
          return live && live->module &&
                 live->getModule<Module>()->playingStep.load() == i;
        },
        [live, i] {
          if (live) live->selectSequenceStep(i);
        }));
    item->owner = this;
    item->index = i;
    menu->addChild(item);
  }
}
void appendSequenceMenu(ui::Menu* menu) {
  refreshSequenceModified();
  WeakPtr<Beekapoo> live = this;
  menu->addChild(createMenuLabel(sequenceStatus()));
  menu->addChild(createSubmenuItem(
      "Scan",
      !getModule<Module>()->scanEnabled.load()  ? "Off"
      : getModule<Module>()->clockedScan.load() ? "Clocked"
                                                : "Continuous",
      [live](ui::Menu* sub) {
        const char* modes[] = {"Off", "Continuous", "Clocked"};
        for (int mode = 0; mode < 3; ++mode)
          sub->addChild(createCheckMenuItem(
              modes[mode], "",
              [live, mode] {
                if (!live) return false;
                auto* m = live->getModule<Module>();
                return mode == (!m->scanEnabled.load()  ? 0
                                : m->clockedScan.load() ? 2
                                                        : 1);
              },
              [live, mode] {
                if (live) {
                  auto* m = live->getModule<Module>();
                  m->clockedScan.store(mode == 2);
                  m->scanEnabled.store(mode != 0);
                  live->saveGroup();
                }
              }));
      }));
  menu->addChild(createCheckMenuItem(
      "Clock enabled", menuShortcut(KeyAction::Clock),
      [live] { return live && live->getModule<Module>()->clockEnabled.load(); },
      [live] {
        if (live) {
          auto* m = live->getModule<Module>();
          m->clockEnabled.store(!m->clockEnabled.load());
          live->saveGroup();
        }
      }));
  menu->addChild(createMenuItem("Choose step", "", [live] {
    if (live) live->showStepSelector();
  }));
  menu->addChild(createSubmenuItem(
      "Delete step", "",
      [live](ui::Menu* sub) {
        if (!live) return;
        for (int i = 0; i < int(live->sequence.steps.size()); ++i)
          sub->addChild(createMenuItem(std::to_string(i + 1), "", [live, i] {
            if (live) live->deleteSequenceStep(i);
          }));
      },
      sequence.steps.size() <= 1));
  menu->addChild(new ui::MenuSeparator);
  menu->addChild(createMenuItem(
      "Advance", menuShortcut(KeyAction::Next, "Actions CV ch 1"),
      [live] {
        if (live && live->sequence.steps.size() > 1)
          live->getModule<Module>()->manualClocks.fetch_add(1);
      },
      sequence.steps.size() <= 1));
  menu->addChild(createMenuItem(
      "Reset", menuShortcut(KeyAction::Reset, "Actions CV ch 3"),
      [live] {
        if (live && live->sequence.steps.size() > 1)
          live->getModule<Module>()->manualResets.fetch_add(1);
      },
      sequence.steps.size() <= 1));
  menu->addChild(
      createMenuItem("Save new Sequence Step",
                     menuShortcut(KeyAction::New, "Actions CV ch 14"), [live] {
                       if (live) live->appendSequenceStep();
                     }));
  menu->addChild(createMenuItem(
      "Update current step",
      menuShortcut(KeyAction::Update, "Actions CV ch 15"),
      [live] {
        if (live) live->updateSequenceStep();
      },
      !sequenceModified));
  menu->addChild(createMenuItem(
      "Recall current step",
      menuShortcut(KeyAction::Recall, "Actions CV ch 16"),
      [live] {
        if (live) live->recallSequenceStep();
      },
      !sequenceModified));
}
ActionButton* createSequenceButton(StripControl control) {
  int i = control - ClockEnabled;
  const int icons[] = {13, 20, 14, 16, 15, 21, 18};
  const char* help[] = {"Clock on/off",
                        "Advance playback\nActions CV ch 1",
                        "Reset playback\nActions CV ch 3",
                        "Save new Sequence Step\nActions CV ch 14",
                        "Update current step\nActions CV ch 15",
                        "Recall current step\nActions CV ch 16",
                        "Delete current step"};
  auto* b = new ActionButton;
  WeakPtr<Beekapoo> live = this;
  b->icon = icons[i];
  if (control == SaveNewStep || control == UpdateStep)
    b->modified = [live] {
      return live && live->sequence.steps.size() > 1 && live->sequenceModified;
    };
  std::string hint = help[i];
  b->help = [live, control, hint] {
    if (control == ClockEnabled)
      return std::string("Clock ") +
             (live && live->module &&
                      live->getModule<Module>()->clockEnabled.load()
                  ? "on"
                  : "off") +
             " — Actions CV ch 1";
    return hint;
  };
  b->configure(18, 18, 1.1f, .8f, .4f, 1900 + i);
  b->textSize = 8;
  bool needsMultipleSteps =
      control == AdvanceStep || control == ResetStep || control == DeleteStep;
  b->enabled = [live, control, needsMultipleSteps] {
    if (!live) return false;
    if (control == UpdateStep || control == RecallStep) {
      live->refreshSequenceModified();
      return live->module && live->sequenceModified;
    }
    return !live->module || !needsMultipleSteps ||
           live->sequence.steps.size() > 1;
  };
  b->pressed = [live, b, control] {
    return b->isEnabled() &&
           (APP->event->getDraggedWidget() == b ||
            (control == ClockEnabled && live && live->module &&
             live->getModule<Module>()->clockEnabled.load()));
  };
  b->action = [live, b, control] {
    auto* m = live ? live->getModule<Module>() : nullptr;
    if (!m || !b->isEnabled()) return;
    switch (control) {
      case ClockEnabled:
        m->clockEnabled.store(!m->clockEnabled.load());
        live->saveGroup();
        break;
      case AdvanceStep:
        m->manualClocks.fetch_add(1);
        break;
      case ResetStep:
        m->manualResets.fetch_add(1);
        break;
      case SaveNewStep:
        live->appendSequenceStep();
        break;
      case UpdateStep:
        live->updateSequenceStep();
        break;
      case RecallStep:
        live->recallSequenceStep();
        break;
      case DeleteStep:
        live->deleteSequenceStep();
        break;
      default:
        break;
    }
  };
  return b;
}
void createSequenceControls() {
  for (int id = ClockEnabled; id < StripControlCount; ++id) {
    auto* b = createSequenceButton(StripControl(id));
    sequenceButtons.push_back(b);
    addChild(b);
  }
  stepSelector = new ActionButton;
  stepSelector->configure(64, 14, 1.f, .6f, .3f, 1950);
  stepSelector->textSize = 9;
  stepSelector->caption = [this] { return sequenceStatus(); };
  stepSelector->help = [this] {
    return sequenceModified
               ? "Choose and recall step\nModified: Save new Sequence Step "
                 "or Update to keep changes"
               : "Choose and recall step";
  };
  stepSelector->action = [this] {
    if (module) showStepSelector();
  };
  addChild(stepSelector);
}
