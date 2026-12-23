#pragma once
// Flatten selected Beeks through the same native Eject history, then group
// the released modules. Module/cable IDs survive, including stacked inputs
// and feedback patched through the previous panels. One Undo restores all.
// Snapshot controls and routing before changing membership. Both entry points
// (Create Beek and logo absorption) restore the same independent shared routes
// and panel intent, then classify cables against the final membership.
struct MergedControls {
  struct Mapping {
    int64_t id;
    int port;
    bool input;
    Beekapoo::SharedInput shared;
  };
  PanelCustomization customization;
  bool grouped = false, groupedPorts = false;
  std::vector<Mapping> mappings;
  std::set<std::pair<int64_t, int>> parameters, locks;
  std::set<int64_t> panels, routed;
  MergeExposure choice;
  std::set<int64_t> keep;
  explicit MergedControls(MergeExposure choice = {}) : choice(choice) {}
  void collect(Beekapoo* owner) {
    if (choice.mode == MergeExposure::Source &&
        owner->module->id == choice.source)
      for (const auto& member : owner->members) keep.insert(member.id);
    if (customization.order.saved.empty() &&
        !owner->customization.order.saved.empty()) {
      grouped = owner->arrangeByModule;
      groupedPorts = owner->groupPortsByModule;
    }
    customization.append(owner->customization);
    for (const auto& p : owner->parameters)
      parameters.insert({p.id, p.paramId});
    locks.insert(owner->randomLocks.begin(), owner->randomLocks.end());
    panels.insert(owner->panelCableIds.begin(), owner->panelCableIds.end());
    routed.insert(owner->routedCableIds.begin(), owner->routedCableIds.end());
    for (const auto& p : owner->ports) {
      auto shared = p.shared;
      shared.incoming.clear();
      for (auto* cw : owner->homeRack->getCompleteCables())
        if (owner->inputRoute(cw->cable) == &p)
          shared.incoming.insert(cw->cable->id);
      mappings.push_back({p.id, p.portId, p.input, shared});
    }
    for (auto* cw : owner->homeRack->getCompleteCables()) {
      if (owner->inputRoute(cw->cable)) routed.insert(cw->cable->id);
      if (owner->cableRole(cw->cable) == Beekapoo::CableRole::Panel)
        panels.insert(cw->cable->id);
    }
  }
  void apply(Beekapoo* owner) const {
    owner->customization = customization;
    owner->randomLocks.insert(locks.begin(), locks.end());
    owner->panelCableIds.insert(panels.begin(), panels.end());
    owner->routedCableIds.insert(routed.begin(), routed.end());
    for (const auto& p : parameters) owner->exposeParameter(p.first, p.second);
    for (const auto& p : mappings)
      if (auto* w = owner->find(p.id)) {
        auto* source = p.input ? w->getInput(p.port) : w->getOutput(p.port);
        if (source && p.shared.key >= 0) {
          // Collapse can automatically expose the temporary first destination.
          // Replace that provisional mapping before restoring independent
          // buses.
          for (auto it = owner->ports.begin(); it != owner->ports.end();) {
            if (it->input && it->id == p.id && it->portId == p.port &&
                it->shared.key < 0) {
              owner->detachInput(*it);
              owner->controls->removeChild(it->face);
              delete it->face;
              it = owner->ports.erase(it);
            } else
              ++it;
          }
          owner->expose(w, source, -1, -1, p.shared);
        } else if (source)
          owner->expose(w, source);
      }
    // Restore routes first. Only unpatched jacks can be removed safely.
    if (choice.mode != MergeExposure::All) {
      owner->clearExposureMappings(3, keep);
      if (choice.mode == MergeExposure::Random)
        owner->exposeSelectionDefaults();
    }
  }
};
inline bool canCreateSelectedGroup() {
  auto* rack = APP->scene->rack;
  auto selected = rack->getSelected();
  if (selected.size() < 2) return false;
  for (auto* w : selected) {
    if (!w->module || !w->visible) return false;
    for (auto* other : rack->getModules())
      if (auto* group = dynamic_cast<Beekapoo*>(other))
        if (group->contains(w->module) && !selected.count(group)) return false;
  }
  return true;
}
inline void createSelectedGroup(MergeExposure choice = {}) {
  if (!canCreateSelectedGroup()) return;
  auto* rack = APP->scene->rack;
  auto selected = rack->getSelected();
  Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
  std::set<int64_t> children;
  std::vector<int64_t> owners;
  MergedControls controls(choice);
  for (auto* w : selected) {
    minimum.x = std::min(minimum.x, w->box.pos.x);
    minimum.y = std::min(minimum.y, w->box.pos.y);
    maximum.x = std::max(maximum.x, w->box.getRight());
    maximum.y = std::max(maximum.y, w->box.getBottom());
    if (auto* group = dynamic_cast<Beekapoo*>(w)) {
      owners.push_back(w->module->id);
      for (const auto& member : group->members) children.insert(member.id);
      controls.collect(group);
    } else
      children.insert(w->module->id);
  }
  auto* module = modelComputerscareBeekapoo->createModule();
  static_cast<Module*>(module)->panelWidth.store(8 * RACK_GRID_WIDTH);
  APP->engine->addModule(module);
  app::ModuleWidget* widget = nullptr;
  try {
    widget = modelComputerscareBeekapoo->createModuleWidget(module);
  } catch (...) {
    APP->engine->removeModule(module);
    delete module;
    throw;
  }
  auto* group = static_cast<Beekapoo*>(widget);
  group->box.pos =
      Vec(maximum.x + RACK_GRID_WIDTH, maximum.y + RACK_GRID_HEIGHT);
  rack->setModulePosNearest(group, group->box.pos);
  rack->addModule(group);
  CableMutation mutation;
  auto* transaction = new TopologyHistory(module->id);
  transaction->name = "create Beekapoo";
  auto* add = new history::ModuleAdd;
  add->setModule(group);
  transaction->push(add);
  for (auto id : owners)
    if (auto* old = dynamic_cast<Beekapoo*>(rack->getModule(id)))
      old->ejectAction(transaction, false);
  rack->deselectAll();
  for (auto id : children)
    if (auto* w = rack->getModule(id)) rack->select(w, true);
  auto* change = group->beginAction("create Beekapoo");
  group->collapse();
  if (!controls.customization.order.saved.empty()) {
    group->arrangeByModule = controls.grouped;
    group->groupPortsByModule = controls.groupedPorts;
  }
  controls.apply(group);
  if (owners.size() < 2 && preferences().startEmpty) {
    group->clearExposureMappings(3);
    group->layoutControls();
  } else if (owners.size() < 2)
    group->exposeSelectionDefaults();
  group->syncInputCables(false);
  mutation.finish();
  group->step();
  group->refreshGeneratedName();
  // The name is generated after the topology transaction finishes. Reflow
  // the header now, before presenting or recording the completed panel.
  group->layoutControls();
  group->saveGroup();
  rack->setModulePosNearest(group, minimum);
  rack->deselectAll();
  rack->select(group, true);
  change->newModuleJ = group->toJson();
  change->after.capture();
  transaction->push(change);
  APP->history->push(transaction);
}

