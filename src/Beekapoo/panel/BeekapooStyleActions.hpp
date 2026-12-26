// Included inside Beekapoo. Every appearance edit is one Rack history entry.
bool switchKey(LabelKey key) const {
  for (auto& p : parameters)
    if (p.id == key.module && p.paramId == key.index)
      return dynamic_cast<ExposedSwitch*>(p.knob);
  return false;
}
void changeLooks(std::function<void(PanelLooks&)> apply) {
  auto* action = beginAction("customize Beekapoo");
  apply(customization.looks);
  layoutControls();
  saveGroup();
  finishAction(action);
}
void chooseStyle(const std::vector<LabelKey>& keys, std::string id) {
  changeLooks([&](PanelLooks& looks) {
    if (keys.empty())
      looks.theme = id;
    else
      for (auto k : keys)
        if (k.kind == 0) looks.overrides[k].face = id;
  });
}
void chooseFinish(const std::vector<LabelKey>& keys, int mode) {
  changeLooks([&](PanelLooks& c) {
    if (keys.empty())
      c.finish = mode;
    else
      for (auto key : keys)
        if (key.kind == 0 && !switchKey(key)) c.overrides[key].finish = mode;
  });
}
void appendFaceChoices(ui::Menu* menu, std::vector<LabelKey> keys = {}) {
  WeakPtr<Beekapoo> live = this;
  auto& look = customization.looks;
  std::string current = keys.empty() ? look.theme : look.get(keys.front()).face;
  menu->addChild(createSubmenuItem(
      keys.empty() ? "Theme" : "Style",
      current.empty() ? "Panel" : faceSpec(current).title,
      [live, keys, current](ui::Menu* sub) {
        auto add = [&](const char* name, std::string id) {
          sub->addChild(createCheckMenuItem(
              name, "", [id, current] { return id == current; },
              [live, keys, id] {
                if (live) live->chooseStyle(keys, id);
              }));
        };
        if (!keys.empty()) add("Panel", "");
        for (auto& s : faceCatalog()) add(s.title, s.id);
      }));
  if (!keys.empty() && switchKey(keys.front())) return;
  int finish = keys.empty() ? look.finish : look.get(keys.front()).finish;
  menu->addChild(createSubmenuItem(
      "Knob finish", finishName(finish), [live, keys, finish](ui::Menu* sub) {
        for (int i = keys.empty() ? AutoFinish : PanelFinish; i <= DarkFinish;
             i++)
          sub->addChild(createCheckMenuItem(
              finishName(i), "", [i, finish] { return i == finish; },
              [live, keys, i] {
                if (live) live->chooseFinish(keys, i);
              }));
      }));
}
struct PaletteInput : ui::TextField {
  WeakPtr<Beekapoo> owner;
  int slot = 0;
  void onAction(const ActionEvent& e) override {
    std::string hex = text.substr(text.size() && text.front() == '#' ? 1 : 0);
    if (hex.size() != 6 ||
        hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
        !owner)
      return;
    int rgb = std::strtol(hex.c_str(), nullptr, 16);
    owner->changeLooks([&](PanelLooks& c) { c.customPalette[slot] = rgb; });
    e.consume(this);
  }
};
void appendLooksMenu(ui::Menu* menu) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(createSubmenuItem("Control styles", "", [live](ui::Menu* sub) {
    if (!live) return;
    live->appendFaceChoices(sub);
    sub->addChild(createSubmenuItem("Custom palette", "", [live](ui::Menu* m) {
      if (!live) return;
      m->addChild(createMenuLabel("#RRGGBB  [Enter] to save"));
      for (int i = 0; i < 6; i++) {
        auto* f = new PaletteInput;
        f->owner = live;
        f->slot = i;
        f->box.size.x = 180;
        f->setText(
            string::f("#%06X", live->customization.looks.customPalette[i]));
        m->addChild(f);
      }
    }));
    sub->addChild(new ui::MenuSeparator);
    sub->addChild(createMenuItem("Clear individual styles", "", [live] {
      if (live)
        live->changeLooks([](PanelLooks& c) {
          for (auto& x : c.overrides) {
            x.second.face.clear();
            x.second.finish = PanelFinish;
          }
        });
    }));
  }));
}
