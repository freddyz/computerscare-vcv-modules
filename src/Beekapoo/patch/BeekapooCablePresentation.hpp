#pragma once
// Native cable endpoints describe the DSP route. A proxy input belongs to
// this container in Rack, but logically ends at one of its child inputs.
const Beekapoo::Port* Beekapoo::inputRoute(const engine::Cable* cable) const {
  if (cable->inputModule != module) return nullptr;
  for (const auto& p : ports)
    if (p.route >= 0 && cable->inputId == Module::inputBase + p.route)
      return &p;
  return nullptr;
}
bool Beekapoo::panelEndpoint(int64_t id, int port, bool input) const {
  for (const auto& p : ports)
    if (p.id == id && p.portId == port && p.input == input) return true;
  return false;
}
Beekapoo::CableRole Beekapoo::cableRole(const engine::Cable* cable) const {
  if (inputBridge(cable)) return CableRole::Bridge;
  const auto* route = inputRoute(cable);
  bool in = route || contains(cable->inputModule);
  bool out = contains(cable->outputModule);
  if (!in && !out) return CableRole::Unrelated;
  if (in != out) return CableRole::Panel;
  bool mappedInput =
      route || panelEndpoint(cable->inputModule->id, cable->inputId, true);
  bool mappedOutput =
      panelEndpoint(cable->outputModule->id, cable->outputId, false);
  return panelCableIds.count(cable->id) && mappedInput && mappedOutput
             ? CableRole::Panel
             : CableRole::Internal;
}
// Cable drawing can be overridden by other plugins. Only Beekapoo's own
// routing decides which cables a gesture is allowed to pick up.
bool protectCable(Beekapoo* owner, const engine::Cable* cable) {
  if (!owner || !cable) return false;
  auto role = owner->cableRole(cable);
  return role == Beekapoo::CableRole::Bridge ||
         (!owner->expanded && role == Beekapoo::CableRole::Internal);
}

struct VisiblePortDeleteItem : ui::MenuItem {
  WeakPtr<Beekapoo> owner;
  WeakPtr<app::PortWidget> source;
  WeakPtr<app::CableWidget> expected;
  int64_t cableId = -1;
  bool editing = false;
  void onAction(const ActionEvent&) override {
    if (disabled || !owner || !source || !expected || !expected->cable ||
        expected->cable->id != cableId)
      return;
    // An undoable Rack delete-by-ID action could target the saved cable
    // directly.
    auto remove = [&] {
      ScopedVisiblePortCables scope(owner.get(), source.get(), true);
      if (owner->homeRack->getTopCable(source.get()) == expected.get())
        source->deleteTopCableAction();
    };
    if (editing)
      owner->withInputCablePresentation(source.get(), remove);
    else
      remove();
  }
};

// A Rack option to skip plugin extensions would avoid parsing the menu.
// PortWidget::createContextMenu() calls the plugin's appendContextMenu()
// even when we bypass its onButton(). Keep only Rack's native prefix while
// the public stack is still isolated. Reject unexpected layouts.
bool keepRackPortCommands(ui::Menu* menu, app::PortWidget* port) {
  auto it = menu->children.begin();
  auto next = [&]() -> widget::Widget* {
    return it == menu->children.end() ? nullptr : *it++;
  };
  auto command = [&](const char* key) {
    auto* item = dynamic_cast<ui::MenuItem*>(next());
    return item && item->text == string::translate(key);
  };
  if (!dynamic_cast<ui::MenuLabel*>(next()) ||
      !command("PortWidget.deleteTopCable") ||
      !command("PortWidget.cloneTopCable") ||
      !command("PortWidget.createCableTop") ||
      !dynamic_cast<ui::MenuSeparator*>(next()))
    return false;
  for (size_t i = 0; i < settings::cableColors.size(); ++i)
    if (!dynamic_cast<ui::MenuItem*>(next())) return false;
  auto count = APP->scene->rack->getCompleteCablesOnPort(port).size();
  if (count) {
    if (!dynamic_cast<ui::MenuSeparator*>(next()) ||
        !dynamic_cast<ui::MenuLabel*>(next()))
      return false;
    for (size_t i = 0; i < count; ++i)
      if (!dynamic_cast<ui::ColorDotMenuItem*>(next())) return false;
    if (count > 1 && !command("PortWidget.allCables")) return false;
  }
  while (it != menu->children.end()) {
    auto* child = *it++;
    menu->removeChild(child);
    delete child;
  }
  return true;
}