// Absorb other containers into this owner instead of creating a replacement.
// Their native Eject transactions preserve IDs; re-exposure restores input
// shared inputs, locks and feedback, including connections between the old
// panels.
void Beekapoo::mergeSelection(MergeExposure choice) {
  auto* rack = homeRack;
  std::vector<int64_t> owners;
  std::set<int64_t> children;
  MergedControls controls(choice);
  controls.collect(this);
  for (auto* selected : rack->getSelected()) {
    if (!canAbsorb(selected)) continue;
    if (auto* other = dynamic_cast<Beekapoo*>(selected)) {
      owners.push_back(other->module->id);
      for (const auto& member : other->members) children.insert(member.id);
      controls.collect(other);
    } else
      children.insert(selected->module->id);
  }
  if (owners.empty()) return;
  CableMutation mutation;
  auto* transaction = new TopologyHistory(module->id);
  transaction->name = "merge Beekapoos";
  // Leaving Edit must finish the packed transition before absorbing another
  // owner. Merely detaching the editor leaves expanded originals in Rack and
  // makes addSelection() preserve that unintended expanded state.
  if (editSession)
    groupAction(true, false, transaction);
  else
    closeView();
  for (auto id : owners)
    if (auto* other = dynamic_cast<Beekapoo*>(rack->getModule(id)))
      other->ejectAction(transaction, false);
  rack->deselectAll();
  for (auto id : children)
    if (auto* w = rack->getModule(id)) rack->select(w, true);
  addSelection(transaction, true);
  auto* change = beginAction("restore merged controls");
  controls.apply(this);
  syncInputCables(expanded);
  layoutControls();
  mutation.finish();
  step();
  saveGroup();
  finishAction(change, transaction);
  rack->deselectAll();
  rack->select(this, true);
  APP->history->push(transaction);
}

