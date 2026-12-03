#pragma once
// Display-only names owned by the Beek. Never change source quantities or
// ports.
std::string Beekapoo::sourceLabel(LabelKey key) {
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
    if (arrangeByModule && p.id != key.module) continue;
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
    auto* child = find(key.module);
    if (!child || !contains(child->module)) continue;
    if (text.empty())
      customLabels.erase(key);
    else
      customLabels[key] = text;
  }
  layoutControls();
  saveGroup();
  finishAction(action);
}
void Beekapoo::appendLabelMenu(ui::Menu* menu, LabelKey key, bool grouped) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(new ui::MenuSeparator);
  menu->addChild(createMenuLabel("Beekapoo"));
  if (key.kind == 0) appendParameterLockItem(menu, key.module, key.index);
  bool shared = grouped && labelTargets(key, true).size() > 1;
  menu->addChild(createMenuItem(shared ? "Rename group" : "Rename", "",
                                [live, key, shared] {
                                  if (live) live->editControlLabel(key, shared);
                                }));
  if (shared)
    menu->addChild(createMenuItem("Rename this", "", [live, key] {
      if (live) live->editControlLabel(key, false);
    }));
  menu->addChild(createMenuItem(
      "Clear custom name", "",
      [live, key] {
        if (live) live->setControlLabels({key}, "");
      },
      !customLabels.count(key)));
}
void Beekapoo::editControlLabel(LabelKey key, bool grouped) {
  if (!module) return;
  if (nameEditor) {
    nameEditor->hide();
    nameEditor->requestDelete();
  }
  auto* editor = new BeekNameEditor(this);
  editor->heading = memberName(key.module) + ": " + sourceLabel(key);
  editor->field->setText(controlLabel(key, sourceLabel(key)));
  editor->field->placeholder = sourceLabel(key);
  editor->field->selectAll();
  WeakPtr<Beekapoo> live = this;
  auto keys = labelTargets(key, grouped);
  editor->saveText = [live, keys](const std::string& text) {
    if (live) live->setControlLabels(keys, text);
  };
  nameEditor = editor;
  APP->scene->addChild(editor);
  editor->step();
}
