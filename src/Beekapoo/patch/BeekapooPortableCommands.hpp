#pragma once
// Rack serialization context could replace these per-command scopes.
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

// Rack filters selection cables by their engine modules. Exposed jacks
// belong to hidden children, so serialize those endpoints through spare
// container ports, with an explicit map back to the children on import.
// Only CableWidget serialization pointers are borrowed; live engine cables,
// native plugs, and selection membership are never changed.
struct PortableSelectionScope {
  struct Group {
    Module* module;
    json_t* previous;
    json_t* contents;
    std::set<int> used;
  };
  struct Wire {
    app::CableWidget* widget;
    engine::Cable* original;
    std::unique_ptr<engine::Cable> serialized;
  };
  std::vector<Group> groups;
  std::vector<Wire> wires;
  PortableSelectionScope()
      : PortableSelectionScope(ScopedGroupCopyPolicy::selected()) {
    captureSelectionMappings();
  }
  explicit PortableSelectionScope(const std::vector<Beekapoo*>& owners) {
    auto* rack = APP->scene->rack;
    std::set<engine::Module*> selected;
    for (auto* w : rack->getSelected()) selected.insert(w->module);
    try {
      for (auto* owner : owners) {
        owner->prepareContainedSave();
        auto* m = owner->getModule<Module>();
        auto* contents = owner->portableContents(false);
        groups.push_back({m, m->copyContents, contents, {}});
        for (const auto& p : owner->ports)
          if (p.route >= 0) groups.back().used.insert(p.route);
      }
      auto ownerOf = [&](engine::Module* m) {
        for (size_t i = 0; i < owners.size(); ++i)
          if (owners[i]->contains(m)) return int(i);
        return -1;
      };
      auto endpoint = [&](int group, engine::Module*& m, int& port,
                          bool input) {
        if (group < 0) return;
        auto& g = groups[group];
        auto* entries = json_object_get(g.contents, "selectionPorts");
        if (!entries) {
          entries = json_array();
          json_object_set_new(g.contents, "selectionPorts", entries);
        }
        int slot = -1;
        for (size_t i = 0; i < json_array_size(entries); ++i) {
          auto* e = json_array_get(entries, i);
          if (json_integer_value(json_object_get(e, "module")) == m->id &&
              json_integer_value(json_object_get(e, "port")) == port &&
              json_is_true(json_object_get(e, "input")) == input)
            slot = json_integer_value(json_object_get(e, "slot"));
        }
        if (slot < 0) {
          for (slot = Module::routeCapacity - 1;
               slot >= 0 && g.used.count(slot); --slot) {
          }
          if (slot < 0)
            throw Exception("Too many exposed connections to save selection");
          g.used.insert(slot);
          json_array_append_new(
              entries,
              json_pack("{s:i,s:I,s:i,s:b}", "slot", slot, "module",
                        json_int_t(m->id), "port", port, "input", input));
        }
        m = g.module;
        port = slot + (input ? Module::inputBase : 0);
      };
      for (auto* cw : rack->getCompleteCables()) {
        auto* c = cw->cable;
        int in = ownerOf(c->inputModule), out = ownerOf(c->outputModule);
        if ((in < 0 && out < 0) || (in >= 0 && in == out)) continue;
        // Internal wires and routed self-patches are already in contents.
        bool internal = false;
        for (auto* owner : owners)
          internal |=
              owner->inputBridge(c) ||
              (owner->inputRoute(c) && owner->contains(c->outputModule));
        if (internal || (in < 0 && !selected.count(c->inputModule)) ||
            (out < 0 && !selected.count(c->outputModule)))
          continue;
        std::unique_ptr<engine::Cable> copy(new engine::Cable(*c));
        endpoint(in, copy->inputModule, copy->inputId, true);
        endpoint(out, copy->outputModule, copy->outputId, false);
        wires.push_back({cw, c, std::move(copy)});
      }
    } catch (...) {
      for (auto& g : groups) json_decref(g.contents);
      throw;
    }
    for (auto& g : groups) g.module->copyContents = g.contents;
    for (auto& w : wires) w.widget->cable = w.serialized.get();
  }
  ~PortableSelectionScope() {
    for (auto& w : wires) w.widget->cable = w.original;
    for (auto& g : groups) {
      g.module->copyContents = g.previous;
      json_decref(g.contents);
    }
  }
};
json_t* portableBeekapooSelection() {
  PortableSelectionScope scope;
  return APP->scene->rack->selectionToJson();
}
void copyBeekapooSelection() {
  try {
    PortableSelectionScope scope;
    APP->scene->rack->copyClipboardSelection();
  } catch (const std::exception& e) {
    osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, e.what());
  }
}
void saveBeekapooSelection(const std::string& path) {
  try {
    PortableSelectionScope scope;
    APP->scene->rack->saveSelection(path);
  } catch (const std::exception& e) {
    osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, e.what());
  }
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