struct MergeSourceItem : ui::MenuItem {
  WeakPtr<Beekapoo> source;
  ~MergeSourceItem() override {
    if (source) source->mergeHighlighted = false;
  }
  void onEnter(const EnterEvent& e) override {
    ui::MenuItem::onEnter(e);
    if (source) source->mergeHighlighted = true;
  }
  void onLeave(const LeaveEvent& e) override {
    if (source) source->mergeHighlighted = false;
    ui::MenuItem::onLeave(e);
  }
};

inline void chooseMergeExposure(Beekapoo* destination) {
  auto* rack = APP->scene->rack;
  std::vector<Beekapoo*> sources;
  if (destination) sources.push_back(destination);
  std::set<int64_t> selection;
  for (auto* w : rack->getSelected()) {
    if (!w->module) return;
    selection.insert(w->module->id);
    if (destination && !destination->canAbsorb(w)) continue;
    if (auto* owner = dynamic_cast<Beekapoo*>(w)) sources.push_back(owner);
  }
  if (sources.size() < 2) {
    if (!destination) createSelectedGroup();
    return;
  }
  std::sort(sources.begin() + (destination ? 1 : 0), sources.end(),
            [](Beekapoo* a, Beekapoo* b) {
              return a->box.pos.y == b->box.pos.y ? a->box.pos.x < b->box.pos.x
                                                  : a->box.pos.y < b->box.pos.y;
            });
  int64_t target = destination ? destination->module->id : -1;
  auto merge = [target, selection](MergeExposure choice) {
    auto* rack = APP->scene->rack;
    if (rack->getSelected().size() != selection.size()) return;
    for (auto* w : rack->getSelected())
      if (!w->module || !selection.count(w->module->id)) return;
    if (target < 0) {
      createSelectedGroup(choice);
      return;
    }
    auto* owner = dynamic_cast<Beekapoo*>(rack->getModule(target));
    if (owner && owner->canAddSelection()) owner->mergeSelection(choice);
  };
  auto* menu = createMenu();
  menu->addChild(createMenuLabel("Exposures after merge"));
  menu->addChild(createMenuItem(
      "Random exposures", "", [merge] { merge(MergeExposure::Random); }, false,
      true));
  menu->addChild(createMenuItem(
      "No exposures", "", [merge] { merge(MergeExposure::Empty); }, false,
      true));
  menu->addChild(new ui::MenuSeparator);
  int number = 0;
  for (auto* source : sources) {
    auto id = source->module->id;
    auto name = source->getModule<Module>()->displayPatchName(
        source->appearance.modules);
    auto label = "Keep from " + std::to_string(++number) + ". " +
                 (name.empty() ? "Beekapoo" : name);
    auto* item = createMenuItem<MergeSourceItem>(
        label, source == destination ? "Destination" : "",
        [merge, id] { merge({MergeExposure::Source, id}); }, false, true);
    item->source = source;
    menu->addChild(item);
  }
  menu->addChild(createMenuItem(
      "Keep all exposures", "", [merge] { merge(MergeExposure::All); }, false,
      true));
  menu->addChild(createMenuLabel("Patched jacks stay exposed"));
}
