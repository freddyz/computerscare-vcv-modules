#pragma once
// Display-only names owned by the Beek. Never change source quantities or
// ports.
std::string Beekapoo::sourceLabel(LabelKey key) {
  if (key.kind == customHeadingLabel) {
    auto* b = customization.custom.find(key.module);
    return b ? b->title : "";
  }
  if (key.kind == moduleHeadingLabel) return memberName(key.module);
  auto* child = find(key.module);
  if (!child || !child->module) return "";
  if (key.kind == 0) {
    auto* q = child->module->getParamQuantity(key.index);
    return q ? q->getLabel() : "Parameter";
  }
  for (const auto& p : ports)
    if (p.id == key.module && p.portId == key.index &&
        p.input == (key.kind == 1) && !p.shared.label.empty())
      return p.shared.label;
  auto* port =
      key.kind == 1 ? child->getInput(key.index) : child->getOutput(key.index);
  auto* info = port ? port->getPortInfo() : nullptr;
  return info ? info->getName() : "Port";
}
std::vector<LabelKey> Beekapoo::labelTargets(LabelKey key, bool grouped) {
  std::vector<LabelKey> result{key};
  if (!grouped || key.kind != 0) return result;
  auto family = paramFamily(sourceLabel(key));
  auto name = controlLabel(key, "");
  for (const auto& p : parameters) {
    if (p.id == key.module && p.paramId == key.index) continue;
    if (customization.custom.active) {
      if (customization.custom.owner({p.id, PanelKey::Param, p.paramId}) !=
          customization.custom.owner({key.module, PanelKey::Param, key.index}))
        continue;
    } else if (arrangeByModule && p.id != key.module)
      continue;
    LabelKey other{p.id, 0, p.paramId};
    if (paramFamily(sourceLabel(other)) == family &&
        controlLabel(other, "") == name)
      result.push_back(other);
  }
  return result;
}
void Beekapoo::setControlLabels(const std::vector<LabelKey>& keys,
                                const std::string& text) {
  auto* action = beginAction("rename exposed label");
  for (auto key : keys) {
    if (key.kind == customHeadingLabel) {
      if (auto* b = customization.custom.find(key.module)) b->name = text;
      continue;
    }
    auto* child = find(key.module);
    if (!child || !contains(child->module)) continue;
    if (text.empty())
      customization.labels.erase(key);
    else
      customization.labels[key] = text;
  }
  layoutControls();
  saveGroup();
  finishAction(action);
}
void Beekapoo::appendLabelMenu(ui::Menu* menu, LabelKey key, bool grouped) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(new ui::MenuSeparator);
  menu->addChild(createMenuLabel("Beekapoo"));
  appendExposureItem(menu, key);
  if (key.kind == 0) appendParameterLockItem(menu, key.module, key.index);
  menu->addChild(new ui::MenuSeparator);
  if (key.kind == 0) {
    appendSizeMenu(menu, key);
    appendFaceChoices(menu, switchKey(key), {key});
  }
  menu->addChild(createMenuItem("Rename control", "", [live, key] {
    if (live) live->editControlLabel(key, false);
  }));
  if (grouped && labelTargets(key, true).size() > 1)
    menu->addChild(createMenuItem("Rename control group", "", [live, key] {
      if (live) live->editControlLabel(key, true);
    }));
  menu->addChild(createCheckMenuItem(
      "Show label", "",
      [live, key] {
        return live && !live->customization.looks.get(key).hidden;
      },
      [live, key] {
        if (live)
          live->changeLooks([&](PanelLooks& c) {
            auto& h = c.overrides[key].hidden;
            h = !h;
          });
      }));
  appendModuleRename(menu, key.module);
  menu->addChild(createMenuItem(
      "Clear custom name", "",
      [live, key] {
        if (live) live->setControlLabels({key}, "");
      },
      !customization.labels.count(key)));
}
void Beekapoo::appendModuleRename(ui::Menu* menu, int64_t id) {
  if (!arrangeByModule || customization.custom.active) return;
  WeakPtr<Beekapoo> live = this;
  menu->addChild(createMenuItem("Rename module", "", [live, id] {
    if (live) live->editControlLabel({id, moduleHeadingLabel, 0}, false);
  }));
}
void Beekapoo::editControlLabel(LabelKey key, bool grouped) {
  editCaption(labelTargets(key, grouped));
}
void Beekapoo::editCaption(std::vector<LabelKey> keys) {
  if (keys.empty() || !module ||
      (keys.front().kind != customHeadingLabel && !find(keys.front().module)))
    return;
  if (nameEditor) {
    nameEditor->hide();
    nameEditor->requestDelete();
  }
  auto* editor = new BeekNameEditor(this);
  editor->showCaption(std::move(keys));
  editor->resetButton->text = "Use calculated name";
  editor->resetButton->help = [] { return "Clear the custom label"; };
  editor->resetButton->action = [editor] {
    editor->field->setText("");
    editor->close(true);
  };
  nameEditor = editor;
  APP->scene->addChild(editor);
  editor->step();
}

int Beekapoo::editingCaption() const {
  auto* editor = dynamic_cast<BeekNameEditor*>(nameEditor.get());
  if (!editor || editor->keys.empty()) return -1;
  const auto& key = editor->keys.front();
  for (int i = 0; i < int(controlLabels.size()); ++i)
    for (const auto& k : controlLabels[i].targets)
      if (!(k < key) && !(key < k)) return i;
  return -1;
}

// Arrange intercepts pointer events before the native front controls see them.
// Use the same hit and caption identities as the front-panel highlight.
bool Beekapoo::highlightsSource(LabelKey key) const {
  auto* editor = dynamic_cast<BeekNameEditor*>(nameEditor.get());
  auto matches = [&](LabelKey target) {
    if (editor) return editor->targets(target);
    if (!arranging) return false;
    if (hoveredCaption >= 0 && hoveredCaption < int(controlLabels.size())) {
      for (const auto& k : controlLabels[hoveredCaption].targets)
        if (!(k < target) && !(target < k)) return true;
      return false;
    }
    if (arrangeOver < 0 || arrangeOver >= int(arrangeSlots.size()))
      return false;
    const auto& slot = arrangeSlots[arrangeOver].key;
    if (customization.custom.active && slot.kind == PanelKey::Block)
      return target.kind == customHeadingLabel && target.module == slot.module;
    int kind = slot.kind == PanelKey::CommonInput    ? 1
               : slot.kind == PanelKey::CommonOutput ? 2
                                                     : slot.source().kind;
    return target.module == slot.module && target.kind == kind &&
           target.index == slot.index;
  };
  if (matches(key)) return true;
  if (customization.custom.active && key.kind == moduleHeadingLabel) {
    for (auto& b : customization.custom.blocks)
      if (matches({b.id, customHeadingLabel, 0}))
        for (auto& p : parameters)
          if (p.id == key.module &&
              customization.custom.owner({p.id, PanelKey::Param, p.paramId}) ==
                  b.id)
            return true;
  }
  // Include the other original inputs driven by a shared front jack.
  if (key.kind == 1)
    for (const auto& port : ports)
      if (port.input && port.shared.key >= 0 &&
          port.targets(key.module, key.index) &&
          matches({port.id, 1, port.portId}))
        return true;
  return false;
}