void protectPortMenu(ui::Menu* menu, Beekapoo* owner, app::PortWidget* port,
                     bool editing, bool protectedStack) {
  if (!owner || !port) return;
  // Stable Rack command IDs would remove the need to match translated text.
  // Rack looks up the top plug again when the action runs. Identify the
  // localized Rack commands together. Plugins can supply entirely different
  // menus (e.g. Macro's second item changes the output voltage).
  const auto deleteText = string::translate("PortWidget.deleteTopCable");
  const auto cloneText = string::translate("PortWidget.cloneTopCable");
  const auto shortcut = widget::getKeyCommandName(0, RACK_MOD_SHIFT) +
                        string::translate("key.click");
  // Trim extensions before retaining pointers to any menu items.
  if (protectedStack && !keepRackPortCommands(menu, port))
    menu->clearChildren();
  ui::MenuItem* remove = nullptr;
  int deletes = 0, clones = 0;
  for (auto* child : menu->children) {
    auto* item = dynamic_cast<ui::MenuItem*>(child);
    if (!item) continue;
    if (item->text == deleteText && item->rightText == shortcut) {
      ++deletes;
      remove = item;
    }
    if (item->text == cloneText) ++clones;
  }
  // Only replace an unknown menu when we explicitly asked Rack to build
  // one for private wiring. Leave third-party menus on ordinary jacks alone.
  if (deletes != 1 || clones != 1) {
    if (!protectedStack) return;
    menu->clearChildren();
    remove = nullptr;
  }
  auto* safe = new VisiblePortDeleteItem;
  safe->owner = owner;
  safe->source = port;
  safe->editing = editing;
  safe->expected = owner->homeRack->getTopCable(port);
  if (safe->expected && safe->expected->cable)
    safe->cableId = safe->expected->cable->id;
  if (!remove) {
    safe->text = deleteText;
    safe->rightText = shortcut;
    safe->disabled = !safe->expected || safe->cableId < 0;
    menu->addChild(safe);
    return;
  }
  safe->text = remove->text;
  safe->rightText = remove->rightText;
  safe->disabled = remove->disabled || !safe->expected;
  menu->addChildAbove(safe, remove);
  menu->removeChild(remove);
  delete remove;
}

bool Beekapoo::reconcileCablePresentation() {
  if (cableMutationDepth()) return false;
  uint64_t topology = cableTopologyHash(homeRack);
  auto add = [&](uint64_t value) {
    topology = (topology ^ value) * 1099511628211ull;
  };
  add(expanded);
  for (const auto& member : members) add(member.id);
  for (const auto& p : ports) {
    add(p.id);
    add(p.portId);
    add(p.input);
    add(p.route);
  }
  for (auto id : panelCableIds) add(id);
  for (auto id : internalCableIds) add(id);
  if (presentationReady && presentationTopology == topology) return false;
  presentationTopology = topology;
  presentationReady = true;
  std::set<int64_t> current, routed;
  bool changed = false;
  for (auto* cw : homeRack->getCompleteCables()) {
    if (discardInvalidBridge(cw)) continue;
    auto* c = cw->cable;
    current.insert(c->id);
    // A native drag/Undo can complete a panel loopback without passing
    // through PortFace::onDragDrop. Infer only genuinely exposed endpoints.
    auto* route = inputRoute(c);
    if (route) routed.insert(c->id);
    bool mappedInput =
        route || panelEndpoint(c->inputModule->id, c->inputId, true);
    bool mappedOutput = panelEndpoint(c->outputModule->id, c->outputId, false);
    if (!expanded && !knownCableIds.count(c->id) &&
        !internalCableIds.count(c->id) && mappedInput && mappedOutput)
      changed |= panelCableIds.insert(c->id).second;
    auto role = cableRole(c);
    if (role == CableRole::Unrelated) continue;
    changed |= !knownCableIds.count(c->id);
    if (role == CableRole::Internal) {
      // Repair old merge snapshots too. Keeping a shared route does not mean
      // that its source has a front-panel jack.
      changed |= panelCableIds.erase(c->id) != 0;
      changed |= internalCableIds.insert(c->id).second;
    } else if (role == CableRole::Panel) {
      changed |= internalCableIds.erase(c->id) != 0;
    }
    bool visible =
        role != CableRole::Bridge && (expanded || role == CableRole::Panel);
    cw->visible = visible;
    showPlugs(cw, visible);
  }
  knownCableIds = std::move(current);
  changed |= routedCableIds != routed;
  routedCableIds = std::move(routed);
  for (auto* ids : {&panelCableIds, &internalCableIds, &routedCableIds})
    for (auto it = ids->begin(); it != ids->end();)
      if (!knownCableIds.count(*it)) {
        it = ids->erase(it);
        changed = true;
      } else
        ++it;
  for (auto it = plugWidgets.begin(); it != plugWidgets.end();)
    if (!knownCableIds.count(it->first))
      it = plugWidgets.erase(it);
    else
      ++it;
  return changed;
}

inline void reconcileBeekCables() {
  if (cableMutationDepth() || !APP || !APP->scene) return;
  std::vector<WeakPtr<Beekapoo>> owners;
  for (auto* w : APP->scene->rack->getModules())
    if (auto* owner = dynamic_cast<Beekapoo*>(w)) owners.push_back(owner);
  for (auto& owner : owners)
    if (owner) {
      owner->resetNameTopology();
      owner->step();
      owner->resetNameTopology();
    }
}
