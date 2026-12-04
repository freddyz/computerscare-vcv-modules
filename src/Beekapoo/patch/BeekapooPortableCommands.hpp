#pragma once
// Native Rack commands share a serializer. Opt in at the command boundary,
// leaving patch saves, autosaves and ordinary history snapshots reference-only.
json_t* Beekapoo::portableJson() {
  prepareContainedSave();
  PortableStateScope scope(getModule<Module>());
  return app::ModuleWidget::toJson();
}
void Beekapoo::copyClipboard() {
  prepareContainedSave();
  PortableStateScope scope(getModule<Module>());
  app::ModuleWidget::copyClipboard();
}
bool Beekapoo::pasteJsonAction(json_t* root) {
  PortableStateScope scope(getModule<Module>());
  return app::ModuleWidget::pasteJsonAction(root);
}
void Beekapoo::finishPortableRestore() {
  if (auto* pending = getModule<Module>()->takeRestore()) {
    DEFER({ json_decref(pending); });
    restore(pending);
  }
}
bool Beekapoo::pasteClipboardAction() {
  bool pasted;
  {
    PortableStateScope scope(getModule<Module>());
    pasted = app::ModuleWidget::pasteClipboardAction();
  }
  finishPortableRestore();
  return pasted;
}
void Beekapoo::loadAction(std::string path) {
  {
    PortableStateScope scope(getModule<Module>());
    app::ModuleWidget::loadAction(path);
  }
  finishPortableRestore();
}
void Beekapoo::save(std::string path) {
  prepareContainedSave();
  PortableStateScope scope(getModule<Module>());
  app::ModuleWidget::save(path);
}

struct PortableSelectionScope {
  std::vector<std::unique_ptr<PortableStateScope>> scopes;
  PortableSelectionScope() {
    for (auto* owner : ScopedGroupCopyPolicy::selected()) {
      owner->prepareContainedSave();
      scopes.emplace_back(new PortableStateScope(owner->getModule<Module>()));
    }
  }
};
json_t* portableBeekapooSelection() {
  PortableSelectionScope scope;
  return APP->scene->rack->selectionToJson();
}
void copyBeekapooSelection() {
  PortableSelectionScope scope;
  APP->scene->rack->copyClipboardSelection();
}
void saveBeekapooSelection(const std::string& path) {
  PortableSelectionScope scope;
  APP->scene->rack->saveSelection(path);
}

// Preserve Rack's native preset menu, including installed presets and nested
// directories. Only submenu actions opt in; root Delete/Bypass/etc do not.
// Wrapping on submenu creation avoids depending on translated menu labels.
struct PortablePresetMenuItem : ui::MenuItem {
  WeakPtr<Beekapoo> owner;
  std::unique_ptr<ui::MenuItem> original;
  bool portable;
  PortablePresetMenuItem(Beekapoo* group, ui::MenuItem* item, bool enabled)
      : owner(group), original(item), portable(enabled) {
    text = item->text;
    rightText = item->rightText;
    disabled = item->disabled;
  }
  static void wrap(ui::Menu* menu, Beekapoo* owner, bool portable) {
    if (!menu) return;
    for (auto next = menu->children.begin(); next != menu->children.end();) {
      auto* item = dynamic_cast<ui::MenuItem*>(*next++);
      if (!item || dynamic_cast<PortablePresetMenuItem*>(item)) continue;
      auto* replacement = new PortablePresetMenuItem(owner, item, portable);
      menu->addChildAbove(replacement, item);
      menu->removeChild(item);
    }
  }
  ui::Menu* createChildMenu() override {
    auto* menu = original->createChildMenu();
    if (owner) wrap(menu, owner.get(), true);
    return menu;
  }
  void step() override {
    original->step();
    text = original->text;
    rightText = original->rightText;
    disabled = original->disabled;
    ui::MenuItem::step();
  }
  void onAction(const ActionEvent& e) override {
    if (!owner) return;
    if (portable) {
      owner->prepareContainedSave();
      {
        PortableStateScope scope(owner->getModule<Module>());
        original->onAction(e);
      }
      if (owner) owner->finishPortableRestore();
    } else {
      original->onAction(e);
    }
  }
};
void Beekapoo::wrapPresetMenu(ui::Menu* menu) {
  PortablePresetMenuItem::wrap(menu, this, false);
}
